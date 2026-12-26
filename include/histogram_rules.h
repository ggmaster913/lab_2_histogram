#pragma once

#include "settings.h"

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

// Числовые группы известны до обхода списка, включая пустые интервалы.
class NumericRule : public IRule<Participant, int, Stats> {
    Settings settings;
public:
    explicit NumericRule(const Settings& config) : settings(config) {}

    bool HasIntervals() const override { return true; }
    int InitialCount() const override { return settings.Size(); }
    // Начала уже есть в настройках, второй массив для них не создаём.
    int GroupKey(int i, const DynamicArray<int>&) const override { return settings.First(i); }
    Interval IntervalAt(int i, const DynamicArray<int>&) const override { return settings.Group(i); }
    std::string MeasureName() const override { return settings.ByAge() ? "Возраст, лет" : "Рост, см"; }
    Order Comparator() const override { return std::less<int>{}; }
    NumericRule* Clone() const override { return new NumericRule(*this); }
    HashFunction Hasher() const override { return IntervalHash; }
    bool Map(const Participant& person, Observation<int, Stats>& pair) const override;
};

// У категории считаем только количество записей.
struct Frequency {
    int count = 0;
    void Merge(const Frequency& other) { count += other.count; }
};

// FIXED Для своего типа ключа можно передать свою хеш-функцию.
template<class K, class Compare>
constexpr auto DefaultKeyHash() -> std::size_t (*)(const K&) {
    // Для произвольной эквивалентности хеш задаёт автор правила. АВЛ обходится без него.
    if constexpr ((std::is_same_v<Compare, std::less<K>> || std::is_same_v<Compare, SurnameLess>)
                  && requires(const K& key) { std::hash<K>{}(key); })
        return [](const K& key) { return std::hash<K>{}(key); };
    else
        return nullptr;
}

// Функция select извлекает ключ из записи. Категории появляются по мере ввода.
template<class T, class K, class Compare = std::less<K>>
struct CategoryRule : IRule<T, K, Frequency> {
private:
    using Hash = typename IRule<T, K, Frequency>::HashFunction;
    Compare less;
    Hash hash;
    K (*select)(const T&);

public:
    // Передаём обычную функцию, например BySurname.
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
        pair = {select(item), {1}};
        return true;
    }
};

using Surnames = MutableArraySequence<std::string>;
using SurnameRule = CategoryRule<std::string, std::string, SurnameLess>;
// В списке фамилий сама строка является ключом.
std::string BySurname(const std::string& name);

// FIXED Для любой упорядоченной характеристики ключ группы — её левая граница.
template<class T, class K, class Compare = std::less<K>>
class RangeRule : public IRule<T, K, Frequency> {
    Partition<K, Compare> partition;
    using Hash = typename IRule<T, K, Frequency>::HashFunction;
    Hash hash;
    K (*select)(const T&);
public:
    RangeRule(const DynamicArray<K>& edges, K (*selector)(const T&), bool closed = true,
              Hash fn = DefaultKeyHash<K, Compare>(), Compare order = {})
        : partition(edges, closed, order), hash(fn), select(selector) {
        if (!select) throw std::invalid_argument("Нужна функция выбора ключа");
    }
    typename IRule<T, K, Frequency>::Order Comparator() const override { return partition.Comparator(); }
    RangeRule* Clone() const override { return new RangeRule(*this); }
    Hash Hasher() const override { return hash; }
    bool HasIntervals() const override { return true; }
    int InitialCount() const override { return partition.Size(); }
    K GroupKey(int i, const DynamicArray<K>&) const override { return partition.First(i); }
    K ValueOf(const T& item) const { return select(item); }
    int IndexOf(const T& item) const { return partition.IndexOf(ValueOf(item)); }
    bool Map(const T& item, Observation<K, Frequency>& pair) const override {
        const int i = IndexOf(item);
        if (i < 0) return false;
        pair = {partition.First(i), {1}};
        return true;
    }
    KeyInterval<K> Group(int i) const { return partition.Group(i); }
    KeyInterval<K> IntervalAt(int i, const DynamicArray<K>&) const override { return Group(i); }
};

using SurnameRangeRule = RangeRule<std::string, std::string, SurnameLess>;
std::string FirstLetter(const std::string& name);
SurnameRangeRule AlphabetRanges();
std::string RangeLabel(const KeyInterval<std::string>& group);
