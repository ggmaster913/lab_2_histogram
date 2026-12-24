#include "histogram.h"

#include <algorithm>
#include <random>
#include <stdexcept>

static void CheckBoundaries(const std::vector<int>& boundaries, bool includeLast) {
    if (boundaries.size() < 2 || boundaries.front() < 0 ||
        boundaries.back() > (includeLast ? 120 : 121)) {
        throw std::invalid_argument("Нужны хотя бы две границы от 0 до 120. Исключённый конец может быть 121.");
    }
    for (std::size_t i = 1; i < boundaries.size(); ++i) {
        if (boundaries[i] <= boundaries[i - 1]) {
            throw std::invalid_argument("Границы должны строго возрастать");
        }
    }
}

Settings CustomSettings(std::vector<int> boundaries, bool includeLast) {
    CheckBoundaries(boundaries, includeLast);
    // Включить 28 равносильно тому, чтобы остановиться перед 29.
    if (includeLast) {
        ++boundaries.back();
    }
    return {boundaries.front(), boundaries.back() - 1, 0, boundaries};
}

std::vector<Interval> MakeGroups(const Settings& settings) {
    if (settings.minAge < 0 || settings.maxAge > 120 || settings.minAge > settings.maxAge) {
        throw std::invalid_argument("Нужен диапазон возрастов внутри 0–120 лет");
    }
    std::vector<Interval> groups;
    const auto& bounds = settings.boundaries;
    if (!bounds.empty()) {
        CheckBoundaries(bounds, false);
        if (bounds.front() != settings.minAge || bounds.back() != settings.maxAge + 1) {
            throw std::invalid_argument("Границы не соответствуют диапазону");
        }
        for (std::size_t i = 1; i < bounds.size(); ++i) {
            groups.push_back({bounds[i - 1], bounds[i] - 1});
        }
        return groups;
    }

    if (settings.width < 1 || settings.width > 121) {
        throw std::invalid_argument("Ширина группы должна быть от 1 до 121");
    }

    for (int first = settings.minAge; first <= settings.maxAge; first += settings.width) {
        int last = std::min(first + settings.width - 1, settings.maxAge);
        groups.push_back({first, last});
    }
    return groups;
}

int BuildHistogram(const Sequence<int>& ages, const Settings& settings, IDictionary<Interval, int>& counts) {
    const auto groups = MakeGroups(settings);
    counts.Clear();
    int skipped = 0;

    for (int i = 0; i < ages.get_length(); ++i) {
        int age = ages.get(i);
        if (age < settings.minAge || age > settings.maxAge) {
            ++skipped;
            continue;
        }

        int number;
        if (settings.boundaries.empty()) {
            number = (age - settings.minAge) / settings.width;
        } else {
            // Первая граница строго больше возраста. Слева от неё нужная группа.
            const auto& bounds = settings.boundaries;
            auto right = std::upper_bound(bounds.begin(), bounds.end(), age);
            number = static_cast<int>(right - bounds.begin()) - 1;
        }

        Interval group = groups[number];
        if (int* count = counts.TryGet(group)) {
            ++(*count);
        } else {
            counts.Add(group, 1);
        }
    }

    // Сохраняем и те группы, в которые никто не попал.
    for (Interval group : groups) {
        if (!counts.ContainsKey(group)) {
            counts.Add(group, 0);
        }
    }
    return skipped;
}

int CountInGroup(const Sequence<int>& ages, Interval group) {
    int count = 0;
    for (int i = 0; i < ages.get_length(); ++i) {
        int age = ages.get(i);
        if (age >= group.first && age <= group.last) {
            ++count;
        }
    }
    return count;
}

MutableArraySequence<int> GenerateAges(int count, int minAge, int maxAge, unsigned seed) {
    if (count < 0 || minAge < 0 || maxAge > 120 || minAge > maxAge) {
        throw std::invalid_argument("Некорректные параметры генерации");
    }
    std::mt19937 random(seed);
    std::uniform_int_distribution<int> age(minAge, maxAge);
    MutableArraySequence<int> ages;
    for (int i = 0; i < count; ++i) {
        ages.append(age(random));
    }
    return ages;
}
