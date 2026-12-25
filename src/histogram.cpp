#include "histogram.h"

#include <algorithm>
#include <random>
#include <stdexcept>

// Берём один показатель из записи, поэтому для роста и возраста подходит один алгоритм.
int ValueOf(const Participant& person, bool byAge) {
    return byAge ? person.age : person.height;
}

// Задаём допустимый диапазон ввода в годах или сантиметрах.
Interval Limits(bool byAge) {
    return byAge ? Interval{0, 120} : Interval{1, 300};
}

// Генерируем возраст в заданных пределах и рост от 140 до 210 см включительно.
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

// Складываем количества и суммы, выбираем меньший минимум и больший максимум.
void Stats::Merge(const Stats& other) {
    if (other.count == 0) return;
    // Первое значение задаёт оба края, иначе ноль пустой группы исказил бы минимум.
    if (count == 0) {
        *this = other;
        return;
    }
    count += other.count;
    sum += other.sum;
    minimum = std::min(minimum, other.minimum);
    maximum = std::max(maximum, other.maximum);
}

// Делим сумму на число участников с дробной частью. У пустой группы среднего нет.
double Stats::Average() const {
    if (count == 0) throw std::domain_error("У пустой группы нет среднего");
    return static_cast<double>(sum) / count;
}

// Проверяем, что есть хотя бы две границы, они допустимы и строго возрастают.
static void CheckBoundaries(const DynamicArray<int>& bounds, bool includeLast, bool byAge) {
    Interval limits = Limits(byAge);
    if (bounds.get_size() < 2 || bounds[0] < limits.first ||
        bounds[bounds.get_size() - 1] > limits.last + (includeLast ? 0 : 1)) {
        throw std::invalid_argument("Проверьте число границ и пределы показателя");
    }
    for (int i = 1; i < bounds.get_size(); ++i) {
        if (bounds[i] <= bounds[i - 1]) {
            throw std::invalid_argument("Границы должны строго возрастать");
        }
    }
}

// Приводим ручные границы к единому правилу — последняя точка уже за диапазоном.
Settings CustomSettings(DynamicArray<int> bounds, bool includeLast, bool byAge) {
    CheckBoundaries(bounds, includeLast, byAge);
    int& end = bounds[bounds.get_size() - 1];
    if (includeLast) ++end;  // Включить 28 равносильно остановке перед 29.
    return {bounds[0], end - 1, 0, bounds, byAge};
}

// Строим интервалы по границам или по шагу. Последний интервал может быть короче.
DynamicArray<Interval> MakeGroups(const Settings& settings) {
    Interval limits = Limits(settings.byAge);
    if (settings.minValue < limits.first || settings.maxValue > limits.last ||
        settings.minValue > settings.maxValue) {
        throw std::invalid_argument("Некорректный диапазон");
    }
    DynamicArray<Interval> groups;
    const DynamicArray<int>& bounds = settings.boundaries;
    if (bounds.get_size() != 0) {
        CheckBoundaries(bounds, false, settings.byAge);
        if (bounds[0] != settings.minValue || bounds[bounds.get_size() - 1] != settings.maxValue + 1) {
            throw std::invalid_argument("Границы не соответствуют диапазону");
        }
        for (int i = 1; i < bounds.get_size(); ++i) {
            groups.append({bounds[i - 1], bounds[i] - 1});
        }
    } else {
        if (settings.width < 1 || settings.width > limits.last - limits.first + 1) {
            throw std::invalid_argument("Некорректная ширина группы");
        }
        for (int first = settings.minValue; first <= settings.maxValue; first += settings.width) {
            groups.append({first, std::min(first + settings.width - 1, settings.maxValue)});
        }
    }
    return groups;
}

// Для равного шага находим номер делением, для своих границ — двоичным поиском.
// Вне диапазона возвращаем −1. Настройки уже проверены в MakeGroups.
int GroupNumber(int value, const Settings& settings) {
    if (value < settings.minValue || value > settings.maxValue) return -1;
    const DynamicArray<int>& bounds = settings.boundaries;
    if (bounds.get_size() == 0) {
        if (settings.width <= 0) throw std::invalid_argument("Шаг должен быть положительным");
        return (value - settings.minValue) / settings.width;
    }
    // Первая граница выше значения завершает группу. Её начало на одну позицию левее.
    const int* right = std::upper_bound(bounds.begin(), bounds.end(), value);
    return static_cast<int>(right - bounds.begin()) - 1;
}

struct Observation {
    Interval key;
    Stats stats;
};

// Map. Каждый учтённый человек даёт одну пару «интервал, статистика одного значения».
static DynamicArray<Observation> MapPeople(const Sequence<Participant>& people,
                                          const Settings& settings, const DynamicArray<Interval>& keys) {
    DynamicArray<Observation> pairs;
    pairs.reserve(people.get_length());
    for (int i = 0; i < people.get_length(); ++i) {
        int value = ValueOf(people.get(i), settings.byAge);
        int number = GroupNumber(value, settings);
        if (number >= 0) pairs.append({keys[number], {1, value, value, value}});
    }
    return pairs;
}

// Reduce. Все записи для одного ключа объединяем в одну статистику.
static void ReduceGroups(const DynamicArray<Observation>& pairs, Groups& groups) {
    for (const Observation& pair : pairs) {
        groups.At(pair.key).Merge(pair.stats);
    }
}

// Создаём все группы заранее, чтобы на гистограмме остались и пустые интервалы.
// Map распределяет людей, Reduce обновляет статистику. Возвращаем число пропусков.
int BuildHistogram(const Sequence<Participant>& people, const Settings& settings, Groups& groups) {
    const DynamicArray<Interval> keys = MakeGroups(settings);
    groups.Clear();
    for (Interval key : keys) groups.Add(key, Stats{});
    const DynamicArray<Observation> pairs = MapPeople(people, settings, keys);
    ReduceGroups(pairs, groups);
    return people.get_length() - pairs.get_size();
}

// Проверка независима от GroupNumber и Merge. Для каждого интервала читаем весь список.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, bool byAge) {
    Stats result;
    for (int i = 0; i < people.get_length(); ++i) {
        int value = ValueOf(people.get(i), byAge);
        if (value < group.first || value > group.last) continue;
        if (result.count == 0 || value < result.minimum) result.minimum = value;
        if (result.count == 0 || value > result.maximum) result.maximum = value;
        ++result.count;
        result.sum += value;
    }
    return result;
}

// Для каждой группы заново проходим список. Это контрольный подсчёт за O(N · G).
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings) {
    DynamicArray<Stats> result;
    for (Interval key : MakeGroups(settings)) {
        result.append(CountInGroup(people, key, settings.byAge));
    }
    return result;
}

// Проверяем каждую группу и равенство «учтено + пропущено = всего участников».
void Verify(const Groups& groups, const DynamicArray<Interval>& keys, const DynamicArray<Stats>& expected,
            int total, int skipped) {
    if (keys.get_size() != expected.get_size() || groups.GetCount() != keys.get_size()) {
        throw std::logic_error("Число групп не совпало");
    }
    int included = 0;
    for (int i = 0; i < keys.get_size(); ++i) {
        if (groups.Get(keys[i]) != expected[i]) throw std::logic_error("Статистика не совпала с перебором");
        included += expected[i].count;
    }
    if (included + skipped != total) throw std::logic_error("Число пропусков не совпало");
}
