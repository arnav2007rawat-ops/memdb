#pragma once

#include "linked_list.hpp"

#include <cstddef>
#include <string>
#include <vector>

class HashTable {
public:
    explicit HashTable(std::size_t bucket_count = 16,
                       double max_load_factor = 0.75);

    void insert_or_assign(const std::string& key, const std::string& value);
    CacheEntry* find(const std::string& key);
    const CacheEntry* find(const std::string& key) const;
    bool contains(const std::string& key) const;
    bool remove(const std::string& key);

    std::size_t size() const;
    bool empty() const;
    void clear();
    std::size_t bucket_count() const;
    double load_factor() const;
    double max_load_factor() const;
    void max_load_factor(double value);
    void rehash(std::size_t new_bucket_count);

private:
    static std::size_t hash_key(const std::string& key);
    std::size_t bucket_index(const std::string& key) const;
    void grow_for_insert();

    std::vector<LinkedList> buckets_;
    std::size_t entry_count_;
    double max_load_factor_;
};