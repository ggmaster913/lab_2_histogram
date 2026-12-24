#pragma once

#include "dictionary.h"
#include "LR2/mutableArraySequence.h"

#include <vector>

struct Interval {
    int first;
    int last;

    bool operator==(const Interval& other) const = default;

    bool operator<(const Interval& other) const {
        if (first != other.first) {
            return first < other.first;
        }
        return last < other.last;
    }
};

struct IntervalHash {
    int operator()(const Interval& group) const {
        // Возраста от 0 до 120. Число 128 позволяет закодировать обе границы.
        return 128 * group.first + group.last + 1;
    }
};

struct Settings {
    int minAge;
    int maxAge;
    int width;
};

std::vector<Interval> MakeGroups(Settings settings);
int BuildHistogram(const Sequence<int>& ages, Settings settings, IDictionary<Interval, int>& counts);
int CountInGroup(const Sequence<int>& ages, Interval group);
MutableArraySequence<int> GenerateAges(int count, int minAge, int maxAge, unsigned seed);
