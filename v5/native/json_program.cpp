#include "json_program.hpp"
#include "bulk_qualification.hpp"
#include "sqlite_projection.hpp"
#include <regex>

namespace v5 {
namespace {
constexpr auto driver_pin="9c2f897c13515ed7f2a437c49c5fc3401496be868bca34407d3af165da9c8e86";

J runtime_pin(const J &material,const char *part) {
  const auto &input=material[part];
  (void)pinned_projection_input(input,16*1024*1024);
  return input;
}

Path signed_binary(const J &identity,const Path &keyring) {
  const auto package=pinned_projection_input(identity["archive"],32*1024*1024);
  const auto signature=pinned_projection_input(identity["signature"]);
  const auto valid=run({"/usr/bin/gpgv","--keyring",keyring,"--status-fd","1",signature,package},
                        {.seconds=12,.max_output_bytes=32768});
  check(valid.find("[GNUPG:] VALIDSIG "+identity["signer"].asString()+" ")!=valid.npos,
        "JSON program source or independent oracle signer differs");
  return package;
}
}

Path json_program_runtime(const J &candidate) {
  const auto &material=candidate["materialization"];
  const auto service=runtime_pin(material,"file_service");
  const auto runtime=runtime_pin(material,"runtime");
  const Path file=service["path"].asString(), library=runtime["path"].asString();
  check(file.filename()=="file-part.so" && library.filename()=="libjq.so.1" &&
        file.parent_path()==library.parent_path(),"JSON callback and signed runtime are not adjacent");
  return file.parent_path();
}

std::string json_program_header(const J &candidate) {
  const auto wrapper=candidate["wrapper"].asString();
  const auto &material=candidate["materialization"];
  const auto service=material["file_service"]["sha256"].asString(), runtime=material["runtime"]["sha256"].asString();
  check(candidate["profile"]["id"]==json_program_profile &&
        std::regex_match(wrapper,std::regex("[a-z0-9_]+")) &&
        std::regex_match(service,std::regex("[a-f0-9]{64}")) && std::regex_match(runtime,std::regex("[a-f0-9]{64}")),
        "JSON source materialization identity differs");
  const auto adapter=bytes(root/"v5/fixtures/jq-part-provider.hpp");
  check(sha(adapter)=="a6e40e328fce1e8cb509f541a8e7ebc18b5d0093437c4277fe97bcbfdde26cbd","JSON callback adaptor changed");
  return "#ifndef BRICK_MINER_JSON_PROGRAM_FILE\n#define BRICK_MINER_JSON_PROGRAM_FILE\n"+
      replace(adapter,"#pragma once\n","")+"\n#endif\nnamespace brick_miner {\n"
      "inline void "+wrapper+"(const char *input,const char *output) {\n"
      "  json_part::file(input,output,\""+std::string(json_program_mount)+"/"+service+"\",\""+service+"\",\""+runtime+"\");\n}\n}\n";
}

bool json_program_equal(const J &left,const J &right) {
  if (left.isNumeric() && right.isNumeric()) return left.asDouble()==right.asDouble();
  if (left.type()!=right.type() || left.size()!=right.size()) return false;
  if (left.isArray()) {
    for (Json::ArrayIndex i=0;i<left.size();++i)
      if (!json_program_equal(left[i],right[i])) return false;
  } else if (left.isObject()) {
    for (const auto &key : left.getMemberNames())
      if (!right.isMember(key) || !json_program_equal(left[key],right[key])) return false;
  } else return left==right;
  return true;
}

J json_program_census(const J &source,const Path &keyring) {
  const auto primary=load(pinned_projection_input(source["discovery"]));
  const auto repeat=load(pinned_projection_input(source["repeat"]));
  const auto &inputs=primary["input"], &declarations=primary["declarations"];
  check(primary["schema"]=="unllm.jq-program-native-parts/1" && repeat["schema"]==primary["schema"] &&
        primary["native_target_calls"]==0 && repeat["native_target_calls"]==0 &&
        inputs["file_driver"]["sha256"]==driver_pin && declarations.isArray() && declarations.size()<=256 &&
        repeat["declarations"].size()==declarations.size(),"Unverified JSON program source census");
  (void)pinned_projection_input(inputs["independent_reference"],16*1024*1024);
  const auto archive=pinned_projection_input(inputs["source"],32*1024*1024);
  const auto package=signed_binary(source["signed_jq"],keyring), oracle=signed_binary(source["signed_jaq"],keyring);
  const auto recipe=bytes(pinned_projection_input(source["signed_jq"]["packaging"]));
  const auto build=corpus_archive_members(package,{".BUILDINFO"}).at(".BUILDINFO");
  const auto source_sha512=run({"/usr/bin/sha512sum",archive},{.seconds=10,.max_output_bytes=1024}).substr(0,128);
  check(build.find("\npkgbuild_sha256sum = "+sha(recipe)+"\n")!=build.npos &&
        recipe.find("sha512sums=('"+source_sha512+"')")!=recipe.npos,
        "JSON source archive no longer joins the signed package recipe");
  const auto member_digest=[](const Path &package,const J &locator) {
    const auto raw=run({"/usr/bin/bsdtar","-xOf",package,locator.asString()},{.seconds=12,.max_output_bytes=16*1024*1024});
    return sha(raw);
  };
  check(inputs["runtime"]["sha256"]==member_digest(package,source["signed_jq"]["runtime_member"]) &&
        inputs["independent_reference"]["sha256"]==member_digest(oracle,source["signed_jaq"]["executable_member"]),
        "JSON runtime or independent executable differs from its signed archive");
  const std::string code=primary["source_member"].asString(), manual=primary["manual_member"].asString();
  const auto material=corpus_archive_members(archive,{code,manual,"COPYING"});
  check(primary["source_member_sha256"]==sha(material.at(code)) && primary["manual_sha256"]==sha(material.at(manual)),
        "JSON source or normative manual differs");
  auto records=array(), jobs=object();
  for (Json::ArrayIndex i=0;i<declarations.size();++i) {
    const auto &decl=declarations[i], &independent=repeat["declarations"][i];
    const auto name=decl["name"].asString(), effect="mined_json_"+name;
    check(decl["name"]==independent["name"] && decl["callback"]==independent["callback"] &&
          decl["disposition"]==independent["disposition"],"JSON source census repeated a different declaration");
    auto state=decl["disposition"].asString();
    auto row=object({{"source","jq"},{"meaning",name},{"entry",object({{"member",code},
        {"sha256",primary["source_member_sha256"]},{"line",decl["registration_line"]}})}});
    if (state=="prepared_reference_and_native_closure") {
      const auto &src=decl["materialization"], &replay=independent["materialization"];
      for (const auto *asset : {"file_service","runtime","source","shared_object"})
        check(src[asset]["sha256"].isString() && src[asset]["sha256"]==replay[asset]["sha256"],
              "JSON materialization differs on clean repeat");
      check(decl["reference"]["sha256"]==independent["reference"]["sha256"] &&
            src["runtime"]["sha256"]==inputs["runtime"]["sha256"] &&
            std::regex_match(name,std::regex("[a-z][a-z0-9_]+")) &&
            decl["definition_line"].asUInt()>0 && decl["registration_line"].asUInt()>decl["definition_line"].asUInt(),
            "JSON callback crossed its signed runtime, source or independent oracle");
      const auto expected=load(pinned_projection_input(decl["reference"]));
      check(expected.isArray() && expected.size()>=2 && expected.size()<=512,"JSON reference sample is outside its bound");
      auto cases=array();
      std::set<std::string> positive;
      for (const auto &trial : expected) {
        const auto &input=trial["case"];
        check(input.isObject() && input.isMember("input") && input["arguments"].isArray() &&
              input["arguments"].size()==decl["arguments"].asUInt() && trial.isMember("result"),
              "JSON reference sample crosses the callable shape");
        const auto formatted=dump(input,false);
        check(formatted.size()<=4096,"JSON input witness exceeds its domain");
        positive.insert(dump(trial["result"],false));
        cases.append(object({{"bytes",formatted},{"expected",trial["result"]},{"json_program_comparator",true}}));
      }
      check(positive.size()>=2,"JSON reference lacks distinct outputs");
      cases.append(object({{"bytes","[]"},{"refuse",true},{"refusal_reason","JSON file part refused the input or output"}}));
      const auto id=sha(dump(array({"unllm.json-program-parts/1",inputs["source"]["sha256"],decl["registration_line"],decl["callback"]}),false));
      const auto job="family-bulk-"+id.substr(0,24);
      auto candidate=object({{"family","jq"},{"runtime_id","jq-program"},{"operation",effect},{"wrapper","invoke_"+effect},
          {"source",object({{"package","jq"},{"version","1.8.2"},{"archive",inputs["source"]},{"licenses",array({"MIT"})},
              {"notice_members",array({"COPYING"})},{"signed_binary",source["signed_jq"]}})},
          {"description","Apply the documented JSON operation "+name},
          {"semantics",object({{"operation",name},{"input_role","Bounded JSON value and ordered parameters"},
              {"output_role","The documented JSON result"}})},
          {"profile",object({{"id",json_program_profile},{"method","program_source"},{"from","application/json"},
              {"scope","One bounded JSON document and ordered arguments for the pinned native callback."}})},
          {"declaration",object({{"candidate_id",id},{"symbol",decl["callback"]},{"member",code},{"line",decl["definition_line"]},
              {"source_sha256",primary["source_member_sha256"]},{"manual",decl["manual"]},{"manual_member",manual},
              {"manual_sha256",primary["manual_sha256"]},{"independent_reference",decl["reference"]}})},
          {"materialization",src},{"cases",cases}});
      (void)json_program_runtime(candidate);
      candidate["adapter_sha256"]=sha(json_program_header(candidate));
      jobs[job]=candidate;
      row["job"]=job;
    }
    row["status"]=state;
    records.append(row);
  }
  return object({{"records",records},{"jobs",jobs},{"runtime",source["discovery"]},
      {"report",object({{"id","jq"},{"scope","Signed program-source and independent jaq reference"},
         {"discovery",source["discovery"]},{"repeat",source["repeat"]},{"ref_ready",jobs.size()},
         {"signed_provider",source["signed_jq"]},{"signed_independent_oracle",source["signed_jaq"]},
         {"all_declarations",declarations.size()}})}});
}
} // namespace v5
