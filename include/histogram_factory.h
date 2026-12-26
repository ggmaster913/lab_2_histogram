#pragma once

#include "histogram.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"

// FIXED Тип словаря задаём явно, без неявного преобразования аргументов в bool.
enum class DictionaryType { Avl, Hash };

// FIXED Только фабрика знает конкретные реализации словаря.
class HistogramFactory {
public:
    template<class T, class Key, class Value>
    static auto Create(DictionaryType type, const IRule<T, Key, Value>& rule) {
        using Result = Histogram<T, Key, Value>;
        // FIXED Один порядок задаёт и направление поиска в дереве, и равенство в цепочке.
        auto less = rule.Comparator();
        if (!less) throw std::invalid_argument("Нужен компаратор ключей");
        switch (type) {
        case DictionaryType::Avl: {
            using Tree = AvlDictionary<Key, Value, decltype(less)>;
            return Result(new Tree(less), rule);
        }
        case DictionaryType::Hash: {
            auto equal = [less](const Key& a, const Key& b) { return Equivalent(less, a, b); };
            using Table = HashDictionary<Key, Value, decltype(equal)>;
            return Result(new Table(rule.Hasher(), Table::DefaultCapacity, equal), rule);
        }
        }
        throw std::invalid_argument("Неизвестный тип словаря");
    }

    static NumericHistogram Numeric(DictionaryType type, const Settings& settings) {
        return Create(type, NumericRule{settings});
    }

    // FIXED Для диапазонов передаём конкретное правило в Create.
    static SurnameHistogram Surnames(DictionaryType type) {
        return Create(type, SurnameRule{BySurname});
    }
};
