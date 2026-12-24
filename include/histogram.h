#pragma once

#include "LR2/dynamicArray.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include "LR2/mutableArraySequence.h"

#include <cstdint>

struct Participant {
    int age;      // полные годы
    int height;   // сантиметры
    bool operator==(const Participant&) const = default;
};

enum class Metric { Age, Height };

struct Interval {
    int first;
    int last;

    bool operator==(const Interval&) const = default;
    bool operator<(const Interval& other) const {
        if (first != other.first) return first < other.first;
        return last < other.last;
    }
};

struct IntervalHash {
    std::size_t operator()(Interval group) const {
        // Беззнаковая арифметика. Младшие биты зависят от обеих границ.
        std::uint32_t left = static_cast<std::uint32_t>(group.first) * 2654435761u;
        std::uint32_t right = static_cast<std::uint32_t>(group.last) << 1;
        std::uint32_t code = left ^ right;
        // Для [0, 0] сохраняем младшие биты, но выдаём положительный код.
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

    bool operator==(const Stats&) const = default;
    void Merge(const Stats& other);
    double Average() const;
};

using People = MutableArraySequence<Participant>;
using Groups = IDictionary<Interval, Stats>;
using AvlGroups = AvlDictionary<Interval, Stats>;
using HashGroups = HashDictionary<Interval, Stats, IntervalHash>;

int ValueOf(const Participant& person, Metric metric);
Interval Limits(Metric metric);
People Generate(int count, int minAge, int maxAge, unsigned seed);
Settings CustomSettings(DynamicArray<int> boundaries, bool includeLast, Metric metric = Metric::Age);
DynamicArray<Interval> MakeGroups(const Settings& settings);
int GroupNumber(int value, const Settings& settings);
int BuildHistogram(const Sequence<Participant>& people, const Settings& settings, Groups& groups);
Stats CountInGroup(const Sequence<Participant>& people, Interval group, Metric metric);
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings);
void Verify(const Groups& groups, const DynamicArray<Interval>& keys, const DynamicArray<Stats>& expected,
            int total, int skipped);
