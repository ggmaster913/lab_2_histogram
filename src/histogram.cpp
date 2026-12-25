#include "histogram.h"

#include <algorithm>
#include <locale>
#include <random>
#include <stdexcept>

// У числовой группы ключом служит её начало. Код положителен даже для нуля.
std::size_t IntervalHash(const int& first) {
    return static_cast<std::size_t>(first) + 1;
}

// Извлекаем один показатель из записи.
static int Age(const Participant& person) { return person.age; }
static int Height(const Participant& person) { return person.height; }

// Меню и отчёт используют это для подписи оси.
bool Settings::ByAge() const { return measure == Age; }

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

// Формируем начала групп один раз по заданному шагу.
Settings::Settings(int first, int last, int step, bool age)
    : uniform(true), measure(age ? Age : Height) {
    Interval limits = Limits(age);
    if (first < limits.first || first > last || last > limits.last)
        throw std::invalid_argument("Некорректный диапазон");
    if (step < 1 || step > limits.last - limits.first + 1)
        throw std::invalid_argument("Некорректная ширина группы");
    bounds.reserve((last - first) / step + 2);
    for (int start = first; start <= last; start += step) bounds.append(start);
    bounds.append(last);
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

// Сохраняем включённый конец диапазона.
Settings::Settings(const DynamicArray<int>& boundaries, bool includeLast, bool age)
    : bounds(boundaries), uniform(false), measure(age ? Age : Height) {
    CheckBoundaries(bounds, includeLast, age);
    if (!includeLast) --bounds[Size()];
}

// Передаём проверку границ конструктору Settings.
Settings CustomSettings(const DynamicArray<int>& bounds, bool includeLast, bool byAge) {
    return Settings(bounds, includeLast, byAge);
}

// Вычисляем конец отрезка по следующему началу или концу диапазона.
Interval Settings::Group(int i) const {
    if (i < 0 || i >= Size()) throw std::out_of_range("Нет такой группы");
    return {First(i), i + 1 == Size() ? Last() : First(i + 1) - 1};
}

// Собираем полные интервалы только по явному запросу.
DynamicArray<Interval> MakeGroups(const Settings& settings) {
    DynamicArray<Interval> result;
    for (int i = 0; i < settings.Size(); ++i) result.append(settings.Group(i));
    return result;
}

// Ищем по началам групп, сохранив вызов GroupNumber(value, settings).
int GroupNumber(int value, const Settings& settings) {
    if (value < settings.First(0) || value > settings.Last()) return -1;
    if (settings.IsUniform()) return (value - settings.First(0)) / settings.Step();
    // Последнее число задаёт конец диапазона и в поиске по началам не участвует.
    const int* begin = settings.bounds.begin();
    const int* right = std::upper_bound(begin, begin + settings.Size(), value);
    return static_cast<int>(right - begin) - 1;
}

// Одно наблюдение даёт частоту 1, сумму, минимум и максимум.
bool NumericRule::Map(const Participant& person, Observation<int, Stats>& pair) const {
    int value = settings.ValueOf(person);
    int number = GroupNumber(value, settings);
    if (number < 0) return false;
    pair = {settings.First(number), {1, value, value, value}};
    return true;
}

// В отдельном списке фамилий ключ совпадает со строкой.
std::string BySurname(const std::string& name) {
    return name;
}

// В русской локали буква Ё идёт после Е. На системах без неё доступна обычная сортировка.
static std::locale SurnameOrder() {
    try {
        return std::locale("ru_RU.UTF-8");
    } catch (const std::runtime_error&) {
        return std::locale::classic();
    }
}

// Порядок вывода не зависит от того, в каком словаре считали частоты.
void SortKeys(DynamicArray<std::string>& names) {
    std::sort(names.begin(), names.end(), SurnameOrder());
}

// Проверка независима от GroupNumber и Merge. Для каждого интервала читаем весь список.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, const Settings& settings) {
    Stats result;
    for (int i = 0; i < people.get_length(); ++i) {
        int value = settings.ValueOf(people.get(i));
        if (value < group.first || value > group.last) continue;
        if (result.count == 0 || value < result.minimum) result.minimum = value;
        if (result.count == 0 || value > result.maximum) result.maximum = value;
        ++result.count;
        result.sum += value;
    }
    return result;
}

// Восстанавливаем один отрезок для каждого прохода по списку.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings) {
    DynamicArray<Stats> result;
    for (int i = 0; i < settings.Size(); ++i) {
        result.append(CountInGroup(people, settings.Group(i), settings));
    }
    return result;
}

// Контрольный подсчёт остаётся независимым от способа хранения.
void Verify(const NumericHistogram& histogram, const DynamicArray<Stats>& expected, int total) {
    const Settings& settings = histogram.Grouping().settings;
    if (settings.Size() != expected.get_size() || histogram.GetCount() != settings.Size())
        throw std::logic_error("Число групп не совпало");
    int included = 0;
    for (int i = 0; i < settings.Size(); ++i) {
        if (histogram.GetStats(settings.First(i)) != expected[i])
            throw std::logic_error("Статистика не совпала с перебором");
        included += expected[i].count;
    }
    if (included + histogram.Skipped() != total)
        throw std::logic_error("Число пропусков не совпало");
}
