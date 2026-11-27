#include <cstdint>
#include <cstdio>
#include <charconv>
#include <string_view>

extern "C" {
void* us_open(const char*);
uint32_t us_schema(const void*);
int32_t us_search(const void*, const char*, const char*, uint32_t, uint32_t*, int64_t*, float*);
int32_t us_search2(const void*, const char*, const char*, const uint32_t*, const int64_t*,
                   uint32_t, uint32_t, uint32_t*, int64_t*, int64_t*, float*);
void us_close(void*);
}

int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) return 2;
    int64_t requested = 0;
    if (argc == 4) {
        const std::string_view id(argv[3]);
        const auto [end, error] = std::from_chars(id.data(), id.data() + id.size(), requested);
        if (error != std::errc{} || end != id.data() + id.size() || requested <= 0) return 2;
    }
    auto* searcher = us_open(argv[1]);
    if (!searcher || us_schema(searcher) < 2) return 3;
    uint32_t shard = 0;
    int64_t pid = 0, found = 0;
    float score = 0;
    const uint32_t source_shard = 0;
    const int count = requested ? us_search2(searcher, argv[2], "contract", &source_shard,
                                               &requested, 1, 1, &shard, &pid, &found, &score)
                                : us_search(searcher, argv[2], nullptr, 1, &shard, &pid, &score);
    us_close(searcher);
    if (count != 1 || shard != 0 || (requested && requested != found)) return 4;
    std::printf("%lld\n", static_cast<long long>(pid));
}
