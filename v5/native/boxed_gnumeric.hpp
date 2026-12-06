#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <dlfcn.h>
#include <link.h>
#include <libgnumeric.h>
#include <expr.h>
#include <func.h>
#include <position.h>
#include <value.h>
#include <workbook.h>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace brick_miner::boxed_gnumeric {
inline void require(bool ok,const char *error) {
  if (!ok) throw std::invalid_argument(error);
}

class Runtime {
  Workbook *workbook_;
  GnmEvalPos position_{};

  static GnmValue *scalar(const QJsonValue &input) {
    if (input.isBool()) return value_new_bool(input.toBool());
    if (input.isDouble() && std::isfinite(input.toDouble())) return value_new_float(input.toDouble());
    require(input.isString() && !input.toString().contains(QChar(0)) &&
            input.toString().toUtf8().size()<=4096,"invalid boxed scalar");
    return value_new_string(input.toString().toUtf8().constData());
  }

  static GnmValue *box(const QJsonValue &input) {
    if (!input.isArray()) return scalar(input);
    const auto outer=input.toArray();
    require(!outer.empty() && outer.size()<=128,"invalid boxed array height");
    const bool matrix=outer.at(0).isArray();
    const auto first=matrix ? outer.at(0).toArray() : outer;
    const auto rows=matrix ? outer.size() : 1;
    require(!first.empty() && first.size()<=128,"invalid boxed array width");
    std::unique_ptr<GnmValue,decltype(&value_release)> boxed(value_new_array_empty(first.size(),rows),value_release);
    for (int row=0;row<rows;++row) {
      const auto cells=matrix ? outer[row].toArray() : outer;
      require(cells.size()==first.size(),"ragged boxed array");
      for (int col=0;col<cells.size();++col)
        value_array_set(boxed.get(),col,row,scalar(cells[col]));
    }
    return boxed.release();
  }

  static QJsonValue unbox(const GnmValue *output) {
    require(output!=nullptr,"boxed callback returned no value");
    if (VALUE_IS_ERROR(output))
      return QJsonObject{{"error",QString::fromUtf8(value_error_name(value_error_classify(output),FALSE))}};
    if (VALUE_IS_STRING(output)) return QString::fromUtf8(value_peek_string(output));
    if (VALUE_IS_BOOLEAN(output)) return static_cast<bool>(value_get_as_checked_bool(output));
    if (VALUE_IS_FLOAT(output) && std::isfinite(value_get_as_float(output)))
      return static_cast<double>(value_get_as_float(output));
    throw std::runtime_error("boxed callback returned a value outside the scalar profile");
  }

public:
  Runtime() {
    gnm_init();
    workbook_=workbook_new_with_sheets(1);
    require(workbook_!=nullptr,"cannot allocate the boxed workbook");
    eval_pos_init_sheet(&position_,workbook_sheet_by_index(workbook_,0));
  }
  Runtime(const Runtime &)=delete;
  Runtime &operator=(const Runtime &)=delete;
  ~Runtime() { g_object_unref(workbook_); }

  GnmFunc *bind(const char *module,const char *symbol,const char *name,const char *arg_spec) {
    // The qualified catalog supplies these constants. User arguments never supply loader data.
    auto *handle=dlopen(module,RTLD_NOW|RTLD_LOCAL|RTLD_NODELETE);
    if (!handle) throw std::runtime_error(dlerror());
    const auto close=[](void *module) { dlclose(module); };
    std::unique_ptr<void,decltype(close)> opened(handle,close);
    const auto *table=static_cast<const GnmFuncDescriptor *>(dlsym(handle,symbol));
    Dl_info location{};
    void *extra=nullptr;
    require(table && dladdr1(table,&location,&extra,RTLD_DL_SYMENT) && location.dli_saddr==table && extra,
            "boxed module lacks its exact descriptor object");
    const auto size=static_cast<const ElfW(Sym) *>(extra)->st_size;
    require(size>0 && size%sizeof(GnmFuncDescriptor)==0 && size/sizeof(GnmFuncDescriptor)<=2048,
            "invalid boxed descriptor extent");
    for (std::size_t i=0;i<size/sizeof(GnmFuncDescriptor) && table[i].name;++i) {
      const auto &descriptor=table[i];
      if (std::string_view(descriptor.name)!=name) continue;
      Dl_info callback{};
      require(descriptor.fn_args && !descriptor.fn_nodes && descriptor.arg_spec &&
              std::string_view(descriptor.arg_spec)==arg_spec &&
              dladdr(reinterpret_cast<const void *>(descriptor.fn_args),&callback) &&
              callback.dli_fbase==location.dli_fbase,"boxed callable or argument ABI differs");
      if (auto *existing=gnm_func_lookup(name,nullptr)) {
        require(gnm_func_is_fixargs(existing) && existing->args_func==descriptor.fn_args,
                "boxed operation collides with an existing function");
        return existing;
      }
      auto *function=gnm_func_add(gnm_func_group_fetch("V5 boxed",nullptr),&descriptor,nullptr);
      require(function!=nullptr,"could not register boxed operation");
      return function;
    }
    throw std::invalid_argument("boxed declaration is absent from the pinned module");
  }

  QJsonValue invoke(GnmFunc *function,const QJsonArray &arguments) const {
    require(function && arguments.size()<=16,"invalid boxed invocation");
    GnmExprList *list=nullptr;
    try {
      for (auto i=arguments.size();i>0;--i)
        list=gnm_expr_list_prepend(list,gnm_expr_new_constant(box(arguments.at(i-1))));
    } catch (...) {
      gnm_expr_list_unref(list);
      throw;
    }
    std::unique_ptr<const GnmExpr,decltype(&gnm_expr_free)> call(gnm_expr_new_funcall(function,list),gnm_expr_free);
    std::unique_ptr<GnmValue,decltype(&value_release)> result(
        gnm_expr_eval(call.get(),&position_,GNM_EXPR_EVAL_PERMIT_NON_SCALAR),value_release);
    return unbox(result.get());
  }
};
} // namespace brick_miner::boxed_gnumeric
