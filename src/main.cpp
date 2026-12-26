#include "histogram_factory.h"
#include "verification.h"
#include "benchmark.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

struct EndOfInput {};

// Принимаем одно целое число в заданных пределах. При ошибке повторяем запрос.
int ReadNumber(const std::string& prompt, int low, int high) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line)) {
            throw EndOfInput{};
        }
        std::istringstream input(line);
        int value;
        char extra;
        if (input >> value && !(input >> extra) && value >= low && value <= high) {
            return value;
        }
        std::cout << "Введите целое число от " << low << " до " << high << ".\n";
    }
}

// Считываем возраст и рост каждого человека и сохраняем в порядке ввода.
People Manual() {
    int count = ReadNumber("Сколько человек (0–10000)? ", 0, 10000);
    People people;
    for (int i = 0; i < count; ++i) {
        std::cout << "Участник № " << i + 1 << '\n';
        int age = ReadNumber("Возраст (0–120 лет): ", 0, 120);
        int height = ReadNumber("Рост (1–300 см): ", 1, 300);
        people.append({age, height});
    }
    return people;
}

// Запрашиваем размер списка, пределы возраста и зерно для повторения генерации.
People ReadGeneration() {
    int count = ReadNumber("Сколько человек (0–200000)? ", 0, 200000);
    int first = ReadNumber("Минимальный возраст (0–120): ", 0, 120);
    int last = ReadNumber("Максимальный возраст: ", first, 120);
    int seed = ReadNumber("Зерно генератора (0–1000000000): ", 0, 1000000000);
    std::cout << "Рост генерируется в пределах 140–210 см.\n";
    return Generate(count, first, last, seed);
}

// Передаём шаг конструктору разбиения.
Settings ReadSettings(bool byAge) {
    Interval limits = Limits(byAge);
    int first = ReadNumber("Нижняя граница: ", limits.first, limits.last);
    int last = ReadNumber("Верхняя граница: ", first, limits.last);
    int width = ReadNumber("Шаг: ", 1, limits.last - limits.first + 1);
    return {first, last, width, byAge};
}

// Читаем свои границы из одной строки и уточняем, включать ли последнюю точку.
Settings ReadCustomSettings(bool byAge) {
    while (true) {
        std::cout << "Введите границы через пробел, например "
                  << (byAge ? "18 21 27 28" : "140 160 185 210") << ".\n"
                  << "Внутренняя граница начинает новую группу. Исключённый конец может равняться "
                  << Limits(byAge).last + 1 << ".\nГраницы: ";
        std::string line;
        if (!std::getline(std::cin, line)) throw EndOfInput{};
        std::istringstream input(line);
        DynamicArray<int> bounds;
        std::string token;
        while (input >> token) {
            std::istringstream number(token);
            int value;
            char extra;
            if (!(number >> value) || number >> extra) {
                bounds.resize(0);
                break;
            }
            bounds.append(value);
        }
        if (bounds.get_size() < 2) {
            std::cout << "Введите минимум два целых числа через пробел.\n";
            continue;
        }
        bool includeLast = ReadNumber("Включить последнюю границу? 1 — да, 0 — нет: ", 0, 1);
        try {
            return CustomSettings(bounds, includeLast, byAge);
        } catch (const std::invalid_argument& error) {
            std::cout << error.what() << '\n';
        }
    }
}

// Превращаем две включённые границы в короткую подпись, например «18–20».
std::string Label(Interval group) {
    return std::to_string(group.first) + "–" + std::to_string(group.last);
}

// Вычисляем границы только при выводе группы.
void ShowPeople(const People& people, const Settings& settings, bool explain) {
    if (people.is_empty()) std::cout << "Список пуст.\n";
    for (int i = 0; i < people.get_length(); ++i) {
        if (i > 0 && i % 100 == 0 && !ReadNumber("Показать ещё? 1 — да, 0 — нет: ", 0, 1)) break;
        const Participant& person = people.get(i);
        std::cout << i + 1 << ". " << person.age << " лет, " << person.height << " см";
        if (explain) {
            int value = settings.ValueOf(person);
            int number = settings.GroupNumber(value);
            std::cout << " | " << value << " → ";
            if (number < 0) std::cout << "вне диапазона";
            else std::cout << "группа № " << number << " → " << Label(settings.Group(number));
        }
        std::cout << '\n';
    }
}

// Консоль строит объект и читает готовые частоты через публичные методы.
void ShowHistogram(const People& people, const Settings& settings, DictionaryType storage) {
    auto histogram = HistogramFactory::Numeric(storage, settings);
    histogram.BuildHistogram(people);
    Verify(histogram, ScanAll(people, settings), people.get_length());
    int skipped = histogram.Skipped();
    int maximum = 0;
    for (int i = 0; i < histogram.GetCount(); ++i) maximum = std::max(maximum, histogram.GetStats(histogram.GetGroup(i)).count);
    // Округляем вверх, чтобы даже самая длинная полоса занимала не больше 40 символов.
    int scale = std::max(1, (maximum + 39) / 40);
    std::cout << histogram.MeasureName()
              << " | 1 # = до " << scale << " чел.\n"
              << "Группа    Человек    Сумма   Мин.   Макс.   Среднее   Гистограмма\n";
    for (int i = 0; i < histogram.GetCount(); ++i) {
        const Stats& stats = histogram.GetStats(histogram.GetGroup(i));
        std::cout << std::left << std::setw(12) << Label(histogram.GetInterval(i)) << std::right
                  << std::setw(7) << stats.count << std::setw(9) << stats.sum;
        if (stats.count == 0) {
            std::cout << "      —       —         —\n";
        } else {
            int length = (stats.count + scale - 1) / scale;
            std::cout << std::setw(7) << stats.minimum << std::setw(8) << stats.maximum
                      << std::fixed << std::setprecision(2) << std::setw(10) << stats.Average()
                      << "   " << std::string(length, '#') << '\n';
        }
    }
    std::cout << "Учтено: " << histogram.Included() << ". Вне диапазона: " << skipped
              << ". Проверка перебором пройдена.\n";
}

// Один выбор хранилища для чисел и фамилий.
DictionaryType ReadStorage() {
    return ReadNumber("1 — AVL, 2 — хеш-таблица: ", 1, 2) == 2 ? DictionaryType::Hash : DictionaryType::Avl;
}

// Группируем отдельный список по фамилиям, сохраняя исходные возраст и рост.
void ShowSurnames(bool ranges = false, bool custom = false) {
    // FIXED Интервалы по целым строкам работают с тем же словарём, что и точные фамилии.
    DynamicArray<std::string> bounds;
    bool closed = true;
    if (custom) {
        std::cout << "Границы по возрастанию через пробел (например, Алексеев Иванов Петров Яшин): ";
        std::string line;
        if (!std::getline(std::cin, line)) throw EndOfInput{};
        std::istringstream input(line);
        std::string edge;
        while (input >> edge) bounds.append(edge);
        closed = ReadNumber("Включать последнюю фамилию? 1 — да, 0 — нет: ", 0, 1);
    }
    const auto rule = custom ? SurnameRangeRule(bounds, BySurname, closed) : AlphabetRanges();
    int count = ReadNumber("Количество фамилий (0–10000): ", 0, 10000);
    Surnames names;
    while (names.get_length() < count) {
        std::cout << "Фамилия: ";
        std::string name;
        if (!std::getline(std::cin, name)) throw EndOfInput{};
        std::size_t first = name.find_first_not_of(" \t");
        if (first != std::string::npos)
            names.append(name.substr(first, name.find_last_not_of(" \t") - first + 1));
    }
    const auto storage = ReadStorage();
    auto histogram = ranges ? HistogramFactory::Create(storage, rule) : HistogramFactory::Surnames(storage);
    histogram.BuildHistogram(names);
    if (ranges) VerifyRanges(histogram, names, rule);
    else VerifyCategories(histogram, names, BySurname);
    for (int i = 0; i < histogram.GetCount(); ++i) {
        const std::string& key = histogram.GetGroup(i);
        int n = histogram.GetStats(key).count;
        std::cout << (histogram.HasIntervals() ? RangeLabel(histogram.GetInterval(i)) : key) << " — " << n << " " << std::string(std::min(n, 40), '#') << '\n';
    }
    if (histogram.HasIntervals()) std::cout << "Пропущено: " << histogram.Skipped() << '\n';
    else std::cout << "Разных фамилий: " << histogram.GetCount() << '\n';
}

// Передаём только выбор пользователя, словарём владеет гистограмма.
void ChooseDictionary(const People& people, const Settings& settings) {
    ShowHistogram(people, settings, ReadStorage());
}

// Получаем пределы и шаг через методы Settings.
void Menu() {
    People people;
    Settings settings{18, 28, 3};
    while (true) {
        std::cout << "\nУчастников: " << people.get_length()
                  << (settings.ByAge() ? " | Возраст, лет: " : " | Рост, см: ")
                  << Label({settings.First(0), settings.Last()})
                  << (settings.IsUniform() ? " | Шаг: " + std::to_string(settings.Step()) : " | Свои границы")
                  << "\n 1. Демонстрация на AVL\n 2. Ввести участников вручную\n 3. Сгенерировать участников\n"
                     " 4. Показать список\n 5. Задать диапазон и шаг\n 6. Выбрать словарь и построить гистограмму\n"
                     " 7. Сравнить три порядка и перебор (benchmark.csv)\n 8. Сравнить на текущем списке (results.csv)\n"
                     " 9. Показать распределение по шагам\n10. Запустить серию замеров (series.csv, series.svg)\n"
                     "11. Выбрать возраст или рост\n12. Задать свои границы групп\n13. Частоты фамилий (отдельный список)\n14. Фамилии по диапазонам А–Г, Д–Й, К–Я\n15. Свои интервалы полных фамилий (с учётом регистра)\n 0. Выход\n";
        int choice = ReadNumber("Команда: ", 0, 15);
        try {
            switch (choice) {
                case 0: return;
                case 1: {
                    const Participant demo[] = {{18,165}, {20,172}, {20,180}, {21,170}, {26,190}, {27,177}, {31,182}};
                    people = People(demo, 7);
                    settings = {18, 28, 3};
                    ShowPeople(people, settings, false);
                    ShowHistogram(people, settings, DictionaryType::Avl);
                    break;
                }
                case 2: people = Manual(); break;
                case 3: people = ReadGeneration(); break;
                case 4: ShowPeople(people, settings, false); break;
                case 5: settings = ReadSettings(settings.ByAge()); break;
                case 6: ChooseDictionary(people, settings); break;
                case 7: RunBenchmark("benchmark.csv"); break;
                case 8: CompareCurrent(people, settings, "results.csv"); break;
                case 9: ShowPeople(people, settings, true); break;
                case 10: RunSeries("series.csv", "series.svg"); break;
                case 11:
                    settings = ReadNumber("1 — возраст, 2 — рост: ", 1, 2) == 1
                        ? Settings{18, 28, 3} : Settings{140, 210, 10, false};
                    break;
                case 13: ShowSurnames(); break;
                case 14: ShowSurnames(true); break;
                case 15: ShowSurnames(true, true); break;
                case 12: settings = ReadCustomSettings(settings.ByAge()); break;
            }
        } catch (const std::invalid_argument& error) {
            std::cerr << error.what() << '\n';
        } catch (const std::ios_base::failure& error) {
            std::cerr << "Проверьте путь и права на запись отчёта. " << error.what() << '\n';
        }
    }
}

} // namespace

// Без аргументов открываем меню. Ключи --benchmark и --series запускают замеры.
int main(int argc, char* argv[]) {
    try {
        if (argc == 1) Menu();
        else if (argc <= 3 && std::string(argv[1]) == "--benchmark") {
            RunBenchmark(argc == 3 ? argv[2] : "benchmark.csv");
        } else if ((argc == 2 || argc == 4) && std::string(argv[1]) == "--series") {
            RunSeries(argc == 4 ? argv[2] : "series.csv", argc == 4 ? argv[3] : "series.svg");
        } else {
            std::cerr << "Запуск: lab2 [--benchmark [CSV] | --series [CSV SVG]]\n";
            return 2;
        }
    } catch (const EndOfInput&) {
        std::cout << "\nВвод завершён.\n";
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }
}
