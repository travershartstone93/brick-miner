#include "bulk_qualification.hpp"
#include "bundle.hpp"
#include "sqlite_projection.hpp"
#include "upstream_documentation.hpp"
#include <QTemporaryDir>
#include <algorithm>
#include <fstream>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
constexpr auto compiler = "/usr/bin/g++-15";
constexpr auto oracle_pin = "57eaf9d0ee5a15f0b44d46b93bfc642995534bc35245aa386032f705bdb7737d";
constexpr auto header_name = "usr/include/gmp.h";

J reference(const Path &path,const std::string &pin) {
  return object({{"path",path.string()},{"sha256",pin}});
}

J source_abi(const J &manifest,const J &discovery,const Path &work) {
  const auto &input = manifest["input"];
  const auto &source = input["source"];
  check(source == discovery["sources"]["gmp"],"GMP source differs from the signed cohort");
  const auto signed_input = [](const J &ref,std::uintmax_t cap) {
    const Path path = fs::canonical(ref["path"].asString());
    check(path.parent_path() == "/var/cache/pacman/pkg" && fs::is_regular_file(path) &&
          fs::file_size(path) <= cap && digest(path) == ref["sha256"].asString(),"Signed GMP cache input changed");
    return path;
  };
  const auto archive = signed_input(source["archive"],32 * 1024 * 1024);
  const auto signature = signed_input(source["signature"],65536);
  const auto keyring = pinned_projection_input(input["keyring"],8 * 1024 * 1024);
  const auto signer = source["signer"].asString();
  const auto verified = run({"/usr/bin/gpgv","--homedir",keyring.parent_path(),"--keyring",keyring,
      "--status-fd","1",signature,archive},{.seconds=12,.max_output_bytes=65536});
  check(verified.find("[GNUPG:] VALIDSIG " + signer + " ") != verified.npos,"GMP archive signer differs");
  const auto header = packaged_evidence_members(archive,{header_name}).at(header_name);
  const auto pin = sha(header);
  check(input["signed_materials"][header_name]["sha256"] == pin,"Signed GMP public header differs");
  save(work / "gmp.h",header);

  const Path runtime = fs::canonical("/usr/lib/libgmp.so.10");
  const auto member = ("usr/lib" / runtime.filename()).string();
  const auto packaged = run({"/usr/bin/bsdtar","-xOf",archive,member},{.seconds=15,.max_output_bytes=2 * 1024 * 1024});
  const auto runtime_pin = digest(runtime);
  check(sha(packaged) == runtime_pin,"Loaded GMP would differ from its signed runtime member");
  const auto dynamic = run({"/usr/bin/readelf","-dW",runtime},{.seconds=10,.max_output_bytes=65536});
  check(dynamic.find("(SONAME)") != dynamic.npos && dynamic.find("[libgmp.so.10]") != dynamic.npos,
        "GMP ELF SONAME differs");
  const auto symbols = run({"/usr/bin/readelf","--dyn-syms","--wide",runtime},{.seconds=10,.max_output_bytes=512 * 1024});
  auto exports = array();
  std::istringstream records(symbols);
  for (std::string line; std::getline(records,line);) {
    std::istringstream row(line);
    std::string number,address,size,type,binding,visibility,section,name;
    if (row >> number >> address >> size >> type >> binding >> visibility >> section >> name &&
        type == "FUNC" && binding == "GLOBAL" && visibility == "DEFAULT" && section != "UND")
      exports.append(name.substr(0,name.find('@')));
  }
  return object({{"header_sha256",pin},{"runtime",reference(runtime,runtime_pin)},
      {"package_member",member},{"soname","libgmp.so.10"},{"exports",exports},
      {"elf_dynamic_sha256",sha(dynamic)},{"elf_symbols_sha256",sha(symbols)}});
}

std::string operand_type(const J &domain) {
  if (domain == "mpz_signed64")
    return "mpz_srcptr";
  check(domain == "bit_index_0_to_126" || domain == "exponent_0_to_64","Unsupported GMP principal operand domain");
  return "mp_bitcnt_t";
}

std::string validate_shape(const J &candidate) {
  const auto &p = candidate["profile"];
  const auto &domain = p["input_domains"];
  const auto &results = p["result_roles"];
  const auto cells = p["initialized_result_cells"].asUInt();
  const auto seeded = p["initialized_mutable_seed"].asBool();
  const auto guard = p["eligibility_guard"].asString();
  check(domain.isArray() && domain.size() >= 1 && domain.size() <= 3 && domain.size() == p["input_roles"].size() &&
        results.isArray() && cells <= 2 && results.size() == (cells == 0 ? 1 : cells) && (!seeded || cells == 1) &&
        p["separate_initialized_outputs"].asBool() == (cells == 2) &&
        (guard == "input domains" || (guard == "nonzero divisor" && domain.size() == 2 && p["input_roles"][1u] == "divisor")),
        "Unsupported GMP principal result or guard shape");
  Strings args(cells,"mpz_ptr");
  for (Json::ArrayIndex i=0; i<domain.size(); ++i) {
    const auto type = operand_type(domain[i]);
    if (i == 0 && seeded)
      check(type == "mpz_srcptr","GMP mutable seed is not a signed integer");
    else
      args.push_back(type);
  }
  const auto scalar = results[0u].asString();
  const bool normalizes = scalar == "comparison_sign_minus1_0_1" || scalar == "boolean_0_or_1";
  check(p["comparison_or_boolean_is_normalized"].asBool() == normalizes,"GMP return normalization does not match roles");
  if (cells == 0)
    check(normalizes || scalar == "bit_count_or_ulong_max" || scalar == "bit_index_or_ulong_max",
          "Unreviewed GMP scalar output");
  else
    for (const auto &role : results)
      check(role == "mpz_integer" || role == "quotient" || role == "signed_remainder","Unreviewed GMP cell output");
  const std::string result = cells ? "void" : normalizes ? "int" : "mp_bitcnt_t";
  check(p["prototype"] == candidate["signature"] && p["prototype"] == result + " (" + join(args,", ") + ")",
        "GMP principal prototype and role-derived ABI differ");
  return result + " (*)(" + join(args,", ") + ")";
}

std::string declaration_checks(const J &principals,const std::set<std::string> &exports) {
  std::string source = "#include \"bulk-gmp-call.hpp\"\n"
                       "static_assert(sizeof(__mpz_struct)==16 && alignof(__mpz_struct)==8);\n"
                       "using namespace brick_miner::bulk_gmp;\n";
  for (const auto *operation : {"__gmpz_init","__gmpz_clear","__gmpz_set_si","__gmpz_sizeinbase","__gmpz_get_str"})
    check(exports.contains(operation),"Missing required GMP integer lifecycle export");
  for (const auto &candidate : principals) {
    const auto symbol = candidate["symbol"].asString();
    check(std::regex_match(symbol,std::regex("__gmpz_[A-Za-z0-9_]+")) && exports.contains(symbol),
          "GMP principal symbol is not defined by the signed runtime");
    const auto fn = validate_shape(candidate);
    source += "static_assert(std::is_same_v<decltype(&" + symbol + "), " + fn + "> ||\n"
              "              std::is_convertible_v<decltype(&" + symbol + "), " + fn + ">);\n"
              "void check_" + symbol + "(const Lifecycle &l, const Policy &p, std::span<const std::string> a) {\n"
              "  call(static_cast<" + fn + ">(&" + symbol + "), l, p, a);\n}\n";
  }
  return source;
}

J cases_for(const J &principals) {
  auto cases = array();
  for (const auto &row : principals) {
    const auto &p = row["profile"];
    const auto &domains = p["input_domains"];
    const auto id = row["candidate_id"].asString();
    const auto append_case = [&](const std::string &name, const J &args) {
      cases.append(object({{"name",id + "/" + name},{"candidate_id",id},{"arguments",args}}));
    };
    const std::array<Strings,6> input = {{{"0","0","0"},{"1","1","1"},{"-7","3","4"},
        {"7","-3","-4"},{"-9223372036854775808","9223372036854775807","1"},
        {"9223372036854775807","-9223372036854775808","-1"}}};
    for (std::size_t i=0; i<input.size(); ++i) {
      auto args = array();
      for (Json::ArrayIndex a=0; a<domains.size(); ++a)
        args.append(domains[a] == "mpz_signed64" ? input[i][a] :
                    domains[a] == "bit_index_0_to_126" ? (i % 2 == 0 ? "0" : "126") : (i % 2 == 0 ? "0" : "64"));
      append_case(std::to_string(i),args);
    }
    auto malformed = array(), out_of_bound = array();
    for (const auto &domain : domains) {
      malformed.append("1");
      out_of_bound.append(domain == "mpz_signed64" ? "9223372036854775808" :
                          domain == "bit_index_0_to_126" ? "127" : "65");
    }
    malformed[0u] = "-0";
    append_case("decimal_spelling",malformed);
    append_case("domain_exceeded",out_of_bound);
  }
  return object({{"schema","unllm.gmp-reference-request/1"},{"cases",cases}});
}

J reference_verdicts(const Path &executable,const Path &source_anchor,const Path &manifest,const std::string &pin,const Path &work,
                    const J &plan,const J &principals) {
  const auto file = work / "request.json";
  write(file,plan);
  auto args = sandbox(executable);
  // Groundwork's executable resolves the native host source path at startup.
  args.insert(args.end()-1,{"--ro-bind",source_anchor,source_anchor,
      "--ro-bind",manifest,"/reference-manifest.json","--ro-bind",file,"/request.json"});
  append(args,{"evaluate","/reference-manifest.json",pin,"/request.json"});
  const auto report = parse(run(args,{.seconds=20,.max_output_bytes=1024 * 1024}));
  const auto &results = report["cases"];
  check(report["schema"] == "unllm.gmp-reference-result/1" && report["mode"] == "evaluate" &&
        report["manifest_sha256"] == pin && report["mismatches"] == 0 && results.isArray() &&
        results.size() == plan["cases"].size(),"GMP independent oracle returned an incomplete plan");
  auto verdicts = array();
  for (Json::ArrayIndex i=0; i<results.size(); ++i) {
    const auto &row = results[i], &requested = plan["cases"][i];
    const auto &obs = row["reference"];
    const auto &p = principals[row["candidate_id"].asString()]["profile"];
    const auto name = row["name"].asString();
    auto reason = "";
    if (name.ends_with("/decimal_spelling"))
      reason = "expected_canonical_decimal";
    else if (name.ends_with("/domain_exceeded"))
      reason = "integer_out_of_domain";
    else if (name.ends_with("/0") && p["eligibility_guard"] == "nonzero divisor")
      reason = "division_by_zero";
    check(row["name"] == requested["name"] && row["candidate_id"] == requested["candidate_id"] &&
          (reason[0] ? obs["status"] == "refused" && obs["reason"] == reason :
                       obs["status"] == "ok" && obs["values"].isArray() && obs["values"].size() == p["result_roles"].size()),
          "GMP independent oracle crossed the ordered cases, domains or guard: " + name);
    auto verdict = requested;
    verdict["expected"] = obs;
    verdicts.append(verdict);
  }
  return verdicts;
}

J gir_dispositions(const J &handoff,const J &inventory,const std::map<std::string,J> &sites,J &dispositions) {
  if (handoff.isNull())
    return {};
  check(handoff["reference_inventory"] == inventory && handoff["candidate_calls"] == 0 &&
        handoff["qualified_additions"] == 0,"GIR handoff crossed the prospective discovery inventory or execution scope");
  const auto manifest = load(pinned_projection_input(handoff["manifest"],64 * 1024 * 1024));
  check(manifest["schema"] == "unllm.signed-gir-annotations/1" && manifest["inputs"]["inventory"] == inventory &&
        manifest["state"] == "development_annotation_inventory","GIR manifest is outside the reference inventory scope");
  const auto &rows = manifest["candidates"];
  auto totals = object();
  std::map<std::string,unsigned> witnesses;
  const auto witness_file = pinned_projection_input(handoff["witnesses"],4 * 1024 * 1024);
  std::ifstream reader(witness_file);
  Json::ArrayIndex cursor = 0;
  for (std::string line; std::getline(reader,line);) {
    const auto value = parse(line);
    const auto id = value["candidate_id"].asString();
    check(cursor < manifest["documented_witnesses"].size() && dump(value) == dump(manifest["documented_witnesses"][cursor++]) &&
          rows[id]["disposition"] == "usable_annotation" && rows[id]["symbol"] == value["symbol"] &&
          value["status"] == "documented_unexecuted","GIR supplier example crossed its exact declaration");
    ++witnesses[id];
  }
  check(reader.eof() && cursor == manifest["documented_witnesses"].size() && cursor == handoff["source_examples"].asUInt(),
        "Incomplete GIR witness stream");
  for (const auto &id : rows.getMemberNames()) {
    const auto &row = rows[id], &header = row["header"];
    const auto site = sites.find(row["site_id"].asString());
    check(site != sites.end() && row["candidate_id"] == id && dispositions[id] == "no_frozen_additional_profile",
          "GIR reuses a candidate outside its pinned pending set");
    const auto &decl = site->second;
    check(decl["candidate_id"] == id && decl["package"] == row["package"] && decl["symbol"] == row["symbol"] &&
          decl["archive_sha256"] == row["source_archive_sha256"] && decl["header_sha256"] == header["sha256"] &&
          decl["member"] == header["member"] && decl["line"] == header["line"] && decl["signature"] == header["signature"],
          "GIR annotation crossed the source declaration");
    const auto count = row["source_grounded_example_count"].asUInt();
    const auto key = row["disposition"].asString();
    check(count == (witnesses.contains(id) ? witnesses.at(id) : 0),
          "GIR supplier example count disagrees with the sealed individual witnesses");
    totals[key] = totals[key].asUInt() + 1;
    dispositions[id] = count ? "gir_supplier_examples_only" : (key.starts_with("gir_") ? key : "gir_" + key);
  }
  check(dump(totals) == dump(handoff["dispositions"]) && rows.size() == handoff["candidate_ids"].asUInt() &&
        witnesses.size() == handoff["candidates_with_examples"].asUInt(),"GIR handoff and readback counts differ");
  return object({{"manifest",handoff["manifest"]},{"witnesses",handoff["witnesses"]},{"candidate_ids",rows.size()},
      {"annotations",totals},{"supplier_examples",cursor},{"example_candidates",Json::UInt64(witnesses.size())},
      {"independent_qualification_profiles",0}});
}

J cohort(const J &discovery,const J &manifest,const J &union_manifest,const Path &catalog,const J &gir) {
  const auto prior = load(project_file(catalog,bulk_record));
  const Path queue = prior["queue"].asString();
  const auto recorded = load(project_file(catalog,"evidence/bulk-frame-union/review.json"));
  const auto terminal = load(pinned_projection_input(recorded["bulk_terminal"],8 * 1024 * 1024));
  const auto &summary = terminal["summary"];
  check(digest(queue / "queue.sqlite") == prior["terminal_sqlite_sha256"].asString() &&
        union_manifest["files"][bulk_record] == digest(catalog / bulk_record) &&
        summary["approval"] == prior["batch"] && summary["terminal"]["sqlite_sha256"] == prior["terminal_sqlite_sha256"],
        "Measured bulk baseline differs");
  std::set<std::string> measured, imported_operations;
  for (const auto &member : prior["members"])
    imported_operations.insert(member["binding"]["key"]["binding_id"].asString());
  auto dispositions = object();
  for (const auto &job : summary["jobs"]) {
    const auto &result = job["qualification"];
    const auto &candidate = result["candidate"];
    const auto id = candidate["declaration"]["candidate_id"].asString();
    const bool staged = imported_operations.contains(candidate["operation"].asString());
    check(job["attempts"] == 1 && measured.insert(id).second && result["ordinary_qualified"] == staged,
          "Measured candidate was repeated or disagrees with installed binding evidence");
    dispositions[id] = staged ? "already_staged_previous_batch" : "previous_" + result["disposition"].asString();
  }
  check(measured.size() == summary["execution"]["attempts"].asUInt(),"Missing prior attempts in the prospective census");
  std::map<std::string,J> sites;
  for (const auto &site : discovery["rows"]) {
    sites.emplace(site["site_id"].asString(),site);
    if (!site["candidate_id"].isString())
      continue;
    const auto id = site["candidate_id"].asString();
    const auto state = site["candidate_disposition"].asString();
    if (!dispositions.isMember(id))
      dispositions[id] = state == "pending_eligibility" ? "no_frozen_additional_profile" : state;
  }
  for (const auto &job : summary["jobs"]) {
    const auto &decl = job["qualification"]["candidate"]["declaration"];
    const auto found = sites.find(decl["site_id"].asString());
    check(found != sites.end() && found->second["candidate_id"] == decl["candidate_id"],
          "Measured candidate crosses the pinned prospective discovery denominator");
  }
  for (const auto &id : manifest["candidates"].getMemberNames()) {
    const auto &row = manifest["candidates"][id];
    const auto found = sites.find(row["site_id"].asString());
    check(found != sites.end() && !measured.contains(id),"GMP evidence has no independent declaration or conflicts with measured scope");
    const auto &site = found->second;
    check(site["package"] == "gmp" && site["candidate_id"] == id && row["candidate_id"] == id &&
          site["archive_sha256"] == row["archive_sha256"] && site["symbol"] == row["symbol"] &&
          site["signature"] == row["signature"] && site["header_sha256"] == row["header"]["sha256"] &&
          site["member"] == row["header"]["member"] && site["line"] == row["header"]["line"] &&
          site["kind"] == "Function" && site["language_linkage"] == "C" && site["external_linkage"].asBool(),
          "GMP reference crossed the exact pinned discovery declaration");
    dispositions[id] = row["disposition"] == "reference_ready" ? "gmp_abi_and_oracle_ready" :
        "gmp_" + row["disposition"].asString();
  }
  const auto gir_summary = gir_dispositions(gir,manifest["input"]["inventory"],sites,dispositions);
  auto totals = object();
  for (const auto &state : dispositions)
    totals[state.asString()] = totals[state.asString()].asUInt() + 1;
  check(dispositions.size() == discovery["discovery_counts"]["candidate_identities"].asUInt64() &&
        totals["already_staged_previous_batch"].asUInt() == prior["members"].size() &&
        totals["gmp_abi_and_oracle_ready"].asUInt() == manifest["counts"]["principal_behavior_projection_groups"].asUInt(),
        "Prospective bulk decision census is incomplete");
  return object({{"inventory_candidates",dispositions.size()},{"counts",totals},{"disposition_by_candidate",dispositions},
                 {"gir",gir_summary}});
}
} // namespace

std::string gmp_candidate_header(const J &candidate,const J &runtime) {
  const auto &member = candidate["declaration"];
  const auto &profile = member["profile"];
  const auto symbol = member["symbol"].asString(), operation = candidate["operation"].asString();
  check(std::regex_match(symbol,std::regex("__gmpz_[A-Za-z0-9_]+")) &&
        std::regex_match(operation,std::regex("gmp_[a-z0-9_]+")),"Invalid GMP registered callable");
  const auto quote = [](const J &value) { return dump(value,false); };
  Strings domains;
  for (const auto &domain : profile["input_domains"])
    domains.push_back(domain == "mpz_signed64" ? "Domain::signed64" :
                      domain == "bit_index_0_to_126" ? "Domain::bit_index" : "Domain::exponent");
  const auto &role = profile["result_roles"][0u];
  const auto outputs = profile["initialized_result_cells"].asUInt();
  const auto scalar = outputs ? "none" : role == "boolean_0_or_1" ? "boolean" :
      role == "comparison_sign_minus1_0_1" ? "sign" : "unsigned_count";
  const auto guard = profile["eligibility_guard"] == "nonzero divisor" ? "nonzero_divisor" : "domains";
  const auto fn = validate_shape(member);
  // Keep the reviewed C++20 source intact. The ordinary emitter uses C++17.
  auto portable = bytes(v5_root() / "fixtures/bulk-gmp-call.hpp");
  for (const auto &[from,to] : std::map<std::string,std::string>{
      {"#include <span>\n",""},{"std::span<const Domain>","ArrayView<Domain>"},
      {"std::span<const std::string>","ArrayView<std::string>"},
      {"[&]<class T>() -> T {","[&](auto type) -> typename decltype(type)::type {\n    using T = typename decltype(type)::type;"},
      {"operand.template operator()<Args>()","operand(ArgumentType<Args>{})"}}) {
    check(portable.find(from) != portable.npos,"Reviewed GMP source no longer matches the C++17 projection");
    portable = replace(portable,from,to);
  }
  return bytes(v5_root() / "fixtures/bulk-api-adapter.hpp") + "\n#ifndef BRICK_MINER_GMP_FILE_ADAPTER\n"
      "#define BRICK_MINER_GMP_FILE_ADAPTER\n" + bytes(v5_root() / "fixtures/bulk-gmp-compat.hpp") + "\n" +
      portable + "\n" + bytes(v5_root() / "fixtures/bulk-gmp-file.hpp") + "\n#endif\n" +
      "\nnamespace brick_miner {\ninline void " + operation + "(const char *input,const char *output) {\n"
      "  using namespace bulk_gmp;\n  static constexpr std::array domains{" + join(domains,", ") + "};\n"
      "  file<" + fn + ">(input, output, " + quote(runtime["path"]) + ", " + quote(runtime["sha256"]) +
      ", " + quote(symbol) + ", {domains, " + std::to_string(outputs) + ", " +
      (profile["initialized_mutable_seed"].asBool() ? "true" : "false") + ", Scalar::" + scalar + ", Guard::" + guard + "});\n}\n}\n";
}

J gmp_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin) {
  const auto &grant = authority["spec"];
  const auto prepared = load(pinned_projection_input(grant["preparation"],4 * 1024 * 1024));
  const auto &principals = prepared["principal_members"], &runtime = grant["runtime"], &parent = grant["qualification_baseline"];
  check(prepared["schema"] == "unllm.prospective-gmp-qualification/1" && prepared["candidate_attempts"] == 0 &&
        prepared["reservations"] == 0 && prepared["catalog"] == parent && prepared["inventory"] == grant["source_inventory"] &&
        grant["source_inventory"] == reference(inventory,inventory_pin) && prepared["reference_manifest"] == grant["reference_manifest"] &&
        prepared["reference_oracle"] == grant["independent_oracle"] && prepared["abi"]["runtime"] == runtime &&
        prepared["adapter"] == grant["prepared_adapter"] && prepared["compiler"] == grant["compiler"] &&
        grant["sources"].size() == 1 && prepared["source"] == grant["sources"][0u] && principals.isObject() &&
        principals.size() == grant["limits"]["max_attempted_candidates"].asUInt() &&
        principals.size() == grant["acceptance"]["cohort_size"].asUInt(), "GMP dispatch crossed the scored preparation");
  (void)pinned_projection_input(grant["source_inventory"]);
  (void)pinned_projection_input(grant["source_keyring"],8 * 1024 * 1024);
  const auto adapter = v5_root() / "fixtures/bulk-gmp-call.hpp";
  check(grant["prepared_adapter"] == reference(adapter,digest(adapter)),"GMP ABI adapter differs from the grant");
  const auto manifest = pinned_projection_input(grant["reference_manifest"],4 * 1024 * 1024);
  const auto oracle = pinned_projection_input(grant["independent_oracle"],16 * 1024 * 1024);
  const Path anchor = prepared["reference_source_anchor"]["path"].asString();
  check(prepared["reference_source_anchor"]["sha256"] == digest(anchor),"GMP reference source anchor changed");
  const auto reference_data = load(manifest);
  check(reference_data["input"]["keyring"] == grant["source_keyring"] &&
        runtime["sha256"] == digest(runtime["path"].asString()) &&
        fs::canonical("/usr/lib/libgmp.so.10") == Path(runtime["path"].asString()) &&
        prepared["abi"]["header_sha256"] == digest("/usr/include/gmp.h") &&
        grant["compiler"]["sha256"] == digest(compiler),"GMP signed compiler, runtime or header changed");
  const auto pattern = runs / "v5-gmp-freeze-XXXXXX";
  check_corpus(pattern);
  QTemporaryDir scratch(QString::fromStdString(pattern.string()));
  check(scratch.isValid(),"Cannot reserve disposable GMP freeze scratch");
  const Path work = scratch.path().toStdString();
  const auto config = load(inventory);
  check(config["stage_counts"]["candidate_identities"] == prepared["cohort"]["inventory_candidates"],
        "GMP preparation omitted original discovery identities");
  auto discovery = object({{"sources",object({{"gmp",config["sources"][0u]["source"]}})}});
  for (const auto &entry : config["sources"])
    if (entry["source"]["package"] == "gmp")
      discovery["sources"]["gmp"] = entry["source"];
  const auto observed_abi = source_abi(reference_data,discovery,work);
  for (const auto &key : prepared["abi"].getMemberNames())
    check(prepared["abi"][key] == observed_abi[key],"Signed GMP ELF evidence changed: " + key);

  const auto families = strings(grant["profile_families"]);
  auto plan = cases_for(principals);
  const auto base_cases = plan["cases"].size();
  const std::array<Strings,4> overlap_cases = {{{"7","3","2"},{"-7","-3","-2"},{"5","8","-1"},{"-1","-1","7"}}};
  std::set<std::string> symbols,operations;
  for (const auto &id : principals.getMemberNames()) {
    const auto &row = principals[id], &p = row["profile"], &domains = p["input_domains"];
    check(row == reference_data["candidates"][id] && row["disposition"] == "reference_ready" &&
          std::ranges::find(families,p["family"].asString()) != families.end() &&
          symbols.insert(row["symbol"].asString()).second && operations.insert(p["behavior_id"].asString()).second,
          "GMP dispatch found a crossed or repeated principal reference");
    for (std::size_t i=0; i<overlap_cases.size(); ++i) {
      auto args = array();
      for (Json::ArrayIndex j=0; j<domains.size(); ++j)
        args.append(domains[j] == "mpz_signed64" ? overlap_cases[i][j] : std::to_string(1u+i));
      // Shared arithmetic probes distinguish rounding and guard behavior without individual case tables.
      plan["cases"].append(object({{"name",id + "/overlap_" + std::to_string(i)},{"candidate_id",id},{"arguments",args}}));
    }
  }
  const auto verdicts = reference_verdicts(oracle,anchor,manifest,grant["reference_manifest"]["sha256"].asString(),
                                           work,plan,principals);
  auto cases = object(), candidates = object(), overlaps = object(), catalog_comparison = array();
  for (Json::ArrayIndex i=0; i<verdicts.size(); ++i) {
    const auto &row = verdicts[i];
    if (i<base_cases)
      check(dump(row) == dump(prepared["oracle_cases"][i]),"Approved GMP independent base cases changed");
    const auto &expected = row["expected"];
    const bool refuse = expected["status"] == "refused";
    cases[row["candidate_id"].asString()].append(object({{"bytes",dump(row["arguments"],false)},
        {"expected",refuse ? J() : expected["values"]},{"refuse",refuse},{"refusal_reason",expected["reason"]}}));
  }
  auto comparisons = grant["comparison_catalogs"];
  comparisons.append(parent);
  for (const auto &comparison : comparisons) {
    const Path package = comparison["path"].asString();
    const auto actual = load(package / "manifest.json");
    check(comparison["sha256"] == digest(package / "manifest.json") &&
          actual["files"]["contracts.json"] == digest(package / "contracts.json") &&
          actual["files"]["bundle/providers/contracts.json"] == digest(package / "bundle/providers/contracts.json"),
          "Unverified GMP overlap comparison catalog");
    const auto raw = load(package / "bundle/providers/contracts.json");
    const auto contracts = load(package / "contracts.json");
    auto hits = array();
    for (const auto &row : raw["providers"]) {
      auto name = row["call"].asString();
      if (const auto ns = name.rfind("::"); ns != name.npos)
        name.erase(0,ns+2);
      if (symbols.contains(name) || (name.starts_with("gmp_") && operations.contains(name.substr(4)))) {
        overlaps[name] = row["id"];
        hits.append(row["id"]);
      }
    }
    for (const auto &contract : contracts)
      if (contract["interface"]["semantic_input"] == "bounded signed-64 decimal-string operands as JSON array")
        check(false,"Existing GMP-shaped behavior requires a cross-catalog oracle comparison");
    catalog_comparison.append(object({{"catalog",comparison},{"raw_bindings",raw["providers"].size()},
        {"contracts",contracts.size()},{"exact_callable_overlaps",hits}}));
  }
  check(overlaps.empty(),"GMP grant crossed previously cataloged callable identity");
  for (const auto &id : principals.getMemberNames()) {
    const auto &row = principals[id], &p = row["profile"];
    const auto operation = "gmp_" + p["behavior_id"].asString();
    const auto job = "family-bulk-" + id.substr(0,24);
    auto candidate = object({{"family","gmp"},{"profile",object({{"id","gmp-integer"},{"from","application/json"},
         {"meaning",p["behavior_id"]}})},{"operation",operation},{"description","GMP integer " + replace(p["behavior_id"].asString(),"_"," ") +
         " with ordered decimal-string results"},{"declaration",row},{"source",prepared["source"]},{"cases",cases[id]}});
    candidate["adapter_sha256"] = sha(gmp_candidate_header(candidate,runtime));
    check(!candidates.isMember(job),"GMP job identity collision");
    candidates[job] = candidate;
  }
  const auto file_adapter = v5_root() / "fixtures/bulk-gmp-file.hpp";
  auto counts = prepared["cohort"]["counts"];
  counts["eligible"] = candidates.size();
  return object({{"schema","unllm.bulk-qualification-preflight/1"},{"approval",authority["proposal"]},{"decision",authority["decision"]},
      {"discovery",grant["source_inventory"]},{"parent",parent},{"limits",grant["limits"]},{"discovery_counts",config["stage_counts"]},
      {"counts",counts},{"candidates",candidates},{"runtime",object({{"gmp",runtime},{"GMP header",reference("/usr/include/gmp.h",digest("/usr/include/gmp.h"))}})},
      {"adapter",grant["prepared_adapter"]},{"probe",reference(file_adapter,digest(file_adapter))},{"compiler",grant["compiler"]},
      {"numeric_scope",object({{"preparation",grant["preparation"]},{"reference_manifest",grant["reference_manifest"]},
          {"independent_oracle",grant["independent_oracle"]},{"additional_cases",verdicts.size()-base_cases},
          {"observation_plan_sha256",sha(dump(verdicts))},{"catalog_comparison",catalog_comparison}})},{"production_activation",false}});
}

J prepare_bulk_gmp(const Path &catalog,const std::string &catalog_pin,const Path &handoff,const std::string &handoff_pin,
                   const Path &gir_handoff,const std::string &gir_pin) {
  const auto oracle = load(pinned_projection_input(reference(handoff,handoff_pin)));
  check(oracle["reference"]["sha256"] == oracle_pin,"The signed-off independent GMP reference executable differs");
  const auto reference_exe = pinned_projection_input(oracle["reference"],16 * 1024 * 1024);
  const Path reference_doc = oracle["source"].asString();
  const auto source_anchor = reference_doc.parent_path().parent_path().parent_path() / "src/host/common.cpp";
  check(source_anchor.is_absolute() && fs::is_regular_file(source_anchor),"Missing GMP reference build source anchor");
  const auto manifest_file = pinned_projection_input(oracle["manifest"],4 * 1024 * 1024);
  const auto manifest = load(manifest_file);
  check(manifest["schema"] == "unllm.gmp-numeric-reference/1" && manifest["state"] == "development_reference_only" &&
        manifest["counts"]["candidate_executions"] == 0 && manifest["counts"]["qualified"] == 0,
        "Expected independent GMP reference coverage without qualification");
  const auto &inputs = manifest["input"];
  const auto &inventory = inputs["inventory"];
  const auto discovery = reviewed_bulk_discovery(inventory["path"].asString(),inventory["sha256"].asString());
  const auto catalog_manifest = load(catalog / "manifest.json");
  verify(catalog,catalog_pin);
  check(catalog_manifest["interfaces"][bulk_union_view]["version"] == "unllm.bulk-frame-union/1",
        "GMP proposal requires the verified cumulative union baseline");
  const auto gir_ref = gir_handoff.empty() ? J() : reference(gir_handoff,gir_pin);
  const auto gir = gir_ref.isNull() ? J() : load(pinned_projection_input(gir_ref));
  const auto census = cohort(discovery,manifest,catalog_manifest,catalog,gir);
  const auto pattern = runs / "v5-bulk-gmp-preflight-XXXXXX";
  check_corpus(pattern);
  QTemporaryDir scratch(QString::fromStdString(pattern.string()));
  check(scratch.isValid(),"Cannot reserve isolated GMP development scratch");
  const Path work = scratch.path().toStdString(), adapter = v5_root() / "fixtures/bulk-gmp-call.hpp";
  auto abi = source_abi(manifest,discovery,work);
  const auto exports = strings(abi["exports"]);
  abi.removeMember("exports");
  auto principals = object();
  std::set<std::string> behavior_ids;
  for (const auto &row : manifest["candidates"])
    if (row["disposition"] == "reference_ready") {
      check(behavior_ids.insert(row["profile"]["behavior_id"].asString()).second &&
            row["header"]["member"] == header_name && row["header"]["sha256"] == abi["header_sha256"],
            "Repeated GMP behavior or crossed header");
      principals[row["candidate_id"].asString()] = row;
    }
  check(principals.size() == manifest["counts"]["principal_behavior_projection_groups"].asUInt(),
        "GMP reference omits principal behavior identities");
  const auto translation = declaration_checks(principals,{exports.begin(),exports.end()});
  save(work / "check.cpp",translation);
  run({compiler,"-std=c++20","-fsyntax-only","-I",work,"-I",adapter.parent_path(),work / "check.cpp"},
      {.seconds=30,.max_output_bytes=256 * 1024});
  const auto plan = cases_for(principals);
  const auto verdicts = reference_verdicts(reference_exe,source_anchor,manifest_file,oracle["manifest"]["sha256"].asString(),
                                           work,plan,principals);
  unsigned refused = 0;
  for (const auto &row : verdicts)
    refused += row["expected"]["status"] == "refused";
  return object({{"schema","unllm.prospective-gmp-qualification/1"},{"status","preflight_only_no_execution_authority"},
      {"catalog",reference(catalog,catalog_pin)},{"reference_handoff",reference(handoff,handoff_pin)},
      {"gir_handoff",gir_ref},
      {"reference_manifest",oracle["manifest"]},{"reference_oracle",oracle["reference"]},
      {"reference_source_anchor",reference(source_anchor,digest(source_anchor))},{"inventory",inventory},
      {"source",inputs["source"]},{"abi",abi},{"compiler",reference(compiler,digest(compiler))},
      {"adapter",reference(adapter,digest(adapter))},{"abi_check_cpp_sha256",sha(translation)},
      {"principal_members",principals},{"oracle_cases",verdicts},{"oracle_cases_ok",verdicts.size()-refused},
      {"oracle_cases_refused",refused},{"cohort",census},{"principal_ceiling_before_novelty",principals.size()},
      {"remaining_gates",array({"ordinary worker dispatch and exact-removal control","reviewed execution decision",
                               "runtime qualification and catalog overlap review"})},
      {"candidate_attempts",0},{"reservations",0},{"ordinary_qualified",0},{"distinct_growth",0},{"staged",0}});
}
} // namespace v5
