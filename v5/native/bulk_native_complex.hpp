#pragma push_macro("complex")
#pragma push_macro("I")
#include </usr/include/complex.h>
#pragma pop_macro("I")
#pragma pop_macro("complex")

namespace brick_miner::bulk_native {
using Complex64 = __complex__ double;
static_assert(sizeof(Complex64)==2*sizeof(double));

enum class ComplexDomain { interior, inverse_trig, tangent, hyperbolic_tangent, power };

struct ComplexParts {
  double real, imag;

  double component_bound() const {
    return std::max(std::abs(real),std::abs(imag));
  }
  Complex64 abi_value() const {
    Complex64 result{};
    __real__ result=real;
    __imag__ result=imag;
    return result;
  }
};

inline ComplexParts complex_parts(const QJsonValue &wire) {
  require(wire.isObject() && wire.toObject().size()==2,"expected_real_imag_pair");
  const auto fields=wire.toObject();
  const ComplexParts value{binary64(fields.value("real")),binary64(fields.value("imag"))};
  require((value.real!=0 || !std::signbit(value.real)) && (value.imag!=0 || !std::signbit(value.imag)),
          "complex_negative_zero_outside_domain");
  require(value.component_bound()<=16,"complex_operand_outside_small_domain");
  return value;
}

inline void check_complex_input(ComplexParts z,ComplexDomain domain) {
  require(z.component_bound()>=0.125,"complex_operand_outside_interior");
  const auto x=static_cast<long double>(z.real), y=static_cast<long double>(z.imag);
  require(y==0 ? x>=0.125L : std::abs(y)>=1e-5L,"complex_operand_on_or_near_cut");
  if (domain==ComplexDomain::inverse_trig)
    require(std::abs(x)>=1e-5L && std::abs(y)>=1e-5L,"complex_inverse_requires_both_components_off_axis");
  if (domain==ComplexDomain::tangent || domain==ComplexDomain::hyperbolic_tangent) {
    const auto angle=domain==ComplexDomain::tangent ? x : y;
    const auto height=domain==ComplexDomain::tangent ? y : x;
    const auto c=std::cos(angle), s=std::sinh(height);
    require(c*c+s*s>=1e-10L,"complex_tangent_too_close_to_pole");
  }
}

inline void check_complex_power(ComplexParts z,ComplexParts exponent) {
  const auto x=static_cast<long double>(z.real), y=static_cast<long double>(z.imag);
  const auto ln=std::log(std::hypot(x,y)), phase=std::atan2(y,x);
  const auto real=exponent.real*ln-exponent.imag*phase, imag=exponent.real*phase+exponent.imag*ln;
  require(std::max(std::abs(real),std::abs(imag))<=64,"complex_power_outside_bounded_exponent");
}

inline QString complex_component(double value) {
  require((value==0 || std::isnormal(value)) && std::abs(value)<=1e12,"complex_result_outside_finite_domain");
  std::uint64_t bits;
  std::memcpy(&bits,&value,sizeof(bits));
  return QString::number(qulonglong(bits),16).rightJustified(16,'0');
}

template<class Result,class... Operands>
QJsonValue invoke_complex(Result (*fn)(Operands...),const QJsonValue &wire,ComplexDomain domain) {
  static_assert((std::is_same_v<Operands,Complex64> && ...));
  static_assert(sizeof...(Operands)==1 || sizeof...(Operands)==2);
  const auto args=tuple(wire,sizeof...(Operands));
  const auto first=complex_parts(args[0]);
  check_complex_input(first,domain);
  Result result{};
  if constexpr (sizeof...(Operands)==2) {
    const auto second=complex_parts(args[1]);
    check_complex_power(first,second);
    if (fn)
      result=fn(first.abi_value(),second.abi_value());
  } else if (fn)
    result=fn(first.abi_value());
  if (!fn)
    return {};
  if constexpr (std::is_same_v<Result,double>)
    return complex_component(result);
  else {
    static_assert(std::is_same_v<Result,Complex64>);
    return QJsonObject{{"real",complex_component(__real__ result)},{"imag",complex_component(__imag__ result)}};
  }
}
} // namespace brick_miner::bulk_native
