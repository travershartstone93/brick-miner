#include "evidence.hpp"
#include <charconv>
#include <iostream>

int main(int argc,char **argv) try {
  using namespace miner;
  using namespace miner::program;
  if(argc==5 && std::string_view(argv[1])=="discover") {
    unsigned quota=0;
    const auto text=std::string_view(argv[4]);
    const auto parsed=std::from_chars(text.data(),text.data()+text.size(),quota);
    check(parsed.ec==std::errc{} && parsed.ptr==text.data()+text.size(),"Invalid project quota");
    const auto scope=pinned_json(object({{"path",argv[2]},{"sha256",argv[3]}}),4);
    std::cout<<dump(discover_programs(scope,argv[3],quota))<<'\n';
    return 0;
  }
  check(argc==6 || (argc==8 && std::string_view(argv[1])=="verify"),
        "Usage: v5-program-source-evidence PHASE REGISTRY PIN PARTITION PIN [MANIFEST PIN for verify]");
  const auto input=[&](unsigned n){return pinned_json(object({{"path",argv[n]},{"sha256",argv[n+1]}}),8);};
  const auto registry=input(2), partition=input(4);
  if(std::string_view(argv[1])=="verify") {
    check(argc==8,"Verify requires a pinned program manifest");
    const auto frozen=input(6);
    const auto observed=evidence(registry,argv[3],partition,argv[5],frozen["phase"].asString());
    check(dump(frozen,false)==dump(observed,false),"Program evidence differs from pinned sources and independent witnesses");
    std::cout<<dump(object({{"status","verified"},{"manifest_sha256",argv[7]},{"counts",observed["counts"]}}))<<'\n';
  } else std::cout<<dump(evidence(registry,argv[3],partition,argv[5],argv[1]))<<'\n';
  return 0;
} catch(const std::exception &error) {
  std::cerr<<error.what()<<'\n';
  return 1;
}
