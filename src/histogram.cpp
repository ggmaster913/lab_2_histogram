#include "histogram.h"

#include <algorithm>
#include <random>
#include <stdexcept>

std::vector<Interval> MakeGroups(Settings settings) {
    if (settings.minAge < 0 || settings.maxAge > 120 || settings.minAge > settings.maxAge) {
        throw std::invalid_argument("Нужен диапазон возрастов внутри 0–120 лет");
    }
    if (settings.width < 1 || settings.width > 121) {
        throw std::invalid_argument("Ширина группы должна быть от 1 до 121");
    }

    std::vector<Interval> groups;
    for (int first = settings.minAge; first <= settings.maxAge; first += settings.width) {
        int last = std::min(first + settings.width - 1, settings.maxAge);
        groups.push_back({first, last});
    }
    return groups;
}

int BuildHistogram(const Sequence<int>& ages, Settings settings, IDictionary<Interval, int>& counts) {
    const auto groups = MakeGroups(settings);
    counts.Clear();
    int skipped = 0;

    for (int i = 0; i < ages.get_length(); ++i) {
        int age = ages.get(i);
        if (age < settings.minAge || age > settings.maxAge) {
            ++skipped;
            continue;
        }

        // Например, при старте 18 и шаге 3 возраст 22 попадает в группу № 1.
        int number = (age - settings.minAge) / settings.width;
        Interval group = groups[number];
        if (counts.ContainsKey(group)) {
            ++counts.At(group);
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
