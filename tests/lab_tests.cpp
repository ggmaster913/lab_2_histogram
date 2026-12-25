#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include "histogram.h"

#include <gtest/gtest.h>

#include <type_traits>

// Создаём участников одинакового роста, чтобы в тесте задать только возраст.
People Ages(std::initializer_list<int> ages) {
    People people;
    for (int age : ages) people.append({age, 170});
    return people;
}

// FIXED Перевели тестовые словари на целые ключи.
using Tree = AvlDictionary<int, int>;
using Table = HashDictionary<int, int, IntervalHash>;

// Проверяем при компиляции, что обе реализации наследуют абстрактный словарь.
static_assert(std::is_abstract_v<IDictionary<int, int>>);
static_assert(std::is_base_of_v<IDictionary<int, int>, Tree>);
static_assert(std::is_base_of_v<IDictionary<int, int>, Table>);

// FIXED Проверяем одноточечную последнюю группу и выход за границы.
TEST(Groups, StartsAndInclusiveEnd) {
    Settings regular{18, 27, 3};
    Settings custom = CustomSettings({18, 21, 24, 27, 28}, false);
    for (const Settings& s : {regular, custom}) {
        ASSERT_EQ(s.Size(), 4);
        EXPECT_EQ(s.Last(), 27);
        EXPECT_EQ(s.Group(3), (Interval{27, 27}));
        EXPECT_EQ(GroupNumber(17, s), -1);
        EXPECT_EQ(GroupNumber(18, s), 0);
        EXPECT_EQ(GroupNumber(20, s), 0);
        EXPECT_EQ(GroupNumber(21, s), 1);
        EXPECT_EQ(GroupNumber(27, s), 3);
        EXPECT_EQ(GroupNumber(28, s), -1);
        EXPECT_THROW(s.Group(4), std::out_of_range);
    }
}

// FIXED Проверяем перестроение при смене конца с теми же началами.
TEST(Groups, SameStartsDifferentEnds) {
    People people = Ages({18, 21, 24, 25});
    NumericHistogram groups(Storage::Hash, {{18, 24, 5}});
    groups.BuildHistogram(people);
    EXPECT_EQ(groups.Skipped(), 1);
    EXPECT_EQ(groups.GetStats(23).count, 1);
    groups = NumericHistogram(Storage::Hash, {{18, 25, 5}});
    groups.BuildHistogram(people);
    EXPECT_EQ(groups.Skipped(), 0);
    EXPECT_EQ(groups.GetStats(23).count, 2);
    EXPECT_EQ(groups.GetCount(), 2);
}

// FIXED Проверяем полученные отрезки с укороченной последней группой.
TEST(Groups, IncludesBothEndsAndShortensLastGroup) {
    const DynamicArray<Interval> expected{{18, 20}, {21, 23}, {24, 26}, {27, 28}};
    EXPECT_EQ(MakeGroups({18, 28, 3}), expected);
    EXPECT_EQ(MakeGroups({0, 120, 121}), (DynamicArray<Interval>{{0, 120}}));
    EXPECT_EQ(MakeGroups({20, 20, 5}), (DynamicArray<Interval>{{20, 20}}));
}

// FIXED Проверяем отклонение неверных параметров конструктором.
TEST(Groups, RejectsInvalidSettings) {
    EXPECT_THROW(MakeGroups({20, 18, 1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({18, 30, 0}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({18, 30, -1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({-1, 30, 1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({0, 121, 1}), std::invalid_argument);
}

// FIXED Проверяем частоты по началам 18, 21, 24 и 27.
void CheckDemo(Storage method) {
    People ages = Ages({18, 20, 20, 21, 26, 27, 31});

    NumericHistogram counts(method, {{18, 28, 3}});
    counts.BuildHistogram(ages);
    EXPECT_EQ(counts.Skipped(), 1);
    EXPECT_EQ(counts.GetCount(), 4);
    EXPECT_EQ(counts.GetStats(18).count, 3);
    EXPECT_EQ(counts.GetStats(21).count, 1);
    EXPECT_EQ(counts.GetStats(24).count, 1);
    EXPECT_EQ(counts.GetStats(27).count, 1);
}

// FIXED Проверяем общий интерфейс гистограммы с двумя способами хранения.
TEST(HistogramTest, DemoThroughAbstractDictionary) {
    CheckDemo(Storage::Avl);
    CheckDemo(Storage::Hash);
}

// FIXED Проверяем очистку старых начал при перестроении.
TEST(HistogramTest, EmptyDataAndRepeatedBuild) {
    People empty;
    NumericHistogram table(Storage::Hash, {{10, 14, 3}});
    table.BuildHistogram(empty);
    EXPECT_EQ(table.Skipped(), 0);
    EXPECT_EQ(table.GetCount(), 2);
    EXPECT_EQ(table.GetStats(10).count, 0);
    EXPECT_EQ(table.GetStats(13).count, 0);
    EXPECT_THROW(table.GetStats(18), std::out_of_range);
}

// FIXED Проверяем пропуски и пустую группу по её началу.
TEST(HistogramTest, BothOutsideEdgesAndEmptyMiddleGroup) {
    People ages = Ages({17, 18, 20, 24, 25});
    NumericHistogram tree(Storage::Avl, {{18, 24, 3}});
    tree.BuildHistogram(ages);
    EXPECT_EQ(tree.Skipped(), 2);
    EXPECT_EQ(tree.GetStats(18).count, 2);
    EXPECT_EQ(tree.GetStats(21).count, 0);
    EXPECT_EQ(tree.GetStats(24).count, 1);
}

// FIXED Читаем одноточечные группы по целому ключу.
TEST(HistogramTest, UnitWidthAndIdenticalAges) {
    const People ages = Generate(30, 20, 20, 42);
    NumericHistogram table(Storage::Hash, {{19, 21, 1}});
    table.BuildHistogram(ages);
    EXPECT_EQ(table.Skipped(), 0);
    EXPECT_EQ(table.GetStats(19).count, 0);
    EXPECT_EQ(table.GetStats(20).count, 30);
    EXPECT_EQ(table.GetStats(21).count, 0);
}

// FIXED Сверяем оба словаря по началам с прямым подсчётом.
TEST(HistogramTest, CountsAgreeWithIndependentScan) {
    const People ages = Generate(1500, 0, 120, 42);
    for (int width : {1, 3, 5, 12, 121}) {
        Settings settings{7, 105, width};
        NumericHistogram tree(Storage::Avl, {settings});
        tree.BuildHistogram(ages);
        int skipped = tree.Skipped();
        NumericHistogram table(Storage::Hash, {settings});
        table.BuildHistogram(ages);
        ASSERT_EQ(table.Skipped(), skipped);
        int total = 0;
        for (int i = 0; i < settings.Size(); ++i) {
            Interval group = settings.Group(i);
            int expected = CountInGroup(ages, group, settings.byAge).count;
            EXPECT_EQ(tree.GetStats(group.first).count, expected);
            EXPECT_EQ(table.GetStats(group.first).count, expected);
            total += expected;
        }
        EXPECT_EQ(total + skipped, ages.get_length());
    }
}

// При одинаковом зерне список повторяется. Ошибочные параметры должны отклоняться.
TEST(Generation, FixedSeedAndWrongParameters) {
    EXPECT_EQ(Generate(100, 0, 120, 31), Generate(100, 0, 120, 31));
    EXPECT_THROW(Generate(10, 30, 18, 1), std::invalid_argument);
    EXPECT_THROW(Generate(-1, 0, 120, 1), std::invalid_argument);
}

// FIXED Проверяем операции словаря на целых ключах.
void CheckDictionary(IDictionary<int, int>& counts) {
    const int group = 18;
    EXPECT_FALSE(counts.ContainsKey(group));
    EXPECT_THROW(counts.Get(group), std::out_of_range);
    EXPECT_THROW(counts.Remove(group), std::out_of_range);
    counts.Add(group, 1);
    EXPECT_THROW(counts.Add(group, 5), std::invalid_argument);
    ++counts.At(group);
    EXPECT_EQ(counts.Get(group), 2);
    counts.Add(21, 4);
    EXPECT_EQ(counts.GetCount(), 2);
    counts.Remove(group);
    EXPECT_FALSE(counts.ContainsKey(group));
    EXPECT_EQ(counts.Get(21), 4);
    counts.Clear();
    EXPECT_EQ(counts.GetCount(), 0);
}

// Дерево и хеш-таблица должны одинаково выполнять операции словаря.
TEST(Dictionary, SameContractForBothImplementations) {
    Tree tree;
    Table table;
    CheckDictionary(tree);
    CheckDictionary(table);
}

// FIXED Проверяем баланс при вставке и удалении целых ключей.
TEST(Avl, KeepsBalanceAfterOrderedInsertsAndRemovals) {
    Tree tree;
    for (int age = 0; age <= 120; ++age) {
        tree.Add(age, age);
        ASSERT_TRUE(tree.IsBalanced());
    }
    for (int age = 0; age <= 120; age += 2) {
        tree.Remove(age);
        ASSERT_TRUE(tree.IsBalanced());
    }
    for (int age = 1; age <= 120; age += 2) {
        EXPECT_EQ(tree.Get(age), age);
    }
}

// FIXED Направляем все начала в один бакет.
struct ConstantHash {
    // Намеренно отправляем все интервалы в бакет 1 для проверки длинной цепочки.
    int operator()(int) const {
        return 1;
    }
};

// FIXED Удаляем средний целый ключ из цепочки.
TEST(Hash, ThreeDifferentGroupsInOneBucket) {
    HashDictionary<int, int, ConstantHash> table;
    table.Add(0, 3);
    table.Add(5, 8);
    table.Add(10, 2);
    table.Remove(5);
    EXPECT_FALSE(table.ContainsKey(5));
    EXPECT_EQ(table.Get(0), 3);
    EXPECT_EQ(table.Get(10), 2);
}

// FIXED Сверяем целые ключи после изменения вместимости.
TEST(Hash, GrowthAndShrinkKeepAllRemainingEntries) {
    Table table;
    EXPECT_EQ(table.GetCapacity(), 8);
    for (int i = 0; i < 32; ++i) {
        table.Add(i, i + 1);
    }
    EXPECT_EQ(table.GetCapacity(), 64);
    for (int i = 0; i < 32; ++i) {
        EXPECT_EQ(table.Get(i), i + 1);
    }
    for (int i = 0; i < 28; ++i) {
        table.Remove(i);
    }
    EXPECT_EQ(table.GetCapacity(), 8);
    EXPECT_EQ(table.GetCount(), 4);
    for (int i = 28; i < 32; ++i) {
        EXPECT_EQ(table.Get(i), i + 1);
    }
}

// FIXED Сравниваем отрезки при включённом и исключённом конце.
TEST(Groups, CustomBoundariesIncludeOrExcludeTheEnd) {
    Settings inclusive = CustomSettings({18, 21, 27, 28}, true);
    Settings exclusive = CustomSettings({18, 21, 27, 28}, false);
    EXPECT_EQ(MakeGroups(inclusive), (DynamicArray<Interval>{{18, 20}, {21, 26}, {27, 28}}));
    EXPECT_EQ(MakeGroups(exclusive), (DynamicArray<Interval>{{18, 20}, {21, 26}, {27, 27}}));
    EXPECT_EQ(MakeGroups(CustomSettings({0, 121}, false)), (DynamicArray<Interval>{{0, 120}}));
}

// Отклоняем неполные, повторяющиеся, убывающие и выходящие за пределы границы.
TEST(Groups, RejectsInvalidCustomBoundaries) {
    EXPECT_THROW(CustomSettings({}, false), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18}, true), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18, 18}, true), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18, 25, 23}, true), std::invalid_argument);
    EXPECT_THROW(CustomSettings({-1, 23}, false), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18, 121}, true), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18, 122}, false), std::invalid_argument);
}

// FIXED Проверяем разные ширины по левым границам.
TEST(HistogramTest, UnequalGroupsMatchIndependentScanOnBothDictionaries) {
    People ages = Ages({17, 18, 20, 20, 21, 26, 27, 28, 31});
    for (bool includeLast : {true, false}) {
        Settings settings = CustomSettings({18, 21, 22, 24, 27, 28}, includeLast);
        int skipped = includeLast ? 2 : 3;
        NumericHistogram tree(Storage::Avl, {settings});
        tree.BuildHistogram(ages);
        ASSERT_EQ(tree.Skipped(), skipped);
        NumericHistogram table(Storage::Hash, {settings});
        table.BuildHistogram(ages);
        ASSERT_EQ(table.Skipped(), skipped);
        for (int i = 0; i < settings.Size(); ++i) {
            Interval group = settings.Group(i);
            int expected = CountInGroup(ages, group, settings.byAge).count;
            EXPECT_EQ(tree.GetStats(group.first).count, expected);
            EXPECT_EQ(table.GetStats(group.first).count, expected);
        }
        EXPECT_EQ(table.GetStats(22).count, 0);
        EXPECT_EQ(tree.GetStats(18).count, 3);
    }
}

// FIXED Проверяем обе версии TryGet на целом ключе.
static void CheckTryGet(IDictionary<int, int>& dict) {
    const IDictionary<int, int>& readOnly = dict;
    EXPECT_EQ(readOnly.TryGet(1), nullptr);
    EXPECT_THROW(dict.At(1), std::out_of_range);
    dict.Add(1, 0);
    int* count = dict.TryGet(1);
    ASSERT_NE(count, nullptr);
    EXPECT_EQ(*count, 0);
    ++(*count);
    EXPECT_EQ(readOnly.Get(1), 1);
    dict.Remove(1);
    EXPECT_EQ(dict.TryGet(1), nullptr);
}

// Отличаем существующую пару с нулевым значением от отсутствующего ключа.
TEST(Dictionary, TryGetDistinguishesMissingFromZero) {
    Tree tree;
    Table table;
    CheckTryGet(tree);
    CheckTryGet(table);
}

// FIXED Проверяем сохранность ключей после удаления корня.
TEST(Avl, RemovingRootWithTwoChildrenKeepsAllOtherCounts) {
    Tree tree;
    for (int age : {4, 2, 6, 1, 3, 5, 7}) tree.Add(age, age + 10);
    tree.Remove(4);
    EXPECT_EQ(tree.GetCount(), 6);
    EXPECT_TRUE(tree.IsBalanced());
    EXPECT_FALSE(tree.ContainsKey(4));
    for (int age : {1, 2, 3, 5, 6, 7}) EXPECT_EQ(tree.Get(age), age + 10);
}

// FIXED Проверяем перестройку с целыми ключами и тремя бакетами.
TEST(Hash, CustomCapacitySurvivesRebuildAndClear) {
    EXPECT_THROW(Table(0), std::invalid_argument);
    EXPECT_THROW(Table(-1), std::invalid_argument);
    Table table(3);
    table.Add(0, 9);
    table.Add(1, 8);
    table.Add(2, table.At(0));
    EXPECT_EQ(table.GetCapacity(), 6);
    EXPECT_EQ(table.Get(2), 9);
    table.Remove(0);
    table.Remove(1);
    EXPECT_EQ(table.GetCapacity(), 3);
    EXPECT_EQ(table.Get(2), 9);
    table.Clear();
    EXPECT_EQ(table.GetCapacity(), 3);
    EXPECT_EQ(table.GetCount(), 0);
}

// Проверяем объединение статистики и запрет вычисления среднего у пустой группы.
TEST(StatsTest, EmptyAndMergedGroups) {
    Stats stats;
    EXPECT_THROW(stats.Average(), std::domain_error);
    stats.Merge({1, 18, 18, 18});
    stats.Merge({});
    stats.Merge({2, 40, 20, 20});
    EXPECT_EQ(stats, (Stats{3, 58, 18, 20}));
    EXPECT_DOUBLE_EQ(stats.Average(), 58.0 / 3);
}

// FIXED Проверяем смену начал при переходе от возраста к росту.
TEST(Histogram, AgeHeightAndOutside) {
    const bool byAge = false; // Для проверки группировки по росту.
    const Participant input[] = {{18, 150}, {20, 175}, {20, 160}, {31, 180}};
    People people(input, 4);
    NumericHistogram table(Storage::Hash, {{18, 28, 3}});
    table.BuildHistogram(people);
    EXPECT_EQ(table.Skipped(), 1);
    EXPECT_EQ(table.GetStats(18), (Stats{3, 58, 18, 20}));
    EXPECT_EQ(table.GetStats(21), Stats{});
    Settings settings = CustomSettings({150, 160, 180}, true, byAge);
    table = NumericHistogram(Storage::Hash, {settings});
    table.BuildHistogram(people);
    EXPECT_EQ(table.Skipped(), 0);
    EXPECT_EQ(table.GetStats(150), (Stats{1, 150, 150, 150}));
    EXPECT_EQ(table.GetStats(160), (Stats{3, 515, 160, 180}));
    EXPECT_THROW(table.GetStats(18), std::out_of_range);
    EXPECT_EQ(MakeGroups(CustomSettings({300,301}, false, byAge)), (DynamicArray<Interval>{{300,300}}));
    EXPECT_THROW(CustomSettings({0,50}, true, byAge), std::invalid_argument);
    EXPECT_THROW(CustomSettings({50,301}, true, byAge), std::invalid_argument);
}

// FIXED Сверяем объект с результатами перебора для разных разбиений.
TEST(Histogram, RandomAgainstScan) {
    const bool byAge = false; // Для проверки группировки по росту.
    for (unsigned seed = 0; seed < 14; ++seed) {
        People people = Generate(300, 0, 120, seed);
        const Settings configs[] = {{0,120,1}, {10,90,7}, {145,205,8,byAge},
                  CustomSettings({120,150,157,198,212}, false, byAge), CustomSettings({0,1,5,40,55,120}, true)};
        for (const Settings& settings : configs) {
            DynamicArray<Stats> expected = ScanAll(people, settings);
            for (Storage method : {Storage::Avl, Storage::Hash}) {
                NumericHistogram result(method, {settings});
                result.BuildHistogram(people);
                EXPECT_NO_THROW(Verify(result, expected, people.get_length()));
            }
        }
    }
}

// FIXED Проверяем обнаружение ошибок без доступа на запись к результату.
TEST(Histogram, VerifyRejectsIncorrectStatsOrSkipped) {
    People people = Ages({18,20,25});
    Settings settings{18,20,3};
    NumericHistogram tree(Storage::Avl, {settings});
    tree.BuildHistogram(people);
    auto expected = ScanAll(people, settings);
    EXPECT_THROW(Verify(tree, expected, 2), std::logic_error);
    ++expected[0].sum;
    EXPECT_THROW(Verify(tree, expected, 3), std::logic_error);
    tree.Clear();
    EXPECT_THROW(Verify(tree, expected, 3), std::logic_error);
}

// FIXED Проверяем срок жизни результата и сброс пропусков при повторном построении.
TEST(Histogram, OwnsResultsAndResets) {
    for (Storage method : {Storage::Avl, Storage::Hash}) {
        NumericHistogram h(method, {{18,28,3}});
        h.BuildHistogram(Ages({18,20,31}));
        EXPECT_EQ(h.GetStats(18).count, 2);
        EXPECT_EQ(h.Skipped(), 1);
        h.BuildHistogram(Ages({28}));
        EXPECT_EQ(h.Skipped(), 0);
        EXPECT_EQ(h.GetStats(18).count, 0);
        EXPECT_EQ(h.GetStats(27).count, 1);
        h.Clear();
        EXPECT_EQ(h.GetCount(), 0);
        EXPECT_THROW(h.GetGroup(0), std::out_of_range);
    }
}

// FIXED Строковые ключи дают одни и те же частоты и порядок для обоих словарей.
TEST(Histogram, SurnameFrequency) {
    MutableArraySequence<NamedPerson> people;
    for (auto name : {"Петров", "Иванов", "Иванов"}) people.append({name});
    for (Storage method : {Storage::Avl, Storage::Hash}) {
        auto h = BySurname(method);
        h.BuildHistogram(people);
        ASSERT_EQ(h.GetCount(), 2);
        EXPECT_EQ(h.GetGroup(0), "Иванов");
        EXPECT_EQ(h.GetStats("Иванов").count, 2);
        EXPECT_EQ(h.GetStats("Петров").count, 1);
        EXPECT_EQ(people.get(0).surname, "Петров");
        EXPECT_THROW(h.GetStats("Сидоров"), std::out_of_range);
        h.BuildHistogram(MutableArraySequence<NamedPerson>{});
        EXPECT_EQ(h.GetCount(), 0);
        EXPECT_THROW(h.GetGroup(0), std::out_of_range);
    }
}

// FIXED Выбираем категорию произвольной записи без изменения шаблона.
TEST(Histogram, OtherRecordType) {
    struct Book { std::string author; int year; };
    MutableArraySequence<Book> books;
    books.append({"A", 2024});
    books.append({"B", 2024});
    Histogram<Book, CategoryRule<Book, int>> h(Storage::Hash, {&Book::year});
    h.BuildHistogram(books);
    EXPECT_EQ(h.GetStats(2024).count, 2);
}
// FIXED Проверяем попадание начала 7 в нулевой бакет.
TEST(Hash, PositiveCodeAndBucketZero) {
    IntervalHash hash;
    EXPECT_EQ(hash(0), 1u);
    EXPECT_EQ(hash(7) % 8, 0u);
}

// FIXED Проверяем код для каждого допустимого начала.
TEST(Hash, CodesForAllStarts) {
    IntervalHash hash;
    for (int first = 0; first <= 300; ++first)
        ASSERT_EQ(hash(first), static_cast<std::size_t>(first + 1));
}

// FIXED Используем начала 18 и 26 для коллизии при восьми бакетах.
TEST(Dictionary, Hash) {
    IntervalHash hash;
    EXPECT_EQ(hash(18) % 8, hash(26) % 8);
    EXPECT_NE(hash(18) % 16, hash(26) % 16);
    Table table;
    table.Add(18, 10);
    table.Add(26, 20);
    ++table.At(26);
    EXPECT_EQ(table.Get(18), 10);
    EXPECT_EQ(table.Get(26), 21);
}

struct Identity {
    // Используем ключ как хеш, чтобы заранее знать индекс бакета.
    int operator()(int value) const { return value; }
};

// При коллизии после половины загрузки таблица должна вырасти и сохранить вставляемую копию.
TEST(Dictionary, EarlyRehash) {
    HashDictionary<int,int,Identity> table;
    for (int i = 0; i < 5; ++i) table.Add(i, 10 + i);
    EXPECT_EQ(table.GetCapacity(), 8);
    EXPECT_THROW(table.Add(0, 0), std::invalid_argument);
    EXPECT_EQ(table.GetCapacity(), 8);
    table.Add(8, table.Get(0));
    EXPECT_EQ(table.GetCapacity(), 16);
    EXPECT_EQ(table.Get(8), 10);
    table.Remove(8);
    EXPECT_EQ(table.GetCapacity(), 16);
    table.Remove(4);
    EXPECT_EQ(table.GetCapacity(), 8);
    for (int i = 0; i < 4; ++i) EXPECT_EQ(table.Get(i), i + 10);
}

// FIXED Проверяем рост и сжатие цепочки целых ключей.
TEST(Dictionary, CollisionGrowthShrink) {
    HashDictionary<int,int,ConstantHash> table;
    for (int i = 0; i < 5; ++i) table.Add(i, i);
    EXPECT_EQ(table.GetCapacity(), 8);
    table.Add(5, 5);
    EXPECT_EQ(table.GetCapacity(), 16);
    for (int i = 6; i < 100; ++i) table.Add(i, i);
    for (int i = 1; i <= 98; ++i) table.Remove(i);
    EXPECT_EQ(table.GetCapacity(), 8);
    EXPECT_EQ(table.GetCount(), 2);
    EXPECT_EQ(table.Get(0), 0);
    EXPECT_EQ(table.Get(99), 99);
    EXPECT_THROW(table.Get(77), std::out_of_range);
}

// Проверяем рост массива, резерв памяти, независимость копии и повторное заполнение.
TEST(Containers, DynamicArrayGrowthAndCopy) {
    DynamicArray<int> values{7, 11};
    values.append(values[0]); // Копирование из самого массива при его расширении.
    EXPECT_EQ(values, (DynamicArray<int>{7, 11, 7}));
    values.reserve(16);
    EXPECT_EQ(values.get_size(), 3);
    EXPECT_GE(values.get_capacity(), 16);
    DynamicArray<int> copy = values;
    copy[0] = 1;
    EXPECT_EQ(values[0], 7);
    values.resize(0);
    EXPECT_EQ(values.begin(), values.end());
    EXPECT_THROW(values[0], std::out_of_range);
    EXPECT_THROW(values.resize(-1), std::invalid_argument);
    values.append(42);
    EXPECT_EQ(values.get(0), 42);
}

// Сравниваем число в узле с искомым значением.
struct MatchesNumber {
    int key;

    bool operator()(int item) const {
        return item == key;
    }
};

// После удаления головы, хвоста и последнего узла проверяем состояние списка.
TEST(Containers, LinkedListRemovesHeadTailAndLastNode) {
    const int keys[] = {1, 9, 17};
    LinkedList<int> chain(keys, 3);
    EXPECT_TRUE(chain.RemoveFirst(MatchesNumber{1}));
    EXPECT_EQ(chain.GetFirst(), 9);
    EXPECT_TRUE(chain.RemoveFirst(MatchesNumber{17}));
    EXPECT_EQ(chain.GetLast(), 9);
    EXPECT_FALSE(chain.RemoveFirst(MatchesNumber{17}));
    EXPECT_TRUE(chain.RemoveFirst(MatchesNumber{9}));
    EXPECT_EQ(chain.GetLength(), 0);
    EXPECT_THROW(chain.GetFirst(), std::out_of_range);
    EXPECT_THROW(chain.GetLast(), std::out_of_range);
    chain.Append(25);
    EXPECT_EQ(chain.GetFirst(), 25);
    EXPECT_EQ(chain.GetLast(), 25);
}

// FIXED Проверяем независимость копий таблицы с целыми ключами.
TEST(Containers, CopyOfTableOwnsIndependentChains) {
    using CollisionTable = HashDictionary<int, int, ConstantHash>;
    CollisionTable original;
    for (int i = 0; i < 20; ++i) original.Add(i, i * 10);
    CollisionTable copy = original;
    CollisionTable assigned;
    assigned.Add(99, 100);
    assigned = copy;
    copy.Remove(9);
    ++assigned.At(9);
    EXPECT_EQ(original.Get(9), 90);
    EXPECT_EQ(assigned.Get(9), 91);
    EXPECT_FALSE(assigned.ContainsKey(99));
    original.Clear();
    EXPECT_EQ(original.GetCapacity(), 8);
    EXPECT_EQ(copy.GetCount(), 19);
    EXPECT_EQ(copy.Get(19), 190);
    EXPECT_EQ(assigned.GetCount(), 20);
}

// FIXED Передаём хеш-таблицу с произвольной вместимостью через IDictionary.
TEST(Histogram, InjectedDictionaryAndBucket) {
    auto table = std::make_unique<HashDictionary<int, Stats, IntervalHash>>(13);
    NumericHistogram h(std::move(table), {{18, 28, 3}});
    h.BuildHistogram(Ages({18, 18}));
    EXPECT_EQ(h.GetStats(18).count, 2);
    EXPECT_EQ(h.GetCapacity(), 13);
    EXPECT_EQ(h.GetBucket(18), 6);
    NumericHistogram tree(Storage::Avl, {{18, 28, 3}});
    EXPECT_FALSE(tree.GetBucket(18).has_value());
    EXPECT_THROW(NumericHistogram(nullptr, NumericRule{{18, 28, 3}}), std::invalid_argument);
}
