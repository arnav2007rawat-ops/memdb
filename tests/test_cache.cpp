#include "cache_manager.hpp"
#include <cassert>
#include <chrono>
#include <thread>

int main() {
    CacheManager cache(2);
    assert(cache.current_memory_usage() == 0);
    assert(cache.peak_memory_usage() == 0);
    assert(cache.set("a", "1"));
    const std::size_t first_usage = cache.current_memory_usage();
    assert(first_usage > 0);
    assert(cache.peak_memory_usage() == first_usage);
    assert(cache.set("b", "2"));
    const std::size_t two_entry_usage = cache.current_memory_usage();
    assert(two_entry_usage > first_usage);
    assert(cache.peak_memory_usage() == two_entry_usage);
    assert(cache.get("a") == "1");
    assert(!cache.get("missing"));
    assert(cache.timing_stats().get_requests == 2);
    assert(cache.timing_stats().get_hits == 1);
    assert(cache.timing_stats().get_misses == 1);
    assert(cache.timing_stats().get_time.count() >= 0);
    assert(cache.timing_stats().set_operations == 2);
    assert(cache.set("a", std::string(100, 'x')));
    const std::size_t larger_update_usage = cache.current_memory_usage();
    assert(larger_update_usage > two_entry_usage);
    assert(cache.set("a", "small"));
    const std::size_t smaller_update_usage = cache.current_memory_usage();
    assert(smaller_update_usage < larger_update_usage);
    assert(cache.size() == 2);
    assert(cache.set("c", "3"));
    assert(!cache.contains("b"));
    assert(cache.contains("a") && cache.contains("c"));
    assert(cache.current_memory_usage() < larger_update_usage);
    cache.remove("a");
    const std::size_t after_delete_usage = cache.current_memory_usage();
    assert(cache.timing_stats().delete_operations == 1);
    assert(cache.timing_stats().capacity_evictions == 1);
    assert(cache.timing_stats().lru_evictions == 1);
    assert(cache.timing_stats().fifo_evictions == 0);
    assert(cache.size() == 1);
    assert(after_delete_usage > 0);
    assert(!cache.remove("missing"));
    assert(cache.timing_stats().delete_operations == 1);
    assert(cache.current_memory_usage() == after_delete_usage);
    cache.clear();
    assert(cache.empty());
    assert(cache.current_memory_usage() == 0);
    assert(cache.peak_memory_usage() >= larger_update_usage);
    assert(cache.timing_stats().capacity_evictions == 1);
    return 0;
}
