#pragma once

#include "histogram_rules.h"
#include "dictionary.h"

#include <utility>

// Один алгоритм построения. Rule определяет, что считать, IDictionary — где хранить.
template<class T, class Key, class Value>
class Histogram {
    using Rule = IRule<T, Key, Value>;
    using Pair = Observation<Key, Value>;

    Rule* rule;
    DynamicArray<Key> categories;
    IDictionary<Key, Value>* groups;
    int skipped = 0;
    int included = 0;

    // FIXED Для Map достаточно последовательного чтения без get(i) и get_length().
    DynamicArray<Pair> MapItems(const IEnumerable<T>& data) {
        DynamicArray<Pair> pairs;
        struct Cursor {
            IEnumerator<T>* it;
            ~Cursor() { delete it; }
        } cursor{data.get_enumerator()};
        while (cursor.it->has_more_elements()) {
            Pair pair;
            if (rule->Map(cursor.it->next(), pair)) pairs.append(pair);
            else ++skipped;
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
                if (rule->InitialCount() != 0) throw std::logic_error("Ключ вне разбиения");
                groups->Add(pair.key, pair.stats);
                categories.append(pair.key);
            }
        }
        // FIXED Порядок вывода задаёт то же правило, которое использует словарь.
        if (categories.get_size() > 1)
            std::sort(categories.begin(), categories.end(), rule->Comparator());
    }

public:
    // FIXED Принимаем словарь во владение даже при ошибке создания полей или копии правила.
    Histogram(IDictionary<Key, Value>* dictionary, const Rule& grouping)
        try : rule(nullptr), groups(dictionary) {
        if (!groups) throw std::invalid_argument("Словарь не задан");
        if (groups->GetCount()) groups->Clear();
        rule = grouping.Clone();
        if (!rule) throw std::invalid_argument("Правило не задано");
    } catch (...) {
        delete dictionary;
        throw;
    }

    Histogram(const Histogram&) = delete;
    Histogram& operator=(const Histogram&) = delete;
    ~Histogram() {
        delete rule;
        delete groups;
    }

    // FIXED Принимаем готовую гистограмму. Временный объект освободит прежние данные.
    void Configure(Histogram&& next) {
        std::swap(rule, next.rule);
        std::swap(groups, next.groups);
        categories.swap(next.categories);
        std::swap(skipped, next.skipped);
        std::swap(included, next.included);
    }

    void Clear() {
        groups->Clear();
        categories.resize(0);
        skipped = 0;
        included = 0;
    }

    // Перед Reduce создаём даже пустые интервалы. Категории появятся при подсчёте.
    void BuildHistogram(const IEnumerable<T>& data) {
        Clear();
        try {
            const DynamicArray<Pair> pairs = MapItems(data);
            for (int i = 0; i < rule->InitialCount(); ++i)
                groups->Add(rule->GroupKey(i, categories), Value{});
            ReduceGroups(pairs);
            included = pairs.get_size();
        } catch (...) {
            // Частичный результат нельзя показывать пользователю.
            Clear();
            throw;
        }
    }

    // Результат можно читать после завершения подсчёта.
    const Rule& Grouping() const { return *rule; }
    int GetCount() const { return groups->GetCount(); }
    // FIXED Сводные данные доступны и после удаления входной последовательности.
    int Skipped() const { return skipped; }
    int Included() const { return included; }
    int Total() const { return included + skipped; }
    bool HasIntervals() const { return rule->HasIntervals(); }
    std::string MeasureName() const { return rule->MeasureName(); }
    // FIXED Словарь доступен только для чтения до перенастройки или удаления гистограммы.
    const IDictionary<Key, Value>& GetGroups() const { return *groups; }
    const Value& GetStats(const Key& key) const { return groups->Get(key); }
    Key GetGroup(int i) const {
        if (i < 0 || i >= GetCount()) throw std::out_of_range("Нет такой группы");
        return rule->GroupKey(i, categories);
    }

    // FIXED Возвращаем обе границы по значению только для построенной группы.
    KeyInterval<Key> GetInterval(int i) const {
        if (i < 0 || i >= GetCount()) throw std::out_of_range("Нет такой группы");
        return rule->IntervalAt(i, categories);
    }

    // FIXED Ищем начало среди отсортированных ключей и проверяем правый край.
    // Явный тип интервала сохраняет вызов GetStats({"A", 1}) для составного ключа.
    template<class K> requires std::is_same_v<K, Key>
    const Value& GetStats(const KeyInterval<K>& requested) const {
        const auto less = rule->Comparator();
        int left = 0, right = GetCount();
        while (left < right) {
            const int mid = left + (right - left) / 2;
            if (less(GetGroup(mid), requested.first)) left = mid + 1;
            else right = mid;
        }
        if (left == GetCount()) throw std::out_of_range("Нет такого интервала");
        const auto actual = GetInterval(left);
        if (!Equivalent(less, actual.first, requested.first) ||
            !Equivalent(less, actual.last, requested.last) || actual.closed != requested.closed)
            throw std::out_of_range("Нет такого интервала");
        return groups->Get(actual.first);
    }
};

using NumericHistogram = Histogram<Participant, int, Stats>;
using SurnameHistogram = Histogram<std::string, std::string, Frequency>;
