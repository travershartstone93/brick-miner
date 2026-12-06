#pragma once
#include "evidence.hpp"

namespace miner::program::followthrough {
constexpr std::uint64_t mib = 1024 * 1024;
J pin(const Path &file);
void publish(const Path &file, const J &value);
RunOptions bounded(int ms = 25000, std::size_t max_output = mib);
bool release_token(const std::string &text);
std::string lower(std::string text);
std::string package_member(const Path &package, const std::string &member,
                           std::size_t limit);

struct Cache {
  Path dir;
  bool offline;
  std::uint64_t download_limit, scratch_limit, previously_reserved = 0, reserved = 0;
  J transfers = array();

  void headroom(std::uint64_t additional) const;
  J store(const std::string &data);
  J fetch(const std::string &url, std::uint64_t limit, const std::string &algorithm,
          const std::string &digest, const Path &local = {});
  J git_archive(const std::string &url, const std::string &ref,
                const std::string &algorithm, const std::string &digest);
};

struct Archive {
  std::set<std::string> members;
  std::string root;
  bool contains(const std::string &relative) const;
};
struct Release {
  J proof;
  Archive files;
};

bool arch_row(const J &row);
J resolve_package(Cache &cache, const J &row, const J &keyring);
Release resolve(Cache &cache, const J &row, const J &keyring);
}
