#pragma once

#include "partition.h"
#include "LR2/mutableArraySequence.h"

#include <string>

struct Participant {
    int age;      // полные годы
    int height;   // сантиметры
    // Сравниваем и возраст, и рост участника.
    bool operator==(const Participant&) const = default;
};

using Interval = KeyInterval<int>;

using People = MutableArraySequence<Participant>;
Interval Limits(bool byAge);
People Generate(int count, int minAge, int maxAge, unsigned seed);

// FIXED Для русских фамилий задаём воспроизводимый порядок с Ё после Е.
struct SurnameLess {
    bool operator()(const std::string& a, const std::string& b) const;
};

// FIXED Два ключа эквивалентны, если ни один не предшествует другому.
template<class Compare, class K>
bool Equivalent(const Compare& less, const K& a, const K& b) {
    return !less(a, b) && !less(b, a);
}

// Хешируем только левую границу.
std::size_t IntervalHash(const int& first);

struct Stats {
    int count = 0;
    long long sum = 0;
    int minimum = 0;
    int maximum = 0;

    static Stats From(int value) { return {1, value, value, value}; }

    // При проверке результата сравниваем все четыре поля статистики.
    bool operator==(const Stats&) const = default;
    // Объединяем статистику наблюдений, попавших в один интервал.
    void Merge(const Stats& other);
    // Вычисляем среднее только для непустой группы.
    double Average() const;
};

// Одно наблюдение даёт ключ и вклад в статистику группы.
template<class Key, class Value>
struct Observation {
    Key key;
    Value stats;
};

// FIXED Общее правило для интервалов и категорий.
template<class T, class K, class V>
class IRule {
public:
    // FIXED Интерфейс передаёт копию компаратора вместе с его настройками.
    using Order = std::function<bool(const K&, const K&)>;
    virtual Order Comparator() const = 0;
    using HashFunction = std::size_t (*)(const K&);
    // FIXED Копируем конкретное правило через интерфейс без срезки объекта.
    virtual IRule* Clone() const = 0;
    // FIXED Для АВЛ достаточно порядка. Хеш нужен только при выборе таблицы.
    virtual HashFunction Hasher() const { return nullptr; }
    virtual ~IRule() = default;
    // FIXED Вид группировки и число заранее известных ключей имеют разный смысл.
    virtual bool HasIntervals() const = 0;
    virtual int InitialCount() const = 0;
    virtual K GroupKey(int i, const DynamicArray<K>& keys) const = 0;
    // FIXED Интервал восстанавливается из правила, отдельный массив отрезков не нужен.
    virtual KeyInterval<K> IntervalAt(int i, const DynamicArray<K>& keys) const = 0;
    virtual std::string MeasureName() const { return {}; }
    virtual bool Map(const T& item, Observation<K, V>& pair) const = 0;
};

// Частота подходит и для точных категорий, и для интервалов.
struct Frequency {
    int count = 0;
    static Frequency From(const auto&) { return {1}; }
    void Merge(const Frequency& other) { count += other.count; }
};

// FIXED Для своего типа ключа можно передать свою хеш-функцию.
template<class K, class Compare>
constexpr auto DefaultKeyHash() -> std::size_t (*)(const K&) {
    // Для произвольной эквивалентности хеш задаёт автор правила. АВЛ обходится без него.
    if constexpr (std::is_same_v<K, int> && std::is_same_v<Compare, std::less<int>>)
        return IntervalHash;
    else if constexpr ((std::is_same_v<Compare, std::less<K>> || std::is_same_v<Compare, SurnameLess>)
                  && requires(const K& key) { std::hash<K>{}(key); })
        return [](const K& key) { return std::hash<K>{}(key); };
    else
        return nullptr;
}

// Функция select извлекает ключ из записи. Категории появляются по мере ввода.
template<class T, class K, class Compare = std::less<K>>
class CategoryRule : public IRule<T, K, Frequency> {
private:
    using Hash = typename IRule<T, K, Frequency>::HashFunction;
    Compare less;
    Hash hash;
    K (*select)(const T&);

public:
    // Функция выбирает точный ключ записи.
    explicit CategoryRule(K (*selector)(const T&), Hash fn = DefaultKeyHash<K, Compare>(), Compare order = {})
        : less(order), hash(fn), select(selector) {
        if (!select) throw std::invalid_argument("Нужна функция выбора категории");
    }

    // До первого прохода список категорий пуст.
    bool HasIntervals() const override { return false; }
    int InitialCount() const override { return 0; }
    K GroupKey(int i, const DynamicArray<K>& keys) const override { return keys.get(i); }
    // FIXED Точная категория представлена одной точкой [ключ, ключ].
    KeyInterval<K> IntervalAt(int i, const DynamicArray<K>& keys) const override {
        const K& key = keys.get(i);
        return {key, key, true};
    }
    typename IRule<T, K, Frequency>::Order Comparator() const override { return less; }
    CategoryRule* Clone() const override { return new CategoryRule(*this); }
    Hash Hasher() const override { return hash; }

    // Любая запись добавляет единицу к частоте своего ключа.
    bool Map(const T& item, Observation<K, Frequency>& pair) const override {
        const K key = select(item);
        pair = {key, Frequency::From(key)};
        return true;
    }
};

using Surnames = MutableArraySequence<std::string>;
using SurnameRule = CategoryRule<std::string, std::string, SurnameLess>;
// В списке фамилий сама строка является ключом.
std::string BySurname(const std::string& name);

// FIXED Правило извлекает признак, а разбиение находит интервал.
template<class T, class K, class Value, class Compare = std::less<K>>
class IntervalRule : public IRule<T, K, Value> {
    using Hash = typename IRule<T, K, Value>::HashFunction;
    using Selector = K (*)(const T&);
    Partition<K, Compare> partition;
    Selector measure;
    Hash hash;
public:
    IntervalRule(const Partition<K, Compare>& groups, Selector select,
                 Hash fn = DefaultKeyHash<K, Compare>())
        : partition(groups), measure(select), hash(fn) {
        if (!measure) throw std::invalid_argument("Нужна функция выбора признака");
    }

    IntervalRule(const DynamicArray<K>& edges, Selector select, bool closed = true,
                 Hash fn = DefaultKeyHash<K, Compare>(), Compare order = {})
        : IntervalRule(Partition<K, Compare>(edges, closed, order), select, fn) {}

    const Partition<K, Compare>& Bounds() const { return partition; }
    Selector GetMeasure() const { return measure; }
    K ValueOf(const T& item) const { return measure(item); }
    KeyInterval<K> Group(int i) const { return partition.Group(i); }

    IntervalRule* Clone() const override { return new IntervalRule(*this); }
    typename IRule<T, K, Value>::Order Comparator() const override { return partition.Comparator(); }
    Hash Hasher() const override { return hash; }
    bool HasIntervals() const override { return true; }
    std::string MeasureName() const override { return {}; }
    int InitialCount() const override { return partition.Size(); }
    K GroupKey(int i, const DynamicArray<K>&) const override { return partition.First(i); }
    KeyInterval<K> IntervalAt(int i, const DynamicArray<K>&) const override { return Group(i); }

    bool Map(const T& item, Observation<K, Value>& pair) const override {
        const K value = measure(item);
        const int i = partition.IndexOf(value);
        if (i < 0) return false;
        pair = {partition.First(i), Value::From(value)};
        return true;
    }
};

using NumericRule = IntervalRule<Participant, int, Stats>;
template<class T, class K, class Compare = std::less<K>>
using RangeRule = IntervalRule<T, K, Frequency, Compare>;

// FIXED Только для возраста и роста показываем [18, 21) как [18, 20].
template<> Interval NumericRule::Group(int i) const;
template<> std::string NumericRule::MeasureName() const;
bool ByAge(const NumericRule& rule);
NumericRule UniformRule(int first, int last, int step, bool byAge = true);
NumericRule CustomRule(const DynamicArray<int>& edges, bool closed, bool byAge = true);

using SurnameRangeRule = RangeRule<std::string, std::string, SurnameLess>;
std::string FirstLetter(const std::string& name);
SurnameRangeRule AlphabetRanges();
std::string RangeLabel(const KeyInterval<std::string>& group);
