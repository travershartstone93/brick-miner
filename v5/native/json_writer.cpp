#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <QString>
#include <algorithm>
#include <charconv>
#include <limits>
#include <sstream>

namespace v5 {
namespace {
QByteArray raw(const J &hex) {
  const auto ascii = QByteArray::fromStdString(hex.asString());
  auto bytes = QByteArray::fromHex(ascii);
  check(hex.isString() && bytes.toHex() == ascii, "invalid hexadecimal oracle");
  return bytes;
}
J observe(const Path &exe, const Path &dir, const J &c, bool ordinary,
          bool existing) {
  fs::create_directories(dir);
  const auto fault = c["fault"].asString();
  std::string target = fault == "missing-parent" ? "missing/out" : "out";
  if (fault == "directory")
    save(dir / "out/member", "sentinel");
  else if (existing)
    save(dir / target, "old");
  auto cmd = sandbox(exe, dir);
  if (fault.starts_with("limit-")) {
    unsigned limit = 0;
    const auto end = fault.data() + fault.size();
    const auto parsed = std::from_chars(fault.data() + 6, end, limit);
    check(parsed.ec == std::errc{} && parsed.ptr == end && limit > 0,
          "invalid output-file limit");
    const auto size = std::to_string(limit);
    cmd.insert(cmd.end() - 1, {"/usr/bin/env", "--ignore-signal=XFSZ",
                               "/usr/bin/prlimit", "--fsize=" + size + ":" + size, "--"});
  }
  J expected_records = array();
  Strings records;
  const bool numbers = c.isMember("values");
  if (numbers) {
    expected_records = c["values"];
    check(expected_records.isArray(), "numeric oracle must be an array");
    for (const auto &value : expected_records) {
      check((value.type() == Json::intValue || value.type() == Json::uintValue) && value.isInt64(),
            "numeric oracle value is outside signed 64-bit integers");
      records.push_back(std::to_string(value.asInt64()));
    }
  } else {
    for (const auto &r : c["records"]) {
      records.push_back(raw(r).toStdString());
      expected_records.append(records.back());
    }
  }
  if (ordinary) {
    auto input = c["input"].asString();
    // The string fixture supplies the expected reversal, which fixes the input order.
    if (!numbers)
      for (auto i = records.rbegin(); i != records.rend(); ++i)
        input += *i + "\n";
    save(dir / "in", input);
    cmd.push_back("in");
  }
  cmd.push_back(target);
  if (!ordinary) {
    if (numbers)
      append(cmd, records);
    else
      for (const auto &r : c["records"])
        cmd.push_back(r.asString());
  }
  auto expected_tree = tree_hashes(dir);
  auto result = execute(cmd, {.seconds = 8, .probe_limits = true});
  check(result.status == (fault.empty() ? 0 : 1) &&
            (ordinary || fault.empty() || result.out == "ios_base::failure"),
        "unexpected writer result " + c["name"].asString() + ": " + result.err);
  J obs = object(
      {{"case", c["name"]},
       {"destination_before", fault == "directory" ? "directory"
                              : existing           ? "regular"
                                                   : "absent"},
       {"exit", result.status},
       {"direct_exception", ordinary || fault.empty() ? J() : J(result.out)}});
  if (c.isMember("expected_hex") || c.isMember("expected_bytes")) {
    auto out = QByteArray::fromStdString(bytes(dir / target));
    const auto expected = numbers ? QByteArray::fromStdString(c["expected_bytes"].asString())
                                  : raw(c["expected_hex"]);
    check(out == expected, "writer bytes differ for " +
                                             c["name"].asString() + ": " +
                                             out.toHex().toStdString());
    bool utf8 = QString::fromUtf8(out).toUtf8() == out;
    check(utf8 != c.get("outside_utf8", false).asBool(),
          "unexpected UTF-8 verdict");
    if (fault.empty() && utf8)
      check(parse(out.toStdString()) == expected_records,
            "independent JSON round trip failed");
    expected_tree[target] = sha(out.toStdString());
    obs["output_hex"] = out.toHex().toStdString();
    obs["utf8_valid"] = utf8;
  } else if (fault == "missing-parent") {
    check(!fs::exists(dir / "missing"), "writer created a missing parent");
  } else
    check(fault == "directory" && fs::is_directory(dir / target),
          "wrong directory effect");
  check(tree_hashes(dir) == expected_tree, "unexpected file effects");
  return obs;
}
J suite(const Path &exe, const Path &dir, const J &cases, bool ordinary) {
  J observations = array();
  for (const auto &c : cases) {
    if (ordinary && c.get("direct_only", false).asBool())
      continue;
    for (bool existing : {false, true}) {
      auto fault = c["fault"].asString();
      if (existing && (fault == "directory" || fault == "missing-parent"))
        continue;
      observations.append(observe(
          exe, dir / c["name"].asString() / (existing ? "existing" : "absent"),
          c, ordinary, existing));
    }
  }
  return observations;
}

J writer_goal(const std::string &outcome) {
  return spec_for("text/plain", "application/json", object({{"outcome", outcome},
                  {"parameters", object()}, {"uncovered", array()}}));
}

J run_writer(const Path &work, const Path &bundle, const std::string &name,
             const J &spec, const J &chain, const J &cases) {
  const auto dir = work / name;
  const auto exe = work / ".test-programs" / name;
  const auto provider = complete_file_plan(bundle, dir, spec, chain);
  build_emission(provider, dir, exe, "g++-15");
  return object({{"program_sha256", digest(exe)}, {"emission_sha256", digest(dir / "component.hpp")},
                 {"input_headers", tree_hashes(dir / "bricks")}, {"cases", suite(exe, dir, cases, true)}});
}

J removed_sink(const Path &reduced, const Path &out, const J &spec, const J &binding) {
  const auto emitted = plan(reduced, spec, out);
  const auto &p = emitted["providers"][0u];
  const auto &holes = p["typed_gaps"];
  check(emitted["providers"].size() == 1 &&
            emitted["interpretation_errors"].empty() &&
            emitted["clarifications"].empty() && p["status"] == "partial" &&
            p["uncovered"].empty() && holes.size() == 1 &&
            holes[0u]["from"] == binding["from"] && holes[0u]["to"] == binding["to"],
        "JSON sink removal differs from the expected typed hole: " + dump(emitted));
  return object({{"bundle_sha256", digest(reduced / "SHA256SUMS")},
                 {"steps", p["plan"]["steps"]}, {"typed_gaps", holes}});
}

J trials(const Path &work, const Path &bundle, const J &binding,
         const J &cases) {
  auto spec = writer_goal("reverse_order");
  const auto chain = array({"read_lines", "reverse_order", "write_texts"});
  J receipt = object({{"spec", spec}, {"bindings", chain}});
  receipt["baseline"] = run_writer(work, verified_base(), "baseline", spec, chain, cases);
  receipt["staged"] = run_writer(work, bundle, "staged", spec, chain, cases);
  auto reduced = work / "control-bundle";
  write_tree(reduced, remove_binding(read_tree(bundle), binding));
  receipt["removed"] = removed_sink(reduced, work / "removed", spec, binding);
  auto dir = work / "integer-sibling",
       exe = work / ".test-programs/remaining-integer-writer";
  auto ids = array({"read_lines", "byte_lengths", "write_numbers"});
  auto sibling = complete_file_plan(reduced, dir, writer_goal("byte_lengths"), ids);
  build_emission(sibling, dir, exe, "g++-15");
  auto sandbox_dir = dir / "case";
  save(sandbox_dir / "in", "aa\n\nz\n");
  auto cmd = sandbox(exe, sandbox_dir);
  append(cmd, {"in", "out"});
  run(cmd, {.seconds = 8, .probe_limits = true});
  check(bytes(sandbox_dir / "out") == "[2,0,1]",
        "same-header integer sibling failed");
  receipt["remaining_sibling"] =
      object({{"bindings", ids},
              {"program_sha256", digest(exe)},
              {"output", load(sandbox_dir / "out")}});
  return receipt;
}

void check_numeric_priority(const J &ref, const std::string &pin, J identity) {
  const auto raw = bytes(project_file(runs, ref["path"].asString()));
  check(sha(raw) == ref["sha256"].asString(), "Changed numeric writer priority ledger");
  const auto report = parse(raw);
  const auto &rows = report["active_bindings"];
  identity.removeMember("contract_sha256");
  identity.removeMember("qualification");
  const auto matches = std::count_if(rows.begin(), rows.end(), [&](const J &row) {
    return row["binding"] == identity && row["ledger_revision"] == ref["ledger_revision"] &&
           row["disposition"] == "pending-qualification" &&
           row["saved_interpretation_requests"].empty() && row["supplied_requests"].empty();
  });
  check(report["catalog_sha256"] == pin && report["needs_evidence_with_saved_interpretation_use"].empty() &&
            matches == 1, "Numeric writer differs from selected pending binding");
}

J numeric_trials(const Path &work, const Path &bundle, const J &binding,
                 const J &fixtures, const J &preflight) {
  const auto reduced = work / "control-bundle";
  write_tree(reduced, remove_binding(read_tree(bundle), binding));
  auto result = object();
  const auto base = verified_base();
  for (const std::string operation : {"byte_lengths", "item_count"}) {
    const auto spec = writer_goal(operation);
    const auto chain = array({"read_lines", operation, "write_numbers"});
    const auto baseline = run_writer(work, base, "baseline-" + operation, spec, chain, fixtures[operation]);
    const auto staged = run_writer(work, bundle, "staged-" + operation, spec, chain, fixtures[operation]);
    const auto &ref = preflight[operation];
    const auto raw = bytes(project_file(runs, ref["path"].asString()));
    check(sha(raw) == ref["sha256"].asString(), "Changed numeric writer preflight");
    const auto reply = parse(raw);
    const auto &provider = reply["providers"][0u];
    check(baseline == staged && reply["providers"].size() == 1 &&
              provider["status"] == "complete" && provider["typed_gaps"].empty() &&
              baseline["emission_sha256"] == sha(provider["source"].asString()),
          "Numeric writer does not reproduce the pinned ordinary route: " + operation);
    const auto removal = removed_sink(reduced, work / ("removed-" + operation), spec, binding);
    auto remaining = array();
    for (const auto &step : removal["steps"])
      if (step.isMember("provider"))
        remaining.append(step["provider"]);
    check(remaining == array({"read_lines", operation}),
          "Numeric sink removal changed the reader or measure: " + operation);
    result[operation] = object({{"spec", spec}, {"bindings", chain}, {"baseline", baseline},
                               {"staged", staged}, {"removed", removal}});
  }
  result["remaining_string_writer"] = run_writer(work, reduced, "remaining-string-writer",
      writer_goal("reverse_order"), array({"read_lines", "reverse_order", "write_texts"}),
      array({fixtures["string_control"]}));
  return result;
}

Path qualify_sequence_writer(const Path &package, const std::string &pin, const Path &registry,
                             const std::string &registry_pin, bool numeric) {
  verify(package, pin);
  const auto src = sources()["retained-json-text-writer"];
  check(src["approval"] == "local-pilot" &&
            digest(src["archive"].asString()) == src["sha256"].asString(),
        "writer source pin or approval");
  J job;
  if (numeric) {
    job = retained_binding_job(registry, "write_numbers", registry_pin);
    check(job == retained_binding_job(v5_root() / "sources.json", "write_numbers") &&
              job["source"] == src["id"] && job["route"] == "direct" &&
              job["stream"] == "foundational" && job["tests"] == "v5/fixtures/write-numbers.json" &&
              !job["approval_reference"].asString().empty(),
          "Unapproved or changed numeric writer job");
  }
  auto work = fresh_run(numeric ? "v5-write-numbers" : "v5-json-writer"), stage = work / ".stage",
       scratch = work / ".test-programs";
  fs::create_directory(scratch);
  auto source = retained_source(stage, src["id"].asString(), "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  auto archived = [&](const std::string &key) {
    auto data = archive_member(src, src[key].asString());
    check(sha(data) == src[key + "_sha256"].asString(),
          "changed archived " + key);
    return data;
  };
  auto prior = parse(archived("documentation"))["providers"];
  save(stage / "upstream-example.cpp", archived("examples"));
  auto bundle = package / "bundle",
       header = stage / "original/headers/json_sequence.hpp";
  auto rows = load(bundle / "providers/contracts.json")["providers"];
  auto binding = [&](const std::string &id) {
    J match;
    for (const auto &r : rows)
      if (r["id"] == id) {
        check(match.isNull(), "duplicate legacy row");
        match = r;
      }
    check(!match.isNull() && std::count(prior.begin(), prior.end(), match) == 1,
          "raw row differs from archived source");
    return match;
  };
  const auto text = binding("write_texts"), numbers = binding("write_numbers");
  const auto &writer = numeric ? numbers : text;
  const auto record = file_binding_identity(writer, bundle);
  check(text["brick"] == "j85" && text["destination_first"] == true &&
            !text.isMember("effect") && text["call"] == src["symbols"][0u] &&
            text["call"] == numbers["call"] && text["header"] == numbers["header"] &&
            numbers["from"] == "integers" && numbers["brick"] == "j85" &&
            numbers["to"] == "out:application/json" && numbers["destination_first"] == true &&
            !numbers.isMember("effect") && !numbers.isMember("args") &&
            digest(header) == record["header_sha256"].asString(),
        "writer binding or implementation mismatch");
  source["binding"] = writer;
  if (numeric) {
    check(job["callable"] == writer["call"], "Numeric writer job has the wrong callable");
    check_numeric_priority(job["priority"], pin, record);
    source["job"] = job;
    source["string_sibling"] = text;
    source["example_scope"] = "The archived test-components.cpp example exercises the string specialization.";
  } else
    source["integer_sibling"] = numbers;
  source["runtime"] = src["runtime"];
  write(stage / "source.json", source);
  const auto dep = src["runtime"];
  auto info = verified_runtime_package(work, dep);
  for (const auto &field : {"pkgver", "arch", "license"})
    check(info.find("\n" + std::string(field) + " = " + dep[field].asString() +
                    "\n") != std::string::npos,
          "unexpected json-c package metadata");
  for (const auto &line :
       Strings{"pkgname = json-c", "url = " + dep["upstream"].asString()})
    check(info.find("\n" + std::string(line) + "\n") != std::string::npos,
          "json-c package identity mismatch");
  fs::copy_file("/usr/share/licenses/json-c/COPYING",
                stage / "notices/json-c-COPYING");
  const std::string fixture_stem = numeric ? "write-numbers" : "write-texts";
  for (const auto &[from, to] :
       std::vector<std::pair<std::string, std::string>>{
           {fixture_stem + ".json", "spec.json"},
           {fixture_stem + "-client.cpp", "client.cpp"},
           {fixture_stem + "-annotation.json", "annotation.json"}}) {
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
    if (numeric)
      check(digest(stage / to) == job["fixture_files"][to].asString(),
            "Numeric writer fixture changed: " + from);
  }
  auto fixture = load(stage / "spec.json");
  check(fixture["binding"] == record["key"], "unexpected structural binding");
  auto tools = file_qualification_tools(), env = tools;
  auto exe = scratch / "client";
  Strings build = {"g++-15",
                   "-std=c++17",
                   "-O1",
                   "-I",
                   header.parent_path(),
                   stage / "client.cpp",
                   "-o",
                   exe};
  append(build, flags({"json-c"}));
  run(build);
  auto abi = sandbox(exe);
  abi.push_back(numeric ? "--int64" : "--int-max");
  const auto observed_abi = parse(run(abi));
  auto deps = run({"ldd", exe});
  std::istringstream libs(deps);
  for (std::string line; std::getline(libs, line);) {
    std::istringstream tokens(line);
    std::string name, arrow, path;
    if (tokens >> name >> arrow >> path && arrow == "=>" &&
        name == "libjson-c.so.5")
      env["linked_json_c_sha256"] = digest(path);
  }
  check(env["linked_json_c_sha256"] ==
            dep["files"]["usr/lib/libjson-c.so.5.5.0"],
        "different runtime json-c");
  env["target"] = run({"g++-15", "-dumpmachine"});
  env["runtime_pkginfo_sha256"] = sha(info);
  env["json_c_version"] = run({"pkg-config", "--modversion", "json-c"});
  env["runtime_keyring_sha256"] = digest(work / "runtime-keyring.gpg");
  if (numeric) {
    check(observed_abi == object({{"bits", 64}, {"min", std::numeric_limits<Json::Int64>::min()},
                                  {"max", std::numeric_limits<Json::Int64>::max()}}),
          "unsupported signed 64-bit writer target");
    env["integer_abi"] = observed_abi;
    const auto direct = suite(exe, work / "direct", fixture["cases"], false);
    check(direct == suite(exe, work / "direct-repeat", fixture["cases"], false),
          "Numeric writer direct cases did not reproduce");
    write(stage / "standalone.json", object({{"cases", direct}, {"integer_abi", observed_abi},
                                             {"processes_per_case_and_state", 2}}));
    write(stage / "integration.json", numeric_trials(work, bundle, writer, fixture, job["preflight"]));
  } else {
    check(observed_abi.isInt() && observed_abi.asInt() == 2147483647, "unsupported signed-int target");
    env["int_max"] = observed_abi;
    write(stage / "standalone.json",
          object({{"cases", suite(exe, work / "direct", fixture["cases"], false)},
                  {"int_max", observed_abi}}));
    write(stage / "integration.json", trials(work, bundle, writer, fixture["cases"]));
  }
  write(stage / "environment.json", env);
  check(tools == file_qualification_tools(), "writer toolchain changed");
  auto contract =
      file_contract(stage, package, record, src, stage / "sources.json");
  if (numeric) {
    contract["qualification"]["scope"] =
        "Detached evidence for the signed 64-bit specialization on the recorded ABI and filesystem. "
        "The writer can leave a partial output on write failure.";
    validate(contract, load(package / "contract.schema.json"));
    return seal_file_qualification(work, package, pin, array({record}), 0, contract);
  }
  contract["qualification"]["scope"] =
      "Detached evidence on the recorded ABI and local filesystem fixtures. "
      "Valid JSON requires UTF-8 input and representable record lengths. No "
      "unrestricted admission.";
  validate(contract, load(package / "contract.schema.json"));
  write(stage / "contract.json", contract);
  write(
      stage / "domain.json",
      object({{"schema", "unllm.scoped-file-evidence-domain/1"},
              {"binding_key", record["key"]},
              {"raw_binding_sha256", record["binding_sha256"]},
              {"logical_id", record["logical_id"]},
              {"implementation_sha256", record["header_sha256"]},
              {"contract_sha256", digest(stage / "contract.json")},
              {"environment_sha256", digest(stage / "environment.json")},
              {"call", writer["call"]},
              {"argument_index", 1},
              {"argument_type", "const std::vector<std::string>&"},
              {"quantifier", "each_record"},
              {"all_of", array({object({{"id", "valid_utf8"}, {"value", true}}),
                                object({{"id", "max_bytes_inclusive"},
                                        {"value", observed_abi}})})},
              {"scope", "Necessary conditions for valid JSON on the tested "
                        "ABI. Size is a source-derived representability limit. "
                        "No large allocation or general success proof."}}));
  return finish_file_stage(work, package, pin, record["logical_id"].asString(),
                           "unllm.scoped-file-evidence/1");
}
} // namespace

Path qualify_json_writer(const Path &package, const std::string &pin, const Path &registry,
                         const std::string &registry_pin) {
  return qualify_sequence_writer(package, pin, registry, registry_pin, false);
}

Path qualify_numeric_writer(const Path &package, const std::string &pin, const Path &registry,
                             const std::string &registry_pin) {
  return qualify_sequence_writer(package, pin, registry, registry_pin, true);
}
} // namespace v5
