#pragma once

#include "LR2/dynamicArray.h"
#include "LR2/LinkedList.h"
#include "dictionary.h"

#include <cstddef>
#include <functional>
#include <limits>
#include <stdexcept>

// В каждом бакете храним цепочку пар «ключ — значение».
template<class Key, class Value, class Equal = std::equal_to<Key>>
class HashDictionary : public IDictionary<Key, Value> {
    struct Entry {
        Key key;
        Value value;
    };

    // FIXED Поиск, проверка повтора и удаление используют одно отношение равенства.
    Equal equal;

    using Bucket = LinkedList<Entry>;
    int startCapacity;

    DynamicArray<Bucket> buckets;
    int count = 0; // кол во ключей
    // Хеш выбирается при создании таблицы. Тип словаря от него не зависит.
    using HashFunction = std::size_t (*)(const Key&);
    HashFunction hash;

    // Получаем индекс от 0 до capacity − 1. Разные ключи могут дать один индекс.
    int BucketIndex(const Key& key, int capacity) const {
        return hash(key) % capacity;
    }

    // Переносим записи в новый массив и пересчитываем индексы под его размер.
    void Rehash(int newCapacity) {
        // Например, при переходе с 8 бакетов на 16 ключ 26 переходит из бакета 3 в 11.
        DynamicArray<Bucket> newBuckets(newCapacity);
        for (const Bucket& bucket : buckets) {
            for (const Entry& entry : bucket) {
                int index = BucketIndex(entry.key, newCapacity);
                newBuckets[index].Append(entry);
            }
        }
        buckets.swap(newBuckets);
    }

public:
    // FIXED Размер по умолчанию задаёт сама таблица.
    static constexpr int DefaultCapacity = 8;

    // Запоминаем начальное число бакетов, чтобы при сжатии не уйти ниже него.
    explicit HashDictionary(HashFunction function, int initialCapacity = DefaultCapacity, Equal same = {})
        : equal(same), startCapacity(initialCapacity), buckets(initialCapacity), hash(function) {
        if (!hash) throw std::invalid_argument("Нужна хеш-функция");
        if (initialCapacity < 1) {
            throw std::invalid_argument("Нужно хотя бы одно место в хеш-таблице");
        }
    }

    // Считаем все ключи, включая несколько записей в одном бакете.
    int GetCount() const override {
        return count;
    }

    // Возвращаем длину массива бакетов, включая пустые бакеты.
    int GetCapacity() const override {
        return buckets.get_size();
    }

    // FIXED Номер бакета доступен только у хеш-таблицы для проверки коллизий.
    int GetBucket(const Key& key) const {
        return BucketIndex(key, GetCapacity());
    }

    // Ищем в одной цепочке. Возвращаем адрес значения или nullptr, если ключа нет.
    // После перестройки старый адрес использовать нельзя.
    Value* TryGet(const Key& key) override {
        int index = BucketIndex(key, GetCapacity());
        for (Entry& entry : buckets[index]) {
            if (equal(entry.key, key)) {
                return &entry.value;
            }
        }
        return nullptr;
    }

    // Вариант для чтения. Сверяем весь ключ, потому что индексы могут совпасть.
    const Value* TryGet(const Key& key) const override {
        int index = BucketIndex(key, GetCapacity());
        for (const Entry& entry : buckets[index]) {
            if (equal(entry.key, key)) {
                return &entry.value;
            }
        }
        return nullptr;
    }

    // Добавляем пару в хвост цепочки. Повторный ключ считаем ошибкой.
    void Add(const Key& key, const Value& value) override {
        if (TryGet(key)) {
            throw std::invalid_argument("Ключ уже есть в словаре");
        }
        // Копируем пару до перестройки на случай, если value взято из этой таблицы.
        Entry entry{key, value};
        // Удваиваем массив перед заполнением или при коллизии, если загрузка уже больше половины.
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

    // Удаляем запись по ключу. При загрузке до четверти включительно пробуем сжать таблицу.
    void Remove(const Key& key) override {
        int index = BucketIndex(key, GetCapacity());
        Bucket& bucket = buckets[index];
        bool removed = bucket.RemoveFirst([&](const Entry& entry) {
            return equal(entry.key, key);
        });
        if (!removed) throw std::out_of_range("Ключ не найден");
        --count;
        if (GetCapacity() > startCapacity && count <= GetCapacity() / 4) {
            Rehash(GetCapacity() / 2);
        }
    }

    // Заменяем таблицу пустой исходного размера. Старые цепочки освободятся при выходе.
    void Clear() override {
        DynamicArray<Bucket> empty(startCapacity);
        buckets.swap(empty);
        count = 0;
    }
};
