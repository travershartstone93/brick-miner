#pragma once
#include <pugixml.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace gir {
struct Document {
  pugi::xml_document xml;

  explicit Document(std::string_view bytes) {
    const auto result = xml.load_buffer(bytes.data(),bytes.size());
    if (!result)
      throw std::runtime_error(std::string("Cannot parse GIR: ") + result.description());
    const auto root = xml.document_element();
    if (std::string_view(root.name()) != "repository" ||
        std::string_view(root.attribute("xmlns").value()) != "http://www.gtk.org/introspection/core/1.0" ||
        std::string_view(root.attribute("xmlns:c").value()) != "http://www.gtk.org/introspection/c/1.0")
      throw std::runtime_error("Expected standard GIR repository namespaces");
  }

  std::vector<pugi::xml_node> callables() const {
    std::vector<pugi::xml_node> result;
    for (const auto &match : xml.select_nodes(
        "/repository/namespace//*[self::function or self::method or self::constructor][@c:identifier]"))
      result.push_back(match.node());
    return result;
  }

  std::vector<pugi::xml_node> functions_named(std::string_view identifier) const {
    std::vector<pugi::xml_node> result;
    for (const auto node : callables())
      if (std::string_view(node.name()) == "function" && node.attribute("c:identifier").value() == identifier)
        result.push_back(node);
    return result;
  }
};
}
