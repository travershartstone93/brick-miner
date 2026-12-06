#include "native_file_program.hpp"
#include "sqlite_projection.hpp"

#include <regex>

namespace v5 {
namespace {
std::string header(const std::string &name,const std::string &pin) {
  const auto source=bytes(root/"v5/fixtures"/name);
  check(sha(source)==pin,"Native file consumer header changed: "+name);
  return source;
}

Path mount_path(const J &candidate) {
  return Path("/opt/brick-standard")/candidate["standard_program"]["runtime"]["files"]["part.so"].asString();
}

bool subprocess_service(const J &candidate) {
  return candidate["materialization"]["layout"]=="signed-subprocess-file/1";
}
}

std::string native_file_header_bytes() {
  return header(native_file_header,"d3c6b2d615dcb2da738085f3337ea66e2a3efdd43c22b76974e0bc459e338210");
}

std::string native_file_transport_bytes() {
  return header("standard_program_transport.h","d1139f886b0b572c65bbf10427a54508cc39556042cf58b062b60f3f6aa5cc52");
}

Path native_file_header_stage(const J &pin) {
  const Path path=pin["path"].asString();
  constexpr auto reviewed="a344729c9bee0980d4128c768f5aae5bdb050e3b4c8a300ec4bcb92636116a45";
  check(path.is_absolute() && path.filename()=="stage-headers.sh" && fs::canonical(path)==path &&
        fs::is_regular_file(path) && fs::file_size(path)<65536 && pin["sha256"]==reviewed &&
        digest(path)==reviewed,"Native file header stage differs from Main's reviewed tool");
  return path;
}

Files native_file_artifacts(const J &candidate) {
  const auto &pins=candidate["materialization"]["files"];
  const auto &runtime=candidate["standard_program"]["runtime"];
  check(candidate["profile"]["id"]==native_file_profile && pins.isObject() &&
        !pins.empty() && pins.size()<=32 && pins.isMember("part.so") &&
        runtime["entry"]=="part.so" && runtime["files"].size()==pins.size(),
        "Native file materialization lacks a bounded entry and runtime");
  static const std::regex basename("[A-Za-z0-9][A-Za-z0-9._-]{0,127}");
  const auto directory=Path(pins["part.so"]["path"].asString()).parent_path();
  if (subprocess_service(candidate)) {
    const auto &host=candidate["materialization"]["host_libraries"];
    check(pins.size()==5 && pins.isMember("worker") && pins.isMember("descriptor.json") &&
          pins.isMember("definition.txt") && pins.isMember("signed-modules.zip") &&
          host.isObject() && !host.empty() && host.size()<=16,
          "Native subprocess part lacks its immutable files and signed host libraries");
    for (const auto &name : host.getMemberNames()) {
      const auto &pin=host[name];
      const Path path=pin["path"].asString();
      check(std::regex_match(name,basename) && path==Path("/usr/lib")/name &&
            fs::is_regular_file(path) && fs::file_size(path)<=32*1024*1024 &&
            digest(path)==pin["sha256"].asString(),"Native subprocess host runtime changed: "+name);
    }
  }
  Files files;
  for (const auto &name : pins.getMemberNames()) {
    const auto path=pinned_projection_input(pins[name],32*1024*1024);
    check(std::regex_match(name,basename) && path==directory/name &&
          pins[name]["sha256"]==runtime["files"][name],
          "Native file artifact crossed the runtime layout");
    files.emplace(name,path.string());
  }
  if (subprocess_service(candidate)) {
    const auto descriptor=load(files.at("descriptor.json"));
    check(descriptor["part_sha256"]==pins["definition.txt"]["sha256"] &&
          descriptor["archive_sha256"]==pins["signed-modules.zip"]["sha256"],
          "Native subprocess crossed the signed definition or archive");
  }
  return files;
}

Strings native_file_link(const J &candidate) {
  const auto source=native_file_artifacts(candidate);
  const auto directory=Path(source.at("part.so")).parent_path().string();
  return {"-L"+directory,"-l:part.so","-Wl,-rpath-link,"+directory,"-Wl,-rpath,"+mount_path(candidate).string()};
}

void bind_native_file(Strings &command,const J &candidate) {
  const auto assets=native_file_artifacts(candidate);
  const auto destination=mount_path(candidate);
  for (const auto &[name,path] : assets)
    command.insert(command.end()-1,{"--ro-bind",path,destination/name});
}

J native_file_dependencies(const Path &executable,const J &candidate) {
  const auto properties=run({"/usr/bin/readelf","-dW",executable},{.seconds=6,.max_output_bytes=65536});
  const auto symbols=run({"/usr/bin/nm","-D","--undefined-only",executable},{.seconds=6,.max_output_bytes=65536});
  check(properties.find("Shared library: [part.so]")!=properties.npos &&
        properties.find("["+mount_path(candidate).string()+"]")!=properties.npos &&
        symbols.find(" unllm_standard_file_1\n")!=symbols.npos,"Ordinary executable lost the fixed native file ABI");
  const auto assets=native_file_artifacts(candidate);
  const auto service=run({"/usr/bin/readelf","-dW",assets.at("part.so")},{.seconds=6,.max_output_bytes=65536});
  const auto exports=run({"/usr/bin/nm","-D","--defined-only",assets.at("part.so")},{.seconds=6,.max_output_bytes=65536});
  check(exports.find(" T unllm_standard_file_1\n")!=exports.npos &&
        (subprocess_service(candidate) || assets.size()==1 || service.find("[$ORIGIN]")!=service.npos),
        "Native service lost its strong ABI or private runpath");
  if (subprocess_service(candidate)) {
    const auto worker=run({"/usr/bin/readelf","-dW",assets.at("worker")},{.seconds=6,.max_output_bytes=65536});
    for (const auto &name : candidate["materialization"]["host_libraries"].getMemberNames())
      check(worker.find("Shared library: ["+name+"]")!=worker.npos,"Native subprocess lost a signed dependency: "+name);
  } else {
    for (const auto &[name,path] : assets)
      if (name!="part.so")
        check(service.find("Shared library: ["+name+"]")!=service.npos,
              "Unexpected unreferenced runtime asset: "+name);
  }
  return object({{"abi","unllm_standard_file_1"},{"runtime",candidate["standard_program"]["runtime"]},
      {"program_sha256",digest(executable)}});
}

J native_file_task(const J &candidate) {
  return object({{"id",candidate["operation"]},{"call",native_file_call},{"header",native_file_header},
      {"from","in:application/json"},{"to","out:application/json"},{"meaning",candidate["description"]},
      {"origin","mined_application"},{"packages",array({"Qt6Core"})}});
}
}
