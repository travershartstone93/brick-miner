#include "standard_program.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <memory>
#include <regex>
#include <sstream>

namespace miner::program::followthrough {
namespace {
using namespace standard;
constexpr auto registry_member = "src/c/symbols_list.h";
constexpr auto test_recipe_member = "src/tests/Makefile.in";
const std::set<std::string> data_families{"arrays", "characters", "cons", "data-and-control-flow",
                                       "numbers", "sequences", "strings"};

struct Rule {
  std::string profile, meaning;
};
const std::map<std::string,Rule> &policies() {
  static const auto rules = [] {
    std::map<std::string,Rule> out;
    const auto add = [&](const char *names, const char *profile, const char *meaning) {
      std::istringstream stream(names);
      for (std::string word; stream >> word;)
        check(out.emplace(word, Rule{profile,meaning}).second, "Repeated standard effect rule");
    };
    add("ABS 1+ 1- SIGNUM CONJUGATE REALPART IMAGPART NUMERATOR DENOMINATOR INTEGER-LENGTH LOGCOUNT LOGNOT",
        "number", "Unary exact-number transformation or component");
    add("+ - * / GCD LCM MAX MIN LOGAND LOGANDC1 LOGANDC2 LOGEQV LOGIOR LOGNAND LOGNOR LOGORC1 LOGORC2 LOGXOR",
        "numbers", "Arithmetic or bitwise result over exact numbers");
    add("EXPT ASH", "power", "Bounded exact power or bit shift");
    add("FLOOR CEILING TRUNCATE ROUND MOD REM", "division", "Signed quotient or remainder with the standard rounding rule");
    add("= /= < <= > >=", "numbers", "Numeric ordering or equality");
    add("EVENP ODDP MINUSP PLUSP ZEROP", "number_predicate", "Predicate over an exact number");
    add("COMPLEX", "numbers", "Construct a complex number from real components");
    add("LOGBITP", "index_number", "Test a numbered bit");
    add("CHAR-CODE CODE-CHAR DIGIT-CHAR-P DIGIT-CHAR STANDARD-CHAR-P GRAPHIC-CHAR-P "
        "ALPHA-CHAR-P ALPHANUMERICP BOTH-CASE-P UPPER-CASE-P LOWER-CASE-P CHAR-UPCASE CHAR-DOWNCASE",
        "character", "Character classification, case, or bounded code conversion");
    add("CHAR= CHAR/= CHAR< CHAR<= CHAR> CHAR>= CHAR-EQUAL CHAR-NOT-EQUAL CHAR-LESSP CHAR-GREATERP "
        "CHAR-NOT-GREATERP CHAR-NOT-LESSP",
        "characters", "Character ordering or equality with the named case rule");
    add("STRING STRING-UPCASE STRING-DOWNCASE STRING-CAPITALIZE", "string", "String or character projection and case transformation");
    add("STRING-TRIM STRING-LEFT-TRIM STRING-RIGHT-TRIM", "trim", "Trim members of a character bag at the specified boundary");
    add("STRING= STRING/= STRING< STRING<= STRING> STRING>= STRING-EQUAL STRING-NOT-EQUAL STRING-LESSP STRING-GREATERP "
        "STRING-NOT-GREATERP STRING-NOT-LESSP", "strings", "String equality or first disagreement index with the named case rule");
    add("PARSE-INTEGER", "parse", "Parse signed digits and return the ending position");
    add("CAR CDR CAAR CADR CDAR CDDR CAAAR CAADR CADAR CADDR CDAAR CDADR CDDAR CDDDR "
        "CAAAAR CAAADR CAADAR CAADDR CADAAR CADADR CADDAR CADDDR CDAAAR CDAADR CDADAR CDADDR CDDAAR CDDADR CDDDAR CDDDDR "
        "FIRST SECOND THIRD FOURTH FIFTH SIXTH SEVENTH EIGHTH NINTH TENTH REST LAST BUTLAST",
        "list", "Project the named cell, prefix, or suffix of bounded cons data");
    add("NTH NTHCDR", "index_list", "Read an indexed list value or suffix");
    add("LIST LIST* VECTOR CONS ACONS APPEND REVAPPEND", "construct", "Construct a bounded sequence or cons from provided values");
    add("MAKE-LIST", "length", "Construct a list with a bounded requested length");
    add("LIST-LENGTH LENGTH REVERSE COPY-SEQ REMOVE-DUPLICATES", "sequence", "Ordered sequence size, transformation, or structural projection");
    add("ELT AREF ROW-MAJOR-AREF CHAR SCHAR BIT SBIT SVREF ARRAY-DIMENSION ARRAY-IN-BOUNDS-P ARRAY-ROW-MAJOR-INDEX",
        "access", "Read an element, dimension, or index from a bounded rank-one value");
    add("ARRAY-RANK ARRAY-TOTAL-SIZE ARRAY-DIMENSIONS ARRAY-HAS-FILL-POINTER-P ADJUSTABLE-ARRAY-P",
        "array", "Array shape or attribute observable from the transport value");
    add("SUBSEQ", "slice", "Return the selected contiguous sequence interval");
    add("FILL-POINTER COPY-LIST COPY-TREE COPY-ALIST", "list", "Read or copy the given value under the standard structural contract");
    add("FIND POSITION COUNT REMOVE MEMBER ADJOIN ASSOC RASSOC", "item_sequence", "Search or filter data using the standard default equality");
    add("SEARCH MISMATCH", "search", "Find a contiguous match or first difference in bounded sequences");
    add("SUBSTITUTE SUBST", "replace", "Return data with the named item replaced using default equality");
    add("BIT-NOT", "bit_unary", "Unary bit vector result in a fresh output");
    add("BIT-AND BIT-ANDC1 BIT-ANDC2 BIT-EQV BIT-IOR BIT-NAND BIT-NOR BIT-ORC1 BIT-ORC2 BIT-XOR",
        "bit_binary", "Position-wise boolean operation on equal-length bit vectors");
    add("NULL NOT ATOM ENDP CONSP LISTP CHARACTERP NUMBERP INTEGERP RATIONALP REALP COMPLEXP "
        "STRINGP SIMPLE-STRING-P VECTORP SIMPLE-VECTOR-P BIT-VECTOR-P SIMPLE-BIT-VECTOR-P ARRAYP SYMBOLP KEYWORDP",
        "predicate", "Test the named class or empty-value property on the bounded value algebra");
    add("IDENTITY", "predicate", "Return the same data value");
    add("EQL EQUAL EQUALP", "equality", "Compare values using the named standard equality relation");
    return out;
  }();
  return rules;
}

bool hex(const std::string &value, unsigned n) {
  return value.size() == n && value.find_first_not_of("0123456789abcdef") == value.npos;
}

struct SuiteFile {
  std::string text, digest;
};
using Suite = std::map<std::string,SuiteFile>;
Suite suite_files(const Path &path, const std::string &prefix) {
  using Handle = std::unique_ptr<archive, decltype(&archive_read_free)>;
  Handle source(archive_read_new(), archive_read_free);
  check(bool(source), "Cannot create suite archive reader");
  archive_read_support_filter_all(source.get());
  archive_read_support_format_tar(source.get());
  check(archive_read_open_filename(source.get(), path.c_str(), 32768) == ARCHIVE_OK, "Cannot open suite data");
  Suite files;
  std::uint64_t total = 0;
  archive_entry *entry = nullptr;
  int result;
  while ((result = archive_read_next_header(source.get(), &entry)) == ARCHIVE_OK) {
    if (archive_entry_filetype(entry) != AE_IFREG || archive_entry_hardlink(entry)) continue;
    const std::string member = archive_entry_pathname(entry);
    check(member.starts_with(prefix), "Suite archive member prefix differs");
    const auto name = member.substr(prefix.size());
    const Path member_path(name);
    const auto size = archive_entry_size(entry);
    check(!name.empty() && name.size() <= 256 && !member_path.is_absolute() &&
        member_path.lexically_normal() == member_path && *member_path.begin() != ".." &&
        size >= 0 && size <= static_cast<long>(mib) && total + size <= 32 * mib && files.size() < 4000,
        "Suite member exceeds content limits");
    std::string content(size, '\0');
    unsigned used = 0;
    while (used < content.size()) {
      const auto read = archive_read_data(source.get(), content.data() + used, content.size() - used);
      check(read > 0, "Truncated suite member");
      used += read;
    }
    total += size;
    const auto digest = sha(content);
    check(files.emplace(name, SuiteFile{std::move(content), digest}).second, "Duplicate suite archive member");
  }
  check(result == ARCHIVE_EOF && files.contains("LICENSE"), "Incomplete conformance suite or notice");
  return files;
}

J location(const std::string &member, const std::string &hash, unsigned line, const std::string &test = {}) {
  auto out = object({{"member",member},{"sha256",hash},{"line",line}});
  if (!test.empty()) out["test"] = test;
  return out;
}

J upstream_suite(const Release &provider, Cache &cache, const J &configuration, Suite &files) {
  const auto archive = verify_pin(provider.proof["archive"]["artifact"],96);
  const auto recipe = package_member(archive, provider.files.root + "/" + test_recipe_member, mib);
  static const std::regex locator(R"(git clone (https://[A-Za-z0-9.-]+/[A-Za-z0-9_./-]+\.git)\b)");
  std::smatch match;
  check(std::regex_search(recipe, match, locator) && recipe.find("ansi-test") != recipe.npos,
        "Authenticated source lacks a recognizable conformance donor");
  const auto url = match[1].str();
  check(configuration["upstream"] == url, "Suite plan upstream differs from authenticated source recipe");
  auto root = url;
  root.resize(root.size() - 4);
  const auto project = root.substr(root.find_last_of('/') + 1);
  const auto rev = configuration["revision"].asString();
  check(release_token(project) && hex(rev,40), "Invalid pinned suite revision");
  const auto commit_artifact = cache.fetch(root + "/-/archive/" + rev + "/" + project + "-" + rev + ".tar.gz",
        16 * mib, "sha256", configuration["archive_sha256"].asString());
  files = suite_files(verify_pin(commit_artifact["artifact"],16), project + "-" + rev + "/");
  std::string catalogue;
  for (const auto &[name,file] : files) {
    check(name.find_first_of("\n\r\\") == name.npos, "Non-canonical suite member name");
    catalogue += file.digest + "  ./" + name + "\n";
  }
  const auto canon = sha(catalogue);
  check(canon == configuration["member_set_sha256"].asString(), "Conformance suite member seal differs");
  const auto line = 1 + std::count(recipe.begin(), recipe.begin() + match.position(), '\n');
  return object({{"upstream",url},{"archive",commit_artifact},{"revision",rev},{"member_set_sha256",canon},
      {"regular_members",Json::UInt64(files.size())},{"license",location("LICENSE",files.at("LICENSE").digest,1)},
      {"provider_recipe",location(test_recipe_member,sha(recipe),line)},{"read_as_data",true}});
}

struct Oracle {
  Path binary, core;
  J proof;
};

Oracle find_oracle(const Release &provider, Cache &cache, const J &screen, const J &keyring) {
  auto attempts = array();
  std::vector<J> alternatives;
  const auto common_lisp = [](const J &row, const char *field) {
    const auto signal = lower(row[field].asString());
    return signal.find("common lisp") != signal.npos || signal.find("common-lisp") != signal.npos;
  };
  const auto provides_common_lisp = [](const J &provisions) {
    return std::ranges::any_of(provisions,[](const J &token){return token=="common-lisp";});
  };
  for (const auto &row : screen["packages"])
    if (arch_row(row) && row["package_base"] != provider.proof["release"]["package_base"] &&
        row["architecture"] == "x86_64" && provides_common_lisp(row["provides"]) &&
        common_lisp(row, "description") && row["family"] == "language_interpreter") alternatives.push_back(row);
  std::ranges::sort(alternatives, [](const auto &a, const auto &b) { return a["package"].asString() < b["package"].asString(); });
  for (const auto &row : alternatives) {
    if (attempts.size() >= 4) break;
    try {
      const auto proof = resolve_package(cache,row,keyring);
      const auto package = row["package"].asString();
      const auto candidate = verify_pin(proof["binary"]["artifact"],96);
      const auto listing = run({"/usr/bin/bsdtar","-tf",candidate}, bounded(15000,2 * mib));
      const auto bin_member = "usr/bin/" + package;
      const auto core_member = "usr/lib/" + package + "/" + package + ".core";
      if (!common_lisp(proof,"signed_description") || !provides_common_lisp(proof["signed_provides"]) ||
          listing.find("\n" + bin_member + "\n") == listing.npos ||
          listing.find("\n" + core_member + "\n") == listing.npos) {
        attempts.append(object({{"release",proof},{"disposition","no_signed_native_binary_and_core_profile"}}));
        continue;
      }
      // This runner is specifically the SBCL binary plus core command
      // interface. An unrelated executable with a similarly named file
      // cannot inherit its approval or its command line.
      check(lower(proof["signed_description"].asString()).find("steel bank common lisp") != std::string::npos,
            "The signed profile does not establish the supported SBCL command interface");
      const auto binary = package_member(candidate,bin_member,4 * mib);
      check(binary.starts_with("\x7f" "ELF"), "Oracle binary is not ELF");
      const auto image = package_member(candidate,core_member,48 * mib);
      check(image.size() >= mib, "Missing signed oracle core");
      cache.headroom(binary.size() + image.size());
      const auto bin = cache.store(binary), core = cache.store(image);
      const auto executable = verify_pin(bin,4);
      fs::permissions(executable,fs::perms::owner_exec,fs::perm_options::add);
      attempts.append(object({{"release",proof},{"disposition","selected_independent_sbcl"}}));
      auto libraries = array();
      for (const auto *path : {"/usr/lib/ld-linux-x86-64.so.2","/usr/lib/libm.so.6","/usr/lib/libc.so.6","/usr/lib/libzstd.so.1"}) {
        const auto local = fs::canonical(path);
        check(fs::is_regular_file(local) && fs::file_size(local) <= 4 * mib,"Unbounded oracle loader dependency");
        const auto name = Path(path).filename().string();
        const auto mount = (name.starts_with("ld-linux") ? "/lib64/" : "/usr/lib/") + name;
        const auto artifact = cache.store(bytes(local));
        if (name.starts_with("ld-linux"))
          fs::permissions(verify_pin(artifact,4),fs::perms::owner_exec,fs::perm_options::add);
        libraries.append(object({{"host_member",local.string()},{"sandbox_member",mount},
            {"artifact",artifact}}));
      }
      return {executable,verify_pin(core,48),object({{"implementation",proof},{"executable_member",bin_member},
          {"image_member",core_member},{"executable",bin},{"image",core},{"decisions",attempts},
          {"host_libraries",libraries},{"sandbox","exact library binds, isolated network and filesystem"}})};
    } catch (const std::exception &error) {
      attempts.append(object({{"row",row},{"disposition","oracle_resolution_failed"},{"reason",error.what()}}));
    }
  }
  throw std::runtime_error("No compatible signed independent Common Lisp runtime: " + dump(attempts,false));
}

struct Candidate {
  J registration, sources = array(), literals = array();
  std::set<std::string> direct_files, all_sites, signatures;
};

std::map<std::string,Candidate> registry(const Release &provider, Cache &cache, J &binary_export) {
  const auto source = package_member(verify_pin(provider.proof["archive"]["artifact"],96),
      provider.files.root + "/" + registry_member,mib);
  const auto archive = verify_pin(provider.proof["binary"]["artifact"],96);
  const auto listing = run({"/usr/bin/bsdtar","-tf",archive},bounded());
  const std::regex filename(R"(usr/lib/libecl\.so\.[0-9]+(?:\.[0-9]+)*)");
  std::istringstream members(listing);
  std::string full;
  for (std::string member; std::getline(members,member);)
    if (std::regex_match(member,filename) && member.size() > full.size()) full = member;
  check(!full.empty(),"Signed binary is missing its native program implementation library");
  const auto elf = cache.store(package_member(archive,full,16 * mib));
  const auto symbols = run({"/usr/bin/readelf","--dyn-syms","--wide",verify_pin(elf,16)},bounded(15000,3 * mib));
  static const std::regex exported(R"(^\s*[0-9]+:\s+\S+\s+\S+\s+FUNC\s+(?:GLOBAL|WEAK)\s+DEFAULT\s+[0-9]+\s+([A-Za-z0-9_]+)\s*$)");
  std::set<std::string> exact;
  std::istringstream dynsym(symbols);
  for (std::string line; std::getline(dynsym,line);) {
    std::smatch m;
    if (std::regex_match(line,m,exported)) exact.insert(m[1].str());
  }
  binary_export = object({{"member",full},{"artifact",elf},{"readelf_sha256",sha(symbols)},
      {"function_symbols",Json::UInt64(exact.size())}});
  const auto digest = sha(source);
  static const std::regex entry(R"reg(^\s*\{"([^"]+)"\s+ECL_FUN\("([A-Za-z_][A-Za-z0-9_]*)",[^\n]+,\s*(-?[0-9]+)\)\s+ECL_VAR\((CL_[A-Z_]+)[,)])reg");
  static const std::regex bridge(R"reg(^\{"([^"]+)" ECL_FUN\("(cl_[A-Za-z0-9_]+)", (?:ECL_NAME\()?([A-Za-z0-9_]+)\)?, (-?[0-9]+)\) ECL_VAR\(CL_ORDINARY,)reg");
  std::map<std::string,Candidate> rows;
  std::istringstream declarations(source);
  unsigned number = 0;
  for (std::string line; std::getline(declarations,line);) {
    ++number;
    std::smatch m;
    if (!std::regex_search(line,m,entry)) continue;
    const auto name = m[1].str(), symbol = m[2].str(), flag = m[4].str();
    auto registration = location(registry_member,digest,number);
    registration["symbol"] = symbol;
    registration["exact_elf_export"] = exact.contains(symbol);
    registration["registration_flag"] = flag;
    const auto arity = std::stoi(m[3].str());
    std::smatch bridge_match;
    registration["native_bridge_registration"] = std::regex_search(line,bridge_match,bridge) &&
        bridge_match[2].str() == bridge_match[3].str() && arity >= -13 && arity <= 12;
    registration["raw_arity"] = arity;
    registration["minimum_arity"] = arity < 0 ? -arity - 1 : arity;
    if (arity >= 0) registration["fixed_arity"] = arity;
    auto &candidate = rows[name];
    if (candidate.registration.isNull() || (!candidate.registration["exact_elf_export"].asBool() && exact.contains(symbol)))
      candidate.registration = registration;
  }
  check(rows.size() >= 300 && rows.size() <= 1000,"Native Common Lisp registration table coverage outside bound");
  return rows;
}

bool named(const Form &form, const char *name) { return form.kind == Form::atom && form.token == name; }

bool accepts(const Rule &rule, const J &reg, const J &args) {
  const auto length = args.size();
  if (length > 12 || length < reg["minimum_arity"].asUInt() ||
      (reg.isMember("fixed_arity") && length != reg["fixed_arity"].asUInt())) return false;
  static const std::set<std::string> keys{"COUNT","END","END1","END2","FROM-END","INITIAL-ELEMENT",
      "JUNK-ALLOWED","RADIX","START","START1","START2"};
  for (unsigned i = 0; i < length; ++i)
    if (args[i].isObject() && args[i].isMember("keyword") && !keys.contains(args[i]["keyword"].asString()) &&
        rule.profile != "predicate" && rule.profile != "equality" && rule.profile != "construct") return false;
  if (rule.profile == "power")
    return length == 2 && args[0].isInt() && args[0].asInt() >= -1000000 && args[0].asInt() <= 1000000 &&
        args[1].isInt() && args[1].asInt() >= -16 && args[1].asInt() <= 16;
  if (rule.profile == "length")
    return length >= 1 && args[0].isUInt() && args[0].asUInt() <= 24;
  if (rule.profile == "bit_unary" || rule.profile == "bit_binary") {
    if (length != (rule.profile == "bit_unary" ? 1U : 2U)) return false;
    for (const auto &arg : args)
      if (!arg.isObject() || !arg.isMember("bits")) return false;
  }
  return true;
}

void remember(Candidate &candidate, const J &site) {
  const auto key = dump(site,false);
  if (candidate.all_sites.insert(key).second && candidate.sources.size() < 12) candidate.sources.append(site);
}

void suite_calls(const Form &form, const std::string &path, const SuiteFile &file,
                 const std::string &test, std::map<std::string,Candidate> &rows) {
  if (form.kind != Form::list || form.arguments.empty() || named(form.arguments[0],"QUOTE")) return;
  const auto &fn = form.arguments[0];
  if (fn.kind == Form::atom && rows.contains(fn.token))
    remember(rows.at(fn.token),location(path,file.digest,form.line,test));
  for (const auto &child : form.arguments) suite_calls(child,path,file,test,rows);
}

void collect_cases(const Form &body, const J &expected, const Bindings &bound,
                   const std::string &path, const SuiteFile &file, const std::string &test,
                   std::map<std::string,Candidate> &rows, bool projection = false, unsigned depth = 0) {
  if (depth > 5 || body.kind != Form::list || body.arguments.empty()) return;
  const auto &forms = body.arguments, &head = forms;
  const auto &op = head.front();
  if (op.kind != Form::atom) return;
  if ((op.token == "LET" || op.token == "LET*") && forms.size() == 3 && forms[1].kind == Form::list) {
    auto locals = bound;
    for (const auto &binding : forms[1].arguments) {
      if (binding.kind != Form::list || binding.arguments.size() != 2 || binding.arguments[0].kind != Form::atom) return;
      const auto value = static_value(binding.arguments[1],op.token == "LET" ? bound : locals);
      if (!value) return;
      locals[binding.arguments[0].token] = *value;
    }
    collect_cases(forms[2],expected,locals,path,file,test,rows,projection,depth+1);
    return;
  }
  if (op.token == "VALUES" && expected.size() == forms.size()-1) {
    for (unsigned i = 1; i < forms.size(); ++i)
      collect_cases(forms[i],array({expected[i-1]}),bound,path,file,test,rows,true,depth+1);
    return;
  }
  if (!rows.contains(op.token) || !policies().contains(op.token)) return;
  auto &candidate = rows.at(op.token);
  if (candidate.literals.size() >= 24) return;
  auto args = array();
  for (auto i = 1U; i < forms.size(); ++i) {
    const auto value = static_value(forms[i],bound);
    if (!value) return;
    args.append(*value);
  }
  if (!accepts(policies().at(op.token),candidate.registration,args)) return;
  const auto key = dump(args,false);
  if (!candidate.signatures.insert(key).second) return;
  candidate.literals.append(object({{"arguments",args},{"expected",expected},
      {"projection",projection},{"origin",projection ? "ansi_projection_checked_in_sbcl" : "ansi_literal_checked_in_sbcl"},
      {"source",location(path,file.digest,body.line,test)}}));
}

J read_conformance(const Suite &files, std::map<std::string,Candidate> &rows) {
  auto scanned = object(), failed = array();
  for (const auto &[path,file] : files) {
    const Path member(path);
    if (!data_families.contains(member.parent_path().string()) || member.extension() != ".lsp") continue;
    auto &count = scanned[member.parent_path().string()];
    count = count.asUInt() + 1;
    auto direct = member.stem().string();
    std::ranges::transform(direct,direct.begin(),[](unsigned char ch){ return std::toupper(ch); });
    if (rows.contains(direct)) rows.at(direct).direct_files.insert(path);
    std::vector<Form> forms;
    try {
      forms = read_forms(file.text);
    } catch (const std::exception &error) {
      failed.append(object({{"member",path},{"sha256",file.digest},{"reason",error.what()}}));
      continue;
    }
    for (const auto &form : forms) {
      if (form.kind != Form::list || form.arguments.size() < 3) continue;
      const auto &args = form.arguments;
      const auto test = args[1].kind == Form::atom ? args[1].token : "top-level-form";
      suite_calls(form,path,file,test,rows);
      if (!named(args[0],"DEFTEST") || args.size() > 35) continue;
      auto expected = array();
      for (unsigned i = 3; i < args.size(); ++i) {
        const auto value = literal(args[i],true);
        if (!value) break;
        expected.append(*value);
      }
      if (expected.size() == args.size()-3)
        collect_cases(args[2],expected,{},path,file,test,rows);
    }
  }
  return object({{"files_by_family",scanned},{"unparsed_members",failed}});
}

J samples(std::string_view profile) {
  const auto list = [](std::initializer_list<J> values) { return object({{"list",array(values)}}); };
  const auto vector = [](std::initializer_list<J> values) { return object({{"vector",array(values)}}); };
  const auto bits = [](const char *s) { return object({{"bits",s}}); };
  const auto character = [](unsigned code) { return object({{"char",code}}); };
  const auto a = list({1,2,1,4}), b = list({3,1,5}), nested = list({list({9,8}),list({7,6}),list({5,4}),list({3,2}),list({1,0}),8,9,10,11,12});
  const auto letters = vector({1,2,3}), pair = object({{"pair",array({4,7})}});
  if (profile == "number" || profile == "number_predicate")
    return array({array({-7}),array({0}),array({9}),array({21}),array({object({{"ratio",array({-9,4})}})}),
        array({object({{"complex",array({3,4})}})})});
  if (profile == "numbers") return array({array({-7,3}),array({2,4}),array({8,2}),array({-5,-3}),
      array({7,7}),array({0,2}),array({9,-1}),array({-3,5,2})});
  if (profile == "power" || profile == "division") return array({array({17,5}),array({-17,5}),
      array({17,-5}),array({10,3}),array({6,2}),array({-5,-2}),array({18,-1})});
  if (profile == "index_number") return array({array({0,1}),array({1,1}),array({4,31}),array({4,7})});
  if (profile == "character") return array({array({character(65)}),array({character(122)}),array({character(57)}),
      array({character(32)}),array({character(9)}),array({character(10)}),array({0}),array({9}),array({65}),array({122})});
  if (profile == "characters") return array({array({character(65),character(97)}),array({character(97),character(98)}),
      array({character(98),character(97)}),array({character(66),character(66)}),array({character(97),character(65)})});
  if (profile == "string") return array({array({"aBc DeF"}),array({"alreadyUPPER"}),array({""}),array({"123."}),
      array({character(97)}),array({object({{"symbol","WORD"}})})});
  if (profile == "trim") return array({array({"ab","abhelloba"}),array({" "," value "}),array({"?","?b??"}),array({"","xyz"})});
  if (profile == "strings") return array({array({"Ab","aB"}),array({"house","horse"}),array({"aa","aa"}),
      array({"az","ac"}),array({"ab","abc"}),array({"z","a"}),array({"abcX","abcy"})});
  if (profile == "parse") return array({array({"-123"}),array({" 45 "}),array({"+9"}),array({"0"}),
      array({"abc",object({{"keyword","JUNK-ALLOWED"}}),true})});
  if (profile == "list") return array({array({a}),array({b}),array({nested}),array({pair}),array({J()}),
      array({list({8,9,10,11,12,13,14,15,16,17})})});
  if (profile == "index_list") return array({array({0,a}),array({1,a}),array({3,a}),array({2,b}),array({0,b})});
  if (profile == "construct") return array({array({1,2}),array({4,7}),array({a,b}),array({J(),b}),
      array({list({7,8}),a}),array({1,2,J()}),array({9,3,a})});
  if (profile == "length") return array({array({1}),array({4}),array({0}),array({5})});
  if (profile == "sequence") return array({array({a}),array({b}),array({letters}),array({"aabra"}),array({bits("11010")}),
      array({J()}),array({vector({2,3,2,4})})});
  if (profile == "array") return array({array({letters}),array({vector({2,3,4,5})}),array({"aabra"}),array({bits("11010")}),
      array({vector({})}),array({a})});
  if (profile == "access") return array({array({letters,0}),array({letters,1}),array({letters,5}),
      array({a,2}),array({b,1}),array({"abcdef",4}),array({"fg",0}),array({bits("0011"),0}),array({bits("0011"),3})});
  if (profile == "slice") return array({array({a,1}),array({b,0,2}),array({letters,0,1}),
      array({"aabba",2,4}),array({bits("11010"),1,4})});
  if (profile == "item_sequence") return array({array({1,a}),array({3,a}),array({9,b}),array({5,b}),
      array({character(97),"abba"}),array({character(120),"abba"}),array({3,letters}),
      array({1,list({pair,object({{"pair",array({1,8})}})})}),array({7,list({pair})})});
  if (profile == "search") return array({array({"ab","babba"}),array({"aba","abbba"}),array({"abc","abc"}),
      array({"x","abcx"}),array({list({1,2}),a}),array({b,a})});
  if (profile == "replace") return array({array({2,1,a}),array({7,3,b}),array({9,6,b}),array({5,3,letters})});
  if (profile == "bit_unary") return array({array({bits("0011")}),array({bits("1011")}),array({bits("0000")}),array({bits("1111")})});
  if (profile == "bit_binary") return array({array({bits("0011"),bits("0101")}),array({bits("1011"),bits("0001")}),
      array({bits("0000"),bits("1100")}),array({bits("1111"),bits("0000")}),array({bits("1101"),bits("1111")})});
  if (profile == "predicate") return array({array({J()}),array({true}),array({0}),array({-5}),array({"x"}),array({a}),
      array({letters}),array({bits("01")}),array({character(97)}),array({pair}),array({object({{"symbol","WORD"}})}),
      array({object({{"keyword","START"}})}),array({object({{"ratio",array({2,3})}})}),
      array({object({{"complex",array({2,3})}})})});
  if (profile == "equality") return array({array({a,a}),array({a,b}),array({1,1}),array({1,3}),
      array({"word","WORD"}),array({"abc","abc"}),array({letters,letters}),array({character(97),character(65)})});
  return array();
}

std::string operation_group(const std::string &name) {
  static const std::map<std::string,std::string> aliases{{"FIRST","CAR"},{"SECOND","CADR"},{"THIRD","CADDR"},
      {"FOURTH","CADDDR"},{"REST","CDR"},{"NOT","NULL"},{"ENDP","NULL"},{"LIST-LENGTH","LENGTH"},
      {"ARRAY-TOTAL-SIZE","LENGTH"},{"ARRAY-DIMENSION","LENGTH"},{"ROW-MAJOR-AREF","AREF"},{"SVREF","AREF"},
      {"BOTH-CASE-P","ALPHA-CHAR-P"},{"SIMPLE-STRING-P","STRINGP"},{"SIMPLE-BIT-VECTOR-P","BIT-VECTOR-P"},
      {"VECTORP","ARRAYP"},
      {"SCHAR","CHAR"},{"SBIT","BIT"},{"+","ADD"},{"-","SUBTRACT"},{"*","MULTIPLY"},{"/","DIVIDE"},
      {"=","NUMERIC-EQUAL"},{"/=","NUMERIC-NOT-EQUAL"},{"<","NUMERIC-LESS"},{"<=","NUMERIC-AT-MOST"},
      {">","NUMERIC-GREATER"},{">=","NUMERIC-AT-LEAST"},{"1+","INCREMENT"},{"1-","DECREMENT"}};
  const auto actual = aliases.contains(name) ? aliases.at(name) : name;
  auto key = lower(actual);
  for (auto &ch : key) {
    if (ch == '=') ch = 'e';
    else if (ch == '/') ch = 'n';
    else if (ch == '<') ch = 'l';
    else if (ch == '>') ch = 'g';
    else if (!(std::isalnum(static_cast<unsigned char>(ch)) || ch == '-')) ch = '_';
  }
  return "common_lisp." + key;
}

bool distinguishes(const J &cases) {
  if (cases.size() < 2) return false;
  std::set<std::string> outputs;
  for (const auto &w : cases) outputs.insert(dump(w["values"],false));
  if (outputs.size() < 2) return false;
  if (std::ranges::all_of(cases,[](const J &w){return w["values"] == w["arguments"] ||
      dump(w["values"],false) == dump(w["arguments"],false);})) return false;
  for (unsigned slot = 0; slot < cases[0]["arguments"].size(); ++slot)
    if (std::ranges::all_of(cases,[slot](const J &w) {
        return w["arguments"].size() > slot && w["values"].size() == 1 &&
            dump(w["arguments"][slot],false) == dump(w["values"][0],false);
      })) return false;
  return true;
}

J choose_roster(std::map<std::string,Candidate> &rows, const J &answers, const J &requests) {
  std::map<std::string,J> cases_by_name;
  std::map<std::string,unsigned> discrepancies;
  auto statuses = object();
  unsigned literal_attempts = 0, literal_accepts = 0, direct_joins = 0, anchored = 0, native = 0;
  for (const auto &request : requests) {
    const auto &answer = answers[request["id"].asString()];
    const auto name = request["name"].asString();
    const bool literal = request.isMember("expected");
    literal_attempts += literal;
    const auto &status = answer["status"];
    if (status != "observed") {
      const auto key = status.asString();
      statuses[key] = statuses[key].asUInt() + 1;
      continue;
    }
    if (literal) {
      const auto &values = answer["values"];
      const auto projection = request["projection"].asBool();
      const auto observed = projection && !values.empty() ? array({values[0]}) : values;
      if (dump(observed,false) != dump(request["expected"],false)) {
        ++discrepancies[name];
        statuses["ansi_expected_differs"] = statuses["ansi_expected_differs"].asUInt() + 1;
        continue;
      }
      ++literal_accepts;
    }
    auto &cases = cases_by_name[name];
    cases.append(object({{"id",request["id"]},{"arguments",request["arguments"]},{"values",answer["values"]},
        {"origin",request["origin"]},{"source",request["source"]}}));
    statuses["accepted_observation"] = statuses["accepted_observation"].asUInt() + 1;
  }
  auto declarations = array(), dispositions = object();
  std::set<std::string> kept, symbols;
  unsigned with_corroboration = 0, literal_only_groups = 0;
  for (auto &[name,row] : rows) {
    const auto group = operation_group(name);
    const auto &entry = static_cast<const J &>(row.registration);
    const auto pure = policies().contains(name);
    const auto has_binding = entry["exact_elf_export"].asBool();
    const auto &cases = cases_by_name[name];
    const auto observed = cases.isNull() ? array() : cases;
    const auto literal_count = std::ranges::count_if(observed, [](const J &w){return w["origin"] != "sbcl_variation";});
    anchored += !row.sources.empty();
    native += has_binding;
    direct_joins += !row.direct_files.empty();
    std::string status;
    if (!pure) status = "outside_reviewed_value_operation_profiles";
    else if (!has_binding) status = "no_exact_exported_native_symbol";
    else if (!entry["native_bridge_registration"].asBool()) status = "native_registration_outside_bridge_profile";
    else if (row.sources.empty()) status = "no_suite_call_site_in_data_families";
    else if (!distinguishes(observed)) status = "insufficient_or_identity_only_observation";
    else if (kept.contains(group) || symbols.contains(entry["symbol"].asString())) status = "known_alias_of_prepared_group";
    else {
      kept.insert(group);
      symbols.insert(entry["symbol"].asString());
      status = "prepared_independent_reference";
      with_corroboration += literal_count != 0;
      auto direct = array();
      for (const auto &w : observed)
        if (w["origin"] != "sbcl_variation") direct.append(w);
      literal_only_groups += distinguishes(direct);
    }
    dispositions[status] = dispositions[status].asUInt() + 1;
    auto out = object({{"name",name},{"registration",row.registration},{"operation_group",group},
        {"suite_direct_files",string_array(Strings(row.direct_files.begin(),row.direct_files.end()))},
        {"suite_call_sites",row.sources},{"suite_call_site_count",Json::UInt64(row.all_sites.size())},
        {"disposition",status},{"ansi_disagreements",discrepancies[name]},
        {"ansi_verified_cases",static_cast<unsigned>(literal_count)},{"cases",observed}});
    if (pure) {
      auto signatures = array();
      std::set<std::string> seen;
      for (const auto &w : observed) {
        auto types = array();
        for (const auto &arg : w["arguments"]) types.append(shape(arg));
        if (seen.insert(dump(types,false)).second) signatures.append(types);
      }
      const auto &rule = policies().at(name);
      unsigned min_arity = 12, max_arity = 0;
      for (const auto &w : observed) {
        min_arity = std::min(min_arity,w["arguments"].size());
        max_arity = std::max(max_arity,w["arguments"].size());
      }
      auto arity = object({{"minimum",observed.empty() ? 0 : min_arity},{"maximum",max_arity}});
      out["meaning"] = object({{"standard_name","COMMON-LISP:" + name},{"profile",rule.profile},{"description",rule.meaning},
          {"confidence",literal_count ? "ansi_cases_checked_in_independent_runtime" : "suite_call_site_and_independent_typed_variations"},
          {"unknowns",array({"target_behavior","catalog_novelty","unprobed_standard_domains"})}});
      out["domain"] = object({{"kind","finite_witnesses"},{"arity",arity},{"argument_shapes",signatures},
          {"bound","Use the evidence case arguments only until an execution domain is reviewed"}});
      out["effects"] = array({"bounded_value_only","no_callable_designators","fresh_inputs"});
    }
    declarations.append(out);
  }
  return object({{"declarations",declarations},{"dispositions",dispositions},{"oracle_outcomes",statuses},
      {"counts",object({{"registrations",Json::UInt64(rows.size())},{"native_elf_exports",native},
          {"direct_filename_joins",direct_joins},{"suite_call_site_joins",anchored},
          {"prepared_distinct_groups",Json::UInt64(kept.size())},{"oracle_attempts",requests.size()},
          {"prepared_with_ansi_agreement",with_corroboration},{"discriminating_ansi_only_groups",literal_only_groups},
          {"ansi_literal_attempts",literal_attempts},{"ansi_literal_matches",literal_accepts},
          {"target_attempts",0},{"qualified",0}})}});
}

J make_requests(std::map<std::string,Candidate> &rows, const J &provider) {
  auto requests = array();
  for (auto &[name,row] : rows) {
    if (!policies().contains(name) || !row.registration["exact_elf_export"].asBool() || row.sources.empty()) continue;
    const auto source = provider["archive"]["artifact"]["sha256"];
    const auto &rule = policies().at(name);
    const auto append_request = [&](J request) {
      request["id"] = sha(dump(array({"unllm.standard-program-case/1",source,name,request["arguments"]}),false));
      request["name"] = name;
      requests.append(request);
    };
    for (const auto &test : row.literals) append_request(test);
    for (const auto &probe : samples(rule.profile)) {
      if (!accepts(rule,row.registration,probe) ||
          !row.signatures.insert(dump(probe,false)).second) continue;
      append_request(object({{"arguments",probe},{"origin","sbcl_variation"},{"source",row.sources[0]}}));
    }
  }
  return requests;
}
}

bool standard_registration_profile(const Archive &archive) {
  return archive.contains(registry_member) && archive.contains(test_recipe_member) &&
      archive.contains("src/h/external.h");
}

J standard_program_parts(const Release &provider, Cache &cache, const J &screen, const J &plan, const Path &work) {
  const auto &settings = plan["standard_program"];
  check(settings["schema"] == "unllm.standard-program-reference-policy/1", "Standard source needs a pinned policy");
  verify_pin(settings["transport"],1);
  Suite files;
  const auto suite = upstream_suite(provider,cache,settings["suite"],files);
  J elf;
  auto rows = registry(provider,cache,elf);
  auto conformance = read_conformance(files,rows);
  const auto reference = find_oracle(provider,cache,screen,plan["arch_keyring"]);
  const auto requests = make_requests(rows,provider.proof);
  publish(work/"requests.json",requests);
  J oracle_receipt;
  const auto answers = observe(reference.binary,reference.core,reference.proof["host_libraries"],work,requests,oracle_receipt);
  auto result = choose_roster(rows,answers,requests);
  result["schema"] = "unllm.standard-program-reference/1";
  result["transport"] = "unllm_standard_file_1";
  result["transport_evidence"] = settings["transport"];
  result["provider"] = provider.proof;
  result["provider_native_binary"] = elf;
  result["suite"] = suite;
  result["oracle"] = reference.proof;
  result["suite_readback"] = conformance;
  result["oracle_batches"] = oracle_receipt;
  result["requests"] = pin(work/"requests.json");
  publish(work/"standard-reference.json",result);
  const auto reference_pin = pin(work/"standard-reference.json");
  const auto &proof = provider.proof;
  const auto native_input = object({{"schema","unllm.standard-native-build/1"},{"reference",reference_pin},
      {"package",proof["binary"]["artifact"]},{"source",proof["archive"]["artifact"]},
      {"recipe",proof["recipe"]["artifact"]},{"keyring",proof["keyring"]},{"signature",proof["signature"]}});
  publish(work/"standard-native-build.json",native_input);
  auto entry = object({{"kind","standard_program_reference"},{"package",provider.proof["release"]["package_base"]},
      {"transport","unllm_standard_file_1"},{"reference",reference_pin},{"target_attempts",0}});
  publish(work/"standard-program-intake.json",entry);
  return object({{"profile","signed_standard_program_reference/1"},{"manifest",reference_pin},
      {"reference_intake",pin(work/"standard-program-intake.json")},{"mine_corpus_source",entry},
      {"native_build_input",pin(work/"standard-native-build.json")},{"counts",result["counts"]},
      {"provider_runtime_status","requires separately reviewed native file bridge and scored authority"}});
}
}
