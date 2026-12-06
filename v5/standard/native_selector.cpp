#include <ecl/ecl.h>

// The donor's registration supplies the arity and the linker symbol.
// The linker must resolve that particular native entry in the signed library.
extern "C" void unllm_selected_entry() asm(UNLLM_ECL_LINK_NAME);
extern "C" const char *unllm_standard_runtime_sha() { return UNLLM_ECL_SHA; }
extern "C" int unllm_standard_arity() { return UNLLM_ECL_ARITY; }
extern "C" cl_object unllm_standard_callable() {
#if UNLLM_ECL_ARITY < 0
  return ecl_make_cfun_va(reinterpret_cast<cl_objectfn>(&unllm_selected_entry),
                          ECL_NIL, ECL_NIL, -UNLLM_ECL_ARITY - 1);
#else
  return ecl_make_cfun(
      reinterpret_cast<cl_objectfn_fixed>(&unllm_selected_entry), ECL_NIL,
      ECL_NIL, UNLLM_ECL_ARITY);
#endif
}
