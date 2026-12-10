#include "queue.hpp"
#include "../standard/program_campaign.hpp"
#include "family_batch.hpp"
#include "gap_batch.hpp"
#include "digest_qualification.hpp"
#include "reviewed_batch.hpp"
#include "regular_release.hpp"
#include "frame_ordinary.hpp"
#include "bulk_qualification.hpp"
#include "boxed_qualification.hpp"
#include "bulk_discovery.hpp"
#include <charconv>
#include <iostream>
#include <limits>
using namespace v5;
int main(int argc, char **argv) try {
  std::string cmd = argc > 1 ? argv[1] : "--help";
  if (cmd == "--help") {
    std::cout << "v5-miner pilot [--steps N] | backfill PACKAGE SHA256 [--profile ID] [--steps N] | "
                 "unattended PACKAGE SHA256 CATALOG SHA256 [--gap-batch FILE SHA256 [--preflight [--prepared-projection FILE SHA256]] | --producer-root DIR | --family-batch FILE SHA256 [--preflight] | --family-controls FREEZE SHA256 | --bulk-discovery BATCH SHA256] [--discovery-module ID] [--steps N] | "
                 "freeze-family-batch PACKAGE SHA256 APPROVAL REVISION [--sqlite-lifecycle-control DIRECTION] | "
                 "prepare-sqlite-proposal PACKAGE SHA256 PRIOR SHA256 REVISION | "
                 "pickup DIR | resume DIR [--steps N] | status "
                 "DIR | cancel DIR | verify PACKAGE SHA256 | qualify-record-digests DECISION SHA256 | "
                 "lookup-record-digest PACKAGE SHA256 ALGORITHM MAX_RECORD_BYTES | "
                 "export-reviewed-record-digests PARENT QUALIFICATION SHA256 [PACKAGE SHA256] | "
                 "qualify-frame-ordinary DECISION SHA256 [--preflight] | "
                 "qualify-bulk BATCH SHA256 DISCOVERY_MANIFEST SHA256 [--preflight] | "
                 "mine-programs CAMPAIGN SHA256 [--preflight] [--offline] | mine-corpus PLAN SHA256 [--preflight] | "
                 "boxed-development DECISION SHA256 | "
                 "export-measured-bulk QUEUE ORIGINAL_WORKER | "
                 "publish-bulk-frame-union PROPOSAL SHA256 | "
                 "review-bulk-eligibility PACKAGE SHA256 INVENTORY SHA256 | "
                 "prepare-bulk-gmp PACKAGE SHA256 REFERENCE_HANDOFF SHA256 [GIR_HANDOFF SHA256] | "
                 "publish-regular-release DECISION SHA256\n";
    return 0;
  }
  if (cmd == "--worker") {
    check(argc == 5 && fs::current_path() == Path(argv[4]) &&
              fs::exists("/opt/brick-worker") &&
              fs::equivalent("/proc/self/exe", "/opt/brick-worker"),
          "expected private step worker");
    auto resources = worker_step(argv[2], argv[3], argv[4]);
    write(Path(argv[4]) / "resource-use.json", resources);
    return 0;
  }
  if (cmd == "verify") {
    check(argc == 4, "expected package and manifest digest");
    std::cout << dump(verify(fs::canonical(argv[2]), argv[3]));
    return 0;
  }
  if (cmd == "mine-corpus" || cmd == "mine-programs") {
    const bool campaign=cmd=="mine-programs";
    check(argc>=4 && argc<=(campaign?6:5),"Expected a pinned corpus or source campaign plan");
    bool preflight=false,offline=false;
    for(int i=4;i<argc;++i) {
      const std::string_view option=argv[i];
      if(option=="--preflight" && !preflight) preflight=true;
      else if(campaign && option=="--offline" && !offline) offline=true;
      else throw std::runtime_error("Unknown or repeated corpus option");
    }
    auto file=fs::canonical(argv[2]);std::string pin=argv[3];
    if(campaign)std::tie(file,pin)=miner::prepare_source_campaign(file,pin,offline);
    if(preflight) {
      std::cout << dump(corpus_preflight_envelope(file,pin));
      return 0;
    }
    const auto work=reserve_bulk_qualification(file,pin,file,pin);
    std::cout << work.string() << std::endl;
    advance(work,std::numeric_limits<unsigned>::max());
    std::cout << dump(finish_bulk_qualification(work));
    return 0;
  }
  if (cmd == "boxed-development") {
    check(argc==4,"Expected the exact boxed development decision");
    const auto result=boxed_development(fs::canonical(argv[2]),argv[3]);
    std::cout<<dump(result);
    return result["verified"].asUInt()==result["development_controls"].asUInt() ? 0 : 1;
  }
  if (cmd == "qualify-bulk") {
    check(argc == 6 || (argc == 7 && std::string_view(argv[6]) == "--preflight"),
          "Expected approved bulk batch and terminal discovery database pins");
    const auto approval = fs::canonical(argv[2]), inventory = fs::canonical(argv[4]);
    if (argc == 7) {
      std::cout << dump(bulk_preflight(approval,argv[3],inventory,argv[5]));
      return 0;
    }
    const auto work = reserve_bulk_qualification(approval,argv[3],inventory,argv[5]);
    std::cout << work.string() << std::endl;
    advance(work,std::numeric_limits<unsigned>::max());
    std::cout << dump(finish_bulk_qualification(work));
    return 0;
  }
  if (cmd == "export-measured-bulk") {
    check(argc == 4,"Expected a completed bulk queue and its original worker");
    std::cout << dump(export_measured_bulk(fs::canonical(argv[2]),fs::canonical(argv[3])));
    return 0;
  }
  if (cmd == "publish-bulk-frame-union") {
    check(argc == 4,"Expected the approved bulk-frame union proposal and its checksum");
    std::cout << dump(publish_bulk_frame_union(fs::canonical(argv[2]),argv[3]));
    return 0;
  }
  if (cmd == "review-bulk-eligibility") {
    check(argc == 6,"Expected pinned catalog and original signed declaration inventory");
    std::cout << dump(review_bulk_eligibility(fs::canonical(argv[2]),argv[3],fs::canonical(argv[4]),argv[5]));
    return 0;
  }
  if (cmd == "prepare-bulk-gmp") {
    check(argc == 6 || argc == 8,"Expected the cumulative package and reviewed qualification handoff pins");
    const auto gir = argc == 8 ? fs::canonical(argv[6]) : Path{};
    std::cout << dump(prepare_bulk_gmp(fs::canonical(argv[2]),argv[3],fs::canonical(argv[4]),argv[5],
                                      gir,argc == 8 ? argv[7] : ""));
    return 0;
  }
  if (cmd == "qualify-record-digests") {
    check(argc == 4,"Expected an approved ordinary digest decision and its digest");
    std::cout << dump(qualify_ordinary_digest_batch(fs::canonical(argv[2]),argv[3]));
    return 0;
  }
  if (cmd == "qualify-frame-ordinary") {
    check(argc == 4 || (argc == 5 && std::string_view(argv[4]) == "--preflight"),
          "Expected a reviewed frame decision and its digest");
    std::cout << dump(qualify_frame_ordinary(fs::canonical(argv[2]),argv[3],argc == 5));
    return 0;
  }
  if (cmd == "publish-regular-release") {
    check(argc == 4,"Expected a reviewed regular release decision and its checksum");
    std::cout << dump(publish_regular_release_candidate(fs::canonical(argv[2]),argv[3]));
    return 0;
  }
  if (cmd == "lookup-record-digest") {
    check(argc == 6,"Expected package, digest, algorithm and admitted maximum record bytes");
    unsigned bound = 0;
    const std::string_view input(argv[5]);
    const auto parsed = std::from_chars(input.begin(),input.end(),bound);
    check(parsed.ec == std::errc{} && parsed.ptr == input.end(),"Invalid admitted maximum record bytes");
    std::cout << dump(select_qualified_record_digest(fs::canonical(argv[2]),argv[3],argv[4],bound));
    return 0;
  }
  if (cmd == "export-reviewed-record-digests") {
    check(argc == 5 || argc == 7,"Expected parent, pinned digest qualification and optional pinned review");
    const auto review = argc == 7 ? fs::canonical(argv[5]) : Path{};
    std::cout << dump(reviewed_digest_export(fs::canonical(argv[2]),fs::canonical(argv[3]),argv[4],review,
                                             argc == 7 ? argv[6] : ""));
    return 0;
  }
  if (cmd == "freeze-family-batch") {
    check(argc == 6 || (argc == 8 && std::string_view(argv[6]) == "--sqlite-lifecycle-control"),
          "Expected family parent, manifest, approval and source revision");
    const auto direction = argc == 8 ? fs::canonical(argv[7]) : Path();
    std::cout << dump(freeze_family_batch(fs::canonical(argv[2]),argv[3],argv[4],argv[5],direction));
    return 0;
  }
  if (cmd == "prepare-sqlite-proposal") {
    check(argc == 7,"Expected pinned parent, prior proposal and worker revision");
    std::cout << dump(prepare_sqlite_proposal(fs::canonical(argv[2]),argv[3],
                                             fs::canonical(argv[4]),argv[5],argv[6]));
    return 0;
  }
  if (cmd == "status" || cmd == "cancel") {
    check(argc == 3, "expected run directory");
    auto p = fs::canonical(argv[2]);
    if (is_bulk_discovery(p)) {
      if (cmd == "cancel")
        cancel_bulk_discovery(p);
      std::cout << dump(bulk_discovery_status(p));
      return 0;
    }
    if (cmd == "cancel")
      cancel_queue(p);
    std::cout << dump(queue_status(p));
    return 0;
  }
  if (cmd == "pickup") {
    check(argc == 3, "Expected an existing producer-root queue directory");
    auto work = fs::canonical(argv[2]);
    const auto batch = plan_pickup_update(work);
    if (!batch.isNull()) {
      work = fresh_run("v5-unattended");
      initialize_queue(work, batch);
    }
    std::cout << work.string() << '\n' << dump(queue_status(work));
    return 0;
  }
  check(cmd == "pilot" || cmd == "backfill" || cmd == "unattended" || cmd == "resume",
        "unknown command " + cmd);
  int offset = cmd == "pilot" ? 2 : cmd == "backfill" ? 4 : cmd == "unattended" ? 6 : 3;
  std::string profile = "path-parts";
  Path gap_batch, producer_root, family_freeze, prepared_projection, bulk_batch;
  std::string gap_pin, discovery_module, family_pin, prepared_pin, bulk_pin;
  bool family_controls = false;
  bool family_preflight = false;
  bool gap_preflight = false;
  if (cmd == "backfill" && argc >= offset + 2 &&
      std::string(argv[offset]) == "--profile") {
    profile = argv[offset + 1];
    offset += 2;
  }
  if (cmd == "unattended" && argc >= offset + 3 && std::string_view(argv[offset]) == "--bulk-discovery") {
    bulk_batch = fs::canonical(argv[offset + 1]);
    bulk_pin = argv[offset + 2];
    offset += 3;
    check(argc == offset || (argc == offset + 2 && std::string_view(argv[offset]) == "--steps"),
          "Bulk discovery accepts only a page step bound");
  }
  if (cmd == "unattended" && argc >= offset + 3 && std::string_view(argv[offset]) == "--gap-batch") {
    gap_batch = fs::canonical(argv[offset + 1]);
    gap_pin = argv[offset + 2];
    offset += 3;
    if (argc > offset && std::string_view(argv[offset]) == "--preflight") {
      gap_preflight = true;
      ++offset;
      if (argc == offset + 3 && std::string_view(argv[offset]) == "--prepared-projection") {
        prepared_projection = fs::canonical(argv[offset + 1]);
        prepared_pin = argv[offset + 2];
        offset += 3;
      }
      check(argc == offset,"Relational gap preflight accepts no discovery override or worker steps");
    }
  }
  if (cmd == "unattended" && gap_batch.empty() && argc >= offset + 2 &&
      std::string_view(argv[offset]) == "--producer-root") {
    producer_root = fs::absolute(argv[offset + 1]).lexically_normal();
    offset += 2;
  }
  if (cmd == "unattended" && gap_batch.empty() && producer_root.empty() &&
      argc >= offset + 3 && (std::string_view(argv[offset]) == "--family-batch" ||
                             std::string_view(argv[offset]) == "--family-controls")) {
    family_controls = std::string_view(argv[offset]) == "--family-controls";
    family_freeze = fs::canonical(argv[offset + 1]);
    family_pin = argv[offset + 2];
    offset += 3;
    if (!family_controls && argc > offset && std::string_view(argv[offset]) == "--preflight") {
      family_preflight = true;
      ++offset;
    }
  }
  if ((!gap_batch.empty() || !producer_root.empty()) && argc >= offset + 2 &&
      std::string_view(argv[offset]) == "--discovery-module") {
    discovery_module = argv[offset + 1];
    check(!discovery_module.empty(), "Expected a registered discovery module ID");
    offset += 2;
  }
  check(argc == offset || argc == offset + 2, "invalid pilot options");
  unsigned steps = std::numeric_limits<unsigned>::max();
  if (argc > offset) {
    check(std::string(argv[offset]) == "--steps", "expected --steps");
    std::string s = argv[offset + 1];
    auto n = std::from_chars(s.data(), s.data() + s.size(), steps);
    check(n.ec == std::errc{} && n.ptr == s.data() + s.size(),
          "invalid step bound");
  }
  Path work;
  if (cmd == "pilot") {
    run({"make", "--no-print-directory", "-s", "-C", root,
         ".build/brick-scan"});
    work = fresh_run("v5-queue");
    std::cout << work.string() << std::endl;
    initialize_queue(work);
  } else if (cmd == "backfill" || cmd == "unattended") {
    const auto package = fs::canonical(argv[2]);
    if (!bulk_batch.empty()) {
      work = reserve_bulk_discovery(package,argv[3],fs::canonical(argv[4]),argv[5],bulk_batch,bulk_pin);
      std::cout << work.string() << std::endl;
    } else if (!family_freeze.empty()) {
      check(package == fs::canonical(argv[4]) && std::string_view(argv[3]) == argv[5],
            "Scoped family comparison must use its approved parent");
      if (family_preflight) {
        check(argc == offset,"Family preflight accepts no worker steps");
        std::cout << dump(preflight_family_batch(package,argv[3],family_freeze,family_pin));
        return 0;
      }
      work = reserve_family_batch(package,argv[3],family_freeze,family_pin,family_controls);
      std::cout << work.string() << std::endl;
    } else if (cmd == "unattended" && gap_batch.empty() && producer_root.empty()) {
      work = reserve_exploratory_run(package,argv[3],fs::canonical(argv[4]),argv[5]);
      std::cout << work.string() << std::endl;
    } else {
      const auto registry = load(v5_root() / "sources.json");
      if (gap_preflight) {
        check(package == fs::canonical(argv[4]) && std::string_view(argv[3]) == argv[5],
              "Relational gap preflight requires a single comparison carrier");
        verify(package,argv[3]);
        std::cout << dump(preflight_relational_gap_batch(registry,gap_batch,gap_pin,prepared_projection,prepared_pin));
        return 0;
      }
      const auto batch = cmd == "backfill" ? plan_backfill(registry, package, argv[3], profile)
          : plan_unattended(registry, package, argv[3], fs::canonical(argv[4]), argv[5],
                            gap_batch, gap_pin, producer_root, discovery_module);
      work = fresh_run(cmd == "backfill" ? "v5-backfill" : "v5-unattended");
      std::cout << work.string() << std::endl;
      initialize_queue(work, batch);
    }
  } else
    work = fs::canonical(argv[2]);
  if (is_bulk_discovery(work)) {
    advance_bulk_discovery(work,steps,cmd == "resume");
    std::cout << dump(bulk_discovery_status(work));
    return 0;
  }
  prepare_exploratory_queue(work);
  advance(work, steps);
  if (fs::is_regular_file(work / "batch.json") &&
      load(work / "batch.json").get("dispatch_schema","") == bulk_dispatch) {
    std::cout << dump(finish_bulk_qualification(work));
    return 0;
  }
  auto state = queue_status(work);
  if (state.isMember("manifest_sha256"))
    std::cout << (work / "stage/package").string() << " "
              << state["manifest_sha256"].asString() << "\n";
  else
    std::cout << dump(state);
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
