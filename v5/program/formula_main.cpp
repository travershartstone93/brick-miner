#include "formula.hpp"
#include <iostream>

int main(int argc,char **argv) try {
  using namespace miner;
  using namespace miner::program;
  if(argc==4 && std::string_view(argv[1])=="select") {
    const auto full=pinned_json(object({{"path",argv[2]},{"sha256",argv[3]}}));
    std::cout<<dump(boxed_selection(full,argv[3]))<<'\n';
    return 0;
  }
  check((argc==7 || (argc==9 && std::string_view(argv[1])=="verify")) && Path(argv[6]).is_absolute(),
        "Usage: v5-openformula-intake PHASE INPUT PIN PARTITION PIN FRESH_SCRATCH [MANIFEST PIN for verify]");
  const auto input=[&](unsigned n){return pinned_json(object({{"path",argv[n]},{"sha256",argv[n+1]}}),4);};
  const auto packet=input(2),partition=input(4);
  check_corpus(argv[6]);
  check(fs::create_directory(argv[6]),"OpenFormula output scratch must be fresh");
  if(std::string_view(argv[1])=="verify") {
    check(argc==9,"Verify requires a manifest and its digest");
    const auto expected=pinned_json(object({{"path",argv[7]},{"sha256",argv[8]}}));
    const auto actual=formula_manifest(packet,argv[3],partition,expected["phase"].asString(),argv[6]);
    check(dump(expected,false)==dump(actual,false),"Formula intake differs from pinned source and independent observations");
    std::cout<<dump(object({{"status","verified"},{"manifest_sha256",argv[8]},{"counts",actual["counts"]}}))<<'\n';
  } else std::cout<<dump(formula_manifest(packet,argv[3],partition,argv[1],argv[6]))<<'\n';
  return 0;
} catch(const std::exception &e) {
  std::cerr<<e.what()<<'\n';
  return 1;
}
