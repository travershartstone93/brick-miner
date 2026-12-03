#include "gir_annotations.hpp"
#include <iostream>

using namespace gir_annotation;

int main() try {
  const gir::Document doc(R"gir(
<repository xmlns="http://www.gtk.org/introspection/core/1.0" xmlns:c="http://www.gtk.org/introspection/c/1.0">
  <namespace name="Fixture">
    <function name="one" c:identifier="fixture_one">
      <doc filename="fixture.c" line="4">The result of `fixture_one ("a", -1)` is an array containing the two strings "a" and "".</doc>
      <source-position filename="fixture.h" line="8"/>
      <return-value transfer-ownership="full"><array c:type="char**"><type name="utf8"/></array></return-value>
      <parameters>
        <parameter name="text" transfer-ownership="none"><type name="utf8" c:type="const char*"/></parameter>
        <parameter name="len" transfer-ownership="none"><type name="gint" c:type="int"/></parameter>
      </parameters>
    </function>
    <method name="read" c:identifier="fixture_read" throws="1">
      <source-position filename="fixture.h" line="22"/>
      <return-value transfer-ownership="none"><type name="gboolean" c:type="int"/></return-value>
      <parameters>
        <instance-parameter name="self" transfer-ownership="none"><type name="Fixture" c:type="Fixture*"/></instance-parameter>
        <parameter name="out" transfer-ownership="full" direction="out" allow-none="1">
          <array c:type="char**" length="1"><type name="guint8"/></array>
        </parameter>
        <parameter name="len" transfer-ownership="none" direction="out"><type name="gsize" c:type="size_t*"/></parameter>
      </parameters>
    </method>
    <function name="conflict" c:identifier="fixture_conflict">
      <return-value transfer-ownership="none"><type name="none" c:type="void"/></return-value>
      <parameters>
        <parameter name="value" transfer-ownership="none" nullable="0" allow-none="1">
          <array c:type="char*" length="8"><type name="guint8"/></array>
        </parameter>
      </parameters>
    </function>
  </namespace>
</repository>
)gir");
  const auto nodes = doc.callables();
  check(nodes.size() == 3 && doc.functions_named("fixture_one").size() == 1 &&
        doc.functions_named("fixture_read").empty(), "Callable tree changed");
  auto annotation = facts(nodes[0],"Fixture.gir",{});
  check(annotation["parameters"][0]["direction"]["status"] == "parser_default" &&
        annotation["return"]["array"]["termination"]["value"] == true &&
        annotation["return"]["array"]["termination"]["status"] == "parser_default",
        "C array and input defaults differ");
  auto lead = object({{"signature","char **(const char *, int)"},{"member","usr/include/fixture.h"},{"line",8}});
  check(match_abi(lead,annotation,false)["status"] == "exact_c_prototype","Exact ABI should join");
  auto relocated = annotation;
  relocated["source_position"]["supplier_file"] = "src/fixture.h";
  check(match_abi(lead,relocated,true)["source_position_join"] == "unique_packaged_basename_at_same_line" &&
        match_abi(lead,relocated,false)["status"] == "contradiction","Ambiguous relocated header accepted");
  relocated["source_position"]["supplier_line"] = "9";
  check(match_abi(lead,relocated,true)["status"] == "contradiction","Relocation suppressed a different declaration line");
  lead["signature"] = "long **(const char *, int)";
  check(match_abi(lead,annotation,false)["reason"] == "c_type_spelling_differs","Crossed return type accepted");
  auto examples = extract_witnesses(annotation,"fixture_one");
  check(examples.size() == 1 && examples[0]["arguments"] == array({"a",-1}) &&
        examples[0]["expected_return"] == array({"a",""}),"Documented literal values differ");
  annotation["doc"]["value"] = replace(annotation["doc"]["value"].asString(),"two strings","three strings");
  check(extract_witnesses(annotation,"fixture_one").empty(),"Unmatched literal count accepted");
  const auto read = facts(nodes[1],"Fixture.gir",{});
  const auto &out = read["parameters"][1];
  check(out["optional"]["value"] == true && out["nullable"]["value"] == false &&
        out["array"]["length_index"]["resolved_parameter"]["c_argument_index"] == 2u &&
        out["array"]["termination"]["value"] == false,"Output or receiver-relative length evidence differs");
  const auto read_lead = object({{"signature","int (Fixture *, char **, size_t *, GError **)"},
      {"member","usr/include/fixture.h"},{"line",22}});
  check(match_abi(read_lead,read,false)["status"] == "exact_c_prototype","Hidden error output changed C ABI");
  const auto conflict = facts(nodes[2],"Fixture.gir",{});
  check(conflict["parameters"][0]["nullable"]["status"] == "contradiction" &&
        conflict["parameters"][0]["array"]["length_index"]["status"] == "contradiction" &&
        match_abi(lead,conflict,false)["status"] == "contradiction","Contradictory roles admitted");
  std::cout << "Passed GIR role, default, ABI, indexed length, contradiction and literal witness controls.\n";
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
