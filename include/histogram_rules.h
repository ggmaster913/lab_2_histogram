#pragma once

#include "LR2/dynamicArray.h"
#include "LR2/mutableArraySequence.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <stdexcept>

struct Participant {
    int age;      // полные годы
    int height;   // сантиметры
    // Сравниваем и возраст, и рост участника.
    bool operator==(const Participant&) const = default;
};

// Оставили обе границы для вывода и проверки.
struct Interval {
    int first;
    int last;

    bool operator==(const Interval&) const = default;
};

// Хешируем только левую границу.
std::size_t IntervalHash(const int& first);

// Храним начала групп и один конец вместо отдельных полей диапазона и шага.
class Settings {
    // Начала групп и один включённый конец всего диапазона.
    DynamicArray<int> bounds;
    bool uniform;
    // Функцию выбираем один раз при настройке разбиения.
    int (*measure)(const Participant&);
public:
    int ValueOf(const Participant& person) const { return measure(person); }
    bool ByAge() const;
    Settings(int first, int last, int step, bool byAge = true);
    Settings(const DynamicArray<int>& boundaries, bool includeLast, bool byAge);

    int Size() const { return bounds.get_size() - 1; }
    int First(int i) const { return bounds.get(i); }
    int Last() const { return bounds[Size()]; }
    bool IsUniform() const { return uniform; }
    int Step() const { return Size() == 1 ? Last() - First(0) + 1 : First(1) - First(0); }
    Interval Group(int i) const;
    friend int GroupNumber(int value, const Settings& settings);
};

struct Stats {
    int count = 0;
    long long sum = 0;
    int minimum = 0;
    int maximum = 0;

    // При проверке результата сравниваем все четыре поля статистики.
    bool operator==(const Stats&) const = default;
    // Объединяем статистику наблюдений, попавших в один интервал.
    void Merge(const Stats& other);
    // Вычисляем среднее только для непустой группы.
    double Average() const;
};

using People = MutableArraySequence<Participant>;

// Возвращаем допустимые границы выбранного показателя.
Interval Limits(bool byAge);
// Создаём список участников. Зерно позволяет повторить опыт на тех же данных.
People Generate(int count, int minAge, int maxAge, unsigned seed);
// Передаём границы по константной ссылке.
Settings CustomSettings(const DynamicArray<int>& boundaries, bool includeLast, bool byAge = true);
// Полный список отрезков создаётся по запросу.
DynamicArray<Interval> MakeGroups(const Settings& settings);
// Ищем номер по началам групп, исключая конечную точку из поиска.
int GroupNumber(int value, const Settings& settings);

// Одно наблюдение даёт ключ и вклад в статистику группы.
template<class Key, class Value>
struct Observation {
    Key key;
    Value stats;
};

// Числовые группы известны до обхода списка, включая пустые интервалы.
struct NumericRule {
    using Key = int;
    using Value = Stats;
    Settings settings;

    int InitialCount() const { return settings.Size(); }
    // Начала уже есть в настройках, второй массив для них не создаём.
    int GroupKey(int i, const DynamicArray<int>&) const { return settings.First(i); }
    static std::size_t Hash(const int& key) { return IntervalHash(key); }
    bool Map(const Participant& person, Observation<int, Stats>& pair) const;
};

// У категории считаем только количество записей.
struct Frequency {
    int count = 0;
    void Merge(const Frequency& other) { count += other.count; }
};

// Функция select извлекает ключ из записи. Категории появляются по мере ввода.
template<class T, class K>
struct CategoryRule {
    using Key = K;
    using Value = Frequency;
private:
    K (*select)(const T&);

public:
    // Передаём обычную функцию, например BySurname.
    explicit CategoryRule(K (*selector)(const T&)) : select(selector) {
        if (!select) throw std::invalid_argument("Нужна функция выбора категории");
    }

    // До первого прохода список категорий пуст.
    int InitialCount() const { return 0; }
    K GroupKey(int i, const DynamicArray<K>& keys) const { return keys.get(i); }
    static std::size_t Hash(const K& key) { return std::hash<K>{}(key); }

    // Любая запись добавляет единицу к частоте своего ключа.
    bool Map(const T& item, Observation<K, Frequency>& pair) const {
        pair = {select(item), {1}};
        return true;
    }
};

using Surnames = MutableArraySequence<std::string>;
using SurnameRule = CategoryRule<std::string, std::string>;
// В списке фамилий сама строка является ключом.
std::string BySurname(const std::string& name);

// Порядок вывода уникальных категорий. Для фамилий учитываем русскую локаль.
template<class Key>
void SortKeys(DynamicArray<Key>& keys) {
    std::sort(keys.begin(), keys.end());
}
void SortKeys(DynamicArray<std::string>& names);
