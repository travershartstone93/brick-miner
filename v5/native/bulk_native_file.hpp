#pragma once

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstring>
#include <dlfcn.h>
#include <limits>
#include <locale.h>
#include <type_traits>

namespace brick_miner::bulk_native {
constexpr int byte_limit = 4096;

inline void require(bool condition,const char *message) {
  if (!condition)
    throw std::invalid_argument(message);
}

class Environment {
  int saved_errno = errno;
  locale_t locale = newlocale(LC_ALL_MASK,"C",nullptr), previous{};
  fenv_t floating{};

public:
  Environment() {
    require(locale != nullptr,"cannot_create_c_locale");
    previous = uselocale(locale);
    if (!previous || feholdexcept(&floating)!=0) {
      if (previous)
        uselocale(previous);
      freelocale(locale);
      errno = saved_errno;
      throw std::runtime_error("cannot_save_native_environment");
    }
    if (fesetround(FE_TONEAREST)!=0) {
      restore();
      throw std::runtime_error("cannot_set_nearest_rounding");
    }
  }
  Environment(const Environment &) = delete;
  Environment &operator=(const Environment &) = delete;
  ~Environment() { restore(); }

private:
  void restore() noexcept {
    fesetenv(&floating);
    uselocale(previous);
    freelocale(locale);
    errno = saved_errno;
  }
};

template<class Fn>
Fn checked_function(QLibrary &library,const char *path,const char *digest,const char *symbol) {
  const auto entry = bulk::checked_symbol<Fn>(library,path,digest,symbol);
  Dl_info found{};
  if (!dladdr(reinterpret_cast<const void *>(entry),&found) ||
      QFileInfo(QString::fromUtf8(found.dli_fname)).canonicalFilePath() != QString::fromUtf8(path))
    throw std::runtime_error("native_callable_origin_changed");
  return entry;
}

inline QJsonArray tuple(const QJsonValue &value,int size) {
  require(value.isArray() && value.toArray().size()==size,"wrong_native_argument_arity");
  return value.toArray();
}

inline int integer(const QJsonValue &value,int least,int most) {
  const auto n = value.toInt();
  require(value.isDouble() && value.toDouble()==n && n>=least && n<=most,"native_integer_outside_domain");
  return n;
}

struct Buffer {
  QByteArray storage;
  int size;
};

inline bool lower_hex(char c) {
  return (c>='0' && c<='9') || (c>='a' && c<='f');
}

inline Buffer bytes_of(const QJsonValue &value,bool terminated) {
  const auto text = value.toString().toLatin1();
  require(value.isString() && text.size()<=2*byte_limit && text.size()%2==0 &&
          std::all_of(text.begin(),text.end(),lower_hex),"expected_bounded_lowercase_octets");
  auto bytes = QByteArray::fromHex(text);
  const auto size = int(bytes.size());
  if (terminated)
    require(size!=0 && bytes.back()=='\0',"expected_terminated_octets");
  if (size==0)
    bytes.append('\0');
  return {std::move(bytes),size};
}

inline int offset(const void *found,const char *base,int size) {
  if (!found)
    return -1;
  for (int i=0;i<=size;++i)
    if (found==base+i)
      return i;
  throw std::runtime_error("native_pointer_outside_buffer");
}

inline int sign(int value) { return (value>0)-(value<0); }

template<class Fn>
QJsonValue ascii(Fn fn,const QJsonValue &value,bool logical) {
  const auto a = tuple(value,1);
  const auto n = integer(a[0],0,127);
  if (!fn)
    return {};
  const auto result = fn(n);
  return logical ? int(result!=0) : result;
}

template<class R,class T>
QJsonValue bits(R (*fn)(T),const QJsonValue &value,bool) {
  static_assert(std::is_unsigned_v<T>);
  const auto a = tuple(value,1);
  const auto text = a[0].toString().toStdString();
  T n{};
  const auto [end,error] = std::from_chars(text.data(),text.data()+text.size(),n);
  require(error==std::errc{} && end==text.data()+text.size() && std::to_string(n)==text,"bit_word_outside_domain");
  if (!fn)
    return {};
  return QString::number(qulonglong(fn(n)));
}

inline double binary64(const QJsonValue &value) {
  static_assert(sizeof(double)==sizeof(std::uint64_t) && std::numeric_limits<double>::is_iec559);
  const auto hex = value.toString().toStdString();
  require(hex.size()==16 && std::all_of(hex.begin(),hex.end(),lower_hex),"expected_hex_binary64");
  std::uint64_t bits{};
  const auto [end,error] = std::from_chars(hex.data(),hex.data()+hex.size(),bits,16);
  require(error==std::errc{} && end==hex.data()+hex.size(),"invalid_binary64");
  double number;
  std::memcpy(&number,&bits,sizeof(number));
  require(number==0.0 || std::isnormal(number),"binary64_outside_finite_normal_domain");
  return number;
}

template<class T> struct Argument { using type=T; };

template<class... Args>
QJsonValue math(double (*fn)(Args...),const QJsonValue &value,bool) {
  const auto a = tuple(value,sizeof...(Args));
  int next = 0;
  auto operand = [&](auto tag) -> typename decltype(tag)::type {
    using T = typename decltype(tag)::type;
    if constexpr (std::is_same_v<T,int>)
      return integer(a[next++],-4096,4096);
    else {
      static_assert(std::is_same_v<T,double>);
      return binary64(a[next++]);
    }
  };
  const std::tuple<Args...> inputs{operand(Argument<Args>{})...};
  if (!fn)
    return {};
  const auto result = std::apply(fn,inputs);
  if (result!=0.0 && !std::isnormal(result))
    throw std::runtime_error("native_result_outside_finite_normal_domain");
  std::uint64_t bits;
  std::memcpy(&bits,&result,sizeof(bits));
  return QString::number(qulonglong(bits),16).rightJustified(16,'0');
}

template<class P,class... Length>
QJsonValue byte(int (*fn)(P,P,Length...),const QJsonValue &value,bool folded) {
  static_assert(sizeof...(Length)<=1);
  constexpr bool strings = std::is_same_v<P,const char *>;
  const auto a = tuple(value,2+sizeof...(Length));
  const auto left = bytes_of(a[0],strings), right = bytes_of(a[1],strings);
  if (folded)
    for (const auto *buf : {&left,&right}) {
      const auto *end = buf->storage.constData()+std::strlen(buf->storage.constData());
      require(std::all_of(buf->storage.constData(),end,[](unsigned char c){return c<=127;}),"fold_requires_ascii");
    }
  if constexpr (sizeof...(Length)==1) {
    const auto limit = strings ? byte_limit : std::min(left.size,right.size);
    const auto n = integer(a[2],0,limit);
    if (fn)
      return sign(fn(left.storage.constData(),right.storage.constData(),n));
  } else if (fn) {
    return sign(fn(left.storage.constData(),right.storage.constData()));
  }
  return {};
}

template<class R>
QJsonValue decimal(R (*fn)(const char *,char **,int),const QJsonValue &value,bool) {
  const auto a = tuple(value,2);
  const auto data = bytes_of(a[0],true);
  const int base = integer(a[1],10,10);
  const std::string_view text(data.storage.constData(),std::strlen(data.storage.constData()));
  require(std::all_of(text.begin(),text.end(),[](unsigned char c){return c<=127;}),"decimal_requires_ascii");
  auto i = text.find_first_not_of(" \t\n\r\v\f");
  if (i!=text.npos) {
    const bool negative = text[i]=='-';
    if (negative || text[i]=='+')
      ++i;
    unsigned long long magnitude{};
    const auto [unused,error] = std::from_chars(text.data()+i,text.data()+text.size(),magnitude);
    const auto max = qulonglong(std::numeric_limits<R>::max());
    require(error!=std::errc::result_out_of_range &&
            magnitude <= max+qulonglong(std::is_signed_v<R> && negative),"decimal_overflow_outside_domain");
  }
  if (!fn)
    return {};
  char *end{};
  const auto result = fn(data.storage.constData(),&end,base);
  const auto string = std::is_signed_v<R> ? QString::number(qlonglong(result)) : QString::number(qulonglong(result));
  return QJsonObject{{"decimal",string},{"end_offset",offset(end,data.storage.constData(),int(text.size()))}};
}

template<class T>
QJsonValue memory(void *(*fn)(void *,T,std::size_t),const QJsonValue &value,bool shared) {
  require(value.isObject(),"expected_memory_arguments");
  const auto a = value.toObject();
  auto destination = bytes_of(a.value("initial_hex"),false);
  const int dst = integer(a.value("destination"),0,destination.size);
  const int n = integer(a.value("count"),0,destination.size-dst);
  auto *base = destination.storage.data();
  void *result = base+dst;
  if constexpr (std::is_same_v<T,int>) {
    const auto fill = integer(a.value("value"),std::numeric_limits<int>::min(),std::numeric_limits<int>::max());
    if (fn)
      result = fn(base+dst,fill,n);
  } else {
    static_assert(std::is_same_v<T,const void *>);
    if (shared) {
      const int src = integer(a.value("source_offset"),0,destination.size-n);
      if (fn)
        result = fn(base+dst,base+src,n);
    } else {
      const auto source = bytes_of(a.value("source_hex"),false);
      require(source.size>=n,"memory_source_outside_buffer");
      if (fn)
        result = fn(base+dst,source.storage.constData(),n);
    }
  }
  if (!fn)
    return {};
  return QJsonObject{{"buffer_hex",QString::fromLatin1(destination.storage.first(destination.size).toHex())},
                     {"return_offset",offset(result,base,destination.size)}};
}

template<class R,class P,class... Rest>
QJsonValue search(R (*fn)(P,Rest...),const QJsonValue &value,bool folded) {
  constexpr bool strings = std::is_same_v<P,const char *>;
  const auto a = tuple(value,1+sizeof...(Rest));
  const auto text = bytes_of(a[0],strings);
  const auto *data = text.storage.constData();
  const auto result = [&]() -> R {
    if constexpr (sizeof...(Rest)==3) {
      const auto needle = bytes_of(a[2],false);
      const auto n = integer(a[1],0,text.size), m = integer(a[3],0,needle.size);
      return fn ? fn(data,n,needle.storage.constData(),m) : R{};
    } else if constexpr (sizeof...(Rest)==2) {
      const auto ch = integer(a[1],0,255), n = integer(a[2],0,text.size);
      return fn ? fn(data,ch,n) : R{};
    } else {
      using Arg = std::tuple_element_t<0,std::tuple<Rest...>>;
      if constexpr (std::is_same_v<Arg,int>) {
        const auto ch = integer(a[1],0,255);
        return fn ? fn(data,ch) : R{};
      } else {
        const auto needle = bytes_of(a[1],true);
        if (folded) {
          const auto ascii_string = [](const char *s) {
            return std::all_of(s,s+std::strlen(s),[](unsigned char c){return c<=127;});
          };
          require(ascii_string(data) && ascii_string(needle.storage.constData()),"fold_requires_ascii");
        }
        return fn ? fn(data,needle.storage.constData()) : R{};
      }
    }
  }();
  if (!fn)
    return {};
  const int valid = strings ? int(std::strlen(data)) :
                    integer(a[sizeof...(Rest)==3 ? 1 : 2],0,text.size);
  if constexpr (std::is_pointer_v<R>)
    return offset(result,data,valid);
  else {
    if (result>static_cast<R>(valid))
      throw std::runtime_error("native_span_outside_buffer");
    return int(result);
  }
}

template<class Fn,class Invoke>
void file(const char *input,const char *output,const char *path,const char *digest,const char *symbol,
          const Invoke &invoke,bool policy,bool validate_only=false) {
  QJsonParseError parse_error;
  const auto raw = bulk::read<256*1024>(input);
  require(raw.find('\0')==raw.npos,"embedded_zero_in_json");
  const auto doc = QJsonDocument::fromJson(QByteArray::fromStdString(raw),&parse_error);
  require(parse_error.error==QJsonParseError::NoError && doc.isArray(),"expected_json_invocation_batch");
  const auto batch = doc.array();
  require(!batch.empty() && batch.size()<=256,"native_invocation_batch_outside_domain");
  // Validate every request before opening the provider's runtime.
  for (const auto &args : batch)
    invoke(Fn{},args,policy);
  if (validate_only)
    return;
  QLibrary library;
  const Environment ambient;
  const auto fn = checked_function<Fn>(library,path,digest,symbol);
  QJsonArray results;
  for (const auto &args : batch)
    results.append(invoke(fn,args,policy));
  bulk::output_json(output,QJsonDocument(results).toJson(QJsonDocument::Compact).toStdString()+"\n");
}
} // namespace brick_miner::bulk_native
