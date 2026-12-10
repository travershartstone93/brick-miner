#include "relational_math.hpp"
#include <bit>
#include <cctype>
#include <cmath>
#include <limits>
#include <optional>

#if __has_include(<mpfr.h>)
#include <mpfr.h>
#endif

namespace v5 {
namespace {
struct Law {
  const char *meaning;
  const char *symbol;
  const char *group;
  unsigned arity = 1;
  bool degrees = false;
};

// A grammar for elementary real-valued functions. The operator comes from
// the signed mathematical description, not the SQL name or its aliases.
std::optional<Law> parse_law(std::string_view meaning) {
  std::string lowercase(meaning);
  std::ranges::transform(lowercase,lowercase.begin(),[](unsigned char c) { return std::tolower(c); });
  meaning=lowercase;
  for (const std::string_view prefix : {"computes ","compute ","returns ","return ","applies "})
    if (meaning.starts_with(prefix)) {
      meaning.remove_prefix(prefix.size());
      break;
    }
  if (meaning.starts_with("the ")) meaning.remove_prefix(4);
  if (meaning.ends_with('.')) meaning.remove_suffix(1);
  for (const std::string_view suffix : {", where x is given in radians"," of x"," to x"})
    if (meaning.ends_with(suffix)) meaning.remove_suffix(suffix.size());
  static constexpr Law laws[] = {
      {"sin","mpfr_sin","sin"}, {"sine","mpfr_sin","sin"},
      {"cos","mpfr_cos","cos"}, {"cosine","mpfr_cos","cos"},
      {"tan","mpfr_tan","tan"}, {"tangent","mpfr_tan","tan"},
      {"cotangent","mpfr_cot","cot"},
      {"arcsine","mpfr_asin","asin"}, {"arccosine","mpfr_acos","acos"},
      {"arctangent","mpfr_atan","atan"}, {"arctangent (y, x)","mpfr_atan2","atan2",2},
      {"arctangent of y/x, but the signs of both arguments are used to determine the quadrant","mpfr_atan2","atan2",2},
      {"hyperbolic sin","mpfr_sinh","sinh"}, {"hyperbolic sine","mpfr_sinh","sinh"},
      {"hyperbolic cos","mpfr_cosh","cosh"}, {"hyperbolic cosine","mpfr_cosh","cosh"},
      {"hyperbolic tan","mpfr_tanh","tanh"}, {"hyperbolic tangent","mpfr_tanh","tanh"},
      {"inverse hyperbolic sine","mpfr_asinh","asinh"},
      {"inverse hyperbolic cosine","mpfr_acosh","acosh"},
      {"inverse hyperbolic tangent","mpfr_atanh","atanh"},
      {"sine, degrees","mpfr_sinu","sin_degrees",1,true},
      {"cosine, degrees","mpfr_cosu","cos_degrees",1,true},
      {"tangent, degrees","mpfr_tanu","tan_degrees",1,true},
      {"arcsine, degrees","mpfr_asinu","asin_degrees",1,true},
      {"arccosine, degrees","mpfr_acosu","acos_degrees",1,true},
      {"arctangent, degrees","mpfr_atanu","atan_degrees",1,true},
      {"square root","mpfr_sqrt","sqrt"}, {"nonnegative square root","mpfr_sqrt","sqrt"},
      {"cube root","mpfr_cbrt","cbrt"},
      {"e to the power of x","mpfr_exp","exp"},
      {"e (the base of natural logarithms) raised to the power x","mpfr_exp","exp"},
      {"natural exponential (e^x)","mpfr_exp","exp"},
      {"natural logarithm","mpfr_log","log_e"},
      {"base 10 logarithm","mpfr_log10","log_10"}, {"10-log","mpfr_log10","log_10"},
      {"base-10 logarithm","mpfr_log10","log_10"},
      {"base 2 logarithm","mpfr_log2","log_2"}, {"2-log","mpfr_log2","log_2"},
      {"base-2 logarithm","mpfr_log2","log_2"},
      {"log of the gamma function","mpfr_lngamma","positive_log_gamma"},
      {"interpolation of (x-1) factorial (so decimal inputs are allowed)","mpfr_gamma","positive_gamma"},
      {"gamma function","mpfr_gamma","positive_gamma"},
  };
  for (const auto &law : laws)
    if (meaning == law.meaning) return law;
  return {};
}

bool in_domain(const Law &law, const J &args) {
  if (!args.isArray() || args.size() != law.arity ||
      !std::ranges::all_of(args, [](const auto &x) {
        if (!x.isNumeric()) return false;
        const auto value=x.asDouble();
        return (value==0 || std::isnormal(value)) && std::abs(value)<=16;
      })) return false;
  const auto x=args[0u].asDouble();
  const std::string_view group=law.group;
  if (group == "sqrt") return x >= 0;
  if (group.starts_with("log_") || group.starts_with("positive_")) return x > 0;
  if (group.starts_with("asin") && group != "asinh") return std::abs(x) <= 1;
  if (group.starts_with("acos") && group != "acosh") return std::abs(x) <= 1;
  if (group == "acosh") return x >= 1;
  if (group == "atanh") return std::abs(x) < 1;
  if (group == "cot") return x != 0;
  if (group == "atan2") return x != 0 || args[1u].asDouble() != 0;
  return true;
}

bool within_two_ulps(double reference, double observed) {
  if (reference == observed) return true;
  if (!std::isfinite(observed) || reference == 0 || std::signbit(reference) != std::signbit(observed))
    return false;
  const auto a=std::bit_cast<std::uint64_t>(reference), b=std::bit_cast<std::uint64_t>(observed);
  return (a>b ? a-b : b-a) <= 2;
}

std::string group_name(const Law &law) { return std::string("bounded_real_")+law.group; }

#if __has_include(<mpfr.h>)
template<class Function>
Function resolve(QLibrary &library,const char *symbol) {
  const auto address=library.resolve(symbol);
  check(address!=nullptr,std::string("Missing signed MPFR reference symbol: ")+symbol);
  return reinterpret_cast<Function>(address);
}

class Real {
public:
  Real(QLibrary &lib)
      : clear_(resolve<decltype(&mpfr_clear)>(lib,"mpfr_clear")) {
    resolve<decltype(&mpfr_init2)>(lib,"mpfr_init2")(value_,53);
  }
  Real(const Real &)=delete;
  ~Real() { clear_(value_); }
  mpfr_ptr get() { return value_; }

private:
  mpfr_t value_;
  decltype(&mpfr_clear) clear_;
};
#endif
} // namespace

std::string RelationalMath::semantic_group(std::string_view meaning) {
  const auto law=parse_law(meaning);
  return law ? group_name(*law) : std::string{};
}

RelationalMath::RelationalMath(const Path &library)
    : library_(QString::fromStdString(library.string())) {
#if __has_include(<mpfr.h>)
  check(library_.load(), "Cannot load the pinned MPFR reference library");
#else
  (void)library;
  throw std::runtime_error("The independent math profile requires the MPFR development header");
#endif
}

J RelationalMath::compare(const J &types,const J &result,std::string_view meaning,
                          const J &arguments,const J &observed) {
  if ((result!="DOUBLE" && result!="float8") ||
      !types.isArray() || types.size()!=arguments.size() ||
      !std::ranges::all_of(types,[&](const auto &type){ return type==result; })) return {};
  const auto law=parse_law(meaning);
  if (!law || !in_domain(*law,arguments)) return {};
#if __has_include(<mpfr.h>)
  Real x(library_), output(library_);
  constexpr auto nearest=MPFR_RNDN;
  const auto set=resolve<decltype(&mpfr_set_d)>(library_,"mpfr_set_d");
  set(x.get(),arguments[0u].asDouble(),nearest);
  if (law->arity==2) {
    Real y(library_);
    set(y.get(),arguments[1u].asDouble(),nearest);
    resolve<decltype(&mpfr_atan2)>(library_,law->symbol)(output.get(),x.get(),y.get(),nearest);
  } else if (law->degrees) {
    resolve<decltype(&mpfr_sinu)>(library_,law->symbol)(output.get(),x.get(),360,nearest);
  } else {
    resolve<decltype(&mpfr_sin)>(library_,law->symbol)(output.get(),x.get(),nearest);
  }
  const auto expected=resolve<decltype(&mpfr_get_d)>(library_,"mpfr_get_d")(output.get(),nearest);
  if (!std::isfinite(expected) || (expected!=0 && !std::isnormal(expected)) ||
      std::abs(expected)>9007199254740991.0) return {};
  return object({{"rule","mpfr_binary64_elementary"},{"value",expected},
      {"agrees",observed.isNumeric() && within_two_ulps(expected,observed.asDouble())},
      {"semantic_group",group_name(*law)}});
#else
  (void)observed;
  return {};
#endif
}

} // namespace v5
