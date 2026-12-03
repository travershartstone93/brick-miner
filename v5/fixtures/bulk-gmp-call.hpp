#pragma once

#include <array>
#include <charconv>
#include <gmp.h>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

namespace brick_miner::bulk_gmp {
enum class Domain { signed64, bit_index, exponent };
enum class Scalar { none, boolean, sign, unsigned_count };
enum class Guard { domains, nonzero_divisor };

struct Policy {
  std::span<const Domain> domains;
  unsigned outputs;
  bool seeded;
  Scalar scalar;
  Guard guard;
};

struct Lifecycle {
  decltype(&mpz_init) init;
  decltype(&mpz_clear) clear;
  decltype(&mpz_set_si) set;
  decltype(&mpz_sizeinbase) size;
  decltype(&mpz_get_str) decimal;
};

class Cells {
  const Lifecycle &operations;
  std::array<__mpz_struct, 5> storage{};
  unsigned live = 0;

public:
  explicit Cells(const Lifecycle &api) : operations(api) {}
  Cells(const Cells &) = delete;
  Cells &operator=(const Cells &) = delete;
  ~Cells() {
    while (live != 0)
      operations.clear(&storage[--live]);
  }
  mpz_ptr create() {
    if (live == storage.size())
      throw std::logic_error("Too many initialized integer cells");
    auto *cell = &storage[live];
    operations.init(cell);
    ++live;
    return cell;
  }
};

inline unsigned long maximum(Domain domain) {
  return domain == Domain::bit_index ? 126 : 64;
}

inline std::vector<long> validated(const Policy &policy, std::span<const std::string> input) {
  static_assert(sizeof(long) == 8 && sizeof(mp_bitcnt_t) == 8 && GMP_NUMB_BITS == 64);
  if (input.size() != policy.domains.size())
    throw std::invalid_argument("wrong_arity");
  std::vector<long> result;
  for (std::size_t i = 0; i < input.size(); ++i) {
    const auto &text = input[i];
    long value{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error == std::errc::result_out_of_range)
      throw std::invalid_argument("integer_out_of_domain");
    if (error != std::errc{} || end != text.data() + text.size() || std::to_string(value) != text)
      throw std::invalid_argument("expected_canonical_decimal");
    const auto domain = policy.domains[i];
    if (domain != Domain::signed64 && (value < 0 || static_cast<unsigned long>(value) > maximum(domain)))
      throw std::invalid_argument("integer_out_of_domain");
    result.push_back(value);
  }
  if (policy.guard == Guard::nonzero_divisor && result.at(1) == 0)
    throw std::invalid_argument("division_by_zero");
  return result;
}

template<class R, class... Args>
std::vector<std::string> call(R (*function)(Args...), const Lifecycle &api, const Policy &policy,
                              std::span<const std::string> input) {
  constexpr auto mutable_cells = (0u + ... + std::is_same_v<Args, mpz_ptr>);
  constexpr bool scalar = !std::is_void_v<R>;
  if (mutable_cells != policy.outputs || scalar != (policy.scalar != Scalar::none) ||
      (policy.seeded && mutable_cells != 1) ||
      sizeof...(Args) + policy.seeded != policy.domains.size() + mutable_cells ||
      (std::is_same_v<R, mp_bitcnt_t> != (policy.scalar == Scalar::unsigned_count)))
    throw std::logic_error("Integer call policy and ABI differ");
  const auto values = validated(policy, input);
  Cells cells(api);
  std::vector<mpz_ptr> outputs;
  std::size_t cursor = 0;
  auto operand = [&]<class T>() -> T {
    if constexpr (std::is_same_v<T, mpz_ptr>) {
      auto *cell = cells.create();
      if (policy.seeded) {
        if (policy.domains[cursor] != Domain::signed64)
          throw std::logic_error("Mutable integer seed requires a signed input domain");
        api.set(cell, values.at(cursor++));
      }
      outputs.push_back(cell);
      return cell;
    } else {
      const auto domain = policy.domains[cursor];
      const long value = values.at(cursor++);
      if constexpr (std::is_same_v<T, mp_bitcnt_t>) {
        if (domain == Domain::signed64)
          throw std::logic_error("Unsigned operand requires an explicit bound");
        return static_cast<mp_bitcnt_t>(value);
      } else {
        static_assert(std::is_same_v<T, mpz_srcptr>);
        if (domain != Domain::signed64)
          throw std::logic_error("Integer cell requires a signed input domain");
        auto *cell = cells.create();
        api.set(cell, value);
        return cell;
      }
    }
  };
  // Braced initialization sequences consumption of the typed input operands.
  const std::tuple<Args...> arguments{operand.template operator()<Args>()...};
  if constexpr (!scalar) {
    std::apply(function, arguments);
    std::vector<std::string> result;
    for (auto *cell : outputs) {
      std::array<char, 128> decimal{};
      if (api.size(cell, 10) > decimal.size() - 2 || !api.decimal(decimal.data(), 10, cell))
        throw std::runtime_error("Integer result outside the bounded projection");
      result.emplace_back(decimal.data());
    }
    return result;
  } else {
    const auto result = std::apply(function, arguments);
    if constexpr (std::is_same_v<R, int>) {
      if (policy.scalar == Scalar::sign)
        return {std::to_string((result > 0) - (result < 0))};
      return {result == 0 ? "0" : "1"};
    } else {
      static_assert(std::is_same_v<R, mp_bitcnt_t>);
      return {std::to_string(result)};
    }
  }
}
} // namespace brick_miner::bulk_gmp
