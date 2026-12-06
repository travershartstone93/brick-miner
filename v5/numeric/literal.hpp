#pragma once
#include <cctype>
#include <stdexcept>
#include <string>
#include <vector>

namespace numeric_parts {
// The accepted text denotes numeric objects. It has no calls to user code,
// assignments, paths, strings, named parameters, or variable lookup outside
// the fixed set of polynomial indeterminates.
class LiteralReader {
  const std::string &input_;
  std::size_t position_ = 0;
  unsigned nodes_ = 0;
  unsigned exponent_budget_ = 0;
  void space() {
    while (position_ < input_.size() &&
           std::isspace(static_cast<unsigned char>(input_[position_])))
      ++position_;
  }
  char peek() {
    space();
    return position_ < input_.size() ? input_[position_] : '\0';
  }
  bool take(char c) {
    if (peek() != c)
      return false;
    ++position_;
    return true;
  }
  void need(char c) {
    if (!take(c))
      throw std::invalid_argument("Expected numeric delimiter");
  }
  void atom(unsigned depth) {
    if (depth > 10 || ++nodes_ > 110)
      throw std::invalid_argument("Numeric object exceeds bounds");
    const auto c = peek();
    if (c == '-' || c == '+') {
      ++position_;
      atom(depth + 1);
      return;
    }
    if (take('(')) {
      expression(depth + 1);
      need(')');
      return;
    }
    if (take('[')) {
      if (!take(']')) {
        if (take(';'))
          need(']');
        else {
          expression(depth + 1);
          while (take(',') || take(';'))
            expression(depth + 1);
          need(']');
        }
      }
      take('~');
      return;
    }
    if (std::isalpha(static_cast<unsigned char>(c))) {
      auto start = position_;
      while (position_ < input_.size() &&
             std::isalnum(static_cast<unsigned char>(input_[position_])))
        ++position_;
      const auto name = input_.substr(start, position_ - start);
      if (name == "Mod") {
        need('(');
        expression(depth + 1);
        need(',');
        expression(depth + 1);
        need(')');
        return;
      }
      if (name == "Mat" || name == "Col" || name == "Vec" ||
          name == "Vecsmall") {
        need('(');
        expression(depth + 1);
        need(')');
        return;
      }
      if (name == "I" || name == "x" || name == "y" || name == "z" ||
          name == "t")
        return;
      throw std::invalid_argument("Unknown numeric constructor");
    }
    const auto start = position_;
    while (position_ < input_.size() &&
           std::isdigit(static_cast<unsigned char>(input_[position_])))
      ++position_;
    if (position_ == start || position_ - start > 48)
      throw std::invalid_argument("Integer literal outside bounds");
  }
  void product(unsigned depth) {
    for (;;) {
      const auto before = exponent_budget_;
      atom(depth);
      if (take('^')) {
        if (before != exponent_budget_)
          throw std::invalid_argument("Nested powers exceed bounds");
        const auto begin = position_;
        unsigned exp = 0;
        while (position_ < input_.size() &&
               std::isdigit(static_cast<unsigned char>(input_[position_]))) {
          exp = exp * 10 + static_cast<unsigned>(input_[position_++] - '0');
          if (exp > 48)
            throw std::invalid_argument("Power exceeds bounds");
        }
        if (begin == position_)
          throw std::invalid_argument("Expected bounded exponent");
        exponent_budget_ += exp + 1;
        if (exponent_budget_ > 100)
          throw std::invalid_argument("Aggregate power budget exceeded");
      }
      if (!take('*') && !take('/'))
        return;
    }
  }
  void expression(unsigned depth) {
    product(depth);
    while (take('+') || take('-'))
      product(depth);
  }

public:
  explicit LiteralReader(const std::string &s) : input_(s) {}
  void value() {
    if (input_.empty() || input_.size() > 512)
      throw std::invalid_argument("Numeric literal size");
    expression(0);
    if (peek())
      throw std::invalid_argument("Trailing numeric expression");
  }
  std::vector<std::string> arguments() {
    if (input_.size() > 1024)
      throw std::invalid_argument("Numeric arguments oversized");
    std::vector<std::string> result;
    if (!peek())
      return result;
    do {
      if (result.size() == 7)
        throw std::invalid_argument("Excess arguments");
      space();
      const auto start = position_;
      expression(0);
      auto text = input_.substr(start, position_ - start);
      LiteralReader(text).value();
      result.push_back(text);
    } while (take(','));
    if (peek())
      throw std::invalid_argument("Trailing numeric argument");
    return result;
  }
};
} // namespace numeric_parts
