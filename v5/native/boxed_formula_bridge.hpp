#pragma once

#include <QJsonArray>
#include <QJsonValue>
#include <dlfcn.h>
#include <memory>
#include <stdexcept>

namespace brick_miner::boxed_formula {
class GnumericBridge {
  using Callback=void (*)(const char *,const char *,const char *,const char *,const QJsonArray *,QJsonValue *);
  static void close(void *module) { if (module) dlclose(module); }
  std::unique_ptr<void,decltype(&close)> library_{nullptr,close};
  Callback callback_=nullptr;
public:
  QJsonValue invoke(const char *module,const char *descriptor,const char *name,const char *signature,
                    const QJsonArray &arguments) {
    if (!library_) {
      // Gnumeric plugin DSOs resolve part of their ABI through the loader's
      // global scope. The scoped sandbox maps only the signed runtime here.
      library_.reset(dlopen("/opt/brick-boxed/libv5-boxed-gnumeric.so",RTLD_NOW|RTLD_GLOBAL|RTLD_NODELETE));
      if (!library_) throw std::runtime_error(dlerror());
      callback_=reinterpret_cast<Callback>(dlsym(library_.get(),"v5_gnumeric_boxed_call_1"));
      if (!callback_) throw std::runtime_error("missing Gnumeric bridge ABI");
    }
    QJsonValue output;
    callback_(module,descriptor,name,signature,&arguments,&output);
    return output;
  }
};
} // namespace brick_miner::boxed_formula
