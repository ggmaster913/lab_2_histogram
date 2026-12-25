#include "histogram.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include <functional>

#include <algorithm>
#include <locale>
#include <random>
#include <stdexcept>

// У числовой группы ключом служит её начало. Код положителен даже для нуля.
std::size_t IntervalHash(const int& first) {
    return static_cast<std::size_t>(first) + 1;
}

// Для строки используем стандартный хеш. Бакеты и цепочки остаются нашими.
static std::size_t SurnameHash(const std::string& name) {
    return std::hash<std::string>{}(name);
}

// Конкретный словарь выбираем только при создании гистограммы.
template<class Key, class Value>
static IDictionary<Key, Value>* MakeDictionary(
        bool useHash, std::size_t (*hash)(const Key&)) {
    if (useHash) return new HashDictionary<Key, Value>(hash);
    return new AvlDictionary<Key, Value>();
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

// Проверяем пользовательские границы до преобразования конца диапазона.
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

// В промежуточной записи хранится только начало группы.
struct Observation {
    int key;
    Stats stats;
};

// Map записывает начало группы и статистику наблюдения.
static DynamicArray<Observation> MapPeople(const Sequence<Participant>& people,
                                          const Settings& settings) {
    DynamicArray<Observation> pairs;
    pairs.reserve(people.get_length());
    for (int i = 0; i < people.get_length(); ++i) {
        int value = settings.ValueOf(people.get(i));
        int number = GroupNumber(value, settings);
        if (number >= 0) pairs.append({settings.First(number), {1, value, value, value}});
    }
    return pairs;
}

// При обычном запуске достаточно выбрать способ хранения.
NumericHistogram::NumericHistogram(bool useHash, const Settings& config)
    : NumericHistogram(MakeDictionary<int, Stats>(useHash, IntervalHash), config) {}

// Можно передать и другой словарь, реализующий тот же интерфейс.
NumericHistogram::NumericHistogram(Groups* dictionary, const Settings& config)
    : Histogram(dictionary), settings(config) {
    if (GetCount() != 0) Clear();
}

// Окно сохраняет объект гистограммы и меняет только параметры и словарь.
void NumericHistogram::Configure(bool useHash, const Settings& config) {
    settings = config;
    ReplaceDictionary(MakeDictionary<int, Stats>(useHash, IntervalHash));
    skipped = 0;
}

// После сброса сохраняются настройки, но нет ни групп, ни пропусков.
void NumericHistogram::Clear() {
    Histogram::Clear();
    skipped = 0;
}

// Возвращаем ключ только для уже построенной группы.
int NumericHistogram::GetGroup(int i) const {
    if (i < 0 || i >= GetCount()) throw std::out_of_range("Нет такой группы");
    return settings.First(i);
}

// Reduce объединяет статистику всех наблюдений с одним ключом.
void NumericHistogram::ReduceGroups(const DynamicArray<Observation>& pairs) {
    for (const Observation& pair : pairs) Add(pair.key, pair.stats);
}

// Сначала создаём даже пустые группы. Повторный запуск заменяет прежний результат.
void NumericHistogram::BuildHistogram(const Sequence<Participant>& people) {
    Clear();
    for (int i = 0; i < settings.Size(); ++i) Add(settings.First(i), Stats{});
    const DynamicArray<Observation> pairs = MapPeople(people, settings);
    ReduceGroups(pairs);
    skipped = people.get_length() - pairs.get_size();
}

// В строковой гистограмме ключом служит фамилия.
SurnameHistogram::SurnameHistogram(bool useHash)
    : Histogram(MakeDictionary<std::string, Frequency>(useHash, SurnameHash)) {}

// Вместе со счётчиками сбрасываем порядок вывода.
void SurnameHistogram::Clear() {
    Histogram::Clear();
    names.resize(0);
}

// В русской локали буква Ё идёт после Е. На системах без неё доступна обычная сортировка.
static std::locale SurnameOrder() {
    try {
        return std::locale("ru_RU.UTF-8");
    } catch (const std::runtime_error&) {
        return std::locale::classic();
    }
}

// В список вывода добавляем каждую фамилию один раз.
void SurnameHistogram::BuildHistogram(const Sequence<std::string>& people) {
    Clear();
    for (int i = 0; i < people.get_length(); ++i) {
        const std::string& name = people.get(i);
        if (Add(name, Frequency{1})) names.append(name);
    }
    if (names.get_size() > 1) std::sort(names.begin(), names.end(), SurnameOrder());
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
    const Settings& settings = histogram.GetSettings();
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
