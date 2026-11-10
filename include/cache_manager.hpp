#pragma once

#include "eviction_policy.hpp"
#include "hash_table.hpp"
#include "min_heap.hpp"
#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>

enum class EvictionPolicyType { LRU, FIFO };

struct CacheTimingStats {
    std::size_t get_requests = 0;
    std::size_t get_hits = 0;
    std::size_t get_misses = 0;
    std::chrono::nanoseconds get_time{};
    std::size_t set_operations = 0;
    std::size_t delete_operations = 0;
    std::size_t capacity_evictions = 0;
    std::size_t lru_evictions = 0;
    std::size_t fifo_evictions = 0;
    std::size_t ttl_expirations = 0;
};

class CacheManager {
public:
    explicit CacheManager(std::size_t capacity,
                           EvictionPolicyType policy = EvictionPolicyType::LRU);
    CacheManager(std::size_t capacity, std::unique_ptr<EvictionPolicy> policy);

    bool set(const std::string& key, const std::string& value);
    bool set(const std::string& key, const std::string& value,
             std::chrono::milliseconds ttl);
    std::optional<std::string> get(const std::string& key);
    bool get(const std::string& key, std::string& value);
    bool contains(const std::string& key);
    bool remove(const std::string& key);
    void clear();
    std::size_t size();
    bool empty() { return size() == 0; }
    std::size_t capacity() const { return capacity_; }
    std::size_t purge_expired();
    const CacheTimingStats& timing_stats() const { return timing_stats_; }

private:
    bool set_value(const std::string& key, const std::string& value);
    void expire_entries();
    void evict_if_needed();
    HashTable table_;
    std::unique_ptr<EvictionPolicy> policy_;
    MinHeap expirations_;
    std::size_t capacity_;
    CacheTimingStats timing_stats_;
    EvictionPolicyType policy_type_;
    bool known_policy_;
};