#include "../../v5/fixtures/bulk-gmp-call.hpp"
#include <algorithm>
#include <cassert>
#include <limits>

using namespace brick_miner::bulk_gmp;

namespace {
int live = 0;
unsigned attempted = 0;
bool oversize_result = false;

void init(mpz_ptr cell) noexcept {
  cell->_mp_d = new mp_limb_t[1]{};
  ++live;
}
void clear(mpz_ptr cell) {
  delete[] cell->_mp_d;
  --live;
}
void set(mpz_ptr cell,long value) {
  cell->_mp_size = (value > 0) - (value < 0);
  cell->_mp_d[0] = value < 0 ? 0ul - static_cast<unsigned long>(value) : static_cast<unsigned long>(value);
}
long small(mpz_srcptr cell) {
  return static_cast<long>(cell->_mp_size < 0 ? 0ul-cell->_mp_d[0] : cell->_mp_d[0]);
}
std::size_t size(mpz_srcptr,int) noexcept {
  return oversize_result ? 1000 : 20;
}
char *decimal(char *out,int,mpz_srcptr cell) {
  const auto formatted = std::to_string(small(cell));
  std::ranges::copy(formatted,out);
  out[formatted.size()] = 0;
  return out;
}
void combined(mpz_ptr quotient,mpz_ptr remainder,mpz_srcptr numerator,mpz_srcptr denominator) {
  ++attempted;
  assert(quotient != remainder && quotient != numerator && remainder != denominator);
  set(quotient,small(numerator)/small(denominator));
  set(remainder,small(numerator)%small(denominator));
}
void accumulate(mpz_ptr seed,mpz_srcptr step,mp_bitcnt_t times) {
  ++attempted;
  set(seed,small(seed)+small(step)*static_cast<long>(times));
}
int compare(mpz_srcptr a,mpz_srcptr b) {
  ++attempted;
  return static_cast<int>(small(a)-small(b));
}
mp_bitcnt_t sentinel(mpz_srcptr) {
  ++attempted;
  return std::numeric_limits<mp_bitcnt_t>::max();
}

template<class Failure,class Attempt>
void refuses(const Attempt &run,const std::string &reason,unsigned expected_attempts) {
  const unsigned before = attempted;
  try {
    run();
    assert(false);
  } catch (const Failure &error) {
    assert(error.what() == reason);
  }
  assert(live == 0 && attempted == before + expected_attempts);
}
} // namespace

int main() {
  const Lifecycle lifecycle{init,clear,set,size,decimal};
  const std::array one{Domain::signed64};
  const std::array two{Domain::signed64,Domain::signed64};
  const std::array seeded{Domain::signed64,Domain::signed64,Domain::exponent};
  const Policy divide{two,2,false,Scalar::none,Guard::nonzero_divisor};
  const auto args = [](auto... text) { return std::array<std::string,sizeof...(text)>{text...}; };
  assert((call(combined,lifecycle,divide,args("-7","3")) == std::vector<std::string>{"-2","-1"}));
  assert((call(accumulate,lifecycle,{seeded,1,true,Scalar::none,Guard::domains},args("-5","3","2")) ==
          std::vector<std::string>{"1"}));
  assert((call(compare,lifecycle,{two,0,false,Scalar::sign,Guard::domains},args("2","10")) ==
          std::vector<std::string>{"-1"}));
  assert((call(sentinel,lifecycle,{one,0,false,Scalar::unsigned_count,Guard::domains},args("-1")) ==
          std::vector<std::string>{"18446744073709551615"}));
  assert(live == 0 && attempted == 4);
  refuses<std::invalid_argument>([&]{ call(combined,lifecycle,divide,args("7","0")); },"division_by_zero",0);
  refuses<std::invalid_argument>([&]{ call(combined,lifecycle,divide,args("-0","3")); },"expected_canonical_decimal",0);
  refuses<std::invalid_argument>([&]{ call(accumulate,lifecycle,{seeded,1,true,Scalar::none,Guard::domains},args("-5","3","65")); },
                                 "integer_out_of_domain",0);
  refuses<std::logic_error>([&]{ call(sentinel,lifecycle,{one,0,false,Scalar::sign,Guard::domains},args("7")); },
                            "Integer call policy and ABI differ",0);
  oversize_result = true;
  refuses<std::runtime_error>([&]{ call(combined,lifecycle,divide,args("7","3")); },
                              "Integer result outside the bounded projection",1);
}
