#include "boxed_gnumeric.hpp"
#include <mutex>

extern "C" void v5_gnumeric_boxed_call_1(const char *module,const char *descriptor,const char *name,
                                         const char *arguments,const QJsonArray *input,QJsonValue *output) {
  static std::mutex lock;
  const std::lock_guard guard(lock);
  brick_miner::boxed_gnumeric::Runtime runtime;
  *output=runtime.invoke(runtime.bind(module,descriptor,name,arguments),*input);
}
