#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "queue.hpp"
#include <QByteArray>
#include <QTemporaryDir>
#include <algorithm>
#include <iterator>
#include <sstream>

namespace v5 {
namespace {
const std::string effect = "archive_files", zip_id = "archive_files_zip";
const std::string all_effect = "archive_members", all_zip_id = "archive_members_zip";
const std::string archive_source = "retained-zip-member-names";

// The byte offsets refer only to the immutable 494-byte transfer fixture.
J spelling_case(const Path &dir, const J &suite, const J &c) {
  auto bytes = QByteArray::fromHex(
      QByteArray::fromStdString(suite["source_hex"].asString()));
  check(bytes.size() == 494 &&
            sha(bytes.toStdString()) == suite["source_sha256"].asString() &&
            bytes.mid(180, 4).toHex() == "504b0304" &&
            bytes.mid(414, 6).toHex() == "504b01021403" &&
            bytes.mid(206, 2).toHex() == "0300" &&
            bytes.mid(442, 2).toHex() == "0300",
        "unexpected local or Unix central-directory header in fixture");
  auto name = QByteArray::fromHex(
      QByteArray::fromStdString(c["stored_name_hex"].asString()));
  check(name.size() == 3 && name.toStdString() == c["members"][3].asString(),
        "inconsistent stored ZIP filename");
  for (auto offset : {210, 460}) {
    check(bytes.mid(offset, 3).toHex() == "615c62", "source name span changed");
    bytes.replace(offset, 3, name);
  }
  auto path = dir / "input";
  save(path, bytes.toStdString());
  check(digest(path) == c["input_sha256"].asString(), "changed spelling fixture");
  run({"unzip", "-tqq", path});
  auto raw = run({"unzip", "-Z1", path});
  auto reported = run({"bsdtar", "-tf", path});
  check(raw == join(strings(c["members"]), "\n") + "\n" &&
            reported == join(strings(c["expected"]), "\n") + "\n",
        "unmatched independent archive inventories");
  return object(
      {{"input_sha256", digest(path)},
       {"unzip_listing", raw},
       {"bsdtar_listing", reported},
       {"local_name_offset", 210},
       {"central_name_offset", 460},
       {"creator_os_byte", 3},
       {"local_name_hex", bytes.mid(210, 3).toHex().toStdString()},
       {"central_name_hex", bytes.mid(460, 3).toHex().toStdString()}});
}
J add_spelling_suite(const Path &stage, J &spec,
                     const std::string &registry_pin, bool all_entries) {
  const auto &id = all_entries ? all_zip_id : zip_id;
  const auto current = retained_binding_job(v5_root() / "sources.json", id);
  const auto job = retained_binding_job(stage / "sources.json", id);
  if (job.isNull()) {
    auto prior = strings(current["prior_registry_sha256"]);
    check(!all_entries && !registry_pin.empty() && std::find(prior.begin(), prior.end(),
                                             registry_pin) != prior.end(),
          "current ZIP qualification needs a spelling suite");
    return J();
  }
  check(job == current && job["source"] == archive_source &&
            job["route"] == "direct" && job["stream"] == "foundational" &&
            job["tests"] == "v5/fixtures/archive-spelling.json",
        "unreviewed ZIP spelling suite");
  auto fixture = project_file(root, job["tests"].asString());
  fs::copy_file(fixture, stage / "archive-spelling.json");
  check(digest(stage / "archive-spelling.json") == job["tests_sha256"].asString(),
        "ZIP spelling suite hash mismatch");
  const auto s = load(stage / "archive-spelling.json");
  for (const auto &c : s["cases"])
    spec["cases"].append(c);
  check(s["cases"].size() == 2 &&
            s["cases"][0]["members"] != s["cases"][1]["members"] &&
            s["cases"][0]["expected"] == s["cases"][1]["expected"],
        "missing equivalent member-name observations");
  write(stage / "spec.json", spec);
  auto a = load(stage / "annotation.json");
  if (!all_entries) {
    a["interface"]["semantic_output"] = s["semantic_output"];
    a["claims"]["refinements"]["detail"] = s["refinements"];
  }
  a["claims"]["refinements"]["evidence"].append("spelling-observations.json");
  write(stage / "annotation.json", a);
  return s;
}
void prepare(const Path &dir, const J &c) {
  fs::create_directories(dir);
  auto path = dir / "input";
  const auto format = c["format"].asString();
  if (format == "missing")
    return;
  if (format == "unrecognized") {
    save(path, std::string("\x04\x01\x02\x03", 4));
    return;
  }
  if (format == "empty-zip") {
    save(path, std::string("PK\005\006", 4) + std::string(18, '\0'));
    return;
  }
  auto files = dir / "members";
  for (const auto &name : {"z", "d/a.txt", "empty", "plain file", ".hidden"})
    save(files / name, name == std::string("empty") ? "" : "data");
  fs::create_symlink("z", files / "shortcut");
  auto tar = dir / "members.tar";
  Strings cmd = {"tar",
                 "--format=ustar",
                 "--mtime=@946684800",
                 "--mode=u+rwX,go=rX",
                 "--owner=0",
                 "--group=0",
                 "--numeric-owner",
                 "--no-recursion",
                 "--hard-dereference",
                 "-cf",
                 tar,
                 "--"};
  append(cmd, strings(c["members"]));
  run(cmd, {.cwd = files});
  if (format == "tar")
    fs::copy_file(tar, path);
  else {
    check(format == "zip", "unknown fixture format");
    run({"bsdtar", "--format", "zip", "--options", "zip:compression=store",
         "-cf", path, "@" + tar.string()});
    check(run({"unzip", "-Z1", path}) ==
              join(strings(c["members"]), "\n") + "\n",
          "independent ZIP inventory disagrees with intended fixture");
    run({"unzip", "-tqq", path});
  }
}

J observe(const Path &exe, const Path &dir, const Path &fixture, const J &c,
          bool ordinary, bool existing = false, bool all = false, bool compare_names = true) {
  fs::create_directories(dir);
  if (fs::exists(fixture))
    fs::copy_file(fixture, dir / "in");
  if (existing)
    save(dir / "out", "sentinel");
  auto expected_tree = tree_hashes(dir);
  auto cmd = sandbox(exe, dir);
  if (!ordinary)
    cmd.push_back(all ? "all" : "regular");
  cmd.push_back("in");
  if (ordinary)
    cmd.push_back("out");
  auto result = execute(cmd, {.seconds = 8, .probe_limits = true});
  bool fail = c.get("error", false).asBool();
  check(result.status == (fail ? 1 : 0),
        "archive case " + c["name"].asString() + " exit " +
            std::to_string(result.status) + " " + result.err);
  J observed;
  if (!fail) {
    auto out = ordinary ? bytes(dir / "out") : result.out;
    observed = parse(out);
    const bool use_members = all && c.isMember("members") && c["format"] != "pinned-spelling";
    check(!compare_names || observed == c[use_members ? "members" : "expected"],
          "wrong member sequence for " + c["name"].asString() + ": " +
              dump(observed));
    if (ordinary)
      expected_tree["out"] = sha(out);
  } else if (!ordinary)
    check(result.out == "runtime_error", "missing expected archive exception");
  check(tree_hashes(dir) == expected_tree &&
            size_t(std::distance(fs::directory_iterator(dir),
                                 fs::directory_iterator())) ==
                expected_tree.size(),
        "unexpected filesystem effect in " + dir.string());
  return object({{"case", c["name"]},
                 {"exit", result.status},
                 {"input_sha256", expected_tree.get("in", J())},
                 {"names", observed},
                 {"destination_before",
                  ordinary ? J(existing ? "existing" : "absent") : J()},
                 {"destination_after_sha256", expected_tree.get("out", J())}});
}

J task(const std::string &mime, const std::string &operation) {
  return spec_for(mime, "application/json",
                  object({{"outcome", operation}, {"parameters", object()},
                          {"uncovered", array()}}));
}

J removed_reader(const Path &catalog, const Path &directory, const J &spec) {
  const auto removed = plan(catalog, spec, directory);
  check(removed["clarifications"].empty() && removed["interpretation_errors"].empty(),
        "unrelated removal error");
  for (const auto &p : removed["providers"])
    check(p["status"] == "partial" && !p["typed_gaps"].empty(),
          "ZIP binding removal still delivered the goal");
  check(!removed["gaps"].empty(), "ZIP removal diagnostic missing");
  auto partial = array();
  for (const auto &p : removed["providers"])
    partial.append(object({{"steps", p["plan"]["steps"]},
                           {"typed_gaps", p["typed_gaps"]},
                           {"uncovered", p["uncovered"]}}));
  return object({{"bundle_sha256", digest(catalog / "SHA256SUMS")},
                 {"gaps", removed["gaps"]}, {"partial", partial}});
}

J surviving_zip_reader(const Path &work, const Path &catalog, const J &cases,
                       bool all_entries) {
  const auto name = all_entries ? "remaining-all-entries" : "remaining-regular";
  const auto dir = work / name, exe = work / ".test-programs" / name;
  const auto chain = array({all_entries ? all_zip_id : zip_id, "write_texts"});
  auto p = complete_file_plan(catalog, dir, task("application/zip", all_entries ? all_effect : effect), chain);
  build_emission(p, dir, exe, "g++-15");
  auto seen = array();
  for (const auto &c : cases) {
    const auto test = c["name"].asString();
    if (test != "archive-order" && test != "only-nonregular")
      continue;
    for (const bool existing : {false, true})
      seen.append(observe(exe, dir / test / (existing ? "existing" : "absent"),
                          work / "fixtures" / test / "input", c, true, existing, all_entries));
  }
  check(seen.size() == 4, "Missing ZIP sibling witnesses");
  return object({{"chain", chain}, {"program_sha256", digest(exe)}, {"cases", seen}});
}

J ordinary_trials(const Path &work, const Path &bundle, const J &row,
                  const J &cases, bool all_entries) {
  const auto operation = row["effect"].asString();
  auto spec = task("application/zip", operation), chain = array({row["id"], "write_texts"});
  J report = object({{"spec", spec}, {"chain", chain}});
  for (const std::string arm : {"baseline", "staged"}) {
    auto dir = work / arm, exe = work / ".test-programs" / arm;
    auto p = complete_file_plan(arm == "baseline" ? verified_base() : bundle,
                                dir, spec, chain);
    build_emission(p, dir, exe, "g++-15");
    J seen = array();
    for (const auto &c : cases) {
      auto name = c["name"].asString();
      for (bool existing : {false, true})
        seen.append(
            observe(exe, dir / name / (existing ? "existing" : "absent"),
                    work / "fixtures" / name / "input", c, true, existing, all_entries));
    }
    report[arm] = object({{"program_sha256", digest(exe)},
                          {"emission_sha256", digest(dir / "component.hpp")},
                          {"input_headers", tree_hashes(dir / "bricks")},
                          {"cases", seen}});
  }
  auto reduced = work / "control-bundle";
  if (all_entries)
    reduced /= "removed-all";
  write_tree(reduced, remove_binding(read_tree(bundle), row));
  report["removed"] = removed_reader(reduced, work / "removed", spec);
  auto dir = work / "tar-sibling", exe = work / ".test-programs/tar-sibling";
  auto ids = array({operation, "write_texts"});
  auto p = complete_file_plan(reduced, dir, task("application/x-tar", operation), ids);
  build_emission(p, dir, exe, "g++-15");
  for (const auto &c : cases)
    if (c["format"] == "tar")
      report["tar_sibling"] =
          object({{"chain", ids},
                  {"program_sha256", digest(exe)},
                  {"observed",
                   observe(exe, dir / "check",
                           work / "fixtures" / c["name"].asString() / "input",
                           c, true, false, all_entries)}});
  check(report["tar_sibling"].isObject(), "missing TAR control");
  if (all_entries) {
    check(report["baseline"] == report["staged"],
          "All-entry ZIP plans or observations differ between catalogs");
    report["regular_sibling"] = surviving_zip_reader(work, reduced, cases, false);
    const auto regular = select_binding(load(bundle / "providers/contracts.json")["providers"],
                                        effect, "x42", "in:application/zip", "strings");
    const auto cut_regular = work / "control-bundle/removed-regular";
    write_tree(cut_regular, remove_binding(read_tree(bundle), regular));
    report["removed_regular"] =
        removed_reader(cut_regular, work / "removed-regular", task("application/zip", effect));
    report["remaining_all_entries"] = surviving_zip_reader(work, cut_regular, cases, true);
  }
  return report;
}
J mixed_entry_types(const Path &file) {
  std::istringstream listing(run({"unzip", "-Z", "-l", file}));
  J entries = array();
  for (std::string line; std::getline(listing, line);) {
    if (line.size() < 11 || line[10] != ' ' ||
        std::string_view("-dl").find(line[0]) == std::string_view::npos)
      continue;
    const char *type = line[0] == 'd' ? "directory" : line[0] == 'l' ? "symlink" : "regular";
    entries.append(array({line.substr(line.rfind(' ') + 1), type}));
  }
  check(entries == array({array({"z", "regular"}), array({"d/", "directory"}),
                          array({"d/a.txt", "regular"}), array({"shortcut", "symlink"}),
                          array({"empty", "regular"}), array({"z", "regular"})}),
        "ZIP witness entry types differ from the independent inventory");
  return entries;
}

J archive_environment(const Path &work, const Path &stage, const J &dep, J env) {
  auto info = verified_runtime_package(work, dep);
  Strings lines = {"pkgname = libarchive",
                   "pkgver = " + dep["pkgver"].asString(),
                   "arch = " + dep["arch"].asString(),
                   "url = " + dep["upstream"].asString()};
  for (const auto &lic : dep["licenses"]) {
    lines.push_back("license = " + lic.asString());
    auto name = lic.asString() + ".txt";
    fs::copy_file(Path("/usr/share/licenses/libarchive") / name,
                  stage / "notices" / name);
  }
  for (const auto &line : lines)
    check(info.find("\n" + line + "\n") != std::string::npos,
          "libarchive package metadata mismatch");
  for (auto name : {"bsdtar", "tar", "unzip"})
    env["fixture_tools"][name] = digest(Path("/usr/bin") / name);
  env["libarchive_version"] = run({"pkg-config", "--modversion", "libarchive"});
  env["pkginfo_sha256"] = sha(info);
  env["runtime_keyring_sha256"] = digest(work / "runtime-keyring.gpg");
  return env;
}

void check_archive_link(const Path &exe, const J &dep, J &env) {
  std::istringstream linked(run({"ldd", exe}));
  for (std::string line; std::getline(linked, line);) {
    std::istringstream values(line);
    std::string name, arrow, path;
    if (values >> name >> arrow >> path && name == "libarchive.so.13" &&
        arrow == "=>")
      env["linked_libarchive_sha256"] = digest(path);
  }
  check(env["linked_libarchive_sha256"] ==
            dep["files"]["usr/lib/libarchive.so.13.8.11"],
        "loaded different libarchive");
}

Path qualify_zip_listing(const Path &package, const std::string &pin,
                          const Path &registry, const std::string &registry_pin,
                          bool all_entries) {
  verify(package, pin);
  const auto &id = all_entries ? all_zip_id : zip_id;
  const auto &operation = all_entries ? all_effect : effect;
  const auto component = all_entries ? "x41" : "x42";
  auto src = sources()[archive_source];
  check(src["approval"] == "local-pilot" &&
            digest(src["archive"].asString()) == src["sha256"].asString(),
        "unapproved or changed archive reader");
  auto work = fresh_run(all_entries ? "v5-zip-members" : "v5-zip-names"), stage = work / ".stage",
       scratch = work / ".test-programs", bundle = package / "bundle";
  fs::create_directory(scratch);
  auto source = retained_source(stage, src["id"].asString(), "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  auto defs = load(bundle / "providers/contracts.json");
  auto row = [&](const std::string &mime) {
    return select_binding(defs["providers"], operation, component, "in:" + mime,
                          "strings");
  };
  auto zip = row("application/zip"), tar = row("application/x-tar"),
       record = file_binding_identity(zip, bundle);
  auto aliased = tar;
  aliased["id"] = id;
  aliased["from"] = "in:application/zip";
  check(aliased == zip && zip["args"] == array() &&
            zip["call"] == (all_entries ? J("bricks::archives::names<>") : src["symbols"][0]) &&
            record["header_sha256"] ==
                digest(stage / "original/headers/archive_ops.hpp"),
        "unexpected ZIP alias");
  auto archived = [&](const std::string &key) {
    auto data = archive_member(src, src[key].asString());
    check(sha(data) == src[key + "_sha256"].asString(),
          "changed archived " + key);
    return data;
  };
  auto docs = archived("documentation");
  auto declaration = operation + "|" + tar["from"].asString() + "|strings|" +
                     tar["call"].asString() + "||" +
                     defs["outcomes"][operation]["meaning"].asString();
  check(docs.find("\n" + declaration + "\n") != std::string::npos,
        "missing upstream operation");
  auto registration = archived("registration");
  check(registration.find("zip.set(\"id\", Json::string(effect + \"_zip\"))") !=
                std::string::npos &&
            registration.find(
                "zip.set(\"from\", Json::string(\"in:application/zip\"))") !=
                std::string::npos,
        "missing MIME alias evidence");
  source["declaration"] = declaration;
  source["registration_sha256"] = sha(registration);
  source[all_entries ? "binding" : "zip_binding"] = zip;
  source["tar_sibling"] = tar;
  source["tar_example"] = parse(archived("examples"))["cases"][operation];
  if (all_entries) {
    const auto job = retained_binding_job(stage / "sources.json", id);
    const auto priority = bytes(project_file(runs, job["priority"]["path"].asString()));
    const auto review = parse(priority);
    check(sha(priority) == job["priority"]["sha256"].asString() &&
              review["catalog_sha256"] == pin && job["callable"] == zip["call"] &&
              review["needs_evidence_with_saved_interpretation_use"][0u]["binding"] == record["key"],
          "All-entry ZIP qualification differs from the reviewed priority");
    source["priority"] = job["priority"];
  }
  write(stage / "source.json", source);
  const auto dep = src["runtime"], toolchain = file_qualification_tools();
  auto env = archive_environment(work, stage, dep, toolchain);
  for (const auto &[from, to] :
       std::vector<std::pair<std::string, std::string>>{
           {"archive-names.json", "spec.json"},
           {"archive-names-client.cpp", "client.cpp"},
           {all_entries ? "archive-members-annotation.json"
                        : "archive-names-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  auto spec = load(stage / "spec.json");
  if (all_entries) {
    spec["regular_control_binding"] = spec["binding"];
    spec["binding"] = record["key"];
  }
  auto spelling = add_spelling_suite(stage, spec, registry_pin, all_entries);
  check(spec["binding"] == record["key"], "wrong archive binding");
  auto exe = scratch / "direct";
  Strings cmd = {"g++-15",
                 "-std=c++17",
                 "-fPIC",
                 "-O1",
                 "-I",
                 stage / "original/headers",
                 stage / "client.cpp",
                 "-o",
                 exe};
  append(cmd, flags({"libarchive", "Qt6Core", "jsoncpp"}));
  run(cmd);
  check_archive_link(exe, dep, env);
  J direct = array(), specialization, spellings;
  for (const auto &c : spec["cases"]) {
    auto name = c["name"].asString();
    auto dir = work / "fixtures" / name, input = dir / "input";
    if (c["format"] == "pinned-spelling")
      spellings[name] = spelling_case(dir, spelling, c);
    else
      prepare(dir, c);
    direct.append(observe(exe, work / "direct" / name, input, c, false, false, all_entries));
    if (name == "archive-order") {
      specialization = observe(exe, work / (all_entries ? "regular-file-control" : "all-entry-control"),
                               input, c, false, false, !all_entries);
      if (all_entries)
        write(stage / "entry-types.json", mixed_entry_types(input));
    }
  }
  if (!spelling.isNull())
    write(stage / "spelling-observations.json", spellings);
  check(specialization["names"].size() == (all_entries ? 4 : 6), "ZIP specialization witness missing");
  write(stage / "standalone.json",
        object({{"cases", direct},
                {all_entries ? "regular_file_specialization" : "all_entry_specialization",
                 specialization}}));
  write(stage / "integration.json",
        ordinary_trials(work, bundle, zip, spec["cases"], all_entries));
  check(toolchain == file_qualification_tools(),
        "archive tools changed during qualification");
  write(stage / "environment.json", env);
  auto contract =
      file_contract(stage, package, record, src, stage / "sources.json");
  return seal_file_qualification(work, package, pin, array({record}), 0,
                                 contract);
}
} // namespace

void qualify_tar_alias(const J &batch, const J &candidate, const Path &out) {
  const Path package = batch["parent"].asString(), bundle = package / "bundle",
      stage = out / ".stage", scratch = out / ".test-programs";
  const auto pin = batch["parent_sha256"].asString();
  const auto &profile = batch["profile"], &row = candidate["binding"],
             &record = candidate["record"], &peer = candidate["predecessor"];
  const auto id = row["id"].asString();
  const auto &rule = profile["archive_rules"][id];
  const auto selection = rule["entries"];
  const bool all = selection == "all";
  check(profile["source"] == archive_source &&
            (all || selection == "regular") &&
            row["call"] == (all ? "bricks::archives::names<>" : "bricks::archives::names<AE_IFREG>"),
        "Unapproved TAR listing specialization");
  const auto src = sources()[archive_source];
  check(src["approval"] == "local-pilot", "TAR alias source approval changed");
  const auto path = project_file(runs, peer["manifest"].asString()), prior = path.parent_path();
  const auto manifest = load(path);
  auto files = tree_hashes(prior);
  files.removeMember("manifest.json");
  const auto peer_source = load(prior / "source.json");
  auto zip = row;
  zip["id"] = rule["zip_sibling"];
  zip["from"] = "in:application/zip";
  const auto defs = load(bundle / "providers/contracts.json");
  const auto rows = defs["providers"];
  const auto prior_trial = load(prior / "integration.json")["tar_sibling"];
  check(digest(path) == peer["manifest_sha256"].asString() &&
            manifest["schema"] == "unllm.binding-qualification-stage/1" &&
            manifest["catalog_sha256"] == pin && files == manifest["files"] &&
            peer_source["tar_sibling"] == row &&
            peer_source[all ? "binding" : "zip_binding"] == zip &&
            std::count(rows.begin(), rows.end(), row) == 1 &&
            std::count(rows.begin(), rows.end(), zip) == 1 &&
            file_binding_identity(row, bundle) == record &&
            digest(prior / "original/headers/archive_ops.hpp") == record["header_sha256"].asString() &&
            prior_trial["chain"] == array({id, "write_texts"}) &&
            prior_trial["observed"]["exit"] == 0,
        "Prior ZIP stage did not qualify this TAR control");
  const auto archived = [&](const std::string &key) {
    const auto bytes = archive_member(src, src[key].asString());
    check(sha(bytes) == src[key + "_sha256"].asString(), "Changed archive " + key);
    return bytes;
  };
  const auto gallery = parse(archived("examples"));
  const auto &oracle = profile["archive_rules"][candidate["rule"].asString()];
  const auto entries = oracle["entries"];
  check(entries == "all" || entries == "regular", "Unknown archive oracle selection");
  const auto example = gallery["cases"][candidate["rule"].asString()];
  const auto declaration = id + "|in:application/x-tar|strings|" + row["call"].asString() +
                           "||" + defs["outcomes"][id]["meaning"].asString();
  check(archived("documentation").find("\n" + declaration + "\n") != std::string::npos &&
            example["source"] == "archive" && example["input_type"] == "application/x-tar" &&
            example["output_type"] == "application/json" && example["params"].empty() &&
            example["expected"].isArray(),
        "Missing exact archived TAR declaration or example");
  auto source = retained_source(stage, archive_source, "project-LICENSE");
  source["binding"] = row;
  source["declaration"] = declaration;
  source["zip_sibling"] = zip;
  source["prior_stage"] = peer;
  source["prior_tar_control"] = prior_trial;
  source["archived_example"] = gallery["cases"][id];
  write(stage / "source.json", source);
  save_file_registry(stage, src, v5_root() / "sources.json", "");
  const auto dep = src["runtime"], tools = file_qualification_tools();
  auto env = archive_environment(out, stage, dep, tools);
  check(load(prior / "environment.json")["linked_libarchive_sha256"] ==
            dep["files"]["usr/lib/libarchive.so.13.8.11"], "Prior control used a different runtime");
  save(stage / "archive-example.tar", QByteArray::fromHex(
      QByteArray::fromStdString(gallery["files_hex"]["archive"].asString())).toStdString());
  auto cases = array({object({{"name", "archive-example"}, {"format", "archived-tar"},
                              {"expected", example["expected"]}})});
  const auto fixture_suite = load(project_file(v5_root(), profile["probes"].asString()));
  for (auto test : fixture_suite["cases"]) {
    if (test["format"] == "empty-zip")
      continue;
    if (test["format"] == "zip")
      test["format"] = "tar";
    if (entries == "all" && test.isMember("members"))
      test["expected"] = test["members"];
    cases.append(test);
  }
  check(std::count_if(cases.begin(), cases.end(), [](const J &test) {
          return test["name"] == "auto-detected-tar" && test["format"] == "tar";
        }) == 1, "Missing fixture for the prior TAR control");
  write(stage / "spec.json", object({{"binding", record["key"]}, {"cases", cases},
                                    {"rule", candidate["rule"]}}));
  fs::copy_file(project_file(v5_root(), profile["client"].asString()), stage / "client.cpp");
  fs::create_directory(scratch);
  const auto exe = scratch / "direct";
  Strings compile{"g++-15", "-std=c++17", "-fPIC", "-O1", "-I", stage / "original/headers",
                  stage / "client.cpp", "-o", exe};
  append(compile, flags({"libarchive", "Qt6Core", "jsoncpp"}));
  run(compile);
  check_archive_link(exe, dep, env);
  QTemporaryDir fixtures(QString::fromStdString((out / ".archives-XXXXXX").string()));
  check(fixtures.isValid(), "Cannot create TAR fixtures in worker scratch");
  const Path root = fixtures.path().toStdString();
  for (const auto &test : cases)
    if (test["format"] != "archived-tar")
      prepare(root / test["name"].asString(), test);
  const auto fixture = [&](const J &test) {
    return test["format"] == "archived-tar" ? stage / "archive-example.tar"
        : root / test["name"].asString() / "input";
  };
  const auto run_direct = [&](const Path &dest) {
    auto trials = array();
    for (const auto &test : cases)
      trials.append(observe(exe, dest / test["name"].asString(), fixture(test),
                            test, false, false, all, false));
    return trials;
  };
  const auto direct = run_direct(out / "direct");
  bool good = true;
  for (Json::ArrayIndex i = 0; i < cases.size(); ++i)
    good &= direct[i]["names"] == cases[i].get("expected", J{});
  auto result = object({{"binding", record["key"]}, {"origin", "retained"},
                        {"control", candidate["control"]}});
  if (!good || candidate["control"].asBool()) {
    check(!good, "Seeded TAR oracle unexpectedly passed");
    result["disposition"] = "rejected";
    result["reason"] = "Direct archive executable disagrees with the reviewed oracle";
    result["observed"] = direct;
    result["suite_sha256"] = digest(stage / "spec.json");
    result["binary_sha256"] = digest(exe);
    fs::remove_all(scratch);
    write(out / "result.json", result);
    return;
  }
  check(run_direct(out / "direct-repeat") == direct, "TAR observations did not reproduce");
  write(stage / "standalone.json", object({{"cases", direct}, {"fresh_processes", 2}}));
  const auto spec = task("application/x-tar", id), chain = array({id, "write_texts"});
  auto integration = object();
  for (const std::string arm : {"baseline", "staged"}) {
    const auto dir = out / arm, program = scratch / arm;
    const auto emitted = complete_file_plan(arm == "baseline" ? verified_base() : bundle,
                                            dir, spec, chain);
    build_emission(emitted, dir, program, "g++-15");
    auto trials = array();
    for (const auto &test : cases) {
      const auto name = test["name"].asString();
      for (bool existing : {false, true}) {
        const auto observed = observe(program, dir / name / (existing ? "existing" : "absent"),
                                      fixture(test), test, true, existing);
        if (test["format"] == "tar" && name == "auto-detected-tar" && !existing)
          check(observed == prior_trial["observed"], "Prior TAR sibling observation changed");
        trials.append(observed);
      }
    }
    integration[arm] = object({{"chain", chain}, {"program_sha256", digest(program)},
                               {"emission_sha256", digest(dir / "component.hpp")}, {"cases", trials}});
  }
  check(integration["baseline"] == integration["staged"], "TAR ordinary arms differ");
  const auto cut = out / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), row));
  integration["removed"] = removed_reader(cut, out / "removed", spec);
  write(stage / "integration.json", integration);
  auto annotation = load(v5_root() / "fixtures" /
      (all ? "archive-members-annotation.json" : "archive-names-annotation.json"));
  annotation["description"] = defs["outcomes"][id]["meaning"];
  annotation["interface"]["semantic_input"] = "A path to a readable TAR archive on the tested filesystem.";
  annotation["interface"]["semantic_output"] = all ? "Ordered archive member pathnames."
                                                       : "Ordered regular file member pathnames.";
  auto &claims = annotation["claims"];
  claims["preconditions"]["detail"] = "The typed row has TAR input and no parameters. The callable uses libarchive content detection.";
  claims["refinements"]["detail"] = "Observed nested paths, repeated names, directory and symlink entries, and archive order on the TAR fixtures.";
  claims["postconditions"]["detail"] = defs["outcomes"][id]["meaning"];
  claims["postconditions"]["evidence"] = array({"standalone.json", "integration.json"});
  claims["invariants"]["detail"] = all ? "Retained entry multiplicity and encounter order on the TAR fixtures."
      : "Retained regular entry multiplicity and encounter order and excluded directories and symlinks on the TAR fixtures.";
  claims["upstream_usage"]["detail"] = "The archived operation and TAR example match the exact retained binding.";
  if (all)
    claims["specification_question"]["evidence"] = array({"spec.json", "integration.json"});
  write(stage / "annotation.json", annotation);
  check(tools == file_qualification_tools(), "Archive tools changed during qualification");
  write(stage / "environment.json", env);
  const auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  const auto sealed = seal_file_qualification(out, package, pin, array({record}), 0, contract);
  result["disposition"] = "qualified";
  result["manifest"] = "stage/manifest.json";
  result["manifest_sha256"] = digest(sealed);
  write(out / "result.json", result);
}

J archive_file_value_cases(const Path &archive, const Path &work) {
  const auto spec = load(archive / "spec.json");
  const bool all_entries = spec.isMember("regular_control_binding");
  auto normalized = array();
  for (const auto &test : spec["cases"]) {
    const auto name = test["name"].asString();
    check(!name.empty() && Path(name).filename() == name && name != "." && name != "..",
          "Invalid archived fixture name");
    const auto dir = work / name;
    const auto format = test["format"].asString();
    auto probe = object({{"name", name}});
    if (format != "missing") {
      auto input = dir / "input";
      if (format == "archived-tar")
        input = project_file(archive, "archive-example.tar");
      else if (format == "pinned-spelling")
        spelling_case(dir, load(archive / "archive-spelling.json"), test);
      else
        prepare(dir, test);
      probe["input_hex"] = QByteArray::fromStdString(bytes(input)).toHex().toStdString();
    }
    if (test.get("error", false).asBool())
      probe["error"] = "runtime_error";
    else
      probe["expected"] = test[all_entries && test.isMember("members") && format != "pinned-spelling"
                                   ? "members" : "expected"];
    normalized.append(probe);
  }
  return normalized;
}

Path qualify_archive_names(const Path &package, const std::string &pin,
                           const Path &registry, const std::string &registry_pin) {
  return qualify_zip_listing(package, pin, registry, registry_pin, false);
}

Path qualify_archive_members(const Path &package, const std::string &pin,
                             const Path &registry, const std::string &registry_pin) {
  return qualify_zip_listing(package, pin, registry, registry_pin, true);
}
} // namespace v5
