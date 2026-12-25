#pragma once

#include "LR2/dynamicArray.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include "LR2/mutableArraySequence.h"

#include <algorithm>
#include <utility>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <functional>

struct Participant {
    int age;      // полные годы
    int height;   // сантиметры
    // Сравниваем и возраст, и рост участника.
    bool operator==(const Participant&) const = default;
};

// FIXED Оставили обе границы для вывода и проверки.
struct Interval {
    int first;
    int last;

    bool operator==(const Interval&) const = default;
};

// FIXED Хешируем только левую границу.
struct IntervalHash {
    std::size_t operator()(int first) const {
        return static_cast<std::size_t>(first) + 1;
    }
};

// FIXED Храним начала групп и один конец вместо отдельных полей диапазона и шага.
class Settings {
    // Начала групп и один включённый конец всего диапазона.
    DynamicArray<int> bounds;
    bool uniform;
public:
    bool byAge;
    Settings(int first, int last, int step, bool byAge = true);
    Settings(const DynamicArray<int>& boundaries, bool includeLast, bool byAge);

    int Size() const { return bounds.get_size() - 1; }
    int First(int i) const { return bounds.get(i); }
    int Last() const { return bounds[Size()]; }
    bool IsUniform() const { return uniform; }
    int Step() const { return Size() == 1 ? Last() - First(0) + 1 : First(1) - First(0); }
    Interval Group(int i) const;
    friend int GroupNumber(int value, const Settings& settings);
};

struct Stats {
    int count = 0;
    long long sum = 0;
    int minimum = 0;
    int maximum = 0;

    // При проверке результата сравниваем все четыре поля статистики.
    bool operator==(const Stats&) const = default;
    // Объединяем статистику наблюдений, попавших в один интервал.
    void Merge(const Stats& other);
    // Вычисляем среднее только для непустой группы.
    double Average() const;
};

using People = MutableArraySequence<Participant>;
// Выбираем возраст или рост из одной записи.
int ValueOf(const Participant& person, bool byAge);
// Возвращаем допустимые границы выбранного показателя.
Interval Limits(bool byAge);
// Создаём список участников. Зерно позволяет повторить опыт на тех же данных.
People Generate(int count, int minAge, int maxAge, unsigned seed);
// FIXED Передаём границы по константной ссылке.
Settings CustomSettings(const DynamicArray<int>& boundaries, bool includeLast, bool byAge = true);
// FIXED Полный список отрезков создаётся по запросу.
DynamicArray<Interval> MakeGroups(const Settings& settings);
// FIXED Ищем номер по началам групп, исключая конечную точку из поиска.
int GroupNumber(int value, const Settings& settings);
// Перебором вычисляем статистику одного интервала для проверки словаря.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, bool byAge);
// Получаем контрольные результаты в порядке следования интервалов.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings);

// FIXED Выбор реализации скрыт от консоли, Qt и замеров.
enum class Storage { Avl, Hash };

template<class Key, class Value>
struct Observation {
    Key key;
    Value stats;
};

// FIXED Правило для чисел хранит собственную копию границ и выбор показателя.
struct NumericRule {
    using Key = int;
    using Value = Stats;
    using Hash = IntervalHash;
    Settings settings;

    int InitialCount() const { return settings.Size(); }
    int InitialKey(int i) const { return settings.First(i); }
    std::optional<Observation<int, Stats>> operator()(const Participant& person) const;
};

// FIXED У категорий есть только частоты. Минимум, сумма и среднее не требуются.
struct Frequency {
    int count = 0;
    void Merge(const Frequency& other) { count += other.count; }
};

// FIXED Признак любой записи выбирает переданная функция, например извлечение фамилии.
template<class T, class K>
struct CategoryRule {
    using Key = K;
    using Value = Frequency;
    using Hash = std::hash<K>;
    std::function<K(const T&)> select;

    std::optional<Observation<K, Frequency>> operator()(const T& item) const {
        return Observation<K, Frequency>{select(item), {1}};
    }
};

// FIXED Только фабрика связывает выбор пользователя с конкретной реализацией.
template<class Rule>
auto MakeDictionary(Storage storage)
    -> std::unique_ptr<IDictionary<typename Rule::Key, typename Rule::Value>> {
    using Key = typename Rule::Key;
    using Value = typename Rule::Value;
    if (storage == Storage::Avl) return std::make_unique<AvlDictionary<Key, Value>>();
    return std::make_unique<HashDictionary<Key, Value, typename Rule::Hash>>();
}

// FIXED Объект владеет правилом, словарём результатов и числом пропусков.
template<class T, class Rule>
class Histogram {
    using Key = typename Rule::Key;
    using Value = typename Rule::Value;
    using Pair = Observation<Key, Value>;
    using Dictionary = IDictionary<Key, Value>;
    static constexpr bool fixedGroups = requires(const Rule& r) {
        r.InitialCount();
        r.InitialKey(0);
    };

    Rule rule;
    std::unique_ptr<Dictionary> groups;
    DynamicArray<Key> categories;
    int skipped = 0;

    // FIXED Map одинаков для любых записей. Правило может пропустить наблюдение.
    DynamicArray<Pair> MapPeople(const Sequence<T>& data) const {
        DynamicArray<Pair> pairs;
        pairs.reserve(data.get_length());
        for (int i = 0; i < data.get_length(); ++i) {
            auto pair = rule(data.get(i));
            if (pair) pairs.append(*pair);
        }
        return pairs;
    }

    // FIXED Заранее создаём пустые интервалы. Категории появляются при первом наблюдении.
    void ReduceGroups(const DynamicArray<Pair>& pairs) {
        if constexpr (fixedGroups) {
            for (int i = 0; i < rule.InitialCount(); ++i)
                groups->Add(rule.InitialKey(i), Value{});
        }
        for (const Pair& pair : pairs) {
            if (Value* stats = groups->TryGet(pair.key)) {
                stats->Merge(pair.stats);
            } else if constexpr (!fixedGroups) {
                groups->Add(pair.key, pair.stats);
                categories.append(pair.key);
            } else {
                throw std::logic_error("Ключ вне разбиения");
            }
        }
        if constexpr (!fixedGroups) {
            if (categories.get_size() > 1)
                std::sort(categories.begin(), categories.end());
        }
    }

public:
    // FIXED Можно передать любую реализацию IDictionary, включая собственную.
    Histogram(std::unique_ptr<Dictionary> dictionary, Rule grouping)
        : rule(std::move(grouping)), groups(std::move(dictionary)) {
        if (!groups) throw std::invalid_argument("Словарь не задан");
        if (groups->GetCount()) groups->Clear();
    }

    // FIXED Для меню и замеров выбираем реализацию через общую фабрику.
    Histogram(Storage storage, Rule grouping)
        : Histogram(MakeDictionary<Rule>(storage), std::move(grouping)) {}

    // FIXED Повторный запуск заменяет результат. Входные записи остаются у вызывающего кода.
    void BuildHistogram(const Sequence<T>& data) {
        auto pairs = MapPeople(data);
        Clear();
        try {
            ReduceGroups(pairs);
            skipped = data.get_length() - pairs.get_size();
        } catch (...) {
            Clear();
            throw;
        }
    }

    // FIXED Сбрасываем результат, сохраняя правило группировки.
    void Clear() {
        groups->Clear();
        categories.resize(0);
        skipped = 0;
    }

    // FIXED Доступ к готовым группам без возможности изменить словарь извне.
    const Rule& Grouping() const { return rule; }
    int GetCount() const { return groups->GetCount(); }
    int Skipped() const { return skipped; }
    int GetCapacity() const { return groups->GetCapacity(); }
    std::optional<int> GetBucket(const Key& key) const { return groups->GetBucket(key); }
    const Value& GetStats(const Key& key) const { return groups->Get(key); }
    Key GetGroup(int i) const {
        if (i < 0 || i >= GetCount()) throw std::out_of_range("Нет такой группы");
        if constexpr (fixedGroups) return rule.InitialKey(i);
        else return categories.get(i);
    }
};

using NumericHistogram = Histogram<Participant, NumericRule>;

// FIXED Отдельная запись для группировки людей по фамилии без числовых полей.
struct NamedPerson {
    std::string surname;
};
using SurnameHistogram = Histogram<NamedPerson, CategoryRule<NamedPerson, std::string>>;
SurnameHistogram BySurname(Storage storage);

// FIXED Проверка читает настройки и результаты из одной и той же гистограммы.
void Verify(const NumericHistogram& histogram, const DynamicArray<Stats>& expected, int total);
