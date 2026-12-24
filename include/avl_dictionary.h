#pragma once

#include "dictionary.h"
#include "tree/BinarySearchTree.h"

#include <limits>
#include <stdexcept>

template<class Key, class Value>
class AvlDictionary : public IDictionary<Key, Value> {
    struct Entry {
        Key key;
        // Дерево выдаёт константную запись. Разрешаем менять только счётчик.
        mutable Value value{};

        bool operator<(const Entry& other) const {
            return key < other.key;
        }
    };

    AVLTree<Entry> tree;

public:
    int GetCount() const override {
        return tree.get_count();
    }

    int GetCapacity() const override {
        return std::numeric_limits<int>::max();
    }

    bool ContainsKey(const Key& key) const override {
        return tree.contains(Entry{key});
    }

    Value& At(const Key& key) override {
        return tree.find(Entry{key}).value;
    }

    void Add(const Key& key, const Value& value) override {
        if (GetCount() == GetCapacity()) {
            throw std::length_error("Достигнут предел числа узлов");
        }
        if (!tree.insert(Entry{key, value})) {
            throw std::invalid_argument("Ключ уже есть в словаре");
        }
    }

    void Remove(const Key& key) override {
        tree.remove(Entry{key});
    }

    void Clear() override {
        tree.clear();
    }

    bool IsBalanced() const {
        return tree.check_invariants();
    }
};
