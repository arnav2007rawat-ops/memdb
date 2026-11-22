#include "cache_manager.hpp"
#include "fifo_policy.hpp"
#include "lru_policy.hpp"

#include <limits>

CacheManager::CacheManager(std::size_t capacity, EvictionPolicyType type)
    : CacheManager(capacity, type == EvictionPolicyType::LRU
        ? std::unique_ptr<EvictionPolicy>(new LRUPolicy)
        : std::unique_ptr<EvictionPolicy>(new FIFOPolicy)) {
    policy_type_ = type;
    known_policy_ = true;
}

CacheManager::CacheManager(std::size_t capacity,
                           std::unique_ptr<EvictionPolicy> policy)
    : policy_(std::move(policy)),
      capacity_(capacity),
      policy_type_(EvictionPolicyType::LRU),
      known_policy_(false) {
    if (!policy_) {
        policy_ = std::unique_ptr<EvictionPolicy>(new LRUPolicy);
        policy_type_ = EvictionPolicyType::LRU;
        known_policy_ = true;
    } else if (dynamic_cast<LRUPolicy*>(policy_.get()) != nullptr) {
        policy_type_ = EvictionPolicyType::LRU;
        known_policy_ = true;
    } else if (dynamic_cast<FIFOPolicy*>(policy_.get()) != nullptr) {
        policy_type_ = EvictionPolicyType::FIFO;
        known_policy_ = true;
    }
}

bool CacheManager::set(const std::string& key, const std::string& value) {
    const bool stored = set_value(key, value);
    if (stored) {
        ++timing_stats_.set_operations;
    }
    return stored;
}

bool CacheManager::set_value(const std::string& key, const std::string& value) {
    expire_entries();
    if (capacity_ == 0) return false;
    CacheEntry* entry = table_.find(key);
    const bool existing = entry != nullptr;
    const std::size_t previous_memory =
        existing ? entry_memory_usage(*entry) : 0;
    table_.insert_or_assign(key, value);
    entry = table_.find(key);
    entry->created_at = std::chrono::steady_clock::now();
    entry->has_expiration = false;
    entry->expires_at = {};
    const std::size_t updated_memory = entry_memory_usage(*entry);
    if (existing) {
        if (updated_memory >= previous_memory) {
            add_memory_usage(updated_memory - previous_memory);
        } else {
            remove_memory_usage(previous_memory - updated_memory);
        }
    } else {
        add_memory_usage(updated_memory);
    }
    if (existing) policy_->on_access(key); else policy_->on_insert(key);
    evict_if_needed();
    return table_.contains(key);
}

bool CacheManager::set(const std::string& key, const std::string& value,
                       std::chrono::milliseconds ttl) {
    if (!set_value(key, value)) return false;
    CacheEntry* entry = table_.find(key);
    entry->has_expiration = true;
    entry->expires_at = entry->created_at + ttl;
    expirations_.push({entry->expires_at, key});
    expire_entries();
    const bool stored = table_.contains(key);
    if (stored) {
        ++timing_stats_.set_operations;
    }
    return stored;
}

void CacheManager::expire_entries() {
    const auto now = std::chrono::steady_clock::now();
    while (!expirations_.empty() && expirations_.top().expires_at <= now) {
        const ExpirationRecord record = expirations_.pop();
        CacheEntry* entry = table_.find(record.key);
        if (entry && entry->has_expiration && entry->expires_at == record.expires_at) {
            const std::size_t memory = entry_memory_usage(*entry);
            policy_->on_remove(record.key);
            if (table_.remove(record.key)) {
                remove_memory_usage(memory);
                ++timing_stats_.ttl_expirations;
            }
        }
    }
}

std::size_t CacheManager::purge_expired() {
    const auto before = table_.size();
    expire_entries();
    return before - table_.size();
}

void CacheManager::evict_if_needed() {
    while (table_.size() > capacity_) {
        const std::optional<std::string> key = policy_->evict_key();
        if (!key) break;
        CacheEntry* entry = table_.find(*key);
        const std::size_t memory = entry ? entry_memory_usage(*entry) : 0;
        policy_->on_remove(*key);
        if (table_.remove(*key)) {
            remove_memory_usage(memory);
            ++timing_stats_.capacity_evictions;
            if (known_policy_) {
                if (policy_type_ == EvictionPolicyType::LRU) {
                    ++timing_stats_.lru_evictions;
                } else {
                    ++timing_stats_.fifo_evictions;
                }
            }
        }
    }
}

std::optional<std::string> CacheManager::get(const std::string& key) {
    const auto started = std::chrono::steady_clock::now();
    ++timing_stats_.get_requests;
    expire_entries();
    CacheEntry* entry = table_.find(key);
    if (!entry) {
        ++timing_stats_.get_misses;
        timing_stats_.get_time += std::chrono::steady_clock::now() - started;
        return std::nullopt;
    }
    policy_->on_access(key);
    ++timing_stats_.get_hits;
    timing_stats_.get_time += std::chrono::steady_clock::now() - started;
    return entry->value;
}
bool CacheManager::get(const std::string& key, std::string& value) {
    auto result = get(key);
    if (!result) return false;
    value = *result;
    return true;
}
bool CacheManager::contains(const std::string& key) {
    expire_entries();
    return table_.contains(key);
}
bool CacheManager::remove(const std::string& key) {
    expire_entries();
    CacheEntry* entry = table_.find(key);
    if (!entry) return false;
    const std::size_t memory = entry_memory_usage(*entry);
    policy_->on_remove(key);
    const bool removed = table_.remove(key);
    if (removed) {
        remove_memory_usage(memory);
        ++timing_stats_.delete_operations;
    }
    return removed;
}
void CacheManager::clear() {
    table_.clear();
    policy_->clear();
    expirations_.clear();
    current_memory_usage_ = 0;
}
std::size_t CacheManager::size() {
    expire_entries();
    return table_.size();
}

std::size_t CacheManager::entry_memory_usage(const CacheEntry& entry) {
    constexpr std::size_t node_link_bytes = sizeof(void*);
    std::size_t result = sizeof(CacheEntry) + node_link_bytes;
    const std::size_t key_bytes = entry.key.size();
    const std::size_t value_bytes = entry.value.size();
    if (result > std::numeric_limits<std::size_t>::max() - key_bytes) {
        return std::numeric_limits<std::size_t>::max();
    }
    result += key_bytes;
    if (result > std::numeric_limits<std::size_t>::max() - value_bytes) {
        return std::numeric_limits<std::size_t>::max();
    }
    return result + value_bytes;
}

void CacheManager::add_memory_usage(std::size_t bytes) {
    const std::size_t maximum = std::numeric_limits<std::size_t>::max();
    if (bytes > maximum - current_memory_usage_) {
        current_memory_usage_ = maximum;
    } else {
        current_memory_usage_ += bytes;
    }
    if (current_memory_usage_ > peak_memory_usage_) {
        peak_memory_usage_ = current_memory_usage_;
    }
}

void CacheManager::remove_memory_usage(std::size_t bytes) {
    current_memory_usage_ =
        bytes > current_memory_usage_ ? 0 : current_memory_usage_ - bytes;
}
