#include "followthrough.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <QByteArray>
#include <QSaveFile>
#include <QTemporaryDir>
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <memory>
#include <regex>
#include <sstream>

namespace miner::program::followthrough {
namespace {
bool hex(const std::string &value, std::size_t size) {
  return value.size() == size && value.find_first_not_of("0123456789abcdef") == value.npos;
}

const std::map<std::string, std::pair<const char *, unsigned>> digest_tools{
    {"sha256", {"/usr/bin/sha256sum", 64}}, {"sha512", {"/usr/bin/sha512sum", 128}},
    {"b2", {"/usr/bin/b2sum", 128}}};

std::string digest(const Path &path, const std::string &algorithm) {
  const auto out = run({digest_tools.at(algorithm).first, path}, bounded());
  const auto value = out.substr(0, out.find(' '));
  check(hex(value, digest_tools.at(algorithm).second), "Invalid digest tool output");
  return value;
}

void atomic_bytes(const Path &path, const std::string &data) {
  QSaveFile file(QString::fromStdString(path.string()));
  check(file.open(QIODevice::WriteOnly) &&
            file.write(data.data(), data.size()) == static_cast<qint64>(data.size()) &&
            file.commit(), "Cannot publish " + path.string());
}

bool https(const std::string &url) {
  static const std::regex form(R"(https://[A-Za-z0-9.-]+(?::443)?/[A-Za-z0-9_./~%+?=&:@-]+)");
  return url.size() <= 1024 && std::regex_match(url, form);
}

std::uint64_t size_of(const Path &path) {
  return fs::is_regular_file(path) ? fs::file_size(path) : 0;
}

J cached_object(const Path &entry, const std::string &algorithm, const std::string &expected,
                std::uint64_t limit) {
  if (!fs::exists(entry)) return {};
  const auto receipt = load(entry);
  const auto file = verify_pin(receipt["artifact"], static_cast<unsigned>((limit + mib - 1) / mib));
  check(fs::file_size(file) <= limit && digest(file, algorithm) == expected,
        "Cached transfer conflicts with its authenticated digest");
  return receipt;
}

void allocate_download(Cache &cache, std::uint64_t limit) {
  check(!cache.offline, "Offline cache miss");
  cache.headroom(limit * 2);
  const auto used = cache.previously_reserved + cache.reserved;
  check(used <= cache.download_limit && limit <= cache.download_limit - used,
        "Download reservation exhausted");
  publish(cache.dir / "download-ledger.json", object({{"schema", "unllm.program-source-download-budget/1"},
      {"reserved_bytes", Json::UInt64(used + limit)}}));
  cache.reserved += limit;
}

void download(Cache &cache, const std::string &url, std::uint64_t limit, const Path &output,
              const std::string &activity, const Path &upload = {}) {
  allocate_download(cache, limit);
  Strings args{"/usr/bin/curl", "-q", "-fLsS", "--proto", "=https", "--proto-redir", "=https",
      "--max-redirs", "4", "--connect-timeout", "8", "--max-time", "50", "--max-filesize",
      std::to_string(limit), "--output", output};
  if (!upload.empty())
    append(args, {"--max-redirs", "0", "-H", "Content-Type: application/x-git-upload-pack-request",
        "-H", "Accept: application/x-git-upload-pack-result", "--data-binary", "@" + upload.string()});
  append(args, {"--", url});
  const auto fetched = execute(args, bounded(55000));
  const auto size = size_of(output);
  cache.transfers.append(object({{"url", url}, {"activity", activity}, {"bytes", Json::UInt64(size)},
                                  {"status", fetched.status}}));
  check(fetched.status == 0 && size > 0 && size <= limit, "Bounded HTTPS transfer failed: " + url + " " + fetched.err);
}

std::string_view packet(std::string_view &stream) {
  unsigned size = 0;
  check(stream.size() >= 4, "Truncated Git pkt-line");
  const auto end = stream.data() + 4;
  const auto result = std::from_chars(stream.data(), end, size, 16);
  check(result.ec == std::errc() && result.ptr == end && size <= stream.size() &&
        (size == 0 || size >= 4), "Invalid Git pkt-line size");
  const auto payload = stream.substr(4, size ? size - 4 : 0);
  stream.remove_prefix(size ? size : 4);
  return payload;
}

std::string encode_packet(const std::string &body) {
  char length[5];
  check(body.size() <= 65516, "Oversized Git upload request");
  std::snprintf(length, sizeof length, "%04x", static_cast<unsigned>(body.size() + 4));
  return length + body;
}

std::string advertised_revision(std::string_view stream, const std::string &ref) {
  check(packet(stream) == "# service=git-upload-pack\n" && packet(stream).empty(),
        "Unsupported Git HTTP advertisement");
  std::string exact, peeled;
  bool shallow = false;
  while (!stream.empty()) {
    auto payload = packet(stream);
    if (payload.empty()) continue;
    if (const auto nul = payload.find('\0'); nul != payload.npos) {
      const auto options = " " + std::string(payload.substr(nul + 1)) + " ";
      shallow = options.find(" shallow ") != options.npos && options.find(" side-band-64k ") != options.npos;
      payload = payload.substr(0, nul);
    }
    if (payload.ends_with('\n')) payload.remove_suffix(1);
    if (payload.size() < 42 || payload[40] != ' ') continue;
    const auto sha1 = std::string(payload.substr(0, 40));
    if (payload.substr(41) == ref && hex(sha1, 40)) exact = sha1;
    else if (payload.substr(41) == ref + "^{}" && hex(sha1, 40)) peeled = sha1;
  }
  check(shallow, "Git server lacks bounded shallow side-band transfer");
  if (hex(ref, 40)) return ref;
  check(!exact.empty(), "Pinned recipe tag was not advertised by the Git server");
  return peeled.empty() ? exact : peeled;
}

std::string expand(const std::string &value, const std::map<std::string, std::string> &vars) {
  static const std::regex variable(R"(\$\{([A-Za-z_][A-Za-z0-9_]*)\}|\$([A-Za-z_][A-Za-z0-9_]*))");
  std::string result;
  std::size_t cursor = 0;
  for (std::sregex_iterator i(value.begin(), value.end(), variable), end; i != end; ++i) {
    result += value.substr(cursor, i->position() - cursor);
    const auto key = (*i)[1].matched ? (*i)[1].str() : (*i)[2].str();
    check(vars.contains(key), "Unsupported recipe variable: " + key);
    result += vars.at(key);
    cursor = i->position() + i->length();
  }
  result += value.substr(cursor);
  check(result.find_first_of("$`\\\"'()<>;|\n\r") == result.npos,
        "Unsupported recipe expansion");
  return result;
}

Strings words(const std::string &data, const std::map<std::string, std::string> &vars) {
  Strings result;
  for (std::size_t i = 0; i < data.size();) {
    if (std::isspace(static_cast<unsigned char>(data[i]))) {
      ++i;
      continue;
    }
    if (data[i] == '#') {
      const auto newline = data.find('\n', i);
      i = newline == data.npos ? data.size() : newline + 1;
      continue;
    }
    if (data[i] == '\'' || data[i] == '"') {
      const char quote = data[i++];
      const auto end = data.find(quote, i);
      check(end != data.npos, "Unterminated static recipe string");
      const auto value = data.substr(i, end - i);
      result.push_back(quote == '\'' ? value : expand(value, vars));
      i = end + 1;
    } else {
      const auto end = data.find_first_of(" \t\r\n", i);
      result.push_back(expand(data.substr(i, end - i), vars));
      i = end == data.npos ? data.size() : end;
    }
    check(i == data.size() || std::isspace(static_cast<unsigned char>(data[i])),
          "Unsupported adjacent recipe tokens");
  }
  return result;
}

struct RecipeSource {
  std::string locator, name, algorithm, expected;
};

std::vector<RecipeSource> source_list(const std::string &recipe, const std::string &arch) {
  static const std::regex function(R"(^[[:blank:]]*(?:function[[:blank:]]+)?\w+[[:blank:]]*\([[:blank:]]*\))",
                                   std::regex::multiline);
  const auto start = std::sregex_iterator(recipe.begin(), recipe.end(), function);
  const auto globals = start == std::sregex_iterator() ? recipe : recipe.substr(0, start->position());
  static const std::regex assignment(R"(^([A-Za-z_][A-Za-z0-9_]*)=(\([^)]*\)|[^\r\n]+))",
                                     std::regex::multiline);
  std::map<std::string, Strings> arrays;
  std::map<std::string, std::string> vars{{"CARCH", arch}};
  for (std::sregex_iterator i(globals.begin(), globals.end(), assignment), end; i != end; ++i) {
    const auto key = (*i)[1].str(), data = (*i)[2].str();
    const bool source_array = key == "source" || key == "source_" + arch;
    const bool digest_array = std::ranges::any_of(digest_tools, [&](const auto &item) {
      return key == item.first + "sums" || key == item.first + "sums_" + arch;
    });
    try {
      if (source_array || digest_array) {
        check(!arrays.contains(key) && data.starts_with('(') && data.ends_with(')'),
              "Repeated or unsupported recipe source/checksum array");
        arrays[key] = words(data.substr(1, data.size() - 2), vars);
      } else if (!data.starts_with('(')) {
        vars.erase(key);
        const auto items = words(data, vars);
        if (items.size() == 1) vars[key] = items.front();
      }
    } catch (const std::exception &) {
      if (source_array || digest_array) throw;
      vars.erase(key);
    }
  }
  std::vector<RecipeSource> sources;
  for (const auto &suffix : {std::string(), "_" + arch}) {
    const auto source = "source" + suffix;
    if (!arrays.contains(source)) continue;
    const auto &locators = arrays.at(source);
    check(locators.size() <= 16, "Recipe source entry bound exceeded");
    for (const std::string algorithm : {"sha512", "b2", "sha256"}) {
      const auto sums = algorithm + "sums" + suffix;
      if (!arrays.contains(sums)) continue;
      const auto &checksums = arrays.at(sums);
      check(locators.size() == checksums.size(), "Recipe source/checksum positions differ");
    }
    for (std::size_t i = 0; i < locators.size(); ++i) {
      RecipeSource item;
      item.locator = locators[i];
      if (const auto alias = item.locator.find("::"); alias != item.locator.npos) {
        item.name = item.locator.substr(0, alias);
        item.locator.erase(0, alias + 2);
      } else item.name = item.locator.substr(item.locator.find_last_of('/') + 1);
      for (const std::string algorithm : {"sha512", "b2", "sha256"}) {
        const auto sums = algorithm + "sums" + suffix;
        if (!arrays.contains(sums)) continue;
        const auto value = arrays.at(sums)[i];
        if (hex(value, digest_tools.at(algorithm).second)) {
          item.algorithm = algorithm;
          item.expected = value;
          break;
        }
      }
      sources.push_back(item);
    }
  }
  check(!sources.empty(), "Authenticated recipe has no statically resolvable source array");
  return sources;
}

bool tar_name(const std::string &name) {
  for (const std::string ext : {".tar", ".tar.gz", ".tgz", ".tar.xz", ".tar.bz2", ".tar.zst"})
    if (name.ends_with(ext)) return true;
  return false;
}

Archive inventory(const Path &source, std::uint64_t maximum) {
  using Reader = std::unique_ptr<archive, decltype(&archive_read_free)>;
  Reader reader(archive_read_new(), archive_read_free);
  check(bool(reader), "Cannot create source archive reader");
  archive_read_support_filter_all(reader.get());
  archive_read_support_format_tar(reader.get());
  check(archive_read_open_filename(reader.get(), source.c_str(), 32768) == ARCHIVE_OK,
        "Cannot list authenticated source archive");
  Archive result;
  std::size_t entries = 0, total = 0;
  int status;
  archive_entry *entry = nullptr;
  while ((status = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK) {
    check(++entries <= (maximum > 256*mib ? 131072u : 32768u), "Source member count exceeds inventory bound");
    if (archive_entry_filetype(entry) != AE_IFREG || archive_entry_hardlink(entry)) continue;
    std::string name = archive_entry_pathname(entry);
    if (name.starts_with("./")) name.erase(0, 2);
    const Path member(name);
    const auto size = archive_entry_size(entry);
    check(!name.empty() && name.size() <= 512 && !member.is_absolute() &&
              member.lexically_normal() == member && *member.begin() != ".." &&
              size >= 0 && static_cast<std::uint64_t>(size) <= maximum - total,
          "Unsafe or oversized source archive member");
    total += size;
    check(result.members.insert(name).second, "Duplicate source file member");
  }
  check(status == ARCHIVE_EOF && !result.members.empty(), "Incomplete or empty source inventory");
  const auto &first = *result.members.begin();
  if (const auto slash = first.find('/'); slash != first.npos) {
    const auto root = first.substr(0, slash);
    if (std::ranges::all_of(result.members, [&](const auto &name) { return name.starts_with(root + "/"); }))
      result.root = root;
  }
  return result;
}

std::map<std::string, std::string> package_fields(const std::string &data) {
  std::map<std::string, std::string> answer;
  std::istringstream lines(data);
  for (std::string line; std::getline(lines, line);) {
    const auto separator = line.find(" = ");
    if (separator != line.npos) answer.try_emplace(line.substr(0, separator), line.substr(separator + 3));
  }
  return answer;
}
}

J pin(const Path &file) {
  check(file.is_absolute() && fs::is_regular_file(file) && !fs::is_symlink(file),
        "Missing artifact " + file.string());
  return object({{"path", file.string()}, {"sha256", digest(file, "sha256")}});
}

void publish(const Path &file, const J &value) { atomic_bytes(file, dump(value)); }

RunOptions bounded(int ms, std::size_t max_output) {
  RunOptions options;
  options.wall_ms = ms;
  options.max_output_bytes = max_output;
  options.own_process_group = true;
  options.environment = {{"LC_ALL", "C"}};
  return options;
}

bool release_token(const std::string &text) {
  return !text.empty() && text.size() <= 240 && std::isalnum(static_cast<unsigned char>(text[0])) &&
      text.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-_+:") == text.npos;
}

std::string lower(std::string text) {
  std::ranges::transform(text, text.begin(), [](unsigned char ch) { return std::tolower(ch); });
  return text;
}

std::string package_member(const Path &package, const std::string &member, std::size_t limit) {
  return run({"/usr/bin/bsdtar", "-xOf", package, member}, bounded(20000, limit));
}

bool Archive::contains(const std::string &relative) const {
  return members.contains(root.empty() ? relative : root + "/" + relative);
}

void Cache::headroom(std::uint64_t additional) const {
  check(fs::space(dir).available >= 12 * 1024 * mib + additional,
        "Corpus free-space floor would be breached");
  std::uint64_t used = 0;
  for (const auto &entry : fs::recursive_directory_iterator(dir)) {
    if (entry.is_symlink()) continue;
    if (entry.is_regular_file()) used += entry.file_size();
    check(used <= scratch_limit && additional <= scratch_limit - used,
          "Corpus scratch reservation exhausted");
  }
}

J Cache::store(const std::string &data) {
  const auto hash = sha(data);
  const auto path = dir / "objects" / hash;
  if (!fs::exists(path)) {
    headroom(data.size());
    atomic_bytes(path, data);
  }
  const auto artifact = object({{"path", path.string()}, {"sha256", hash}});
  verify_pin(artifact, 96);
  return artifact;
}

J Cache::fetch(const std::string &url, std::uint64_t limit, const std::string &algorithm,
               const std::string &expected, const Path &local) {
  check(https(url) && limit > 0 && limit <= 96 * mib && digest_tools.contains(algorithm) &&
        hex(expected, digest_tools.at(algorithm).second), "Invalid authenticated transfer request");
  const auto entry = dir / "transfers" / sha(dump(array({algorithm, expected}), false));
  auto result = cached_object(entry, algorithm, expected, limit);
  if (result.isObject()) {
    transfers.append(object({{"artifact", result["artifact"]}, {"activity", "authenticated_cache_hit"}}));
    return result;
  }
  std::string activity = "distribution_package_cache";
  auto path = local;
  const bool reuse = !local.empty() && fs::is_regular_file(local) && fs::file_size(local) <= limit &&
                     digest(local, algorithm) == expected;
  QTemporaryDir temp(QString::fromStdString((dir / "download-XXXXXX").string()));
  check(temp.isValid(), "Cannot allocate transfer scratch");
  if (!reuse) {
    path = Path(temp.path().toStdString()) / "object";
    activity = "https_download";
    download(*this, url, limit, path, activity);
  }
  check(digest(path, algorithm) == expected, "Transfer digest differs from signed expectation: " + url);
  const auto data = bytes(path);
  result = object({{"artifact", store(data)}, {"algorithm", algorithm}, {"expected", expected},
                   {"locator", url}, {"first_retrieval", activity}, {"bytes", Json::UInt64(data.size())}});
  if (reuse) transfers.append(object({{"artifact", result["artifact"]}, {"activity", activity}}));
  publish(entry, result);
  return result;
}

J Cache::git_archive(const std::string &url, const std::string &ref,
                     const std::string &algorithm, const std::string &expected) {
  const bool large = download_limit >= 1024 * mib && scratch_limit >= 3072 * mib;
  const std::uint64_t max_pack = (large ? 192 : 64) * mib;
  const std::uint64_t max_archive = (large ? 768 : 96) * mib;
  check(https(url) && !ref.starts_with('-'), "Unsupported Git source locator");
  static const std::regex revision(R"((refs/tags/[A-Za-z0-9_./+-]+|[0-9a-f]{40}))");
  check(std::regex_match(ref, revision) && ref.find("..") == ref.npos &&
        hex(expected, digest_tools.at(algorithm).second), "Unbounded or unpinned Git source revision");
  const auto entry = dir / "transfers" / sha(dump(array({"git-archive", url, ref, algorithm, expected}), false));
  auto result = cached_object(entry, algorithm, expected, max_archive);
  if (result.isObject()) {
    transfers.append(object({{"artifact", result["artifact"]}, {"activity", "authenticated_cache_hit"}}));
    return result;
  }
  headroom(max_pack * 2 + max_archive * 2 + 4 * mib);
  QTemporaryDir temp(QString::fromStdString((dir / "git-XXXXXX").string()));
  check(temp.isValid(), "Cannot allocate Git source scratch");
  const Path workspace = temp.path().toStdString(), repo = workspace / "repo.git", output = workspace / "source.tar";
  const auto advertisement = workspace / "advertisement", request = workspace / "request",
      response = workspace / "response";
  download(*this, url + "/info/refs?service=git-upload-pack", 4 * mib, advertisement, "git_ref_advertisement");
  const auto revision_id = advertised_revision(bytes(advertisement), ref);
  save(request, encode_packet("want " + revision_id + " side-band-64k no-progress ofs-delta\n") +
                encode_packet("deepen 1\n") + "0000" + encode_packet("done\n"));
  download(*this, url + "/git-upload-pack", max_pack, response, "git_shallow_fetch", request);
  const auto received = bytes(response);
  std::string_view packets(received);
  std::string packed, shallow;
  while (!packets.empty()) {
    const auto body = packet(packets);
    if (body.empty() || body == "NAK\n") continue;
    if (body.front() == '\1') packed.append(body.substr(1));
    else if (body.front() == '\2') continue;
    else if (body == "shallow " + revision_id) shallow = revision_id + "\n";
    else check(false, "Unexpected Git upload response");
  }
  check(packed.starts_with("PACK") && !packed.empty(), "Missing shallow Git pack");
  // Git resolves and archives authenticated pack data locally. The transfer
  // layer caps both HTTP bodies before this process can see them.
  const Strings prefix{"/usr/bin/prlimit", "--fsize=" + std::to_string(max_archive), "--as=1073741824",
      "--cpu=45", "--", "/usr/bin/env", "-i", "PATH=/usr/bin", "LC_ALL=C",
      "GIT_CONFIG_NOSYSTEM=1", "GIT_CONFIG_GLOBAL=/dev/null", "GIT_ATTR_NOSYSTEM=1",
      "GIT_TERMINAL_PROMPT=0", "GIT_ALLOW_PROTOCOL=https", "/usr/bin/git"};
  const auto git = [&](const Strings &tail, int ms = 10000, const std::string &input = std::string()) {
    auto args = prefix;
    append(args, tail);
    auto options = bounded(ms);
    options.input = input;
    return run(args, options);
  };
  git({"init", "--quiet", "--bare", "--template=", repo});
  if (!shallow.empty()) save(repo / "shallow", shallow);
  git({"-C", repo, "index-pack", "--stdin", "--strict"}, 20000, packed);
  check(git({"-C", repo, "cat-file", "-t", revision_id}) == "commit\n", "Invalid Git checkout identity");
  std::string archive_policy = "git_archive";
  git({"-C", repo, "-c", "core.abbrev=no", "-c", "core.attributesFile=/dev/null",
       "archive", "--format=tar", "--output=" + output.string(), revision_id});
  if (digest(output, algorithm) != expected) {
    // One legacy release representation ignores export-ignore attributes.
    // Exact receipt digest equality is required for either representation.
    fs::create_directories(repo / "info");
    save(repo / "info/attributes", "* -export-ignore\n");
    archive_policy = "git_archive_without_export_ignores";
    git({"-C", repo, "-c", "core.abbrev=no", "-c", "core.attributesFile=/dev/null",
         "archive", "--format=tar", "--output=" + output.string(), revision_id});
  }
  check(digest(output, algorithm) == expected, "Git archive differs from authenticated recipe checksum");
  const auto archived = pin(output);
  const auto object_path = dir / "objects" / archived["sha256"].asString();
  if (!fs::exists(object_path)) fs::rename(output, object_path);
  const auto artifact = pin(object_path);
  check(artifact["sha256"] == archived["sha256"], "Source object collided");
  result = object({{"artifact", artifact}, {"algorithm", algorithm}, {"expected", expected},
      {"locator", url}, {"ref", ref}, {"revision", revision_id}, {"archive_policy", archive_policy},
      {"pack_bytes", Json::UInt64(packed.size())}});
  publish(entry, result);
  return result;
}

bool arch_row(const J &row) {
  return row["registry"] == "arch-core" || row["registry"] == "arch-extra";
}

J resolve_package(Cache &cache, const J &row, const J &keyring) {
  check(arch_row(row), "No supported signed package resolver for registry");
  const auto package = row["package"].asString(), base = row["package_base"].asString(),
      version = row["version"].asString(), filename = row["filename"].asString(),
      arch = row["architecture"].asString();
  check(release_token(package) && release_token(base) && release_token(version) && release_token(filename) &&
            (arch == "x86_64" || arch == "any") && filename.starts_with(package + "-") &&
            filename.ends_with(".pkg.tar.zst"), "Invalid registry package identity");
  const auto size_text = row["compressed_bytes"].asString();
  check(!size_text.empty() && size_text.size() < 12 &&
        size_text.find_first_not_of("0123456789") == size_text.npos, "Unbounded registry package size");
  const auto maximum = std::stoull(size_text);
  const auto url = "https://archive.archlinux.org/packages/" + package.substr(0, 1) + "/" + package + "/" + filename;
  const auto binary = cache.fetch(url, maximum, "sha256", row["binary_archive_sha256"].asString(),
                                 Path("/var/cache/pacman/pkg") / filename);
  const auto binary_path = verify_pin(binary["artifact"], 96);
  const auto encoded = row["signature_base64"].asString();
  check(!encoded.empty() && encoded.size() < 16384, "Index lacks a bounded detached package signature");
  const auto decoded = QByteArray::fromBase64(QByteArray::fromStdString(encoded), QByteArray::AbortOnBase64DecodingErrors);
  check(!decoded.isEmpty(), "Unparseable package signature");
  const auto signature = cache.store(decoded.toStdString());
  const auto ring = verify_pin(keyring, 4);
  const auto status = run({"/usr/bin/gpgv", "--homedir", cache.dir, "--keyring", ring, "--status-fd", "1",
                           verify_pin(signature, 1), binary_path}, bounded());
  const std::regex proof(R"(\[GNUPG:\] VALIDSIG ([A-F0-9]{40}) )");
  std::smatch signer;
  check(std::regex_search(status, signer, proof), "No trusted detached package signer");
  const auto package_metadata = package_member(binary_path, ".PKGINFO", 128 * 1024);
  const auto signed_fields = package_fields(package_metadata);
  const auto build = package_fields(package_member(binary_path, ".BUILDINFO", mib));
  check(signed_fields.at("pkgname") == package && signed_fields.at("pkgbase") == base &&
            signed_fields.at("pkgver") == version && signed_fields.at("arch") == arch &&
            build.at("pkgbase") == base && build.at("pkgver") == version && build.at("pkgarch") == arch,
        "Signed package identity differs from discovery hint");
  auto provides = array();
  std::istringstream metadata(package_metadata);
  for (std::string line; std::getline(metadata,line);)
    if (line.starts_with("provides = ")) provides.append(line.substr(11));
  return object({{"release", row}, {"signed_description", signed_fields.at("pkgdesc")}, {"signed_provides", provides}, {"binary", binary},
      {"signature", signature}, {"signer", signer[1].str()}, {"keyring", keyring},
      {"pkgbuild_sha256", build.at("pkgbuild_sha256sum")}});
}

Release resolve(Cache &cache, const J &row, const J &keyring) {
  auto release = resolve_package(cache, row, keyring);
  const auto base = row["package_base"].asString(), version = row["version"].asString(),
      arch = row["architecture"].asString();
  const auto label = version.substr(version.find(':') == version.npos ? 0 : version.find(':') + 1);
  const auto packaging = "https://gitlab.archlinux.org/archlinux/packaging/packages/" + base +
                         "/-/raw/" + label + "/";
  const auto recipe = cache.fetch(packaging + "PKGBUILD", mib, "sha256", release["pkgbuild_sha256"].asString());
  const auto sources = source_list(bytes(verify_pin(recipe["artifact"], 1)), arch);
  const auto primary_count = std::ranges::count_if(sources, [](const auto &source) {
    return source.locator.starts_with("git+") || tar_name(source.name);
  });
  const auto matches_component = [&](const auto &source) {
    return source.name == base && !source.algorithm.empty() &&
           (source.locator.starts_with("git+") || tar_name(source.name));
  };
  check(primary_count == 1 || std::ranges::count_if(sources, matches_component)==1,
        "Recipe has no unique supported primary source archive");
  auto primary = object(), dispositions = array();
  for (const auto &source : sources) {
    auto disposition = object({{"name", source.name}, {"locator", source.locator},
                               {"algorithm", source.algorithm}, {"expected", source.expected}});
    if (primary_count > 1 && (source.locator.starts_with("git+") || tar_name(source.name)) &&
        !matches_component(source)) {
      disposition["status"]="separate_source_component_not_enrolled";
    } else if (source.locator.starts_with("git+")) {
      static const std::regex git_source(R"(git\+(https://[^#]+)#(tag|commit)=([^?#]+))");
      std::smatch match;
      check(!source.algorithm.empty() && std::regex_match(source.locator, match, git_source),
            "Unsupported or unchecked Git release constraint");
      const auto ref = (match[2] == "tag" ? "refs/tags/" : "") + match[3].str();
      primary = cache.git_archive(match[1].str(), ref, source.algorithm, source.expected);
      disposition["status"] = "authenticated_primary_archive";
    } else if (tar_name(source.name)) {
      check(!source.algorithm.empty(), "Primary source archive has no authenticated checksum");
      primary = cache.fetch(source.locator, 64 * mib, source.algorithm, source.expected);
      disposition["status"] = "authenticated_primary_archive";
    } else if (source.name.ends_with(".patch") && !source.algorithm.empty() &&
               (https(source.locator) || release_token(source.locator))) {
      const auto locator = https(source.locator) ? source.locator : packaging + source.locator;
      disposition["transfer"] = cache.fetch(locator, mib, source.algorithm, source.expected);
      disposition["status"] = "authenticated_auxiliary_patch_unapplied";
    } else disposition["status"] = "auxiliary_input_not_applied_or_required";
    dispositions.append(disposition);
  }
  const bool large = cache.download_limit >= 1024*mib && cache.scratch_limit >= 3072*mib;
  const auto files = inventory(verify_pin(primary["artifact"], large ? 768 : 96), (large ? 1024 : 256)*mib);
  release.removeMember("pkgbuild_sha256");
  release["recipe"]=recipe;
  release["archive"]=primary;
  release["inputs"]=dispositions;
  release["archive_root"]=files.root;
  release["regular_source_members"]=Json::UInt64(files.members.size());
  return {release,files};
}
}
