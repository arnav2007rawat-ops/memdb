#include "cache_manager.hpp"
#include <cassert>

int main() {
    CacheManager fifo(2, EvictionPolicyType::FIFO);
    fifo.set("a", "1"); fifo.set("b", "2");
    const std::size_t before_eviction = fifo.current_memory_usage();
    fifo.get("a");
    fifo.set("c", "3");
    assert(!fifo.contains("a"));
    assert(fifo.contains("b") && fifo.contains("c"));
    assert(fifo.current_memory_usage() == before_eviction);
    assert(fifo.timing_stats().capacity_evictions == 1);
    assert(fifo.timing_stats().fifo_evictions == 1);
    assert(fifo.timing_stats().lru_evictions == 0);
    assert(fifo.timing_stats().set_operations == 3);
    return 0;
}
