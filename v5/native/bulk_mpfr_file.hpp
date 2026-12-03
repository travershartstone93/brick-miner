#pragma once
// Included in the ordinary emitted provider to keep its lifetime and guards local.

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>
#include <dlfcn.h>
#include <mpfr.h>
#include <tuple>
#include <type_traits>

namespace brick_miner::bulk_mpfr {
enum class Domain { dyadic, signed_word, unsigned_word };
struct Guards { int divisor; int binary_exponent; };
struct Operand { long significand; int exponent; };

template<class Fn>
Fn resolve(QLibrary &library,const char *origin,const char *name) {
  const auto symbol = library.resolve(name);
  Dl_info loaded{};
  if (!symbol || !dladdr(reinterpret_cast<const void *>(symbol),&loaded) ||
      QFileInfo(QString::fromUtf8(loaded.dli_fname)).canonicalFilePath() != QString::fromUtf8(origin))
    throw std::runtime_error("MPFR callable resolved outside its pinned ELF");
  return reinterpret_cast<Fn>(symbol);
}

inline void dependency(const char *path,const char *pin) {
  QFile file(QString::fromUtf8(path));
  QCryptographicHash hash(QCryptographicHash::Sha256);
  if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file) || hash.result().toHex() != pin)
    throw std::runtime_error("MPFR GMP dependency digest differs");
  const auto handle = dlopen("libgmp.so.10",RTLD_NOW | RTLD_NOLOAD);
  if (!handle)
    throw std::runtime_error("MPFR did not load GMP");
  const auto symbol = dlsym(handle,"__gmpz_init");
  Dl_info loaded{};
  const bool exact = symbol && dladdr(symbol,&loaded) &&
      QFileInfo(QString::fromUtf8(loaded.dli_fname)).canonicalFilePath() == QString::fromUtf8(path);
  dlclose(handle);
  if (!exact)
    throw std::runtime_error("MPFR resolved a different GMP dependency");
}

struct Api {
  decltype(&mpfr_init2) init;
  decltype(&mpfr_clear) clear;
  decltype(&mpfr_set_si_2exp) set;
  decltype(&mpfr_number_p) finite;
  decltype(&mpfr_get_d_2exp) parts;
  decltype(&mpfr_flags_save) flags;
  decltype(&mpfr_flags_restore) restore;
};

class ScopedFlags {
  const Api &api;
  const mpfr_flags_t saved;

public:
  explicit ScopedFlags(const Api &functions) : api(functions), saved(api.flags()) {}
  ScopedFlags(const ScopedFlags &) = delete;
  ScopedFlags &operator=(const ScopedFlags &) = delete;
  ~ScopedFlags() { api.restore(saved,MPFR_FLAGS_ALL); }
};

class Cells {
  const Api &api;
  std::array<__mpfr_struct,5> cells{};
  unsigned live = 0;

public:
  explicit Cells(const Api &functions) : api(functions) {}
  Cells(const Cells &) = delete;
  Cells &operator=(const Cells &) = delete;
  ~Cells() {
    while (live)
      api.clear(&cells[--live]);
  }
  mpfr_ptr create(mpfr_prec_t precision) {
    auto *cell = &cells.at(live);
    api.init(cell,precision);
    ++live;
    return cell;
  }
};

inline mpfr_rnd_t rounding(const QString &name) {
  if (name == "MPFR_RNDN") return MPFR_RNDN;
  if (name == "MPFR_RNDZ") return MPFR_RNDZ;
  if (name == "MPFR_RNDU") return MPFR_RNDU;
  if (name == "MPFR_RNDD") return MPFR_RNDD;
  if (name == "MPFR_RNDA") return MPFR_RNDA;
  throw std::invalid_argument("unsupported_rounding");
}

inline Operand operand(const QJsonValue &value,Domain domain) {
  const auto entry = value.toObject();
  const auto text = entry.value("significand").toString().toStdString();
  const auto exponent = entry.value("exponent");
  const int power = exponent.toInt();
  if (entry.size() != 2 || !entry.value("significand").isString() || !exponent.isDouble() ||
      exponent.toDouble() != power)
    throw std::invalid_argument("expected_binary_rational");
  long significand{};
  const auto [end,error] = std::from_chars(text.data(),text.data()+text.size(),significand);
  if (error != std::errc{} || end != text.data()+text.size() ||
      std::to_string(significand) != text || significand < -(1L<<20) || significand > (1L<<20))
    throw std::invalid_argument("significand_out_of_domain");
  if (domain != Domain::dyadic && (power != 0 || (domain == Domain::unsigned_word && significand < 0)))
    throw std::invalid_argument("integer_operand_out_of_domain");
  if (power < -16 || power > 16)
    throw std::invalid_argument("binary_exponent_out_of_domain");
  return {significand,power};
}

template<class T> struct Argument { using type = T; };

template<std::size_t N,class... Args>
QJsonObject call(int (*function)(mpfr_ptr,Args...),const Api &api,const std::array<Operand,N> &operands,
                 int precision,mpfr_rnd_t rounding_mode) {
  static_assert(sizeof...(Args) == N+1 && sizeof(long) == 8);
  ScopedFlags flags(api);
  Cells cells(api);
  auto *result = cells.create(precision);
  unsigned cursor = 0;
  auto convert = [&](auto type) -> typename decltype(type)::type {
    using T = typename decltype(type)::type;
    if constexpr (std::is_same_v<T,mpfr_rnd_t>) {
      return rounding_mode;
    } else {
      const auto value = operands.at(cursor++);
      if constexpr (std::is_same_v<T,mpfr_srcptr>) {
        auto *cell = cells.create(64);
        if (api.set(cell,value.significand,value.exponent,MPFR_RNDN) != 0)
          throw std::runtime_error("MPFR input failed exact initialization");
        return cell;
      } else {
        static_assert(std::is_same_v<T,long> || std::is_same_v<T,unsigned long>);
        return static_cast<T>(value.significand);
      }
    }
  };
  // List initialization sequences the independently initialized inputs in ABI order.
  const std::tuple<Args...> args{convert(Argument<Args>{})...};
  const auto ternary = std::apply([&](auto... inputs){ return function(result,inputs...); },args);
  if (!api.finite(result))
    throw std::runtime_error("MPFR left the finite result projection");
  long exponent{};
  const double fraction = api.parts(&exponent,result,MPFR_RNDN);
  // A <=32-bit result has an exact double mantissa, even when its value is large.
  const auto mantissa = std::ldexp(fraction,32);
  if (!std::isfinite(mantissa) || std::abs(mantissa) > 4294967296.0 || std::trunc(mantissa) != mantissa ||
      exponent < -256 || exponent > 256)
    throw std::runtime_error("MPFR result did not fit its exact dyadic projection");
  long value = static_cast<long>(mantissa);
  exponent = value ? exponent-32 : 0;
  while (value && value % 2 == 0) {
    value /= 2;
    ++exponent;
  }
  return QJsonObject{{"value",QJsonObject{{"significand",QString::number(qlonglong(value))},{"exponent",int(exponent)}}},
                     {"ternary_direction",(ternary > 0) - (ternary < 0)}};
}

template<class Fn,std::size_t N>
void file(const char *input,const char *output,const char *path,const char *pin,const char *symbol,
          const char *gmp_path,const char *gmp_pin,const std::array<Domain,N> &domains,Guards guards) {
  const auto raw = bulk::read<512>(input);
  QJsonParseError error;
  const auto document = QJsonDocument::fromJson(QByteArray::fromStdString(raw),&error);
  if (error.error != QJsonParseError::NoError || !document.isObject() || raw.find('\0') != raw.npos)
    throw std::invalid_argument("expected_mpfr_request");
  const auto request = document.object();
  const auto precision = request.value("precision");
  const int bits = precision.toInt();
  if (!precision.isDouble() || precision.toDouble() != bits || bits < 2 || bits > 32)
    throw std::invalid_argument("precision_out_of_domain");
  const auto mode = rounding(request.value("rounding").toString());
  const auto args = request.value("operands").toArray();
  if (!request.value("operands").isArray() || args.size() != qsizetype(N))
    throw std::invalid_argument("operand_arity_mismatch");
  if (request.size() != 3)
    throw std::invalid_argument("expected_mpfr_request");
  std::array<Operand,N> operands;
  for (std::size_t i=0;i<N;++i)
    operands[i] = operand(args[qsizetype(i)],domains[i]);
  if (guards.divisor >= 0 && operands.at(guards.divisor).significand == 0)
    throw std::invalid_argument("non_finite_exact_result");
  if (guards.binary_exponent >= 0) {
    const auto word = operands.at(guards.binary_exponent);
    if (word.exponent != 0 || word.significand < -16 || word.significand > 16)
      throw std::invalid_argument("binary_exponent_out_of_domain");
  }

  QLibrary library;
  (void)bulk::checked_symbol<Fn>(library,path,pin,symbol);
  const auto function = resolve<Fn>(library,path,symbol);
  dependency(gmp_path,gmp_pin);
  const auto tls = resolve<decltype(&mpfr_buildopt_tls_p)>(library,path,"mpfr_buildopt_tls_p");
  const auto emin = resolve<decltype(&mpfr_get_emin)>(library,path,"mpfr_get_emin");
  const auto emax = resolve<decltype(&mpfr_get_emax)>(library,path,"mpfr_get_emax");
  if (!tls() || emin() > -256 || emax() < 256)
    throw std::runtime_error("MPFR requires a thread-local wide exponent environment");
  const Api api{resolve<decltype(&mpfr_init2)>(library,path,"mpfr_init2"),
                resolve<decltype(&mpfr_clear)>(library,path,"mpfr_clear"),
                resolve<decltype(&mpfr_set_si_2exp)>(library,path,"mpfr_set_si_2exp"),
                resolve<decltype(&mpfr_number_p)>(library,path,"mpfr_number_p"),
                resolve<decltype(&mpfr_get_d_2exp)>(library,path,"mpfr_get_d_2exp"),
                resolve<decltype(&mpfr_flags_save)>(library,path,"mpfr_flags_save"),
                resolve<decltype(&mpfr_flags_restore)>(library,path,"mpfr_flags_restore")};
  const auto result = call(function,api,operands,bits,mode);
  bulk::output_json(output,QJsonDocument(result).toJson(QJsonDocument::Compact).toStdString()+"\n");
}
} // namespace brick_miner::bulk_mpfr
