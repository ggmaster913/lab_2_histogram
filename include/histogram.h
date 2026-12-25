#pragma once

#include "LR2/dynamicArray.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include "LR2/mutableArraySequence.h"

#include <cstddef>

struct Participant {
    int age;      // полные годы
    int height;   // сантиметры
    // Сравниваем и возраст, и рост участника.
    bool operator==(const Participant&) const = default;
};

struct Interval {
    int first;
    int last;

    // Интервалы равны, только если совпадают обе границы.
    bool operator==(const Interval&) const = default;
    // Для дерева сравниваем сначала начала интервалов, при равенстве — концы.
    bool operator<(const Interval& other) const {
        if (first != other.first) return first < other.first;
        return last < other.last;
    }
};

struct IntervalHash {
    // Нумеруем интервалы по правой границе, затем по левой. Нумерация начинается с 1.
    std::size_t operator()(Interval group) const {
        const std::size_t first = group.first;
        const std::size_t last = group.last;
        const std::size_t before = last * (last + 1) / 2;
        return before + first + 1;
    }
};

struct Settings {
    int minValue;
    int maxValue;
    int width;
    DynamicArray<int> boundaries{}; // только свои границы, последняя исключена
    bool byAge = true; // true — по возрасту, false — по росту.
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
using Groups = IDictionary<Interval, Stats>;
using AvlGroups = AvlDictionary<Interval, Stats>;
using HashGroups = HashDictionary<Interval, Stats, IntervalHash>;

// Выбираем возраст или рост из одной записи.
int ValueOf(const Participant& person, bool byAge);
// Возвращаем допустимые границы выбранного показателя.
Interval Limits(bool byAge);
// Создаём список участников. Зерно позволяет повторить опыт на тех же данных.
People Generate(int count, int minAge, int maxAge, unsigned seed);
// Подготавливаем заданные вручную границы с учётом последнего значения.
Settings CustomSettings(DynamicArray<int> boundaries, bool includeLast, bool byAge = true);
// Строим упорядоченный список интервалов с включёнными концами.
DynamicArray<Interval> MakeGroups(const Settings& settings);
// Возвращаем номер группы с нуля или −1 для значения вне диапазона.
int GroupNumber(int value, const Settings& settings);
// Заполняем выбранный словарь и возвращаем число пропущенных участников.
int BuildHistogram(const Sequence<Participant>& people, const Settings& settings, Groups& groups);
// Перебором вычисляем статистику одного интервала для проверки словаря.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, bool byAge);
// Получаем контрольные результаты в порядке следования интервалов.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings);
// Сверяем записи словаря и количество пропусков с результатом перебора.
void Verify(const Groups& groups, const DynamicArray<Interval>& keys, const DynamicArray<Stats>& expected,
            int total, int skipped);
