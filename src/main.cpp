#include "avl_dictionary.h"
#include "benchmark.h"
#include "hash_dictionary.h"
#include "histogram.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

struct EndOfInput {};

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

MutableArraySequence<int> ReadAges() {
    int count = ReadNumber("Сколько человек (0–10000)? ", 0, 10000);
    MutableArraySequence<int> ages;
    for (int i = 0; i < count; ++i) {
        int age = ReadNumber("Возраст № " + std::to_string(i + 1) + " (0–120): ", 0, 120);
        ages.append(age);
    }
    return ages;
}

MutableArraySequence<int> ReadGeneration() {
    int count = ReadNumber("Сколько человек (0–200000)? ", 0, 200000);
    int first = ReadNumber("Минимальный возраст (0–120): ", 0, 120);
    int last = ReadNumber("Максимальный возраст: ", first, 120);
    int seed = ReadNumber("Зерно генератора (0–1000000000): ", 0, 1000000000);
    return GenerateAges(count, first, last, seed);
}

Settings ReadSettings() {
    int first = ReadNumber("Нижняя граница (0–120): ", 0, 120);
    int last = ReadNumber("Верхняя граница: ", first, 120);
    int width = ReadNumber("Ширина группы в годах (1–121): ", 1, 121);
    return {first, last, width};
}

void ShowAges(const Sequence<int>& ages) {
    if (ages.is_empty()) {
        std::cout << "Список пуст.\n";
        return;
    }
    for (int i = 0; i < ages.get_length(); ++i) {
        if (i > 0 && i % 100 == 0 && ReadNumber("Показать ещё? 1 — да, 0 — нет: ", 0, 1) == 0) {
            break;
        }
        std::cout << std::setw(4) << ages.get(i);
        if ((i + 1) % 20 == 0) {
            std::cout << '\n';
        }
    }
    std::cout << '\n';
}

void ShowHistogram(const Sequence<int>& ages, Settings settings, IDictionary<Interval, int>& counts) {
    const int skipped = BuildHistogram(ages, settings, counts);
    const auto groups = MakeGroups(settings);
    int maximum = 0;
    for (Interval group : groups) {
        maximum = std::max(maximum, counts.Get(group));
    }

    // На большом наборе ограничиваем длину столбца 40 символами.
    const int scale = std::max(1, (maximum + 39) / 40);
    std::cout << "Возраст    Человек    Гистограмма (1 # = до " << scale << " чел.)\n";
    for (Interval group : groups) {
        int count = counts.Get(group);
        int length = (count + scale - 1) / scale;
        std::string label = std::to_string(group.first) + "–" + std::to_string(group.last);
        std::cout << std::left << std::setw(11) << label << std::right << std::setw(9) << count << "    " << std::string(length, '#') << '\n';
    }
    std::cout << "Учтено: " << ages.get_length() - skipped << ". Вне диапазона: " << skipped << ".\n";
}

void ChooseDictionary(const Sequence<int>& ages, Settings settings) {
    int choice = ReadNumber("1 — AVL, 2 — хеш-таблица: ", 1, 2);
    if (choice == 1) {
        AvlDictionary<Interval, int> tree;
        ShowHistogram(ages, settings, tree);
    } else {
        HashDictionary<Interval, int, IntervalHash> table;
        ShowHistogram(ages, settings, table);
    }
}

void Menu() {
    MutableArraySequence<int> ages;
    Settings settings{18, 28, 3};

    while (true) {
        std::cout << "\nГистограмма возрастов | Человек: " << ages.get_length()
                  << " | Диапазон: " << settings.minAge << "–" << settings.maxAge
                  << " | Шаг: " << settings.width << "\n"
                     "1. Демонстрация\n"
                     "2. Ввести возраста вручную\n"
                     "3. Сгенерировать возраста\n"
                     "4. Показать исходные возраста\n"
                     "5. Задать диапазон и ширину групп\n"
                     "6. Выбрать словарь и построить гистограмму\n"
                     "7. Сравнить алгоритмы и сохранить benchmark.csv\n"
                     "0. Выход\n";
        int choice = ReadNumber("Команда: ", 0, 7);
        switch (choice) {
            case 0: return;
            case 1: {
                const int example[] = {18, 20, 20, 21, 26, 27, 31};
                ages = MutableArraySequence<int>(example, 7);
                settings = {18, 28, 3};
                ShowAges(ages);
                std::cout << "AVL. Возраст 20 встречается дважды. Оба участника попадают в группу 18–20.\n";
                AvlDictionary<Interval, int> tree;
                ShowHistogram(ages, settings, tree);
                break;
            }
            case 2: ages = ReadAges(); break;
            case 3: ages = ReadGeneration(); break;
            case 4: ShowAges(ages); break;
            case 5: settings = ReadSettings(); break;
            case 6: ChooseDictionary(ages, settings); break;
            case 7: RunBenchmark("benchmark.csv"); break;
        }
    }
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc == 1) {
            Menu();
        } else if (argc <= 3 && std::string(argv[1]) == "--benchmark") {
            RunBenchmark(argc == 3 ? argv[2] : "benchmark.csv");
        } else {
            std::cerr << "Запуск: lab2 [--benchmark [путь-к-CSV]]\n";
            return 2;
        }
    } catch (const EndOfInput&) {
        std::cout << "\nВвод завершён.\n";
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }
}
