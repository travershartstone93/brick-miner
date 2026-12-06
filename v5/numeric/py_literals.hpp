#pragma once
#include "common.hpp"
#include <Python.h>
#include <cmath>
#include <regex>
namespace numeric_parts::py {
using namespace miner;
// The helpers use CPython's parser as data. A donor expression is never eval'd.
inline void decref(PyObject *p) { Py_XDECREF(p); }
using Ref = std::unique_ptr<PyObject, decltype(&decref)>;
inline Ref own(PyObject *p) { return Ref(p, decref); }
inline Ref field(PyObject *node, const char *key) {
  return own(PyObject_GetAttrString(node, key));
}
inline std::string text(PyObject *o) {
  if (!o || !PyUnicode_Check(o))
    return {};
  Py_ssize_t size = 0;
  const char *s = PyUnicode_AsUTF8AndSize(o, &size);
  return s ? std::string(s, size) : std::string{};
}
inline std::string attr(PyObject *n, const char *key) {
  return text(field(n, key).get());
}
inline std::string kind(PyObject *node) {
  return node ? Py_TYPE(node)->tp_name : "";
}
inline std::size_t size(PyObject *list) {
  return list && PyList_Check(list) ? PyList_GET_SIZE(list) : 0;
}
inline PyObject *at(PyObject *list, unsigned i) {
  return PyList_GET_ITEM(list, i);
}
inline unsigned lineno(PyObject *node) {
  auto n = field(node, "lineno");
  return n ? PyLong_AsUnsignedLong(n.get()) : 0;
}
inline Ref ast(const std::string &source, bool expression) {
  PyCompilerFlags flags{};
  flags.cf_flags = PyCF_ONLY_AST;
  if (source.find('\0') != source.npos)
    return own(nullptr);
  auto parsed = own(Py_CompileStringExFlags(
      source.c_str(), "<signed-donor>",
      expression ? Py_eval_input : Py_file_input, &flags, -1));
  if (!parsed)
    PyErr_Clear();
  if (parsed && expression)
    return field(parsed.get(), "body");
  return parsed;
}
inline std::optional<J> value(PyObject *node, unsigned depth, unsigned &nodes) {
  if (!node || depth > 8 || ++nodes > 96)
    return {};
  const auto tag = kind(node);
  if (tag == "Constant") {
    auto v = field(node, "value");
    if (v.get() == Py_None)
      return object({{"type", "none"}});
    if (PyBool_Check(v.get()))
      return object({{"type", "bool"}, {"value", v.get() == Py_True}});
    if (PyLong_Check(v.get())) {
      const auto digits = text(own(PyObject_Str(v.get())).get());
      if (digits.size() > 21)
        return {};
      return object({{"type", "integer"}, {"value", digits}});
    }
    if (PyFloat_Check(v.get())) {
      const auto num = PyFloat_AsDouble(v.get());
      if (std::isfinite(num) && std::abs(num) < 1.e20)
        return object({{"type", "float"}, {"value", num}});
    }
    return {};
  }
  if (tag == "Name") {
    const auto id = attr(node, "id");
    if (id == "pi" || id == "I" || id == "E")
      return object({{"type", "constant"}, {"name", id}});
    if (id.size() == 1 && id[0] >= 'a' && id[0] <= 'z')
      return object({{"type", "symbol"}, {"name", id}});
    return {};
  }
  if (tag == "Tuple" || tag == "List" || tag == "Set") {
    auto elts = field(node, "elts");
    if (size(elts.get()) > 32)
      return {};
    J items = array();
    for (unsigned i = 0; i < size(elts.get()); ++i) {
      auto item = value(at(elts.get(), i), depth + 1, nodes);
      if (!item)
        return {};
      items.append(*item);
    }
    return object({{"type", tag}, {"items", items}});
  }
  if (tag == "Dict") {
    auto keys = field(node, "keys"), values = field(node, "values");
    if (size(keys.get()) > 24)
      return {};
    J pairs = array();
    for (unsigned i = 0; i < size(keys.get()); ++i) {
      auto k = value(at(keys.get(), i), depth + 1, nodes),
           v = value(at(values.get(), i), depth + 1, nodes);
      if (!k || !v)
        return {};
      pairs.append(array({*k, *v}));
    }
    return object({{"type", tag}, {"pairs", pairs}});
  }
  if (tag == "UnaryOp") {
    const auto op = kind(field(node, "op").get());
    if (op != "USub" && op != "UAdd")
      return {};
    auto arg = value(field(node, "operand").get(), depth + 1, nodes);
    if (!arg)
      return {};
    return object({{"type", op}, {"operand", *arg}});
  }
  if (tag == "BinOp") {
    const auto op = kind(field(node, "op").get());
    if (op != "Add" && op != "Sub" && op != "Mult" && op != "Div" &&
        op != "Pow")
      return {};
    auto a = value(field(node, "left").get(), depth + 1, nodes),
         b = value(field(node, "right").get(), depth + 1, nodes);
    if (!a || !b)
      return {};
    if (op == "Pow" &&
        ((*b)["type"] != "integer" || (*b)["value"].asString().size() > 2 ||
         std::stoi((*b)["value"].asString()) > 20 ||
         dump(*a).find("\"Pow\"") != std::string::npos))
      return {};
    return object({{"type", op}, {"left", *a}, {"right", *b}});
  }
  if (tag == "Call") {
    auto fn = field(node, "func");
    if (kind(fn.get()) != "Name")
      return {};
    const auto name = attr(fn.get(), "id");
    // These constructors belong to the bounded symbolic value transport.
    static const std::set<std::string> constructors{
        "Integer", "Rational",        "Tuple",    "FiniteSet",
        "Matrix",  "ImmutableMatrix", "Interval", "sqrt"};
    if (!constructors.contains(name) || size(field(node, "keywords").get()))
      return {};
    auto args = field(node, "args");
    if (size(args.get()) > 8)
      return {};
    J items = array();
    for (unsigned j = 0; j < size(args.get()); ++j) {
      auto arg = value(at(args.get(), j), depth + 1, nodes);
      if (!arg)
        return {};
      items.append(*arg);
    }
    return object(
        {{"type", "constructor"}, {"name", name}, {"arguments", items}});
  }
  return {};
}
inline std::optional<J> arguments(PyObject *call) {
  if (kind(call) != "Call" || size(field(call, "keywords").get()))
    return {};
  auto args = field(call, "args");
  if (size(args.get()) > 8)
    return {};
  J list = array();
  unsigned nodes = 0;
  for (unsigned i = 0; i < size(args.get()); ++i) {
    auto v = value(at(args.get(), i), 0, nodes);
    if (!v)
      return {};
    list.append(*v);
  }
  return list;
}
inline std::string callable_name(PyObject *call) {
  if (kind(call) != "Call")
    return {};
  auto fn = field(call, "func");
  return kind(fn.get()) == "Name" ? attr(fn.get(), "id") : "";
}
} // namespace numeric_parts::py
