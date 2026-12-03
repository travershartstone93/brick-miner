#pragma once
#include "common.hpp"
#include "gir_document.hpp"

namespace gir_annotation {
using namespace miner;
constexpr auto schema = "unllm.signed-gir-annotations/1";
constexpr auto parser_policy = "https://gnome.pages.gitlab.gnome.org/glib/coverage/girepository/girparser.c.gcov.html";

std::string_view attr(pugi::xml_node node, const char *name);
bool identifier(std::string_view text);
J location(pugi::xml_node node, const std::string &member, const std::vector<std::size_t> &line_breaks);
J facts(pugi::xml_node node, const std::string &member, const std::vector<std::size_t> &line_breaks);
J match_abi(const J &lead, const J &annotation, bool unique_archive_basename);
J extract_witnesses(const J &annotation, const std::string &symbol);
J build(const Path &handoff, const std::string &handoff_pin, const Path &batch, const std::string &batch_pin,
        const std::string &source_filter);
}
