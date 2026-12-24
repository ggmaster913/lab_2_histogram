#pragma once

#include "LR2/dynamicArray.h"
#include "LR2/LinkedList.h"
#include "dictionary.h"

#include <functional>
#include <limits>
#include <stdexcept>

template<class Key, class Value, class Hash = std::hash<Key>>
class HashDictionary : public IDictionary<Key, Value> {
    struct Entry {
        Key key;
        Value value;
    };

    using Bucket = LinkedList<Entry>;
    int startCapacity;

    DynamicArray<Bucket> buckets;
    int count = 0;
    Hash hash;

    int BucketIndex(const Key& key, int capacity) const {
        return static_cast<std::size_t>(hash(key)) % capacity;
    }

    void Rehash(int newCapacity) {
        // Модуль изменился, поэтому заново вычисляем номер бакета для каждой пары.
        DynamicArray<Bucket> newBuckets(newCapacity);
        for (const auto& bucket : buckets) {
            for (const Entry& entry : bucket) {
                int index = BucketIndex(entry.key, newCapacity);
                newBuckets[index].Append(entry);
            }
        }
        buckets.swap(newBuckets);
    }

public:
    explicit HashDictionary(int initialCapacity = 8)
        : startCapacity(initialCapacity), buckets(initialCapacity) {
        if (initialCapacity < 1) {
            throw std::invalid_argument("Нужно хотя бы одно место в хеш-таблице");
        }
    }

    int GetCount() const override {
        return count;
    }

    int GetCapacity() const override {
        return buckets.get_size();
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
        bool collision = buckets[BucketIndex(key, capacity)].GetLength() != 0;
        if (count + 1 == capacity || (collision && count > capacity / 2)) {
            if (GetCapacity() > std::numeric_limits<int>::max() / 2) {
                throw std::length_error("Достигнут предел числа бакетов");
            }
            Rehash(GetCapacity() * 2);
        }
        int index = BucketIndex(entry.key, GetCapacity());
        buckets[index].Append(entry);
        ++count;
    }

    void Remove(const Key& key) override {
        int index = BucketIndex(key, GetCapacity());
        Bucket& bucket = buckets[index];
        bool removed = bucket.RemoveFirst([&](const Entry& entry) {
            return entry.key == key;
        });
        if (!removed) throw std::out_of_range("Ключ не найден");
        --count;
        if (GetCapacity() > startCapacity && count <= GetCapacity() / 4) {
            Rehash(GetCapacity() / 2);
        }
    }

    void Clear() override {
        DynamicArray<Bucket> empty(startCapacity);
        buckets.swap(empty);
        count = 0;
    }
};
