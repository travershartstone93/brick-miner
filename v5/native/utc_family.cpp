#include "utc_family.hpp"
#include "adapter_assessment.hpp"
#include "exploratory.hpp"
#include "pilot.hpp"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <iomanip>
#include <limits>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
using namespace std::chrono;
constexpr auto forward_id = "posix_to_civil";
constexpr auto reverse_id = "civil_to_posix";
constexpr auto queue_schema = "brick-miner.exploratory-family-preparation/1";

J pinned(const Path &file, const std::string &pin, std::uintmax_t maximum) {
  check(fs::is_regular_file(file) && fs::file_size(file) <= maximum,
        "Invalid UTC preparation evidence: " + file.string());
  const auto content = bytes(file);
  check(sha(content) == pin, "UTC preparation pin mismatch: " + file.string());
  return parse(content);
}

std::optional<FlatCPrototype> named_prototype(const std::string &line, const std::string &symbol) {
  static const std::regex identifier("[A-Za-z_][A-Za-z0-9_]*");
  if (!std::regex_match(symbol, identifier))
    return {};
  const auto name = line.find("int " + symbol + "(");
  if (name == line.npos)
    return {};
  const auto open = line.find('(', name);
  const auto close = line.find(");", open);
  if (close == line.npos)
    return {};
  auto p = flat_c_prototype("int " + line.substr(open, close - open + 1));
  if (!p)
    return {};
  static const std::regex parameter("(.+[ *])([A-Za-z_][A-Za-z0-9_]*)");
  for (auto &type : p->parameters) {
    std::smatch identified;
    if (!std::regex_match(type, identified, parameter))
      return {};
    type = identified[1].str();
    type.erase(type.find_last_not_of(" \t") + 1);
  }
  return p;
}

J manual_contract(const J &row, const J &manual, const J &policy, bool forward) {
  const auto symbol = row["symbol"].asString();
  if (manual["state"] != "documented_for_review")
    return {};
  check(manual["declaration_sha256"] == compact_hash(row), "Crossed callable-bound UTC manual contract");
  const auto low = policy["domain"]["first_year"].asString();
  const auto high = policy["domain"]["last_year"].asString();
  const std::regex year_range("\\byears? " + low + " (?:to|and) " + high + "\\b");
  const std::regex status("\\breturn(?:s)? 1 for success(?: or)? 0 (?:on|for) failure\\b");
  J description, returns;
  std::optional<FlatCPrototype> synopsis;
  J cites = object();
  const auto &passages = manual["passages"];
  for (const auto &key : passages.getMemberNames()) {
    const auto &passage = passages[key];
    const auto text = passage["text"].asString();
    if (passage["section"] == "DESCRIPTION" && text.starts_with(symbol + "() converts ") &&
        text.find("POSIX time") != text.npos && std::regex_search(text, year_range) &&
        (!forward || text.find("without including leap seconds") != text.npos)) {
      description = passage;
      cites["description"] = key;
    }
    if (passage["section"] == "RETURN VALUES" && text.find(symbol + "()") != text.npos &&
        std::regex_search(text, status)) {
      returns = passage;
      cites["returns"] = key;
    }
    if (passage["section"] == "SYNOPSIS") {
      const auto entry = named_prototype(text, symbol);
      if (entry) {
        check(!synopsis, "Ambiguous UTC manual prototype");
        synopsis = entry;
        cites["synopsis"] = key;
      }
    }
  }
  if (description.isNull() || returns.isNull() || !synopsis)
    return {};
  const auto header = flat_c_prototype(row["signature"].asString());
  const bool conflict = *synopsis != *header;
  return object({{"page",manual["page"]},{"record_sha256",compact_hash(manual)},{"passages",cites},
      {"synopsis_parameter_types",string_array(synopsis->parameters)},{"header_manual_type_conflict",conflict},
      {"prototype_authority","signed_header"},{"failure_output_contract","unspecified"}});
}

J direction(const J &row, const J &manual, const J &policy, bool forward) {
  const auto symbol = row["symbol"].asString();
  auto header = named_prototype(row["source_line"].asString(), symbol);
  const auto ast = flat_c_prototype(row["signature"].asString());
  check(header && ast == header && row["kind"] == "Function" && row["owner"] == "",
        "UTC call shape differs from the signed declaration line");
  const auto documentation = manual_contract(row,manual,policy,forward);
  if (documentation.isNull())
    return {};
  const auto input = forward ? "posix_seconds" : "utc_civil_fields";
  const auto output = forward ? "utc_civil_fields" : "posix_seconds";
  const auto operands = forward ? "posix_seconds, &civil_out" : "&civil_in, &posix_out";
  return object({{"id",forward ? forward_id : reverse_id},{"declaration",row},
      {"declaration_sha256",compact_hash(row)},{"input",input},{"output",output},
      {"call_shape",object({{"status_type",header->result},{"parameter_types",string_array(header->parameters)},
        {"arguments",forward ? array({"posix_seconds","&civil_out"}) : array({"&civil_in","&posix_out"})},
        {"cpp_invocation","const int status = ::" + symbol + "(" + operands + ");"},
        {"caller_owned_output",forward ? "struct tm civil_out{}" : "int64_t posix_out{}"},
        {"read_output_when",policy["status"]["success"]}})},
      {"manual",documentation}});
}

J family_contract(const J &batch, const J &policy) {
  const FlatCPrototype forward{"int",{"int64_t","struct tm *"}};
  const FlatCPrototype reverse{"int",{"const struct tm *","int64_t *"}};
  J match;
  for (const auto &source : batch["sources"]) {
    const auto &manuals = source["upstream_documentation"]["callables"];
    if (source["source"]["approval"] != "discovery-only" || !manuals.isArray())
      continue;
    for (const auto &family : source["families"]) {
      if (family["state"] != "pending_review" || family["qualification"]["authorized"] != false)
        continue;
      J to_civil, to_seconds;
      bool ambiguous = false;
      auto deferred = array();
      for (const auto &row : family["samples"]) {
        const auto proto = flat_c_prototype(row["signature"].asString());
        if (proto != forward && proto != reverse) {
          deferred.append(object({{"declaration",row},{"reason","Outside the exact fixed-width bidirectional call shapes"}}));
          continue;
        }
        auto &selected = proto == forward ? to_civil : to_seconds;
        ambiguous |= !selected.isNull();
        selected = row;
      }
      if (ambiguous || to_civil.isNull() || to_seconds.isNull())
        continue;
      const auto manual_for = [&](const J &row) {
        J found;
        for (const auto &manual : manuals)
          if (manual["declaration_sha256"] == compact_hash(row)) {
            check(found.isNull(), "Repeated UTC declaration documentation");
            found = manual;
          }
        return found;
      };
      const auto decode = direction(to_civil,manual_for(to_civil),policy,true);
      const auto encode = direction(to_seconds,manual_for(to_seconds),policy,false);
      if (decode.isNull() || encode.isNull())
        continue;
      check(match.isNull(), "Multiple exploratory families satisfy the registered UTC policy");
      match = object({{"family_id",family["id"]},{"module",source["module"]},
          {"archive",source["source"]["package"]},{"registration_sha256",source["registration_sha256"]},
          {"directions",array({decode,encode})},
          {"other_callables",deferred}});
    }
  }
  return match;
}

sys_seconds midnight(const year_month_day &civil) {
  check(civil.ok(), "Invalid generated civil anchor");
  return sys_days(civil);
}

J utc_fields(sys_seconds point) {
  const auto day = floor<days>(point);
  const year_month_day civil(day);
  const hh_mm_ss clock(point - day);
  return object({{"year",int(civil.year())},{"month",unsigned(civil.month())},{"day",unsigned(civil.day())},
      {"hour",Json::Int64(clock.hours().count())},{"minute",Json::Int64(clock.minutes().count())},
      {"second",Json::Int64(clock.seconds().count())}});
}

sys_seconds from_civil(const J &civil) {
  return midnight(year(civil["year"].asInt())/civil["month"].asUInt()/civil["day"].asUInt()) +
      hours(civil["hour"].asInt()) + minutes(civil["minute"].asInt()) + seconds(civil["second"].asInt());
}

std::string iso(const J &civil) {
  std::ostringstream out;
  out << std::setfill('0') << std::setw(4) << civil["year"].asInt() << '-'
      << std::setw(2) << civil["month"].asUInt() << '-' << std::setw(2) << civil["day"].asUInt() << 'T'
      << std::setw(2) << civil["hour"].asUInt() << ':' << std::setw(2) << civil["minute"].asUInt()
      << ':' << std::setw(2) << civil["second"].asUInt() << 'Z';
  return out.str();
}

J generate_cases(const J &policy) {
  const auto first = policy["domain"]["first_year"].asInt();
  const auto last = policy["domain"]["last_year"].asInt();
  const auto low = midnight(year(first)/January/1);
  const auto upper = midnight(year(last + 1)/January/1);
  std::map<sys_seconds, Strings> points;
  const auto radius = policy["generation"]["neighbor_seconds"].asInt();
  auto add = [&](sys_seconds anchor, const std::string &axis) {
    for (int shift = -radius; shift <= radius; ++shift)
      points[anchor + seconds(shift)].push_back(axis);
  };
  add(low,"lower-year-boundary");
  add(upper,"upper-year-boundary");
  add(sys_seconds{},"epoch");
  add(sys_seconds(seconds(std::numeric_limits<std::int32_t>::max()) + seconds(1)),"signed-32-bit-boundary");
  for (const auto &century : policy["generation"]["century_years"]) {
    const auto y = year(century.asInt());
    add(midnight(y/March/1), y.is_leap() ? "leap-century-transition" : "non-leap-century-transition");
  }

  auto forward = array(), reverse = array(), diagnostics = array();
  const auto &budget = policy["budget"];
  const auto accepted = std::count_if(points.begin(), points.end(),
      [&](const auto &point) { return point.first >= low && point.first < upper; });
  const auto case_count = points.size() + accepted + 1; // One non-leap February 29 diagnostic.
  check(case_count <= budget["max_cases"].asUInt() && case_count <= budget["max_reference_processes"].asUInt(),
        "Generated UTC case budget exceeded");
  const Path date = policy["reference"]["path"].asString();
  check(digest(date) == policy["reference"]["sha256"].asString(), "Independent GNU date pin mismatch");
  unsigned processes = 0;
  const auto reference = [&](const std::string &value, const std::string &format) {
    check(++processes <= budget["max_reference_processes"].asUInt(), "UTC reference process budget exceeded");
    auto command = sandbox(date);
    command.insert(command.end() - 1, {"--setenv","TZ","UTC0"});
    append(command, {"-u","--date=" + value,format});
    return execute(command, {.wall_ms=budget["wall_ms_per_reference"].asInt(),.max_output_bytes=256,
        .own_process_group=true});
  };
  const auto result = [&](const std::string &value, const std::string &format) {
    const auto ref = reference(value,format);
    check(ref.status == 0 && !ref.timed_out && !ref.output_exhausted &&
              ref.out.ends_with('\n'), "Independent GNU date refused generated UTC reference");
    return ref.out.substr(0, ref.out.size() - 1);
  };
  for (const auto &[point, axes] : points) {
    const auto seconds_value = point.time_since_epoch().count();
    const auto stamp = std::to_string(seconds_value);
    const auto civil = utc_fields(point);
    if (point < low || point >= upper) {
      const auto year_text = result("@" + stamp, "+%Y");
      int parsed = 0;
      const auto read = std::from_chars(year_text.data(), year_text.data() + year_text.size(), parsed);
      check(read.ec == std::errc{} && read.ptr == year_text.data() + year_text.size() &&
                parsed == civil["year"].asInt() && (parsed < first || parsed > last),
            "Independent references disagree on an out-of-domain POSIX value");
      diagnostics.append(object({{"direction",forward_id},{"axes",string_array(axes)},
          {"input",Json::Int64(seconds_value)},{"reference_year",parsed},{"candidate_expected_status",J()},
          {"reason","Outside the documented input domain"}}));
      continue;
    }
    const auto calendar = iso(civil);
    check(from_civil(civil) == point && result("@" + stamp,"+%Y-%m-%dT%H:%M:%SZ") == calendar &&
              result(calendar,"+%s") == stamp, "Independent references disagree on a generated UTC case");
    forward.append(object({{"axes",string_array(axes)},{"input",Json::Int64(seconds_value)},
        {"expected_status",policy["status"]["success"]},{"expected_output",civil}}));
    reverse.append(object({{"axes",string_array(axes)},{"input",civil},
        {"expected_status",policy["status"]["success"]},{"expected_output",Json::Int64(seconds_value)}}));
  }
  for (const auto &century : policy["generation"]["century_years"]) {
    const auto y = year(century.asInt());
    const auto invalid = y/February/29;
    if (invalid.ok())
      continue;
    auto diagnostic = utc_fields(midnight(y/February/28));
    diagnostic["day"] = 29;
    const auto rejected = reference(iso(diagnostic),"+%s");
    check(rejected.status == 1 && !rejected.timed_out && !rejected.output_exhausted,
          "GNU date and C++20 disagree on an invalid calendar date");
    diagnostics.append(object({{"direction",reverse_id},{"input",diagnostic},{"reference","invalid Gregorian date"},
        {"candidate_expected_status",J()},{"reason","Exact invalid-field handling is unverified"}}));
  }
  check(forward.size() + reverse.size() + diagnostics.size() == case_count && processes == case_count,
        "Generated UTC case accounting differs");
  return object({{forward_id,forward},{reverse_id,reverse},{"diagnostics",diagnostics},
      {"reference_processes",processes}});
}

void check_policy(const J &policy) {
  const auto &domain = policy["domain"], &gen = policy["generation"], &budget = policy["budget"];
  check(policy["schema"] == "brick-miner.utc-family-qualification-policy/1" &&
            domain == object({{"calendar","proleptic_gregorian"},{"time_scale","posix_seconds"},{"timezone","UTC"},
                              {"leap_seconds",false},{"first_year",0},{"last_year",9999}}) &&
            gen["neighbor_seconds"].isUInt() && gen["neighbor_seconds"].asUInt() <= 2 &&
            gen["century_years"].isArray() && gen["century_years"].size() == 2 &&
            policy["status"] == object({{"success",1},{"failure",0}}) &&
            policy["reference"]["path"] == "/usr/bin/date" && policy["reference"]["sha256"].isString() &&
            budget["max_cases"].isUInt() && budget["max_cases"].asUInt() <= 96 &&
            budget["max_reference_processes"].isUInt() && budget["max_reference_processes"].asUInt() <= 96 &&
            budget["wall_ms_per_reference"].isUInt() && budget["wall_ms_per_reference"].asUInt() > 0 &&
            budget["wall_ms_per_reference"].asUInt() <= 3000, "Unsupported UTC family preparation policy");
  std::set<bool> leap;
  for (const auto &y : gen["century_years"]) {
    check(y.isUInt() && y.asUInt() >= 100 && y.asUInt() <= 9900 && y.asUInt() % 100 == 0,
          "UTC generation requires bounded century anchors");
    leap.insert(year(y.asInt()).is_leap());
  }
  check(leap.size() == 2, "UTC generation requires both leap and non-leap century anchors");
}

J utc_plan(const J &family, const J &policy, const std::string &policy_pin,
           const std::string &catalog_pin, const J &cases) {
  return object({{"schema","brick-miner.utc-family-qualification-plan/1"},
      {"policy_sha256",policy_pin},{"catalog_sha256",catalog_pin},{"policy",policy},{"family",family},
      {"civil_representation",object({{"tm_year","year - 1900"},{"tm_mon","month - 1"},{"tm_mday","day"},
          {"tm_hour","hour"},{"tm_min","minute"},{"tm_sec","second"}})},
      {"references",array({"C++20 Gregorian calendar", "Pinned GNU date in UTC"})},
      {"cases",cases},{"candidate_executions",0},{"qualification_authorized",false},
      {"staging_authorized",false},{"release_authorized",false}});
}

void check_cached_cases(const J &cases, const J &policy) {
  const auto &forward = cases[forward_id], &reverse = cases[reverse_id], &diagnostics = cases["diagnostics"];
  const auto count = forward.size() + reverse.size() + diagnostics.size();
  const auto &budget = policy["budget"];
  check(cases.isObject() && cases.size() == 4 && forward.isArray() && reverse.isArray() &&
            diagnostics.isArray() && !forward.empty() && forward.size() == reverse.size() &&
            count <= budget["max_cases"].asUInt() && count <= budget["max_reference_processes"].asUInt() &&
            cases["reference_processes"].isUInt() && cases["reference_processes"].asUInt() == count,
        "Frozen UTC cases differ from their reference budget");
  for (Json::ArrayIndex index = 0; index < forward.size(); ++index) {
    const auto &decode = forward[index], &encode = reverse[index];
    check(decode["input"].isInt64() && decode["expected_output"].isObject() &&
              decode["input"] == encode["expected_output"] && decode["expected_output"] == encode["input"] &&
              decode["axes"] == encode["axes"] && decode["expected_status"] == policy["status"]["success"] &&
              encode["expected_status"] == policy["status"]["success"],
          "Frozen UTC case pair crosses its directions");
  }
  for (const auto &row : diagnostics)
    check(row.isMember("candidate_expected_status") && row["candidate_expected_status"].isNull(),
          "Frozen diagnostic gained an unsupported candidate expectation");
}
} // namespace

J prepare_utc_family(const Path &batch_path, const std::string &batch_pin,
                     const Path &policy_path, const std::string &policy_pin,
                     const Path &prior_plan, const std::string &prior_pin) {
  check_corpus(batch_path);
  const auto batch = pinned(batch_path,batch_pin,1024 * 1024);
  const auto policy = pinned(policy_path,policy_pin,32 * 1024);
  check_policy(policy);
  const auto &nomination = batch["nomination"];
  const auto &exploration = nomination["exploratory"];
  check(nomination["schema"] == "unllm.unattended-nomination/1" && exploration.isObject() &&
            !nomination.isMember("gap_batch"), "Expected a frozen ordinary exploratory batch");
  const auto catalog_pin = nomination["comparison_manifest_sha256"].asString();
  const auto checked = exploratory_batch(load(v5_root() / "sources.json"),
      nomination["comparison_package"].asString(), catalog_pin, exploration,{},batch);
  const auto family = family_contract(checked,policy);
  check(!family.isNull(), "No documented bidirectional fixed-width UTC family was found");
  const auto prior = prior_plan.empty() ? J() : pinned(prior_plan,prior_pin,1024 * 1024);
  check(prior_plan.empty() || dump(prior["family"]) == dump(family), "Crossed UTC family or conversion direction");
  auto plan = utc_plan(family,policy,policy_pin,catalog_pin,generate_cases(policy));
  plan["batch_sha256"] = batch_pin;
  check(prior_plan.empty() || dump(prior) == dump(plan), "UTC plan differs from deterministic reference checks");
  return plan;
}

J prepare_registered_utc_family(const J &registry, const J &exploration,
                                const std::string &catalog_pin, const J &frozen) {
  const auto &entry = registry["exploratory_family_preparation"];
  const auto &ref = entry["policy"];
  check(entry.isObject() && entry.size() == 2 && entry["schema"] == queue_schema &&
            ref.isObject() && ref.size() == 2 && ref["path"].isString() && ref["sha256"].isString(),
        "Invalid exploratory family preparation registration");
  const auto policy_pin = ref["sha256"].asString();
  const auto policy = pinned(project_file(v5_root(),ref["path"].asString()),policy_pin,32 * 1024);
  check_policy(policy);

  const auto discovery_pin = sha(dump(exploration)), registration_pin = compact_hash(entry);
  const auto family = family_contract(exploration,policy);
  auto prepared = array(), pending = array();
  for (const auto &source : exploration["sources"])
    for (const auto &candidate : source["families"])
      if (candidate["state"] == "pending_review" && candidate["id"] != family["family_id"])
        pending.append(candidate["id"]);
  if (!frozen.isNull())
    check(frozen["schema"] == queue_schema && frozen["registration_sha256"] == registration_pin &&
              frozen["exploration_sha256"] == discovery_pin && frozen["prepared"].isArray() &&
              frozen["prepared"].size() == (family.isNull() ? 0u : 1u),
          "Frozen family preparation differs from registered discovery evidence");
  if (!family.isNull()) {
    J cases;
    if (frozen.isNull()) {
      cases = generate_cases(policy);
    } else {
      const auto &cached = frozen["prepared"][0];
      const auto &plan = cached["plan"];
      check(plan.isObject() && cached["plan_sha256"] == sha(dump(plan)),
            "Frozen UTC plan pin mismatch");
      check(dump(plan["family"]) == dump(family), "Crossed UTC family or conversion direction");
      check(digest(policy["reference"]["path"].asString()) == policy["reference"]["sha256"].asString(),
            "Independent GNU date pin changed since UTC preparation");
      check_cached_cases(plan["cases"],policy);
      cases = plan["cases"];
    }
    auto plan = utc_plan(family,policy,policy_pin,catalog_pin,cases);
    plan["exploration_sha256"] = discovery_pin;
    prepared.append(object({{"state","prepared_for_review"},{"family_id",family["family_id"]},
        {"plan_sha256",sha(dump(plan))},{"plan",plan},
        {"reference_agreement","C++20 and pinned GNU date agreed during preparation"},
        {"runtime_abi","unverified"},{"source_permission","discovery-only"}}));
  }
  const auto result = object({{"schema",queue_schema},{"registration_sha256",registration_pin},
      {"exploration_sha256",discovery_pin},{"policy",ref},{"prepared",prepared},{"unmatched_pending",pending}});
  check(frozen.isNull() || dump(frozen) == dump(result), "Frozen family preparation differs from its plan or policy");
  return result;
}
} // namespace v5
