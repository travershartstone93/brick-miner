namespace {
using namespace brick_miner::bulk_native;

extern "C" Complex64 ordered_complex_control(Complex64 a,Complex64 b) {
  require(fegetround()==FE_TONEAREST,"complex_control_requires_rne");
  Complex64 result{};
  __real__ result=__real__ a+2*__imag__ b;
  __imag__ result=__imag__ a-__real__ b;
  return result;
}

extern "C" double scalar_complex_control(Complex64 a) {
  return 8*__real__ a+__imag__ a;
}

QJsonObject lanes(const char *real,const char *imag) {
  return QJsonObject{{"real",real},{"imag",imag}};
}

void verify_complex_adapter() {
  const auto first=lanes("4000000000000000","4008000000000000");
  const auto second=lanes("4010000000000000","4014000000000000");
  const auto rounding=fegetround();
  require(fesetround(FE_DOWNWARD)==0,"cannot_set_control_rounding");
  {
    const Environment ambient;
    require(invoke_complex(&ordered_complex_control,QJsonArray{first,second},ComplexDomain::power)==
            lanes("4028000000000000","bff0000000000000"),"complex_abi_operand_or_result_order");
    require(invoke_complex(&scalar_complex_control,QJsonArray{first},ComplexDomain::interior)==
            QJsonValue("4033000000000000"),"complex_abi_scalar_projection");
    using Unary=Complex64(*)(Complex64);
    const auto refusal=[](const QJsonValue &operand,ComplexDomain domain) {
      try { (void)invoke_complex(Unary{},QJsonArray{operand},domain); }
      catch (const std::invalid_argument &) { return; }
      throw std::runtime_error("complex_domain_control_was_accepted");
    };
    refusal(lanes("c000000000000000","0000000000000000"),ComplexDomain::interior);
    refusal(lanes("0000000000000000","4000000000000000"),ComplexDomain::inverse_trig);
    refusal(lanes("4000000000000000","8000000000000000"),ComplexDomain::interior);
    refusal(lanes("7ff0000000000000","4000000000000000"),ComplexDomain::interior);
    refusal(lanes("4031000000000000","4000000000000000"),ComplexDomain::interior);
    refusal(lanes("3ff921fb54442d18","0000000000000000"),ComplexDomain::tangent);
    refusal(lanes("0000000000000000","3ff921fb54442d18"),ComplexDomain::hyperbolic_tangent);
    refusal(QJsonArray{"4000000000000000","4008000000000000"},ComplexDomain::interior);
  }
  require(fegetround()==FE_DOWNWARD && fesetround(rounding)==0,"complex_rounding_not_restored");
}
} // namespace
