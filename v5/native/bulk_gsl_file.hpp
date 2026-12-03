#include <link.h>
#include <mutex>
#include <tuple>
#include <vector>

namespace brick_miner::bulk_gsl {
using bulk_native::require;

struct LibraryPin { const char *path, *digest; };
using ErrorHandler = void(const char *,const char *,int,int);

template<std::size_t N>
void verified_closure(const std::array<LibraryPin,N> &pins) {
  std::vector<QString> loaded;
  dl_iterate_phdr([](dl_phdr_info *entry,std::size_t,void *output) {
    if (*entry->dlpi_name)
      static_cast<std::vector<QString> *>(output)->push_back(
          QFileInfo(QString::fromUtf8(entry->dlpi_name)).canonicalFilePath());
    return 0;
  },&loaded);
  for (const auto &pin : pins) {
    require(std::find(loaded.begin(),loaded.end(),QString::fromUtf8(pin.path))!=loaded.end(),
            "gsl_signed_dependency_not_loaded");
    QFile file(QString::fromUtf8(pin.path));
    QCryptographicHash hash(QCryptographicHash::Sha256);
    require(file.open(QIODevice::ReadOnly) && hash.addData(&file) && hash.result().toHex()==pin.digest,
            "gsl_signed_dependency_changed");
  }
}

class ErrorScope {
  using Set = ErrorHandler *(*)(ErrorHandler *);
  Set restore_;
  ErrorHandler *previous_;

public:
  ErrorScope(QLibrary &library,const LibraryPin &gsl)
      : restore_(bulk_native::checked_function<Set>(library,gsl.path,gsl.digest,"gsl_set_error_handler")),
        previous_(bulk_native::checked_function<ErrorHandler *(*)()>(
            library,gsl.path,gsl.digest,"gsl_set_error_handler_off")()) {}
  ErrorScope(const ErrorScope &) = delete;
  ErrorScope &operator=(const ErrorScope &) = delete;
  ~ErrorScope() { restore_(previous_); }
};

inline std::mutex handler_lock;

inline std::uint64_t encoded(const QJsonValue &value) {
  const auto text=value.toString().toLatin1();
  require(value.isString() && text.size()==16 &&
          std::all_of(text.cbegin(),text.cend(),bulk_native::lower_hex),"gsl_expected_exact_binary64_hex");
  std::uint64_t bits{};
  const auto result=std::from_chars(text.constData(),text.constData()+text.size(),bits,16);
  require(result.ec==std::errc{},"gsl_expected_exact_binary64_hex");
  return bits;
}

inline double finite_double(const QJsonValue &value) {
  const auto bits=encoded(value);
  double number;
  std::memcpy(&number,&bits,sizeof(number));
  require(std::isfinite(number) && std::abs(number)<=1e6,"gsl_binary64_outside_bound");
  return number;
}

template<class T>
T integer(const QJsonValue &value) {
  constexpr auto least=std::numeric_limits<T>::min(), greatest=std::numeric_limits<T>::max();
  const double number=value.toDouble(std::numeric_limits<double>::quiet_NaN());
  require(value.isDouble() && std::isfinite(number) && std::trunc(number)==number &&
          number>=least && number<=greatest,"gsl_integer_outside_exact_type");
  return static_cast<T>(number);
}

inline QString bit_string(double value) {
  require(std::isfinite(value),"gsl_result_not_finite");
  std::uint64_t bits;
  std::memcpy(&bits,&value,sizeof(bits));
  return QString::number(qulonglong(bits),16).rightJustified(16,'0');
}

// The signed header supplies gsl_sf_result and its exact C layout.
template<class Fn,class Arguments>
double invoke(Fn fn,const Arguments &args) {
  return std::apply([&](auto... values) -> double {
    if constexpr (std::is_invocable_r_v<int,Fn,decltype(values)...,gsl_sf_result *>) {
      gsl_sf_result result{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::quiet_NaN()};
      const int status=fn(values...,&result);
      require(status==0 && std::isfinite(result.val) && std::isfinite(result.err) && result.err>=0,
              "gsl_successful_initialized_result_required");
      return result.val;
    } else {
      return fn(values...);
    }
  },args);
}

template<class Fn,class Decode,std::size_t N>
void file(const char *input,const char *output,const char *symbol,const LibraryPin &gsl,
          const std::array<LibraryPin,N> &closure,const char *domain,const Decode &decode) {
  const auto raw=bulk::read<64*1024>(input);
  QJsonParseError error;
  const auto document=QJsonDocument::fromJson(QByteArray::fromStdString(raw),&error);
  require(raw.find('\0')==raw.npos && error.error==QJsonParseError::NoError && document.isArray(),
          "gsl_expected_json_batch");
  const auto rows=document.array();
  require(!rows.empty() && rows.size()<=64,"gsl_batch_outside_bound");
  const auto admitted=QJsonDocument::fromJson(QByteArray(domain)).array();
  std::vector<decltype(decode(QJsonArray{}))> calls;
  for (const auto &row : rows) {
    require(row.isArray() && admitted.contains(row),"gsl_tuple_outside_reviewed_domain");
    calls.push_back(decode(row.toArray()));
  }
  const bulk_native::Environment environment;
  QLibrary library;
  const auto fn=bulk_native::checked_function<Fn>(library,gsl.path,gsl.digest,symbol);
  verified_closure(closure);
  const std::lock_guard<std::mutex> guard(handler_lock);
  const ErrorScope handler(library,gsl);
  QJsonArray answers;
  for (const auto &args : calls)
    answers.append(bit_string(invoke(fn,args)));
  bulk::output_json(output,QJsonDocument(answers).toJson(QJsonDocument::Compact).toStdString()+"\n");
}
} // namespace brick_miner::bulk_gsl
