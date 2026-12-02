#include "hash_table.hpp"

#include <cassert>
#include <cmath>
#include <stdexcept>
#include <string>

int main() {
    HashTable table(1, 0.75);

    assert(table.empty());
    assert(table.size() == 0);
    assert(table.bucket_count() == 1);
    assert(table.load_factor() == 0.0);
    assert(!table.contains("missing"));
    assert(table.find("missing") == nullptr);

    table.insert_or_assign("name", "MemDB");
    assert(!table.empty());
    assert(table.size() == 1);
    assert(table.bucket_count() > 1);
    assert(table.load_factor() <= table.max_load_factor());
    assert(table.contains("name"));
    assert(table.find("name") != nullptr);
    assert(table.find("name")->value == "MemDB");

    CacheEntry* stable_entry = table.find("name");
    table.insert_or_assign("name", "Updated MemDB");
    assert(table.size() == 1);
    assert(table.find("name") == stable_entry);
    assert(table.find("name")->value == "Updated MemDB");

    table.insert_or_assign("language", "C++");
    assert(table.size() == 2);
    assert(table.find("language")->value == "C++");

    const HashTable& read_only_table = table;
    const CacheEntry* entry = read_only_table.find("name");
    assert(entry != nullptr);
    assert(entry->value == "Updated MemDB");
    assert(read_only_table.contains("language"));

    assert(!table.remove("missing"));
    assert(table.size() == 2);
    assert(table.remove("name"));
    assert(!table.contains("name"));
    assert(table.size() == 1);
    assert(!table.remove("name"));

    table.clear();
    assert(table.empty());
    assert(table.size() == 0);
    assert(table.find("language") == nullptr);

    HashTable collision_table(1, 0.75);
    for (int index = 0; index < 256; ++index) {
        collision_table.insert_or_assign(
            "key-" + std::to_string(index),
            "value-" + std::to_string(index));
    }
    assert(collision_table.bucket_count() > 1);
    assert(collision_table.size() == 256);
    for (int index = 0; index < 256; ++index) {
        const auto key = "key-" + std::to_string(index);
        assert(collision_table.find(key)->value ==
               "value-" + std::to_string(index));
    }

    const std::size_t before_update = collision_table.bucket_count();
    collision_table.insert_or_assign("key-10", "updated");
    assert(collision_table.size() == 256);
    assert(collision_table.bucket_count() == before_update);
    assert(collision_table.find("key-10")->value == "updated");
    assert(collision_table.remove("key-10"));
    assert(collision_table.size() == 255);
    assert(!collision_table.contains("key-10"));

    collision_table.clear();
    assert(collision_table.empty());
    assert(collision_table.bucket_count() == before_update);
    collision_table.insert_or_assign("after-clear", "works");
    assert(collision_table.find("after-clear")->value == "works");

    HashTable explicit_table(2, 0.75);
    explicit_table.insert_or_assign("large", std::string(4096, 'x'));
    CacheEntry* large_entry = explicit_table.find("large");
    explicit_table.rehash(64);
    assert(explicit_table.find("large") == large_entry);
    assert(explicit_table.find("large")->value.size() == 4096);
    assert(explicit_table.bucket_count() == 64);

    bool invalid_factor_rejected = false;
    try {
        HashTable invalid(4, 0.0);
    } catch (const std::invalid_argument&) {
        invalid_factor_rejected = true;
    }
    assert(invalid_factor_rejected);

    invalid_factor_rejected = false;
    try {
        explicit_table.max_load_factor(-1.0);
    } catch (const std::invalid_argument&) {
        invalid_factor_rejected = true;
    }
    assert(invalid_factor_rejected);
    assert(std::isfinite(explicit_table.load_factor()));

    return 0;
}