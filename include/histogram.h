#pragma once

#include "LR2/dynamicArray.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include "LR2/mutableArraySequence.h"

#include <cstdint>

struct Participant {
    int age;      // полные годы
    int height;   // сантиметры
    // Сравниваем и возраст, и рост участника.
    bool operator==(const Participant&) const = default;
};

enum class Metric { Age, Height };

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
    // Получаем хеш двух границ. Номер бакета затем вычисляет BucketIndex.
    std::size_t operator()(Interval group) const {
        // Умножаем начало на нечётную константу и сохраняем младшие 32 бита произведения.
        std::uint32_t left = static_cast<std::uint32_t>(group.first) * 2654435761u;
        // Сдвиг на один бит удваивает конец интервала и меняет положение его битов.
        std::uint32_t right = static_cast<std::uint32_t>(group.last) << 1;
        // XOR ставит единицу там, где биты двух чисел различаются.
        std::uint32_t code = left ^ right;
        // Нулевой хеш, например для [0, 0], заменяем на 2³⁰. При 8 бакетах индекс останется нулевым.
        return code == 0 ? (1u << 30) : code;
    }
};

struct Settings {
    int minValue;
    int maxValue;
    int width;
    DynamicArray<int> boundaries{}; // только свои границы, последняя исключена
    Metric metric = Metric::Age;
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
int ValueOf(const Participant& person, Metric metric);
// Возвращаем допустимые границы выбранного показателя.
Interval Limits(Metric metric);
// Создаём список участников. Зерно позволяет повторить опыт на тех же данных.
People Generate(int count, int minAge, int maxAge, unsigned seed);
// Подготавливаем заданные вручную границы с учётом последнего значения.
Settings CustomSettings(DynamicArray<int> boundaries, bool includeLast, Metric metric = Metric::Age);
// Строим упорядоченный список интервалов с включёнными концами.
DynamicArray<Interval> MakeGroups(const Settings& settings);
// Возвращаем номер группы с нуля или −1 для значения вне диапазона.
int GroupNumber(int value, const Settings& settings);
// Заполняем выбранный словарь и возвращаем число пропущенных участников.
int BuildHistogram(const Sequence<Participant>& people, const Settings& settings, Groups& groups);
// Перебором вычисляем статистику одного интервала для проверки словаря.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, Metric metric);
// Получаем контрольные результаты в порядке следования интервалов.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings);
// Сверяем записи словаря и количество пропусков с результатом перебора.
void Verify(const Groups& groups, const DynamicArray<Interval>& keys, const DynamicArray<Stats>& expected,
            int total, int skipped);
