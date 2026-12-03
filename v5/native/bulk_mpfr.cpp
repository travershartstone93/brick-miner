#include "bulk_qualification.hpp"
#include "sqlite_projection.hpp"
#include "upstream_documentation.hpp"
#include <QTemporaryDir>
#include <algorithm>
#include <array>
#include <regex>

namespace v5 {
namespace {
constexpr auto fixture = "native/bulk_mpfr_file.hpp";
constexpr auto main_header = "usr/include/mpfr.h";

J file_ref(const Path &path,const std::string &digest_value) {
  return object({{"path",path.string()},{"sha256",digest_value}});
}

struct Shape {
  std::string prototype;
  Strings domains;
  int divisor = -1, exponent = -1, breadth = 0;
};

Shape shape_for(const J &candidate) {
  const auto &p = candidate["profile"];
  const auto &roles = p["operand_roles"], &expression = p["normalized_expression"];
  check(roles.isArray() && !roles.empty() && roles.size() <= 4 && expression.isArray() && p["rounding"] ==
        "one final rounding at requested destination precision","Unreviewed MPFR result or rounding protocol");
  auto shape = Shape{};
  Strings types{"mpfr_ptr"};
  for (Json::ArrayIndex i=0;i<roles.size();++i) {
    const auto &role = roles[i], &domain = role["domain"];
    const auto type = role["signed_header_type"].asString();
    check(role["position"].asUInt() == i,"MPFR operand order differs from its native ABI");
    if (type == "mpfr_srcptr" && domain == "finite_binary_rational") {
      shape.domains.push_back("dyadic");
      shape.breadth += 2;
    } else if ((type == "long" || type == "mpfr_exp_t") && domain == "bounded_signed_word") {
      shape.domains.push_back("signed_word");
      ++shape.breadth;
    } else {
      check(type == "unsigned long" && domain == "bounded_unsigned_word","MPFR operand ABI is outside the reviewed profile");
      shape.domains.push_back("unsigned_word");
    }
    types.push_back(type);
  }
  types.push_back("mpfr_rnd_t");
  check(candidate["signature"] == "int ("+join(types,", ")+")","MPFR roles do not match the signed prototype");
  shape.prototype = "int (*)("+join(types,", ")+")";
  const auto arg = [&](const J &node) {
    check(node.isArray() && node.size() == 2 && node[0u] == "arg" && node[1u].isUInt() &&
          node[1u].asUInt() < roles.size(),"Unsupported MPFR guard argument");
    return node[1u].asInt();
  };
  const auto inspect = [&](const auto &visit,const J &node,unsigned depth) -> void {
    check(depth <= 6 && node.isArray() && node.size() >= 2 && node[0u].isString(),"Unbounded MPFR expression guard");
    const auto op = node[0u].asString();
    if (op == "arg") {
      (void)arg(node);
      return;
    }
    if (op == "pow2") {
      check(depth == 1 && node.size() == 2 && shape.exponent < 0,"Unsupported MPFR exponent guard");
      shape.exponent = arg(node[1u]);
      check(shape.domains[shape.exponent] != "dyadic","MPFR power-of-two exponent requires a word operand");
      return;
    }
    if (op == "abs" || op == "neg")
      check(node.size() == 2,"Invalid MPFR unary expression");
    else
      check(node.size() == 3 && (op == "add" || op == "sub" || op == "mul" || op == "div"),
            "Unreviewed MPFR expression operator");
    if (op == "div") {
      check(depth == 0 && node[2u].isArray() && node[2u].size() == 2,"MPFR divisor has no bounded guard");
      if (node[2u][0u] != "pow2")
        shape.divisor = arg(node[2u]);
    }
    for (Json::ArrayIndex i=1;i<node.size();++i)
      visit(visit,node[i],depth+1);
  };
  inspect(inspect,expression,0);
  return shape;
}

std::string checked_archive_member(const J &source,const Path &keyring,const J &runtime) {
  const auto pinned_cache = [](const J &ref,std::uintmax_t limit) {
    const auto path = fs::canonical(ref["path"].asString());
    check(path.parent_path() == "/var/cache/pacman/pkg" && fs::is_regular_file(path) && fs::file_size(path) <= limit &&
          ref["sha256"] == digest(path),"Signed MPFR cohort cache input changed");
    return path;
  };
  const auto archive = pinned_cache(source["archive"],32*1024*1024);
  const auto signature = pinned_cache(source["signature"],65536);
  const auto signed_status = run({"/usr/bin/gpgv","--homedir",keyring.parent_path(),"--keyring",keyring,
                                 "--status-fd","1",signature,archive},{.seconds=15,.max_output_bytes=65536});
  check(signed_status.find("[GNUPG:] VALIDSIG "+source["signer"].asString()+" ") != signed_status.npos,
        "MPFR cohort archive signer changed");
  const Path path = runtime["path"].asString();
  const auto member = "usr/lib/"+path.filename().string();
  const auto signed_data = run({"/usr/bin/bsdtar","-xOf",archive,member},{.seconds=15,.max_output_bytes=2*1024*1024});
  check(path.parent_path() == "/usr/lib" && runtime["sha256"] == digest(path) && runtime["sha256"] == sha(signed_data),
        "MPFR cohort installed ELF differs from the signed member");
  return member;
}

J signed_environment(const J &sources,const J &grant,const J &reference,const Path &work) {
  const auto keyring = pinned_projection_input(grant["source_keyring"],8*1024*1024);
  const auto &runtime = grant["runtime"], &gmp = grant["gmp_dependency"];
  const auto mpfr_member = checked_archive_member(sources["mpfr"],keyring,runtime);
  const auto gmp_member = checked_archive_member(sources["gmp"],keyring,gmp);
  check(fs::canonical("/usr/lib/libgmp.so.10") == Path(gmp["path"].asString()) &&
        fs::canonical("/usr/lib/libmpfr.so.6") == Path(runtime["path"].asString()),"MPFR runtime loader aliases differ");
  const auto dynamic = run({"/usr/bin/readelf","-dW",runtime["path"].asString()},{.seconds=10,.max_output_bytes=65536});
  const auto symbols = run({"/usr/bin/readelf","-sW",runtime["path"].asString()},{.seconds=10,.max_output_bytes=1024*1024});
  check(dynamic.find("(SONAME)") != dynamic.npos && dynamic.find("[libmpfr.so.6]") != dynamic.npos &&
        dynamic.find("[libgmp.so.10]") != dynamic.npos,"MPFR recorded native dependency differs");
  for (const auto *name : {"__gmpfr_flags","__gmpfr_emin","__gmpfr_emax"})
    check(std::regex_search(symbols,std::regex("TLS[ ]+GLOBAL[ ]+DEFAULT[ ]+[0-9]+[ ]+"+std::string(name)+"\n")),
          "MPFR ELF did not establish thread-local state");
  const auto &manual = reference["inputs"]["manual"];
  const auto mpfr_archive = sources["mpfr"]["archive"]["path"].asString();
  const auto gmp_archive = sources["gmp"]["archive"]["path"].asString();
  const auto manual_member = manual["member"].asString();
  const auto members = packaged_evidence_members(mpfr_archive,{main_header,manual_member});
  const auto gmp_header = packaged_evidence_members(gmp_archive,{"usr/include/gmp.h"}).at("usr/include/gmp.h");
  const auto header = members.at(main_header);
  check(manual["archive_member_sha256"] == sha(members.at(manual_member)) &&
        reference["inputs"]["header"]["sha256"] == sha(header) && digest("/usr/include/mpfr.h") == sha(header) &&
        digest("/usr/include/gmp.h") == sha(gmp_header),"MPFR signed header or manual differs");
  save(work / "mpfr.h",header);
  save(work / "gmp.h",gmp_header);
  return object({{"mpfr_member",mpfr_member},{"gmp_member",gmp_member},{"mpfr_dynamic_sha256",sha(dynamic)},
      {"mpfr_symbols_sha256",sha(symbols)},{"thread_local_state",true},{"symbols",symbols},
      {"required_min_exponent",-256},{"required_max_exponent",256}});
}

J request_cases(const J &members) {
  constexpr std::array modes{"MPFR_RNDN","MPFR_RNDZ","MPFR_RNDU","MPFR_RNDD","MPFR_RNDA"};
  constexpr std::array<long,4> positive{5,2,3,4}, mixed{-7,2,5,-3}, cancel{5,3,-14,1}, upper{1048576,2,1,2};
  auto cases = array();
  for (const auto &id : members.getMemberNames()) {
    const auto shape = shape_for(members[id]);
    const auto args = [&](const auto &significands,bool fraction) {
      auto values = array();
      for (std::size_t i=0;i<shape.domains.size();++i) {
        auto value = significands[i];
        if (shape.domains[i] == "unsigned_word" && value < 0)
          value = -value;
        const int exponent = fraction && shape.domains[i] == "dyadic" && int(i) != shape.exponent && i == 0 ? -1 : 0;
        values.append(object({{"significand",std::to_string(value)},{"exponent",exponent}}));
      }
      return values;
    };
    const auto add_case = [&](const std::string &tag,int precision,const char *mode,const J &values) {
      cases.append(object({{"name",id+"/"+tag},{"candidate_id",id},{"precision",precision},
          {"rounding",mode},{"operands",values}}));
    };
    for (unsigned i=0;i<modes.size();++i)
      add_case("shared_"+std::to_string(i),2,modes[i],args(positive,false));
    for (unsigned i=0;i<modes.size();++i)
      add_case("mixed_"+std::to_string(i),2,modes[i],args(mixed,true));
    add_case("cancellation",3,modes[0],args(cancel,false));
    add_case("precision_32",32,modes[0],args(upper,false));
    add_case("refuse_precision",33,modes[0],args(positive,false));
    add_case("refuse_rounding",2,"MPFR_RNDF",args(positive,false));
    add_case("refuse_arity",2,modes[0],array());
    auto invalid = args(positive,false);
    if (shape.divisor >= 0)
      invalid[shape.divisor]["significand"] = "0";
    else if (shape.exponent >= 0)
      invalid[shape.exponent]["significand"] = "17";
    else
      invalid[0u]["significand"] = "1048577";
    add_case("refuse_guard",2,modes[0],invalid);
  }
  check(cases.size() <= 512,"MPFR independent request exceeds the bounded reference size");
  return object({{"schema","unllm.mpfr-reference-request/1"},{"cases",cases}});
}

J read_oracle(const Path &exe,const Path &manifest,const Path &work,const J &plan,const J &ref) {
  const auto source_anchor = root.parent_path() / "brick-miner-v5-mpfr-reference/src/host/common.cpp";
  check(fs::is_regular_file(source_anchor),"Missing pinned MPFR oracle process source anchor");
  const auto file = work / "request.json";
  write(file,plan);
  auto args = sandbox(exe);
  args.insert(args.end()-1,{"--ro-bind",source_anchor,source_anchor,
      "--ro-bind",manifest,"/reference-manifest.json","--ro-bind",file,"/request.json"});
  append(args,{"evaluate","/reference-manifest.json",ref["sha256"].asString(),"/request.json"});
  const auto answer = parse(run(args,{.seconds=20,.max_output_bytes=2*1024*1024}));
  check(answer["schema"] == "unllm.mpfr-reference-result/1" && answer["mode"] == "evaluate" &&
        answer["manifest_sha256"] == ref["sha256"] && answer["mismatches"] == 0 &&
        answer["cases"].size() == plan["cases"].size(),"MPFR independent oracle did not return the sealed case plan");
  return answer;
}
} // namespace

std::string mpfr_candidate_header(const J &candidate,const J &runtime,const J &gmp) {
  const auto &row = candidate["declaration"];
  const auto symbol = row["symbol"].asString(), name = candidate["operation"].asString();
  check(name == symbol && candidate["wrapper"] == "invoke_"+symbol &&
        std::regex_match(symbol,std::regex("mpfr_[a-z0-9_]+")),"Invalid registered MPFR operation");
  const auto shape = shape_for(row);
  Strings domains;
  for (const auto &domain : shape.domains)
    domains.push_back("Domain::"+domain);
  const auto quote = [](const J &value) { return dump(value,false); };
  return bytes(v5_root() / "fixtures/bulk-api-adapter.hpp") +
      "\n#ifndef BRICK_MINER_MPFR_FILE_ADAPTER\n#define BRICK_MINER_MPFR_FILE_ADAPTER\n" +
      bytes(v5_root() / fixture) + "\n#endif\nnamespace brick_miner {\n"
      "inline void "+candidate["wrapper"].asString()+"(const char *input,const char *output) {\n  using namespace bulk_mpfr;\n"
      "  static constexpr std::array domains{"+join(domains,", ")+"};\n"
      "  file<"+shape.prototype+">(input, output, "+quote(runtime["path"])+", "+quote(runtime["sha256"])+", "+
      quote(symbol)+", "+quote(gmp["path"])+", "+quote(gmp["sha256"])+", domains, {"+
      std::to_string(shape.divisor)+", "+std::to_string(shape.exponent)+"});\n}\n}\n";
}

J mpfr_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin) {
  const auto &grant = authority["spec"], &manifest_ref = grant["reference_manifest"], &domain = grant["reference_domain"];
  const auto pin_of = [](const Path &path) { return file_ref(path,digest(path)); };
  const auto manifest_file = pinned_projection_input(manifest_ref,16*1024*1024);
  const auto oracle = pinned_projection_input(grant["independent_oracle"],16*1024*1024);
  const auto oracle_linkage = run({"/usr/bin/readelf","-dW",oracle},{.seconds=10,.max_output_bytes=65536});
  check(!std::regex_search(oracle_linkage,std::regex("NEEDED[^\n]*lib(mpfr|gmp)")),
        "MPFR oracle directly links the candidate runtime");
  (void)pinned_projection_input(grant["reference_seal"]);
  (void)pinned_projection_input(grant["reference_inputs"]);
  const auto reference = load(manifest_file);
  const auto &inputs = reference["inputs"], &counts = reference["counts"];
  check(reference["schema"] == "unllm.signed-mpfr-reference/1" && reference["domain"] == domain &&
        inputs["input"] == grant["reference_inputs"] && inputs["keyring"] == grant["source_keyring"] &&
        inputs["inventory"] == grant["source_inventory"] && grant["source_inventory"] == file_ref(inventory,inventory_pin) &&
        counts["candidate_executions"] == 0 && counts["qualified"] == 0 &&
        grant["compiler"] == pin_of("/usr/bin/g++-15"),"MPFR scored input or reference scope differs");
  const auto discovery = reviewed_bulk_discovery(inventory,inventory_pin);
  auto sources = object();
  for (const auto &source : grant["sources"]) {
    const auto id = source["package"].asString();
    check(discovery["sources"][id] == source && !sources.isMember(id),"MPFR source crossed the signed inventory");
    sources[id] = source;
  }
  check(sources.size() == 2 && sources.isMember("gmp") && sources["mpfr"] == inputs["source"],
        "MPFR reference does not pin the exact granted source and dependency");
  const auto pattern = runs / "v5-mpfr-freeze-XXXXXX";
  check_corpus(pattern);
  QTemporaryDir scratch(QString::fromStdString(pattern.string()));
  check(scratch.isValid(),"Cannot reserve MPFR preflight scratch");
  const Path work = scratch.path().toStdString();
  auto abi = signed_environment(sources,grant,reference,work);
  const auto exports = abi["symbols"].asString();
  abi.removeMember("symbols");
  std::map<std::string,J> sites;
  std::set<std::string> mpfr_ids;
  for (const auto &row : discovery["rows"]) {
    if (row["package"] == "mpfr" && row["candidate_disposition"] == "pending_eligibility" && row["candidate_id"].isString()) {
      sites.emplace(row["site_id"].asString(),row);
      mpfr_ids.insert(row["candidate_id"].asString());
    }
  }
  auto members = object(), dispositions = object();
  std::map<std::string,std::vector<Shape>> groups;
  std::string translation = "#include <mpfr.h>\n#include <type_traits>\n";
  for (const auto &id : reference["candidates"].getMemberNames()) {
    const auto &row = reference["candidates"][id], &header = row["header"];
    const auto site = sites.find(row["site_id"].asString());
    check(mpfr_ids.erase(id) == 1 && site != sites.end() && site->second["candidate_id"] == id &&
          row["candidate_id"] == id && site->second["symbol"] == row["symbol"] &&
          site->second["signature"] == row["signature"] && site->second["archive_sha256"] == row["archive_sha256"] &&
          site->second["header_sha256"] == header["sha256"] && site->second["member"] == header["member"] &&
          site->second["line"] == header["line"] && site->second["column"] == header["column"],
          "MPFR reference crossed an exact discovery declaration");
    const auto disposition = row["disposition"].asString();
    dispositions[disposition] = dispositions[disposition].asUInt() + 1;
    if (disposition != "bounded_reference")
      continue;
    const auto symbol = row["symbol"].asString();
    check(std::regex_match(symbol,std::regex("mpfr_[a-z0-9_]+")) &&
          std::regex_search(exports,std::regex("FUNC[ ]+GLOBAL[ ]+DEFAULT[ ]+[0-9]+[ ]+"+symbol+"(\n|@)")),
          "MPFR candidate has no exact signed ELF function export: "+symbol);
    const auto shape = shape_for(row);
    const auto &group = row["profile"]["expression_sha256"];
    const auto &canonical = reference["expression_groups"][group.asString()];
    const auto equivalents = strings(canonical["candidates"]);
    check(canonical["expression"] == row["profile"]["normalized_expression"] &&
          std::ranges::find(equivalents,id) != equivalents.end(),
          "MPFR normalized group crossed its declared candidate");
    groups[group.asString()].push_back(shape);
    members[id] = row;
    translation += "static_assert(std::is_convertible_v<decltype(&"+symbol+"), "+shape.prototype+">);\n";
  }
  check(mpfr_ids.empty() && dump(dispositions) == dump(counts["dispositions"]) &&
        members.size() == grant["acceptance"]["cohort_size"].asUInt() &&
        members.size() == grant["limits"]["max_attempted_candidates"].asUInt() &&
        groups.size() == counts["distinct_normalized_expressions"].asUInt(),
        "MPFR preflight does not cover the entire reviewed cohort");
  for (const auto &[id,variants] : groups) {
    const auto broadest = std::ranges::max_element(variants,{},&Shape::breadth);
    const auto weight = [](const std::string &type) { return type == "dyadic" ? 2 : type == "signed_word" ? 1 : 0; };
    for (const auto &variant : variants)
      check(variant.domains.size() == broadest->domains.size() && variant.divisor == broadest->divisor &&
            variant.exponent == broadest->exponent &&
            std::equal(variant.domains.begin(),variant.domains.end(),broadest->domains.begin(),
                       [&](const auto &narrow,const auto &wide){return weight(narrow)<=weight(wide);}),
            "MPFR expression variants lack a reviewed covering domain: "+id);
  }
  save(work / "check.cpp",translation);
  run({"/usr/bin/g++-15","-std=c++17","-fsyntax-only","-I",work,work / "check.cpp"},{.seconds=20,.max_output_bytes=131072});

  const auto plan = request_cases(members);
  const auto answer = read_oracle(oracle,manifest_file,work,plan,manifest_ref);
  auto cases = object(), shared = object(), comparisons = array();
  for (Json::ArrayIndex i=0;i<plan["cases"].size();++i) {
    const auto &requested = plan["cases"][i], &row = answer["cases"][i], &observed = row["reference"];
    const auto name = row["name"].asString(), id = row["candidate_id"].asString();
    const bool refuse = name.find("/refuse_") != name.npos;
    check(row["name"] == requested["name"] && row["candidate_id"] == requested["candidate_id"] &&
          observed["status"] == (refuse ? "refused" : "ok"),"MPFR oracle differed on a frozen case disposition: "+name);
    auto wire = requested;
    wire.removeMember("name");
    wire.removeMember("candidate_id");
    auto output = observed;
    output.removeMember("status");
    const auto expected = refuse ? J() : output;
    auto probe = object({{"bytes",dump(wire,false)},{"expected",expected},{"refuse",refuse},{"refusal_reason",observed["reason"]}});
    cases[id].append(probe);
    if (name.find("/shared_") != name.npos) {
      auto &common = shared[members[id]["profile"]["expression_sha256"].asString()][name.substr(name.find('/')+1)];
      check(common.isNull() || dump(common)==dump(probe),"Equivalent MPFR expressions disagreed on common ordered inputs");
      common = probe;
    }
  }
  auto catalogs = grant["comparison_catalogs"];
  catalogs.append(grant["qualification_baseline"]);
  std::set<std::string> symbols;
  for (const auto &row : members)
    symbols.insert(row["symbol"].asString());
  for (const auto &ref : catalogs) {
    const Path package = ref["path"].asString();
    const auto doc = load(package / "manifest.json");
    check(ref["sha256"] == digest(package / "manifest.json") &&
          doc["files"]["bundle/providers/contracts.json"] == digest(package / "bundle/providers/contracts.json") &&
          doc["files"]["contracts.json"] == digest(package / "contracts.json"),"MPFR overlap baseline changed");
    const auto raw = load(package / "bundle/providers/contracts.json");
    for (const auto &row : raw["providers"]) {
      const auto name = row["call"].asString();
      check(!symbols.contains(row["id"].asString()) && !symbols.contains(name.substr(name.rfind("::") == name.npos ?
            0 : name.rfind("::")+2)),"Exact MPFR callable overlaps a pinned catalog");
    }
    const auto contracts = load(package / "contracts.json");
    for (const auto &contract : contracts)
      check(contract["interface"]["semantic_input"] != "bounded dyadic operands, precision and rounding as JSON object",
            "Existing rounded-dyadic scope requires independent overlap review");
    comparisons.append(object({{"catalog",ref},{"raw_bindings",raw["providers"].size()},{"contracts",contracts.size()},
                                {"exact_callable_overlaps",array()}}));
  }
  auto jobs = object();
  for (const auto &id : members.getMemberNames()) {
    const auto &row = members[id], &profile = row["profile"];
    const auto symbol = row["symbol"].asString(), job = "family-bulk-"+id.substr(0,24);
    const auto shape = shape_for(row);
    auto candidate = object({{"family","mpfr"},{"profile",object({{"id","mpfr-rounded"},{"from","application/json"},
        {"expression_sha256",profile["expression_sha256"]},{"breadth",shape.breadth}})},
        {"operation",symbol},{"wrapper","invoke_"+symbol},{"description","MPFR "+profile["normalized_supplier_claim"].asString()},
        {"source",sources["mpfr"]},{"manual_member",inputs["manual"]["member"]},{"declaration",row},{"cases",cases[id]}});
    candidate["adapter_sha256"] = sha(mpfr_candidate_header(candidate,grant["runtime"],grant["gmp_dependency"]));
    check(!jobs.isMember(job),"MPFR queued identity collision");
    jobs[job] = candidate;
  }
  return object({{"schema","unllm.bulk-qualification-preflight/1"},{"approval",authority["proposal"]},{"decision",authority["decision"]},
      {"discovery",grant["source_inventory"]},{"parent",grant["qualification_baseline"]},{"limits",grant["limits"]},
      {"discovery_counts",discovery["discovery_counts"]},{"counts",object({{"eligible",jobs.size()},{"mpfr_candidates",314},
      {"mpfr_dispositions",dispositions},{"distinct_expressions",Json::UInt64(groups.size())}})},{"candidates",jobs},
      {"runtime",object({{"mpfr",grant["runtime"]},{"gmp",grant["gmp_dependency"]},
                         {"MPFR header",pin_of("/usr/include/mpfr.h")},{"GMP header",pin_of("/usr/include/gmp.h")}})},
      {"adapter",pin_of(v5_root()/fixture)},{"probe",pin_of(v5_root()/"fixtures/bulk-api-adapter.hpp")},{"compiler",grant["compiler"]},
      {"numeric_scope",object({{"reference_manifest",manifest_ref},{"independent_oracle",grant["independent_oracle"]},
          {"reference_seal",grant["reference_seal"]},{"observation_plan_sha256",sha(dump(answer))},
          {"oracle_linkage_sha256",sha(oracle_linkage)},{"abi",abi},
          {"abi_probe_sha256",sha(translation)},{"catalog_comparison",comparisons}})},{"production_activation",false}});
}
} // namespace v5
