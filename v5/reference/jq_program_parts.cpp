#include "common.hpp"
#include <archive.h>
#include <archive_entry.h>
#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <iostream>
#include <memory>
#include <regex>
#include <sstream>

using namespace miner;

namespace {
std::map<std::string, std::string> source_members(const Path &archive_path) {
  const auto data = bytes(archive_path);
  std::unique_ptr<archive, decltype(&archive_read_free)> reader(
      archive_read_new(), archive_read_free);
  check(bool(reader), "Cannot allocate source reader");
  archive_read_support_filter_all(reader.get());
  archive_read_support_format_tar(reader.get());
  check(archive_read_open_memory(reader.get(), data.data(), data.size()) ==
            ARCHIVE_OK,
        "Cannot open source archive");
  const std::regex code_member(R"re(^src/[A-Za-z0-9_.-]+\.(c|h|jq|inc)$)re");
  std::map<std::string, std::string> result;
  archive_entry *entry = nullptr;
  int status;
  size_t total = 0;
  while ((status = archive_read_next_header(reader.get(), &entry)) ==
         ARCHIVE_OK) {
    const std::string name = archive_entry_pathname(entry);
    if (name != "docs/content/manual/v1.8/manual.yml" &&
        !std::regex_match(name, code_member))
      continue;
    const auto length = archive_entry_size(entry);
    check(length >= 0 && length <= 8 * 1024 * 1024 &&
              total + length <= 64 * 1024 * 1024 &&
              archive_entry_filetype(entry) == AE_IFREG &&
              !archive_entry_symlink(entry) && !archive_entry_hardlink(entry) &&
              !result.contains(name),
          "Invalid or duplicate source member");
    total += length;
    auto &out = result[name];
    out.resize(length);
    size_t pos = 0;
    while (pos < out.size()) {
      auto n =
          archive_read_data(reader.get(), out.data() + pos, out.size() - pos);
      check(n > 0, "Truncated source member");
      pos += n;
    }
  }
  check(status == ARCHIVE_EOF, "Incomplete source archive");
  return result;
}

J checked_pin(const Path &path) {
  return object({{"path", path.string()}, {"sha256", sha(bytes(path))}});
}

std::map<std::string, J> manual_sections(const std::string &data) {
  const auto document = YAML::Load(data);
  std::map<std::string, J> result;
  const std::regex identifier("[a-z][a-z0-9_]*");
  for (const auto &section : document["sections"]) {
    for (const auto &entry : section["entries"]) {
      if (!entry["title"] || !entry["body"])
        continue;
      const auto title = entry["title"].as<std::string>();
      const auto body = entry["body"].as<std::string>();
      const J proof = object({{"line", entry.Mark().line + 1},
                              {"title", title},
                              {"description_sha256", sha(body)}});
      for (std::sregex_iterator it(title.begin(), title.end(), identifier), end;
           it != end; ++it) {
        // Only the first term of a backtick-delimited operation is a
        // declaration.
        const auto index = static_cast<size_t>(it->position());
        if (index && title[index - 1] == '\x60')
          result.emplace(it->str(), proof);
      }
    }
  }
  return result;
}

J input_grid(int count) {
  const auto data = parse(
      R"!([null,false,true,-3,0,1,2,3.5,"","a","ab","  α \t","false","12","[1,2]",
    [],[1,2],[2,1,2],["ab","a"],[65,955],["k"],[0],[["k"]],{},{"k":1},{"z":2,"a":1},
    {"k":{"a":3},"b":[1,2]}])!");
  const auto arguments = parse(
      R"!([null,false,0,1,-1,"a","ab","k",[],[0],["k"],[1,2],[["k"]],{"k":1}])!");
  J grid = array();
  for (const auto &input : data) {
    if (count == 0) {
      grid.append(object({{"input", input}, {"arguments", array()}}));
      continue;
    }
    for (const auto &argument : arguments) {
      J args = array();
      args.append(argument);
      if (count == 1) {
        grid.append(object({{"input", input}, {"arguments", args}}));
        continue;
      }
      for (const auto &value : parse(R"!([null,4,"ab",[1]])!")) {
        auto two = args;
        two.append(value);
        grid.append(object({{"input", input}, {"arguments", two}}));
      }
    }
  }
  return grid;
}

std::string oracle_filter(const std::string &name, int arity) {
  auto call = name;
  if (arity > 1) {
    call += "(";
    for (int i = 0; i < arity - 1; ++i) {
      if (i)
        call += ";";
      call += "$r.arguments[" + std::to_string(i) + "]";
    }
    call += ")";
  }
  return ".[] as $r | try ([$r.input | " + call +
         "] | if length==1 then {case:$r,result:.[0]} else empty end) catch "
         "empty";
}

std::string c_wrapper(const std::string &symbol, int arity) {
  std::string args, call;
  for (int i = 0; i < arity; ++i) {
    args += ", jv";
    call += ", values[" + std::to_string(i) + "]";
  }
  return "#include <jq.h>\nextern jv " + symbol + "(jq_state *" + args +
         ");\nunsigned unllm_jv_arity(void) { return " + std::to_string(arity) +
         "; }\n"
         "__attribute__((visibility(\"default\"))) jv unllm_jv_apply(jv "
         "*values) { return " +
         symbol + "(NULL" + call + "); }\n";
}

bool permitted_import(std::string name) {
  const auto version = name.find('@');
  if (version != name.npos)
    name.resize(version);
  static const std::set<std::string> runtime{"_ITM_registerTMCloneTable",
                                             "_ITM_deregisterTMCloneTable",
                                             "__cxa_finalize",
                                             "__gmon_start__",
                                             "__stack_chk_fail",
                                             "__assert_fail",
                                             "memcpy",
                                             "memcmp",
                                             "memset",
                                             "memmove",
                                             "strcmp",
                                             "strlen",
                                             "strncmp",
                                             "strstr",
                                             "bsearch",
                                             "qsort",
                                             "free",
                                             "malloc",
                                             "realloc",
                                             "calloc"};
  if (runtime.contains(name))
    return true;
  static const std::set<std::string> excluded{
      "jv_dump", "jv_dumpf", "jv_load_file", "jv_mem_set_nomem_handler"};
  return name.starts_with("jv_") && !excluded.contains(name);
}

J materialize(const Path &work, const Path &object_file, const Path &api,
              const Path &runtime, const Path &driver,
              const std::string &symbol, int arity) {
  const auto local = work / "part.o", source = work / "entry.c",
             image = work / "part.so";
  run({"/usr/bin/objcopy", "--globalize-symbol=" + symbol, object_file, local});
  save(source, c_wrapper(symbol, arity));
  const auto result =
      execute({"/usr/bin/gcc", "-D_GNU_SOURCE", "-fPIC", "-Os", "-shared",
               "-I" + api.string(),
               "-Wl,--gc-sections,-z,defs,-z,now,--version-script=" +
                   (work / "exports.map").string(),
               source, local, runtime, "-o", image});
  if (result.status)
    return object({{"status", "link_refusal"},
                   {"diagnostic", result.err.substr(0, 400)}});
  const auto undefined =
      run({"/usr/bin/nm", "-D", "-u", "--format=posix", image});
  J deps = array();
  std::istringstream lines(undefined);
  for (std::string line; std::getline(lines, line);) {
    const auto name = line.substr(0, line.find(' '));
    deps.append(name);
    if (!permitted_import(name))
      return object({{"status", "external_effect_or_unreviewed_import"},
                     {"symbol", name}});
  }
  const auto shim = work / "entry.o", program = work / "program";
  run({"/usr/bin/gcc", "-Os", "-fPIC", "-I" + api.string(), "-c", source, "-o",
       shim});
  fs::copy_file(runtime, work / "libjq.so.1");
  run({"/usr/bin/c++",
       "-Wl,--gc-sections,-z,now,--disable-new-dtags,-rpath,$ORIGIN", driver,
       shim, local, runtime, "-lQt6Core", "-ljsoncpp", "-o", program});
  const auto service = work / "file-part.so";
  const auto visibility = work / "file-exports.map";
  save(visibility, "{ global: unllm_json_file_1; local: *; };\n");
  run({"/usr/bin/c++", "-shared",
       "-Wl,--gc-sections,-z,defs,-z,now,--disable-new-dtags,-rpath,$ORIGIN",
       "-Wl,--version-script=" + visibility.string(), driver, shim, local,
       runtime, "-lQt6Core", "-ljsoncpp", "-o", service});
  return object({{"status", "linked"},
                 {"direct_callback", symbol},
                 {"imports", deps},
                 {"source", checked_pin(source)},
                 {"shared_object", checked_pin(image)},
                 {"program", checked_pin(program)},
                 {"file_service", checked_pin(service)},
                 {"runtime", checked_pin(work / "libjq.so.1")}});
}

void run_intake(const J &plan, const Path &work) {
  check(!fs::exists(work), "Output already exists");
  fs::create_directories(work);
  auto pinned = [&](const std::string &field) {
    const auto &entry = plan[field];
    const Path p = entry["path"].asString();
    check(p.is_absolute() && fs::is_regular_file(p) &&
              fs::file_size(p) <= 128 * 1024 * 1024 &&
              sha(bytes(p)) == entry["sha256"].asString(),
          "Input differs: " + field);
    return p;
  };
  check(plan["schema"] == "unllm.jq-program-part-input/1",
        "Unexpected input schema");
  auto archive = pinned("source"), reference = pinned("independent_reference"),
       runtime = pinned("runtime");
  const auto driver_source = pinned("file_driver");
  const auto members = source_members(archive);
  const auto &spec = members.at("docs/content/manual/v1.8/manual.yml");
  const auto docs = manual_sections(spec);
  check(!docs.empty(), "No source operation documentation");
  const auto &code = members.at("src/builtin.c");
  for (const auto &[name, contents] : members)
    if (name.starts_with("src/"))
      save(work / name, contents);
  const auto source_dir = work / "src";
  std::ostringstream inc;
  for (unsigned char ch : bytes(source_dir / "builtin.jq"))
    inc << static_cast<unsigned>(ch) << ",";
  save(source_dir / "builtin.inc", inc.str());
  const auto whole = work / "native.o";
  const auto driver = work / "file-driver.o";
  Strings driver_command{"/usr/bin/c++", "-std=c++20", "-Os", "-fPIC",
                         "-I" + source_dir.string()};
  std::istringstream flags(
      run({"/usr/bin/pkg-config", "--cflags", "Qt6Core", "jsoncpp"}));
  for (std::string flag; flags >> flag;)
    driver_command.push_back(flag);
  append(driver_command, {"-c", driver_source, "-o", driver});
  run(driver_command);
  run({"/usr/bin/gcc", "-D_GNU_SOURCE", "-Os", "-fPIC", "-ffunction-sections",
       "-fdata-sections", "-fno-inline", "-fkeep-static-functions",
       "-fvisibility=hidden",
       "-ffile-prefix-map=" + work.string() + "=upstream", "-I" + work.string(),
       "-I" + source_dir.string(), "-c", source_dir / "builtin.c", "-o",
       whole});
  const std::regex registration(
      R"re(^\s*CFUNC\((f_[A-Za-z0-9_]+), "([a-zA-Z][a-zA-Z0-9_]*)", ([1-3])\),)re");
  const std::regex definition(
      R"re(^static jv (f_[A-Za-z0-9_]+)\(jq_state \*jq[, )])re");
  std::map<std::string, std::vector<int>> locations;
  std::istringstream src(code);
  int number = 0;
  for (std::string line; std::getline(src, line);) {
    ++number;
    std::smatch m;
    if (std::regex_search(line, m, definition))
      locations[m[1]].push_back(number);
  }
  src.clear();
  src.str(code);
  number = 0;
  J rows = array();
  for (std::string line; std::getline(src, line);) {
    ++number;
    std::smatch m;
    if (!std::regex_search(line, m, registration))
      continue;
    const std::string symbol = m[1], name = m[2];
    const int arity = std::stoi(m[3]);
    J row = object({{"name", name},
                    {"callback", symbol},
                    {"abi", "jv_native_record"},
                    {"arguments", arity - 1},
                    {"registration_line", number}});
    auto assess = [&]() -> std::string {
      if (!docs.contains(name))
        return "unjoined_manual";
      row["manual"] = docs.at(name);
      if (locations[symbol].size() != 1)
        return "context_dependent_callback";
      row["definition_line"] = locations[symbol].front();
      // Passing NULL is valid only when the implementation ignores jq_state.
      std::istringstream body_lines(code);
      std::string bodyline, body;
      for (int n = 1; std::getline(body_lines, bodyline); ++n) {
        if (n < locations[symbol].front())
          continue;
        if (n == locations[symbol].front()) {
          const auto brace = bodyline.find('{');
          if (brace == bodyline.npos)
            return "unsupported_definition_layout";
          bodyline = bodyline.substr(brace + 1);
        }
        body += bodyline + "\n";
        if (bodyline.starts_with("}") ||
            (n == locations[symbol].front() && bodyline.ends_with("}")))
          break;
      }
      if (std::regex_search(body, std::regex(R"x(\bjq\b)x")))
        return "requires_state";
      if (body.find("#if") != body.npos)
        return "build_profile_condition";
      const auto dir = work / name;
      fs::create_directory(dir);
      save(dir / "exports.map", "{ global: unllm_jv_apply; local: *; };\n");
      row["materialization"] =
          materialize(dir, whole, source_dir, runtime, driver, symbol, arity);
      if (row["materialization"]["status"] != "linked")
        return "unsupported_native_closure";
      const auto args = oracle_filter(name, arity);
      RunOptions opts;
      opts.input = dump(input_grid(arity - 1));
      opts.wall_ms = 4000;
      opts.seconds = 3;
      opts.max_output_bytes = 2 * 1024 * 1024;
      auto invocation = sandbox(reference);
      invocation.push_back("-c");
      invocation.push_back(args);
      auto ref = execute(invocation, opts);
      if (ref.status != 0)
        return "independent_reference_refusal";
      J cases = array();
      std::set<std::string> outputs;
      std::istringstream output(ref.out);
      unsigned unrepresentable = 0;
      for (std::string observation; std::getline(output, observation);) {
        J item;
        try {
          item = parse(observation);
        } catch (const std::exception &) {
          ++unrepresentable;
          continue;
        }
        check(item.isObject() && item.isMember("case") &&
                  item.isMember("result"),
              "Independent reference returned an unexpected envelope");
        cases.append(item);
        outputs.insert(dump(item["result"]));
      }
      row["unrepresentable_reference_rows"] = unrepresentable;
      row["observations"] = cases.size();
      row["distinct_results"] = static_cast<int>(outputs.size());
      write(dir / "reference.json", cases);
      row["reference"] = checked_pin(dir / "reference.json");
      return outputs.size() > 1 ? "prepared_reference_and_native_closure"
                                : "insufficient_variation";
    };
    row["disposition"] = assess();
    rows.append(row);
  }
  J out = object({{"schema", "unllm.jq-program-native-parts/1"},
                  {"input", plan},
                  {"source_member", "src/builtin.c"},
                  {"source_member_sha256", sha(code)},
                  {"manual_member", "docs/content/manual/v1.8/manual.yml"},
                  {"manual_sha256", sha(spec)},
                  {"native_target_calls", 0},
                  {"qualified_or_staged", 0},
                  {"declarations", rows}});
  write(work / "parts.json", out);
}
} // namespace

int main(int argc, char **argv) {
  try {
    check(argc == 4, "usage: v5-jq-program-parts PLAN SHA256 NEW_OUTPUT");
    const auto plan = bytes(argv[1]);
    check(sha(plan) == argv[2], "Input pin mismatch");
    run_intake(parse(plan), fs::absolute(argv[3]));
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
