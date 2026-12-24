#pragma once

#include "dictionary.h"

#include <functional>
#include <limits>
#include <list>
#include <stdexcept>
#include <vector>

template<class Key, class Value, class Hash = std::hash<Key>>
class HashDictionary : public IDictionary<Key, Value> {
    struct Entry {
        Key key;
        Value value;
    };

    using Bucket = std::list<Entry>;
    int startCapacity;

    std::vector<Bucket> buckets;
    int count = 0;
    Hash hash;

    int BucketIndex(const Key& key, int capacity) const {
        return static_cast<std::size_t>(hash(key)) % capacity;
    }

    void Rehash(int newCapacity) {
        // Модуль изменился, поэтому заново вычисляем номер корзины для каждой пары.
        std::vector<Bucket> newBuckets(newCapacity);
        for (const auto& bucket : buckets) {
            for (const Entry& entry : bucket) {
                int index = BucketIndex(entry.key, newCapacity);
                newBuckets[index].push_back(entry);
            }
        }
        buckets.swap(newBuckets);
    }

public:
    explicit HashDictionary(int initialCapacity = 8) : startCapacity(initialCapacity) {
        if (initialCapacity < 1) {
            throw std::invalid_argument("Нужно хотя бы одно место в хеш-таблице");
        }
        buckets.resize(initialCapacity);
    }

    int GetCount() const override {
        return count;
    }

    int GetCapacity() const override {
        return static_cast<int>(buckets.size());
    }

    Value* TryGet(const Key& key) override {
        int index = BucketIndex(key, GetCapacity());
        for (Entry& entry : buckets[index]) {
            if (entry.key == key) {
                return &entry.value;
            }
        }
        return nullptr;
    }

    const Value* TryGet(const Key& key) const override {
        int index = BucketIndex(key, GetCapacity());
        for (const Entry& entry : buckets[index]) {
            if (entry.key == key) {
                return &entry.value;
            }
        }
        return nullptr;
    }

    void Add(const Key& key, const Value& value) override {
        if (TryGet(key)) {
            throw std::invalid_argument("Ключ уже есть в словаре");
        }
        // Копируем пару до перестройки на случай, если value взято из этой таблицы.
        Entry entry{key, value};
        // При загрузке больше половины растём раньше, если цепочка уже занята.
        int capacity = GetCapacity();
        bool collision = !buckets[BucketIndex(key, capacity)].empty();
        if (count + 1 == capacity || (collision && count > capacity / 2)) {
            if (GetCapacity() > std::numeric_limits<int>::max() / 2) {
                throw std::length_error("Достигнут предел числа корзин");
            }
            Rehash(GetCapacity() * 2);
        }
        int index = BucketIndex(entry.key, GetCapacity());
        buckets[index].push_back(entry);
        ++count;
    }

    void Remove(const Key& key) override {
        int index = BucketIndex(key, GetCapacity());
        Bucket& bucket = buckets[index];
        for (auto it = bucket.begin(); it != bucket.end(); ++it) {
            if (it->key == key) {
                bucket.erase(it);
                --count;
                if (GetCapacity() > startCapacity && count <= GetCapacity() / 4) {
                    Rehash(GetCapacity() / 2);
                }
                return;
            }
        }
        throw std::out_of_range("Ключ не найден");
    }

    void Clear() override {
        buckets.clear();
        buckets.resize(startCapacity);
        count = 0;
    }
};
