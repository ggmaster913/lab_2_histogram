#include "settings.h"

#include <random>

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

// FIXED Проверяем пределы до выделения памяти под равномерное разбиение.
static Partition<int> UniformGroups(int first, int last, int step, bool age) {
    const Interval limits = Limits(age);
    if (first < limits.first || last > limits.last || step > limits.last - limits.first + 1)
        throw std::invalid_argument("Некорректный диапазон или шаг");
    return Partition<int>(first, last, step);
}

Settings::Settings(int first, int last, int step, bool age)
    : partition(UniformGroups(first, last, step, age)), uniform(true), measure(age ? Age : Height) {}

Settings::Settings(const DynamicArray<int>& boundaries, bool includeLast, bool age)
    : partition(boundaries, includeLast), uniform(false), measure(age ? Age : Height) {
    const Interval limits = Limits(age);
    if (First(0) < limits.first || Last() > limits.last)
        throw std::invalid_argument("Проверьте пределы показателя");
}

// Передаём проверку границ конструктору Settings.
Settings CustomSettings(const DynamicArray<int>& bounds, bool includeLast, bool byAge) {
    return Settings(bounds, includeLast, byAge);
}

// Вычисляем конец отрезка по следующему началу или концу диапазона.
Interval Settings::Group(int i) const {
    const auto group = partition.Group(i);
    return {group.first, group.closed ? group.last : group.last - 1};
}

// FIXED Для ручного разбиения ширина первого интервала не является общим шагом.
int Settings::Step() const {
    if (!IsUniform()) throw std::logic_error("У ручного разбиения нет заданного шага");
    return Size() == 1 ? Last() - First(0) + 1 : First(1) - First(0);
}

// FIXED Настройки сами выбирают поиск. Доступ к приватному разбиению извне не нужен.
int Settings::GroupNumber(int value) const {
    if (!IsUniform()) return partition.IndexOf(value);
    if (value < First(0) || value > Last()) return -1;
    return (value - First(0)) / Step();
}
