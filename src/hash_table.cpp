#include "hash_table.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

HashTable::HashTable(std::size_t bucket_count, double max_load_factor)
    : buckets_(bucket_count == 0 ? 1 : bucket_count),
      entry_count_(0),
      max_load_factor_(max_load_factor) {
    if (!std::isfinite(max_load_factor_) || max_load_factor_ <= 0.0) {
        throw std::invalid_argument("maximum load factor must be positive");
    }
}

void HashTable::insert_or_assign(const std::string& key,
                                 const std::string& value) {
    LinkedList& bucket = buckets_[bucket_index(key)];
    const bool existing = bucket.contains(key);
    if (!existing) {
        grow_for_insert();
    }

    LinkedList& target_bucket = buckets_[bucket_index(key)];
    target_bucket.insert_or_assign(key, value);
    if (!existing) {
        ++entry_count_;
    }
}

CacheEntry* HashTable::find(const std::string& key) {
    return buckets_[bucket_index(key)].find(key);
}

const CacheEntry* HashTable::find(const std::string& key) const {
    return buckets_[bucket_index(key)].find(key);
}

bool HashTable::contains(const std::string& key) const {
    return find(key) != nullptr;
}

bool HashTable::remove(const std::string& key) {
    if (buckets_[bucket_index(key)].remove(key)) {
        --entry_count_;
        return true;
    }
    return false;
}

std::size_t HashTable::size() const {
    return entry_count_;
}

bool HashTable::empty() const {
    return entry_count_ == 0;
}

void HashTable::clear() {
    for (LinkedList& bucket : buckets_) {
        bucket.clear();
    }
    entry_count_ = 0;
}

std::size_t HashTable::bucket_count() const {
    return buckets_.size();
}

double HashTable::load_factor() const {
    return static_cast<double>(entry_count_) /
           static_cast<double>(buckets_.size());
}

double HashTable::max_load_factor() const {
    return max_load_factor_;
}

void HashTable::max_load_factor(double value) {
    if (!std::isfinite(value) || value <= 0.0) {
        throw std::invalid_argument("maximum load factor must be positive");
    }
    max_load_factor_ = value;
    if (load_factor() > max_load_factor_) {
        const auto required = static_cast<std::size_t>(
            std::ceil(static_cast<double>(entry_count_) / max_load_factor_));
        rehash(required > buckets_.size() ? required : buckets_.size());
    }
}

void HashTable::rehash(std::size_t new_bucket_count) {
    if (new_bucket_count == 0) {
        new_bucket_count = 1;
    }

    std::vector<LinkedList> new_buckets(new_bucket_count);
    for (LinkedList& old_bucket : buckets_) {
        LinkedList::Node* current = old_bucket.head_;
        while (current != nullptr) {
            LinkedList::Node* next = current->next;
            const std::size_t index =
                hash_key(current->entry.key) % new_bucket_count;
            current->next = new_buckets[index].head_;
            new_buckets[index].head_ = current;
            ++new_buckets[index].entry_count_;
            current = next;
        }
        old_bucket.head_ = nullptr;
        old_bucket.entry_count_ = 0;
    }
    buckets_.swap(new_buckets);
}

void HashTable::grow_for_insert() {
    const double next_load =
        static_cast<double>(entry_count_ + 1) /
        static_cast<double>(buckets_.size());
    if (next_load <= max_load_factor_) {
        return;
    }

    const std::size_t maximum = std::numeric_limits<std::size_t>::max();
    if (buckets_.size() > maximum / 2) {
        throw std::length_error("hash table cannot grow further");
    }

    std::size_t new_bucket_count = buckets_.size() * 2;
    const auto required = static_cast<std::size_t>(
        std::ceil(static_cast<double>(entry_count_ + 1) /
                  max_load_factor_));
    if (required > new_bucket_count) {
        new_bucket_count = required;
    }
    rehash(new_bucket_count);
}

std::size_t HashTable::hash_key(const std::string& key) {
    std::size_t hash = 14695981039346656037ull;

    for (unsigned char character : key) {
        hash ^= character;
        hash *= 1099511628211ull;
    }

    return hash;
}

std::size_t HashTable::bucket_index(const std::string& key) const {
    return hash_key(key) % buckets_.size();
}
