#include "cache_manager.hpp"
#include <cassert>
#include <chrono>
#include <thread>

int main() {
    CacheManager cache(4);
    cache.set("short", "value", std::chrono::milliseconds(20));
    const std::size_t before_expiration = cache.current_memory_usage();
    assert(before_expiration > 0);
    assert(cache.contains("short"));
    std::this_thread::sleep_for(std::chrono::milliseconds(35));
    assert(!cache.contains("short"));
    assert(cache.current_memory_usage() == 0);
    assert(cache.peak_memory_usage() == before_expiration);
    assert(cache.timing_stats().ttl_expirations == 1);
    assert(cache.timing_stats().capacity_evictions == 0);
    assert(cache.timing_stats().delete_operations == 0);
    assert(cache.purge_expired() == 0);
    assert(cache.timing_stats().ttl_expirations == 1);
    assert(!cache.set("instant", "x", std::chrono::milliseconds(0)));
    assert(!cache.contains("instant"));
    assert(cache.timing_stats().ttl_expirations == 2);
    assert(cache.timing_stats().set_operations == 1);

    CacheManager refreshed(2);
    assert(refreshed.set("renewed", "old", std::chrono::milliseconds(20)));
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    assert(refreshed.set("renewed", "new", std::chrono::milliseconds(60)));
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
    assert(refreshed.contains("renewed"));
    assert(refreshed.timing_stats().ttl_expirations == 0);
    assert(refreshed.purge_expired() == 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(45));
    assert(!refreshed.contains("renewed"));
    assert(refreshed.timing_stats().ttl_expirations == 1);
    return 0;
}
