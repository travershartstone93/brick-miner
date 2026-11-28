#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <utility>
#include <vector>

extern "C" {
void* us_open(const char*);
uint32_t us_schema(const void*);
int32_t us_search2(const void*, const char*, const char*, const uint32_t*, const int64_t*,
                   uint32_t, uint32_t, uint32_t*, int64_t*, int64_t*, float*);
void us_close(void*);
}

int main(int argc, char **argv) {
  if (argc != 5) return 2;
  uint32_t limit = 0;
  const std::string_view bound(argv[4]);
  const auto [end, error] = std::from_chars(bound.data(), bound.data() + bound.size(), limit);
  if (error != std::errc{} || end != bound.data() + bound.size() || !limit || limit > 100000) return 2;
  auto *searcher = us_open(argv[1]);
  if (!searcher) return 3;
  if (us_schema(searcher) < 2) {
    us_close(searcher);
    return 3;
  }
  std::vector<uint32_t> shards(limit);
  std::vector<int64_t> pids(limit), docs(limit);
  std::vector<float> scores(limit);
  const int count = us_search2(searcher, argv[3], argv[2], nullptr, nullptr, 0, limit,
                               shards.data(), pids.data(), docs.data(), scores.data());
  us_close(searcher);
  if (count < 0 || uint32_t(count) >= limit ||
      std::any_of(shards.begin(), shards.begin() + count, [](uint32_t shard) { return shard != 0; })) return 4;
  std::vector<std::pair<int64_t, int64_t>> hits;
  for (int i = 0; i < count; ++i) hits.emplace_back(pids[i], docs[i]);
  std::sort(hits.begin(), hits.end());
  for (const auto &[pid, doc] : hits)
    std::printf("%lld\t%lld\n", static_cast<long long>(pid), static_cast<long long>(doc));
  return 0;
}
