#include "cache_manager.hpp"
#include <cassert>
#include <chrono>
#include <thread>

int main() {
    CacheManager cache(2);
    assert(cache.set("a", "1"));
    assert(cache.set("b", "2"));
    assert(cache.get("a") == "1");
    assert(!cache.get("missing"));
    assert(cache.timing_stats().get_requests == 2);
    assert(cache.timing_stats().get_hits == 1);
    assert(cache.timing_stats().get_misses == 1);
    assert(cache.timing_stats().get_time.count() >= 0);
    assert(cache.timing_stats().set_operations == 2);
    assert(cache.set("c", "3"));
    assert(!cache.contains("b"));
    assert(cache.contains("a") && cache.contains("c"));
    cache.remove("a");
    assert(cache.timing_stats().delete_operations == 1);
    assert(cache.timing_stats().capacity_evictions == 1);
    assert(cache.timing_stats().lru_evictions == 1);
    assert(cache.timing_stats().fifo_evictions == 0);
    assert(cache.size() == 1);
    assert(!cache.remove("missing"));
    assert(cache.timing_stats().delete_operations == 1);
    cache.clear();
    assert(cache.empty());
    assert(cache.timing_stats().capacity_evictions == 1);
    return 0;
}
