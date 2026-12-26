#pragma once

#include "dictionary.h"
#include "tree/BinarySearchTree.h"

#include <functional>
#include <limits>
#include <stdexcept>

// Адаптер позволяет работать с деревом из ЛР 1 через общий интерфейс словаря.
template<class Key, class Value, class Compare = std::less<Key>>
class AvlDictionary : public IDictionary<Key, Value> {
    struct Entry {
        Key key;
        // Поле mutable позволяет обновлять статистику, сохраняя ключ на месте.
        mutable Value value{};
    };

    // FIXED Сравниваем только ключи в том же порядке, что и границы.
    struct EntryLess {
        Compare less;
        bool operator()(const Entry& a, const Entry& b) const {
            return less(a.key, b.key);
        }
    };
    AVLTree<Entry, EntryLess> tree;

public:
    explicit AvlDictionary(Compare less = {}) : tree(EntryLess{less}) {}

    // Каждый узел дерева хранит одну пару «ключ — значение».
    int GetCount() const override {
        return tree.get_count();
    }

    // Узлы выделяются по одному. Верхний предел задаёт тип счётчика.
    int GetCapacity() const override {
        return std::numeric_limits<int>::max();
    }

    // Ищем узел по ключу и даём доступ к его значению для изменения.
    Value* TryGet(const Key& key) override {
        const Entry* entry = tree.try_find(Entry{key});
        return entry ? &entry->value : nullptr;
    }

    // Для чтения возвращаем адрес значения или nullptr, если ключа нет.
    const Value* TryGet(const Key& key) const override {
        const Entry* entry = tree.try_find(Entry{key});
        return entry ? &entry->value : nullptr;
    }

    // Вставляем новый узел. Дерево само восстанавливает баланс и сообщает о повторах.
    void Add(const Key& key, const Value& value) override {
        if (GetCount() == GetCapacity()) {
            throw std::length_error("Достигнут предел числа узлов");
        }
        if (!tree.insert(Entry{key, value})) {
            throw std::invalid_argument("Ключ уже есть в словаре");
        }
    }

    // Поручаем дереву удалить узел по ключу и восстановить баланс.
    void Remove(const Key& key) override {
        tree.remove(Entry{key});
    }

    // Освобождаем все узлы и оставляем пустой словарь.
    void Clear() override {
        tree.clear();
    }

    // Проверяем порядок ключей, высоты и баланс дерева после изменений.
    bool IsBalanced() const {
        return tree.check_invariants();
    }
};
