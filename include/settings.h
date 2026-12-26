#pragma once

#include "LR2/dynamicArray.h"
#include "LR2/mutableArraySequence.h"

#include <algorithm>
#include <cstddef>
#include <type_traits>
#include <functional>
#include <string>
#include <stdexcept>

struct Participant {
    int age;      // полные годы
    int height;   // сантиметры
    // Сравниваем и возраст, и рост участника.
    bool operator==(const Participant&) const = default;
};

// FIXED Полный интервал создаём для вывода и проверки по запросу.
template<class K>
struct KeyInterval {
    K first;
    K last;
    bool closed = true;

    bool operator==(const KeyInterval&) const = default;
};
using Interval = KeyInterval<int>;

// FIXED Одна схема хранения для любых упорядоченных ключей.
template<class K, class Compare = std::less<K>>
class Partition {
    Compare less;
    DynamicArray<K> bounds;
    bool includeLast;
public:
    Partition(const DynamicArray<K>& edges, bool closed, Compare order = {})
        : less(order), bounds(edges), includeLast(closed) {
        if (Size() < 1) throw std::invalid_argument("Нужны минимум две границы");
        for (int i = 1; i <= Size(); ++i)
            if (!less(bounds[i-1], bounds[i]))
                throw std::invalid_argument("Границы должны строго возрастать");
    }

    // В равномерном разбиении последняя группа может состоять из одной точки.
    Partition(int first, int last, int step) requires (std::is_same_v<K, int> && std::is_same_v<Compare, std::less<int>>)
        : includeLast(true) {
        if (step <= 0 || last < first) throw std::invalid_argument("Некорректный диапазон или шаг");
        for (long long x = first; x <= last; x += step) bounds.append(static_cast<int>(x));
        bounds.append(last);
    }

    const Compare& Comparator() const { return less; }
    int Size() const { return bounds.get_size() - 1; }
    const K& First(int i) const {
        if (i < 0 || i >= Size()) throw std::out_of_range("Нет такой группы");
        return bounds[i];
    }
    const K& Last() const { return bounds[Size()]; }
    bool IncludesLast() const { return includeLast; }
    KeyInterval<K> Group(int i) const {
        return {First(i), bounds[i + 1], includeLast && i + 1 == Size()};
    }
    int IndexOf(const K& value) const {
        if (less(value, First(0)) || less(Last(), value)) return -1;
        if (!includeLast && !less(value, Last())) return -1;
        const K* begin = bounds.begin();
        return static_cast<int>(std::upper_bound(begin, begin + Size(), value, less) - begin) - 1;
    }
};

// Храним начала групп и один конец вместо отдельных полей диапазона и шага.
class Settings {
    Partition<int> partition;
    bool uniform;
    // Функцию выбираем один раз при настройке разбиения.
    int (*measure)(const Participant&);
public:
    int ValueOf(const Participant& person) const { return measure(person); }
    bool ByAge() const;
    Settings(int first, int last, int step, bool byAge = true);
    Settings(const DynamicArray<int>& boundaries, bool includeLast, bool byAge);

    int Size() const { return partition.Size(); }
    int First(int i) const { return partition.First(i); }
    int Last() const { return partition.IncludesLast() ? partition.Last() : partition.Last() - 1; }
    bool IsUniform() const { return uniform; }
    int Step() const;
    Interval Group(int i) const;
    int GroupNumber(int value) const;
};

using People = MutableArraySequence<Participant>;

// Возвращаем допустимые границы выбранного показателя.
Interval Limits(bool byAge);
// Создаём список участников. Зерно позволяет повторить опыт на тех же данных.
People Generate(int count, int minAge, int maxAge, unsigned seed);
// Передаём границы по константной ссылке.
Settings CustomSettings(const DynamicArray<int>& boundaries, bool includeLast, bool byAge = true);
