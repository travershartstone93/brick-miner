#include "standard_program.hpp"

#include <regex>
#include <sstream>

namespace miner::program::followthrough::standard {
namespace {
// Inputs become bounded literal forms. The caller never passes reader text,
// package names, functions or callbacks through the value transport.
constexpr auto oracle_driver = R"LISP(
(defpackage :groundwork-data (:use))
(in-package :cl-user)
(defun jstr (s)
  (write-char #\")
  (loop for c across s for n = (char-code c) do
    (cond ((or (= n 34) (= n 92)) (write-char #\\) (write-char c))
          ((< n 32) (format t "\\u~4,'0X" n))
          ((< n 128) (write-char c))
          (t (error "Non-ASCII reference value"))))
  (write-char #\"))
(defun jarray (s depth)
  (write-char #\[)
  (loop for v across s for i from 0 do
    (when (plusp i) (write-char #\,))
    (jvalue v (1+ depth)))
  (write-char #\]))
(defun jvalue (v depth)
  (when (> depth 16) (error "Reference depth"))
  (cond
    ((null v) (write-string "null"))
    ((eq v t) (write-string "true"))
    ((integerp v)
      (cond ((<= (- 9007199254740991) v 9007199254740991) (format t "~D" v))
            ((<= (integer-length v) 160) (format t "{\"integer\":\"~D\"}" v))
            (t (error "Reference integer outside bound"))))
    ((and (rationalp v) (not (integerp v)))
     (write-string "{\"ratio\":")
     (jarray (vector (numerator v) (denominator v)) depth) (write-char #\}))
    ((complexp v)
     (write-string "{\"complex\":")
     (jarray (vector (realpart v) (imagpart v)) depth) (write-char #\}))
    ((characterp v) (format t "{\"char\":~D}" (char-code v)))
    ((stringp v)
     (when (> (length v) 256) (error "Reference string outside bound"))
     (jstr v))
    ((bit-vector-p v)
     (when (> (length v) 128) (error "Reference bit vector outside bound"))
     (write-string "{\"bits\":\"")
     (loop for i below (length v) do (format t "~D" (bit v i)))
     (write-string "\"}"))
    ((vectorp v)
     (unless (and (<= (length v) 128) (eq (array-element-type v) t))
       (error "Reference vector outside envelope"))
     (write-string "{\"vector\":") (jarray v depth) (write-char #\}))
    ((symbolp v)
     (write-string (if (keywordp v) "{\"keyword\":" "{\"symbol\":"))
     (jstr (symbol-name v)) (write-char #\}))
    ((consp v)
     (let ((items nil) (cursor v))
       (loop while (consp cursor) for i from 0 do
         (when (>= i 64) (error "Reference list outside bound"))
         (push (car cursor) items) (setf cursor (cdr cursor)))
       (cond ((null cursor)
              (write-string "{\"list\":")
              (jarray (coerce (nreverse items) 'vector) depth))
             (t
              (write-string "{\"pair\":")
              (jarray (vector (car v) (cdr v)) depth)))
       (write-char #\})))
    (t (error "Unsupported reference value"))))
(defun run-one (id thunk)
  (handler-case
    (let* ((values (multiple-value-list (funcall thunk)))
           (serialized
             (with-output-to-string (*standard-output*)
               (when (> (length values) 32) (error "Too many reference values"))
               (jarray (coerce values 'vector) 0))))
      (format t "{\"id\":\"~A\",\"status\":\"observed\",\"values\":~A}~%" id serialized))
    (arithmetic-error () (format t "{\"id\":\"~A\",\"status\":\"arithmetic_error\"}~%" id))
    (type-error () (format t "{\"id\":\"~A\",\"status\":\"type_error\"}~%" id))
    (error () (format t "{\"id\":\"~A\",\"status\":\"unrepresentable_or_refused\"}~%" id))))
)LISP";

Strings oracle_command(const Path &binary, const Path &core, const J &libraries, const Path &script) {
  Strings args{"/usr/bin/prlimit", "--cpu=20", "--fsize=1048576", "--", "/usr/bin/bwrap",
      "--die-with-parent", "--unshare-all", "--new-session", "--clearenv", "--setenv", "LC_ALL", "C",
      "--dev", "/dev", "--dir", "/lib64", "--dir", "/usr/lib"};
  for (const auto &library : libraries)
    append(args,{"--ro-bind",verify_pin(library["artifact"],4),library["sandbox_member"].asString()});
  append(args,{"--ro-bind", binary, "/oracle", "--ro-bind", core, "/image",
      "--ro-bind", script, "/requests.lisp", "/oracle", "--core", "/image",
      "--dynamic-space-size", "192", "--noinform", "--no-userinit", "--no-sysinit", "--script", "/requests.lisp"});
  return args;
}
}

J observe(const Path &binary, const Path &image, const J &libraries, const Path &work,
          const J &requests, J &receipt) {
  static const std::regex operation(R"([A-Z0-9+*/<>=-]{1,48})");
  static const std::regex id(R"([a-f0-9]{64})");
  constexpr unsigned batch_size = 180;
  check(requests.isArray() && requests.size() <= 4500, "Oracle request bound exceeded");
  auto answers = object();
  receipt = array();
  for (unsigned begin = 0; begin < requests.size(); begin += batch_size) {
    const auto end = std::min(begin + batch_size, requests.size());
    auto script = std::string(oracle_driver);
    std::set<std::string> pending;
    for (auto index = begin; index < end; ++index) {
      const auto &request = requests[index];
      const auto name = request["name"].asString(), case_id = request["id"].asString();
      check(std::regex_match(name, operation) && std::regex_match(case_id, id) &&
                request["arguments"].size() <= 32 && pending.insert(case_id).second,
            "Invalid generated oracle call");
      script += "(run-one \"" + case_id + "\" (lambda () (cl:" + name;
      for (const auto &arg : request["arguments"]) script += " " + lisp_value(arg);
      script += ")))\n";
    }
    check(script.size() < mib, "Generated oracle program exceeds bound");
    const auto stem = std::to_string(begin / batch_size + 1);
    const auto file = work / ("oracle-" + stem + ".lisp");
    save(file, script);
    const auto raw = run(oracle_command(binary, image, libraries, file), bounded(30000, 3 * mib));
    const auto output = work / ("oracle-" + stem + ".jsonl");
    save(output, raw);
    std::istringstream lines(raw);
    for (std::string line; std::getline(lines, line);) {
      check(line.starts_with('{'), "Independent oracle emitted an unexpected line: " + line.substr(0,160));
      const auto row = parse(line);
      const auto case_id = row["id"].asString();
      check(pending.erase(case_id) == 1 && !answers.isMember(case_id) &&
              (row["status"] != "observed" || row["values"].isArray()), "Unexpected oracle response");
      answers[case_id] = row;
    }
    check(pending.empty(), "Missing oracle observations");
    receipt.append(object({{"program", pin(file)}, {"responses", pin(output)}, {"attempts", end - begin}}));
  }
  return answers;
}
}
