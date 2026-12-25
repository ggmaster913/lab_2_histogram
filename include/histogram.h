#pragma once

#include "histogram_rules.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"

#include <utility>

// Один алгоритм построения. Rule определяет, что считать, IDictionary — где хранить.
template<class T, class Rule>
class Histogram {
    using Key = typename Rule::Key;
    using Value = typename Rule::Value;
    using Pair = Observation<Key, Value>;

    Rule rule;
    DynamicArray<Key> categories;
    IDictionary<Key, Value>* groups;
    int skipped = 0;

    // Выбор реализации выполняем один раз при настройке.
    static IDictionary<Key, Value>* MakeDictionary(bool useHash) {
        if (useHash) return new HashDictionary<Key, Value>(Rule::Hash);
        return new AvlDictionary<Key, Value>();
    }

    // Map. Правило возвращает false для записи вне диапазона.
    DynamicArray<Pair> MapPeople(const Sequence<T>& data) const {
        DynamicArray<Pair> pairs;
        pairs.reserve(data.get_length());
        for (int i = 0; i < data.get_length(); ++i) {
            Pair pair;
            if (rule.Map(data.get(i), pair)) pairs.append(pair);
        }
        return pairs;
    }

    // Reduce. Готовую группу обновляем, новую категорию запоминаем один раз.
    void ReduceGroups(const DynamicArray<Pair>& pairs) {
        for (const Pair& pair : pairs) {
            Value* current = groups->TryGet(pair.key);
            if (current) {
                current->Merge(pair.stats);
            } else {
                if (rule.InitialCount() != 0) throw std::logic_error("Ключ вне разбиения");
                groups->Add(pair.key, pair.stats);
                categories.append(pair.key);
            }
        }
        if (categories.get_size() > 1) SortKeys(categories);
    }

public:
    // Словарь создаётся после того, как скопированы настройки.
    Histogram(bool useHash, const Rule& grouping)
        : rule(grouping), groups(MakeDictionary(useHash)) {}

    // Можно передать собственную реализацию. Владение переходит гистограмме.
    Histogram(IDictionary<Key, Value>* dictionary, const Rule& grouping)
        try : rule(grouping), groups(dictionary) {
            if (!groups) throw std::invalid_argument("Словарь не задан");
            if (groups->GetCount()) groups->Clear();
        } catch (...) {
            delete dictionary;
            throw;
        }

    // Гистограмма единолично владеет словарём.
    Histogram(const Histogram&) = delete;
    Histogram& operator=(const Histogram&) = delete;
    ~Histogram() { delete groups; }

    // Создаём замену до обмена. При выходе деструктор next удалит прежний словарь.
    void Configure(bool useHash, const Rule& grouping) {
        Histogram next(useHash, grouping);
        std::swap(rule, next.rule);
        std::swap(groups, next.groups);
        categories.resize(0);
        skipped = 0;
    }

    // Повторный запуск сохраняет правило и очищает предыдущий результат.
    void Clear() {
        groups->Clear();
        categories.resize(0);
        skipped = 0;
    }

    // Перед Reduce создаём даже пустые интервалы. Категории появятся при подсчёте.
    void BuildHistogram(const Sequence<T>& data) {
        Clear();
        try {
            const DynamicArray<Pair> pairs = MapPeople(data);
            for (int i = 0; i < rule.InitialCount(); ++i)
                groups->Add(rule.GroupKey(i, categories), Value{});
            ReduceGroups(pairs);
            skipped = data.get_length() - pairs.get_size();
        } catch (...) {
            // Частичный результат нельзя показывать пользователю.
            Clear();
            throw;
        }
    }

    // Результат можно читать после завершения подсчёта.
    const Rule& Grouping() const { return rule; }
    int GetCount() const { return groups->GetCount(); }
    int Skipped() const { return skipped; }
    int GetCapacity() const { return groups->GetCapacity(); }
    int GetBucket(const Key& key) const { return groups->GetBucket(key); }
    const Value& GetStats(const Key& key) const { return groups->Get(key); }
    Key GetGroup(int i) const {
        if (i < 0 || i >= GetCount()) throw std::out_of_range("Нет такой группы");
        return rule.GroupKey(i, categories);
    }
};

using NumericHistogram = Histogram<Participant, NumericRule>;
using SurnameHistogram = Histogram<std::string, SurnameRule>;

// Перебором вычисляем статистику одного интервала для проверки словаря.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, const Settings& settings);
// Получаем контрольные результаты в порядке следования интервалов.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings);
// Сверяем частоты и пропуски с независимым подсчётом.
void Verify(const NumericHistogram& histogram, const DynamicArray<Stats>& expected, int total);
