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

// FIXED Формируем начала групп один раз по заданному шагу.
Settings::Settings(int first, int last, int step, bool age)
    : uniform(true), byAge(age) {
    Interval limits = Limits(age);
    if (first < limits.first || first > last || last > limits.last)
        throw std::invalid_argument("Некорректный диапазон");
    if (step < 1 || step > limits.last - limits.first + 1)
        throw std::invalid_argument("Некорректная ширина группы");
    bounds.reserve((last - first) / step + 2);
    for (int start = first; start <= last; start += step) bounds.append(start);
    bounds.append(last);
}

// FIXED Проверяем пользовательские границы до преобразования конца диапазона.
static void CheckBoundaries(const DynamicArray<int>& bounds, bool includeLast, bool age) {
    const int size = bounds.get_size() - 1;
    Interval limits = Limits(age);
    if (size < 1 || bounds[0] < limits.first || bounds[size] > limits.last + !includeLast)
        throw std::invalid_argument("Проверьте число границ и пределы показателя");
    for (int i = 1; i <= size; ++i) {
        if (bounds[i] <= bounds[i - 1])
            throw std::invalid_argument("Границы должны строго возрастать");
    }
}

// FIXED Сохраняем включённый конец диапазона.
Settings::Settings(const DynamicArray<int>& boundaries, bool includeLast, bool age)
    : bounds(boundaries), uniform(false), byAge(age) {
    CheckBoundaries(bounds, includeLast, age);
    if (!includeLast) --bounds[Size()];
}

// FIXED Передаём проверку границ конструктору Settings.
Settings CustomSettings(const DynamicArray<int>& bounds, bool includeLast, bool byAge) {
    return Settings(bounds, includeLast, byAge);
}

// FIXED Вычисляем конец отрезка по следующему началу или концу диапазона.
Interval Settings::Group(int i) const {
    if (i < 0 || i >= Size()) throw std::out_of_range("Нет такой группы");
    return {First(i), i + 1 == Size() ? Last() : First(i + 1) - 1};
}

// FIXED Собираем полные интервалы только по явному запросу.
DynamicArray<Interval> MakeGroups(const Settings& settings) {
    DynamicArray<Interval> result;
    for (int i = 0; i < settings.Size(); ++i) result.append(settings.Group(i));
    return result;
}

// FIXED Ищем по началам групп, сохранив вызов GroupNumber(value, settings).
int GroupNumber(int value, const Settings& settings) {
    if (value < settings.First(0) || value > settings.Last()) return -1;
    if (settings.IsUniform()) return (value - settings.First(0)) / settings.Step();
    // Последнее число задаёт конец диапазона и в поиске по началам не участвует.
    const int* begin = settings.bounds.begin();
    const int* right = std::upper_bound(begin, begin + settings.Size(), value);
    return static_cast<int>(right - begin) - 1;
}

// FIXED В промежуточной записи хранится только начало группы.
struct Observation {
    int key;
    Stats stats;
};

// FIXED Map записывает начало группы и статистику наблюдения.
static DynamicArray<Observation> MapPeople(const Sequence<Participant>& people,
                                          const Settings& settings) {
    DynamicArray<Observation> pairs;
    pairs.reserve(people.get_length());
    for (int i = 0; i < people.get_length(); ++i) {
        int value = ValueOf(people.get(i), settings.byAge);
        int number = GroupNumber(value, settings);
        if (number >= 0) pairs.append({settings.First(number), {1, value, value, value}});
    }
    return pairs;
}

// Reduce. Все записи для одного ключа объединяем в одну статистику.
static void ReduceGroups(const DynamicArray<Observation>& pairs, Groups& groups) {
    for (const Observation& pair : pairs) {
        groups.At(pair.key).Merge(pair.stats);
    }
}

// FIXED Создаём пустые группы по началам без массива интервалов.
int BuildHistogram(const Sequence<Participant>& people, const Settings& settings, Groups& groups) {
    groups.Clear();
    for (int i = 0; i < settings.Size(); ++i) groups.Add(settings.First(i), Stats{});
    const DynamicArray<Observation> pairs = MapPeople(people, settings);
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

// FIXED Восстанавливаем один отрезок для каждого прохода по списку.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings) {
    DynamicArray<Stats> result;
    for (int i = 0; i < settings.Size(); ++i) {
        result.append(CountInGroup(people, settings.Group(i), settings.byAge));
    }
    return result;
}

// FIXED Сверяем статистику по левым границам из Settings.
void Verify(const Groups& groups, const Settings& settings, const DynamicArray<Stats>& expected,
            int total, int skipped) {
    if (settings.Size() != expected.get_size() || groups.GetCount() != settings.Size()) {
        throw std::logic_error("Число групп не совпало");
    }
    int included = 0;
    for (int i = 0; i < settings.Size(); ++i) {
        if (groups.Get(settings.First(i)) != expected[i]) throw std::logic_error("Статистика не совпала с перебором");
        included += expected[i].count;
    }
    if (included + skipped != total) throw std::logic_error("Число пропусков не совпало");
}
