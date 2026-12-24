#include "histogram.h"

#include <algorithm>
#include <random>
#include <stdexcept>

int ValueOf(const Participant& person, Metric metric) {
    return metric == Metric::Age ? person.age : person.height;
}

Interval Limits(Metric metric) {
    return metric == Metric::Age ? Interval{0, 120} : Interval{1, 300};
}

People Generate(int count, int minAge, int maxAge, unsigned seed) {
    if (count < 0 || minAge < 0 || maxAge > 120 || minAge > maxAge) {
        throw std::invalid_argument("Некорректные параметры генерации");
    }
    std::mt19937 random(seed);
    std::uniform_int_distribution<int> age(minAge, maxAge);
    std::uniform_int_distribution<int> height(140, 210);
    People people;
    for (int i = 0; i < count; ++i) {
        people.append({age(random), height(random)});
    }
    return people;
}

void Stats::Merge(const Stats& other) {
    if (other.count == 0) return;
    if (count == 0) {
        *this = other;
        return;
    }
    count += other.count;
    sum += other.sum;
    minimum = std::min(minimum, other.minimum);
    maximum = std::max(maximum, other.maximum);
}

double Stats::Average() const {
    if (count == 0) throw std::domain_error("У пустой группы нет среднего");
    return static_cast<double>(sum) / count;
}

static void CheckBoundaries(const std::vector<int>& bounds, bool includeLast, Metric metric) {
    Interval limits = Limits(metric);
    if (bounds.size() < 2 || bounds.front() < limits.first ||
        bounds.back() > limits.last + (includeLast ? 0 : 1)) {
        throw std::invalid_argument("Проверьте число границ и пределы показателя");
    }
    for (std::size_t i = 1; i < bounds.size(); ++i) {
        if (bounds[i] <= bounds[i - 1]) {
            throw std::invalid_argument("Границы должны строго возрастать");
        }
    }
}

Settings CustomSettings(std::vector<int> bounds, bool includeLast, Metric metric) {
    CheckBoundaries(bounds, includeLast, metric);
    if (includeLast) ++bounds.back();  // Включить 28 равносильно остановке перед 29.
    return {bounds.front(), bounds.back() - 1, 0, bounds, metric};
}

std::vector<Interval> MakeGroups(const Settings& settings) {
    Interval limits = Limits(settings.metric);
    if (settings.minValue < limits.first || settings.maxValue > limits.last ||
        settings.minValue > settings.maxValue) {
        throw std::invalid_argument("Некорректный диапазон");
    }
    std::vector<Interval> groups;
    const auto& bounds = settings.boundaries;
    if (!bounds.empty()) {
        CheckBoundaries(bounds, false, settings.metric);
        if (bounds.front() != settings.minValue || bounds.back() != settings.maxValue + 1) {
            throw std::invalid_argument("Границы не соответствуют диапазону");
        }
        for (std::size_t i = 1; i < bounds.size(); ++i) {
            groups.push_back({bounds[i - 1], bounds[i] - 1});
        }
    } else {
        if (settings.width < 1 || settings.width > limits.last - limits.first + 1) {
            throw std::invalid_argument("Некорректная ширина группы");
        }
        for (int first = settings.minValue; first <= settings.maxValue; first += settings.width) {
            groups.push_back({first, std::min(first + settings.width - 1, settings.maxValue)});
        }
    }
    return groups;
}

// Настройки проверены при построении списка интервалов.
int GroupNumber(int value, const Settings& settings) {
    if (value < settings.minValue || value > settings.maxValue) return -1;
    const auto& bounds = settings.boundaries;
    if (bounds.empty()) {
        if (settings.width <= 0) throw std::invalid_argument("Шаг должен быть положительным");
        return (value - settings.minValue) / settings.width;
    }
    auto right = std::upper_bound(bounds.begin(), bounds.end(), value);
    return static_cast<int>(right - bounds.begin()) - 1;
}

struct Observation {
    Interval key;
    Stats stats;
};

// Map. Каждый учтённый человек даёт одну пару «интервал, статистика одного значения».
static std::vector<Observation> MapPeople(const Sequence<Participant>& people,
                                          const Settings& settings, const std::vector<Interval>& keys) {
    std::vector<Observation> pairs;
    pairs.reserve(people.get_length());
    for (int i = 0; i < people.get_length(); ++i) {
        int value = ValueOf(people.get(i), settings.metric);
        int number = GroupNumber(value, settings);
        if (number >= 0) pairs.push_back({keys[number], {1, value, value, value}});
    }
    return pairs;
}

// Reduce. Все записи для одного ключа объединяем в одну статистику.
static void ReduceGroups(const std::vector<Observation>& pairs, Groups& groups) {
    for (const auto& pair : pairs) {
        groups.At(pair.key).Merge(pair.stats);
    }
}

int BuildHistogram(const Sequence<Participant>& people, const Settings& settings, Groups& groups) {
    const auto keys = MakeGroups(settings);
    groups.Clear();
    for (Interval key : keys) groups.Add(key, Stats{});
    const auto pairs = MapPeople(people, settings, keys);
    ReduceGroups(pairs, groups);
    return people.get_length() - static_cast<int>(pairs.size());
}

// Проверка независима от GroupNumber и Merge. Для каждого интервала читаем весь список.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, Metric metric) {
    Stats result;
    for (int i = 0; i < people.get_length(); ++i) {
        int value = ValueOf(people.get(i), metric);
        if (value < group.first || value > group.last) continue;
        if (result.count == 0 || value < result.minimum) result.minimum = value;
        if (result.count == 0 || value > result.maximum) result.maximum = value;
        ++result.count;
        result.sum += value;
    }
    return result;
}

std::vector<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings) {
    std::vector<Stats> result;
    for (Interval key : MakeGroups(settings)) {
        result.push_back(CountInGroup(people, key, settings.metric));
    }
    return result;
}

void Verify(const Groups& groups, const std::vector<Interval>& keys, const std::vector<Stats>& expected,
            int total, int skipped) {
    if (keys.size() != expected.size() || groups.GetCount() != static_cast<int>(keys.size())) {
        throw std::logic_error("Число групп не совпало");
    }
    int included = 0;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (groups.Get(keys[i]) != expected[i]) throw std::logic_error("Статистика не совпала с перебором");
        included += expected[i].count;
    }
    if (included + skipped != total) throw std::logic_error("Число пропусков не совпало");
}
