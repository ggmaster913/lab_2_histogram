#include "histogram_factory.h"
#include "verification.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"

#include <gtest/gtest.h>

#include <type_traits>

// FIXED Только в тестах собираем все интервалы для сравнения с ожидаемым массивом.
static DynamicArray<Interval> MakeGroups(const NumericRule& settings) {
    DynamicArray<Interval> result;
    for (int i = 0; i < settings.InitialCount(); ++i) result.append(settings.Group(i));
    return result;
}

// Создаём участников одинакового роста, чтобы в тесте задать только возраст.
People Ages(std::initializer_list<int> ages) {
    People people;
    for (int age : ages) people.append({age, 170});
    return people;
}

// Два словаря с одинаковыми типами ключа и значения.
using Tree = AvlDictionary<int, int>;
using Table = HashDictionary<int, int>;

// Проверяем при компиляции, что обе реализации наследуют абстрактный словарь.
static_assert(std::is_abstract_v<IDictionary<int, int>>);
static_assert(std::is_base_of_v<IDictionary<int, int>, Tree>);
static_assert(std::is_base_of_v<IDictionary<int, int>, Table>);

// FIXED Проверяем выбор словаря до запуска программы.
template<class Choice>
concept FactoryAccepts = requires(Choice option, const NumericRule& r) {
    HistogramFactory::Create(option, r);
};
static_assert(FactoryAccepts<DictionaryType>);
static_assert(!FactoryAccepts<bool>);
static_assert(!FactoryAccepts<AvlDictionary<int, Stats>*>);
static_assert(!FactoryAccepts<int>);

TEST(Factory, RejectUnknownDictionary) {
    EXPECT_THROW(HistogramFactory::Create(static_cast<DictionaryType>(99), UniformRule(18, 24, 3)),
                 std::invalid_argument);
}

TEST(Groups, StepOnlyForUniformPartition) {
    auto regular = UniformRule(18, 27, 3);
    auto single = UniformRule(18, 18, 3);
    auto custom = CustomRule({18, 21, 28}, false);
    EXPECT_EQ(regular.Bounds().Step(), 3);
    EXPECT_EQ(single.Bounds().Step(), 1);
    EXPECT_THROW(custom.Bounds().Step(), std::logic_error);
    EXPECT_EQ(custom.Bounds().IndexOf(27), 1);
    EXPECT_EQ(custom.Bounds().IndexOf(28), -1);
}

TEST(Groups, ControlScanRespectsOpenEnd) {
    auto settings = UniformRule(18, 24, 3);
    auto people = Ages({18, 20, 21});
    EXPECT_EQ(CountInGroup(people, {18, 21, false}, settings).count, 2);
    EXPECT_EQ(CountInGroup(people, {18, 21, true}, settings).count, 3);
}

// Проверяем одноточечную последнюю группу и выход за границы.
TEST(Groups, StartsAndInclusiveEnd) {
    auto regular = UniformRule(18, 27, 3);
    NumericRule custom = CustomRule({18, 21, 24, 27, 28}, false);
    for (const NumericRule& s : {regular, custom}) {
        ASSERT_EQ(s.InitialCount(), 4);
        EXPECT_EQ(s.Group(s.InitialCount() - 1).last, 27);
        EXPECT_EQ(s.Group(3), (Interval{27, 27}));
        EXPECT_EQ(s.Bounds().IndexOf(17), -1);
        EXPECT_EQ(s.Bounds().IndexOf(18), 0);
        EXPECT_EQ(s.Bounds().IndexOf(20), 0);
        EXPECT_EQ(s.Bounds().IndexOf(21), 1);
        EXPECT_EQ(s.Bounds().IndexOf(27), 3);
        EXPECT_EQ(s.Bounds().IndexOf(28), -1);
        EXPECT_THROW(s.Group(4), std::out_of_range);
    }
}

// Проверяем перестроение при смене конца с теми же началами.
TEST(Groups, SameStartsDifferentEnds) {
    People people = Ages({18, 21, 24, 25});
    auto groups = HistogramFactory::Create(DictionaryType::Hash, UniformRule(18, 24, 5));
    groups.BuildHistogram(people);
    EXPECT_EQ(groups.Skipped(), 1);
    EXPECT_EQ(groups.GetStats(23).count, 1);
    groups.Configure(HistogramFactory::Create(DictionaryType::Hash, UniformRule(18, 25, 5)));
    groups.BuildHistogram(people);
    EXPECT_EQ(groups.Skipped(), 0);
    EXPECT_EQ(groups.GetStats(23).count, 2);
    EXPECT_EQ(groups.GetCount(), 2);
}

// Проверяем полученные отрезки с укороченной последней группой.
TEST(Groups, IncludesBothEndsAndShortensLastGroup) {
    const DynamicArray<Interval> expected{{18, 20}, {21, 23}, {24, 26}, {27, 28}};
    EXPECT_EQ(MakeGroups(UniformRule(18, 28, 3)), expected);
    EXPECT_EQ(MakeGroups(UniformRule(0, 120, 121)), (DynamicArray<Interval>{{0, 120}}));
    EXPECT_EQ(MakeGroups(UniformRule(20, 20, 5)), (DynamicArray<Interval>{{20, 20}}));
}

// Проверяем отклонение неверных параметров конструктором.
TEST(Groups, RejectsInvalidSettings) {
    EXPECT_THROW(UniformRule(20, 18, 1), std::invalid_argument);
    EXPECT_THROW(UniformRule(18, 30, 0), std::invalid_argument);
    EXPECT_THROW(UniformRule(18, 30, -1), std::invalid_argument);
    EXPECT_THROW(UniformRule(-1, 30, 1), std::invalid_argument);
    EXPECT_THROW(UniformRule(0, 121, 1), std::invalid_argument);
}

// Проверяем частоты по началам 18, 21, 24 и 27.
void CheckDemo(DictionaryType method) {
    People ages = Ages({18, 20, 20, 21, 26, 27, 31});

    auto counts = HistogramFactory::Create(method, UniformRule(18, 28, 3));
    counts.BuildHistogram(ages);
    EXPECT_EQ(counts.Skipped(), 1);
    EXPECT_EQ(counts.GetCount(), 4);
    EXPECT_EQ(counts.GetStats(18).count, 3);
    EXPECT_EQ(counts.GetStats(21).count, 1);
    EXPECT_EQ(counts.GetStats(24).count, 1);
    EXPECT_EQ(counts.GetStats(27).count, 1);
}

// Проверяем общий интерфейс гистограммы с двумя способами хранения.
TEST(HistogramTest, DemoThroughAbstractDictionary) {
    CheckDemo(DictionaryType::Avl);
    CheckDemo(DictionaryType::Hash);
}

// Проверяем очистку старых начал при перестроении.
TEST(HistogramTest, EmptyDataAndRepeatedBuild) {
    People empty;
    auto table = HistogramFactory::Create(DictionaryType::Hash, UniformRule(10, 14, 3));
    table.BuildHistogram(empty);
    EXPECT_EQ(table.Skipped(), 0);
    EXPECT_EQ(table.GetCount(), 2);
    EXPECT_EQ(table.GetStats(10).count, 0);
    EXPECT_EQ(table.GetStats(13).count, 0);
    EXPECT_THROW(table.GetStats(18), std::out_of_range);
}

// Проверяем пропуски и пустую группу по её началу.
TEST(HistogramTest, BothOutsideEdgesAndEmptyMiddleGroup) {
    People ages = Ages({17, 18, 20, 24, 25});
    auto tree = HistogramFactory::Create(DictionaryType::Avl, UniformRule(18, 24, 3));
    tree.BuildHistogram(ages);
    EXPECT_EQ(tree.Skipped(), 2);
    EXPECT_EQ(tree.GetStats(18).count, 2);
    EXPECT_EQ(tree.GetStats(21).count, 0);
    EXPECT_EQ(tree.GetStats(24).count, 1);
}

// Читаем одноточечные группы по целому ключу.
TEST(HistogramTest, UnitWidthAndIdenticalAges) {
    const People ages = Generate(30, 20, 20, 42);
    auto table = HistogramFactory::Create(DictionaryType::Hash, UniformRule(19, 21, 1));
    table.BuildHistogram(ages);
    EXPECT_EQ(table.Skipped(), 0);
    EXPECT_EQ(table.GetStats(19).count, 0);
    EXPECT_EQ(table.GetStats(20).count, 30);
    EXPECT_EQ(table.GetStats(21).count, 0);
}

// Сверяем оба словаря по началам с прямым подсчётом.
TEST(HistogramTest, CountsAgreeWithIndependentScan) {
    const People ages = Generate(1500, 0, 120, 42);
    for (int width : {1, 3, 5, 12, 121}) {
        auto settings = UniformRule(7, 105, width);
        auto tree = HistogramFactory::Create(DictionaryType::Avl, settings);
        tree.BuildHistogram(ages);
        int skipped = tree.Skipped();
        auto table = HistogramFactory::Create(DictionaryType::Hash, settings);
        table.BuildHistogram(ages);
        ASSERT_EQ(table.Skipped(), skipped);
        int total = 0;
        for (int i = 0; i < settings.InitialCount(); ++i) {
            Interval group = settings.Group(i);
            int expected = CountInGroup(ages, group, settings).count;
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

// Проверяем операции словаря на целых ключах.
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
    Table table(IntervalHash);
    CheckDictionary(tree);
    CheckDictionary(table);
}

// Проверяем баланс при вставке и удалении целых ключей.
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

// Направляем все начала в один бакет.
static std::size_t ConstantHash(const int&) { return 1; }

// Удаляем средний целый ключ из цепочки.
TEST(Hash, ThreeDifferentGroupsInOneBucket) {
    Table table(ConstantHash);
    table.Add(0, 3);
    table.Add(5, 8);
    table.Add(10, 2);
    table.Remove(5);
    EXPECT_FALSE(table.ContainsKey(5));
    EXPECT_EQ(table.Get(0), 3);
    EXPECT_EQ(table.Get(10), 2);
}

// Сверяем целые ключи после изменения вместимости.
TEST(Hash, GrowthAndShrinkKeepAllRemainingEntries) {
    Table table(IntervalHash);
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

// Сравниваем отрезки при включённом и исключённом конце.
TEST(Groups, CustomBoundariesIncludeOrExcludeTheEnd) {
    NumericRule inclusive = CustomRule({18, 21, 27, 28}, true);
    NumericRule exclusive = CustomRule({18, 21, 27, 28}, false);
    EXPECT_EQ(MakeGroups(inclusive), (DynamicArray<Interval>{{18, 20}, {21, 26}, {27, 28}}));
    EXPECT_EQ(MakeGroups(exclusive), (DynamicArray<Interval>{{18, 20}, {21, 26}, {27, 27}}));
    EXPECT_EQ(MakeGroups(CustomRule({0, 121}, false)), (DynamicArray<Interval>{{0, 120}}));
}

// Отклоняем неполные, повторяющиеся, убывающие и выходящие за пределы границы.
TEST(Groups, RejectsInvalidCustomBoundaries) {
    EXPECT_THROW(CustomRule({}, false), std::invalid_argument);
    EXPECT_THROW(CustomRule({18}, true), std::invalid_argument);
    EXPECT_THROW(CustomRule({18, 18}, true), std::invalid_argument);
    EXPECT_THROW(CustomRule({18, 25, 23}, true), std::invalid_argument);
    EXPECT_THROW(CustomRule({-1, 23}, false), std::invalid_argument);
    EXPECT_THROW(CustomRule({18, 121}, true), std::invalid_argument);
    EXPECT_THROW(CustomRule({18, 122}, false), std::invalid_argument);
}

// Проверяем разные ширины по левым границам.
TEST(HistogramTest, UnequalGroupsMatchIndependentScanOnBothDictionaries) {
    People ages = Ages({17, 18, 20, 20, 21, 26, 27, 28, 31});
    for (bool includeLast : {true, false}) {
        NumericRule settings = CustomRule({18, 21, 22, 24, 27, 28}, includeLast);
        int skipped = includeLast ? 2 : 3;
        auto tree = HistogramFactory::Create(DictionaryType::Avl, settings);
        tree.BuildHistogram(ages);
        ASSERT_EQ(tree.Skipped(), skipped);
        auto table = HistogramFactory::Create(DictionaryType::Hash, settings);
        table.BuildHistogram(ages);
        ASSERT_EQ(table.Skipped(), skipped);
        for (int i = 0; i < settings.InitialCount(); ++i) {
            Interval group = settings.Group(i);
            int expected = CountInGroup(ages, group, settings).count;
            EXPECT_EQ(tree.GetStats(group.first).count, expected);
            EXPECT_EQ(table.GetStats(group.first).count, expected);
        }
        EXPECT_EQ(table.GetStats(22).count, 0);
        EXPECT_EQ(tree.GetStats(18).count, 3);
    }
}

// Проверяем обе версии TryGet на целом ключе.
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
    Table table(IntervalHash);
    CheckTryGet(tree);
    CheckTryGet(table);
}

// Проверяем сохранность ключей после удаления корня.
TEST(Avl, RemovingRootWithTwoChildrenKeepsAllOtherCounts) {
    Tree tree;
    for (int age : {4, 2, 6, 1, 3, 5, 7}) tree.Add(age, age + 10);
    tree.Remove(4);
    EXPECT_EQ(tree.GetCount(), 6);
    EXPECT_TRUE(tree.IsBalanced());
    EXPECT_FALSE(tree.ContainsKey(4));
    for (int age : {1, 2, 3, 5, 6, 7}) EXPECT_EQ(tree.Get(age), age + 10);
}

// Проверяем перестройку с целыми ключами и тремя бакетами.
TEST(Hash, CustomCapacitySurvivesRebuildAndClear) {
    EXPECT_THROW(Table(IntervalHash, 0), std::invalid_argument);
    EXPECT_THROW(Table(IntervalHash, -1), std::invalid_argument);
    Table table(IntervalHash, 3);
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

// Проверяем смену начал при переходе от возраста к росту.
TEST(Histogram, AgeHeightAndOutside) {
    const bool byAge = false; // Для проверки группировки по росту.
    const Participant input[] = {{18, 150}, {20, 175}, {20, 160}, {31, 180}};
    People people(input, 4);
    auto table = HistogramFactory::Create(DictionaryType::Hash, UniformRule(18, 28, 3));
    table.BuildHistogram(people);
    EXPECT_EQ(table.Skipped(), 1);
    EXPECT_EQ(table.GetStats(18), (Stats{3, 58, 18, 20}));
    EXPECT_EQ(table.GetStats(21), Stats{});
    NumericRule settings = CustomRule({150, 160, 180}, true, byAge);
    table.Configure(HistogramFactory::Create(DictionaryType::Hash, settings));
    table.BuildHistogram(people);
    EXPECT_EQ(table.Skipped(), 0);
    EXPECT_EQ(table.GetStats(150), (Stats{1, 150, 150, 150}));
    EXPECT_EQ(table.GetStats(160), (Stats{3, 515, 160, 180}));
    EXPECT_THROW(table.GetStats(18), std::out_of_range);
    EXPECT_EQ(MakeGroups(CustomRule({300,301}, false, byAge)), (DynamicArray<Interval>{{300,300}}));
    EXPECT_THROW(CustomRule({0,50}, true, byAge), std::invalid_argument);
    EXPECT_THROW(CustomRule({50,301}, true, byAge), std::invalid_argument);
}

// Сверяем объект с результатами перебора для разных разбиений.
TEST(Histogram, RandomAgainstScan) {
    const bool byAge = false; // Для проверки группировки по росту.
    for (unsigned seed = 0; seed < 14; ++seed) {
        People people = Generate(300, 0, 120, seed);
        const NumericRule configs[] = {UniformRule(0,120,1), UniformRule(10,90,7), UniformRule(145,205,8,byAge),
                  CustomRule({120,150,157,198,212}, false, byAge), CustomRule({0,1,5,40,55,120}, true)};
        for (const NumericRule& settings : configs) {
            DynamicArray<Stats> expected = ScanAll(people, settings);
            for (auto method : {DictionaryType::Avl, DictionaryType::Hash}) {
                auto result = HistogramFactory::Create(method, settings);
                result.BuildHistogram(people);
                EXPECT_NO_THROW(Verify(result, expected, people.get_length()));
            }
        }
    }
}

// Проверяем обнаружение ошибок без доступа на запись к результату.
TEST(Histogram, VerifyRejectsIncorrectStatsOrSkipped) {
    People people = Ages({18,20,25});
    auto settings = UniformRule(18,20,3);
    auto tree = HistogramFactory::Create(DictionaryType::Avl, settings);
    tree.BuildHistogram(people);
    DynamicArray<Stats> expected = ScanAll(people, settings);
    EXPECT_THROW(Verify(tree, expected, 2), std::logic_error);
    ++expected[0].sum;
    EXPECT_THROW(Verify(tree, expected, 3), std::logic_error);
    tree.Clear();
    EXPECT_THROW(Verify(tree, expected, 3), std::logic_error);
}

// Проверяем срок жизни результата и сброс пропусков при повторном построении.
TEST(Histogram, OwnsResultsAndResets) {
    for (auto method : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Create(method, UniformRule(18,28,3));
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

// Строковые ключи дают одни и те же частоты и порядок для обоих словарей.
TEST(Histogram, SurnameFrequency) {
    Surnames people;
    for (const char* name : {"Петров", "Иванов", "Иванов"}) people.append(name);
    for (auto method : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Surnames(method);
        h.BuildHistogram(people);
        ASSERT_EQ(h.GetCount(), 2);
        EXPECT_EQ(h.GetGroup(0), "Иванов");
        EXPECT_EQ(h.GetStats("Иванов").count, 2);
        EXPECT_EQ(h.GetStats("Петров").count, 1);
        EXPECT_EQ(people.get(0), "Петров");
        EXPECT_THROW(h.GetStats("Сидоров"), std::out_of_range);
        h.BuildHistogram(Surnames{});
        EXPECT_EQ(h.GetCount(), 0);
        EXPECT_THROW(h.GetGroup(0), std::out_of_range);
    }
}

// Один тип таблицы можно настроить двумя разными функциями при создании.
TEST(Hash, FunctionInConstructor) {
    Table a(IntervalHash);
    Table b(ConstantHash);
    EXPECT_EQ(a.GetBucket(18), 3);
    EXPECT_EQ(b.GetBucket(18), 1);
    EXPECT_THROW(Table(nullptr), std::invalid_argument);
    for (int i = 0; i < 50; ++i) b.Add(i, i);
    EXPECT_EQ(b.GetBucket(18), 1);
    EXPECT_EQ(b.Get(18), 18);
}

// Проверяем попадание начала 7 в нулевой бакет.
TEST(Hash, PositiveCodeAndBucketZero) {
    EXPECT_EQ(IntervalHash(0), 1u);
    EXPECT_EQ(IntervalHash(7) % 8, 0u);
}

// Проверяем код для каждого допустимого начала.
TEST(Hash, CodesForAllStarts) {
    for (int first = 0; first <= 300; ++first)
        ASSERT_EQ(IntervalHash(first), static_cast<std::size_t>(first + 1));
}

// Используем начала 18 и 26 для коллизии при восьми бакетах.
TEST(Dictionary, Hash) {
    EXPECT_EQ(IntervalHash(18) % 8, IntervalHash(26) % 8);
    EXPECT_NE(IntervalHash(18) % 16, IntervalHash(26) % 16);
    Table table(IntervalHash);
    table.Add(18, 10);
    table.Add(26, 20);
    ++table.At(26);
    EXPECT_EQ(table.Get(18), 10);
    EXPECT_EQ(table.Get(26), 21);
}

// При таком хеше заранее знаем индекс каждого ключа.
static std::size_t Identity(const int& key) { return key; }

// При коллизии после половины загрузки таблица должна вырасти и сохранить вставляемую копию.
TEST(Dictionary, EarlyRehash) {
    Table table(Identity);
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

// Проверяем рост и сжатие цепочки целых ключей.
TEST(Dictionary, CollisionGrowthShrink) {
    Table table(ConstantHash);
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

// Проверяем независимость копий таблицы с целыми ключами.
TEST(Containers, CopyOfTableOwnsIndependentChains) {
    Table original(ConstantHash);
    for (int i = 0; i < 20; ++i) original.Add(i, i * 10);
    Table copy = original;
    Table assigned(Identity);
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

// Передаём хеш-таблицу с произвольной вместимостью через IDictionary.
TEST(Histogram, InjectedDictionaryAndBucket) {
    auto config = UniformRule(18, 28, 3);
    auto* table = new HashDictionary<int, Stats>(IntervalHash, 13);
    NumericHistogram h(table, config);
    h.BuildHistogram(Ages({18, 18}));
    EXPECT_EQ(h.GetStats(18).count, 2);
    static_assert(std::is_same_v<decltype(h.GetGroups()), const IDictionary<int, Stats>&>);
    EXPECT_EQ(&h.GetGroups(), table);
    EXPECT_EQ(h.GetGroups().GetCapacity(), 13);
    EXPECT_EQ(table->GetBucket(18), 6);
    EXPECT_THROW(NumericHistogram(nullptr, config), std::invalid_argument);
}


// Начала соседних групп и последняя точка встречаются в выборке ровно по одному разу.
TEST(Histogram, BoardExample) {
    People ages = Ages({0, 9, 10, 29, 30, 79, 80});
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        for (bool includeLast : {false, true}) {
            NumericRule settings = CustomRule({0, 10, 30, 80}, includeLast);
            auto h = HistogramFactory::Create(storage, settings);
            h.BuildHistogram(ages);
            ASSERT_EQ(h.GetCount(), 3);
            EXPECT_EQ(h.GetStats(0).count, 2);
            EXPECT_EQ(h.GetStats(10).count, 2);
            EXPECT_EQ(h.GetStats(30).count, includeLast ? 3 : 2);
            EXPECT_EQ(h.Skipped(), includeLast ? 0 : 1);
            EXPECT_EQ(h.GetInterval(2).last, includeLast ? 80 : 79);
        }
    }
}

// Сброс через общий класс очищает также список вывода у строковой гистограммы.
TEST(Histogram, SurnameReuse) {
    Surnames input;
    input.append("Петров");
    input.append("Иванов");
    auto names = HistogramFactory::Surnames(DictionaryType::Hash);
    names.BuildHistogram(input);
    SurnameHistogram& result = names;
    EXPECT_EQ(result.GetStats("Петров").count, 1);
    result.Clear();
    EXPECT_EQ(result.GetCount(), 0);
    EXPECT_THROW(names.GetGroup(0), std::out_of_range);
    names.BuildHistogram(input);
    EXPECT_EQ(names.GetGroup(0), "Иванов");
    EXPECT_EQ(names.GetStats("Иванов").count, 1);
}

// Через общий интерфейс передаём дерево и проверяем его после пересчёта.
TEST(Histogram, InjectedAvlStaysBalanced) {
    auto config = UniformRule(0, 120, 1);
    AvlDictionary<int, Stats>* tree = new AvlDictionary<int, Stats>();
    // FIXED Проверяем именно переданное дерево, которым владеет гистограмма.
    NumericHistogram histogram(tree, config);
    ASSERT_EQ(&histogram.GetGroups(), tree);
    for (unsigned seed = 0; seed < 10; ++seed) {
        histogram.BuildHistogram(Generate(300, 0, 120, seed));
        EXPECT_TRUE(tree->IsBalanced());
        EXPECT_EQ(tree->GetCount(), 121);
        EXPECT_EQ(histogram.GetCount(), 121);
    }
    histogram.Clear();
    EXPECT_THROW(histogram.GetStats(18), std::out_of_range);
}

// Замена и уничтожение гистограммы освобождают каждый словарь ровно один раз.
TEST(Histogram, DictionaryLifetime) {
    static_assert(!std::is_copy_constructible_v<NumericHistogram>);
    static_assert(!std::is_copy_assignable_v<SurnameHistogram>);
    struct TrackedTree : AvlDictionary<int, Stats> {
        int& destroyed;
        explicit TrackedTree(int& counter) : destroyed(counter) {}
        ~TrackedTree() override { ++destroyed; }
    };
    int destroyed = 0;
    auto config = UniformRule(18, 28, 3);
    {
        NumericHistogram h(new TrackedTree(destroyed), config);
        h.BuildHistogram(Ages({18, 19, 50}));
        EXPECT_EQ(destroyed, 0);
        h.Configure(HistogramFactory::Create(DictionaryType::Hash, config));
        EXPECT_EQ(destroyed, 1);
        EXPECT_EQ(h.GetCount(), 0);
        EXPECT_EQ(h.Skipped(), 0);
        h.BuildHistogram(Ages({18, 19}));
        EXPECT_EQ(h.GetStats(18).count, 2);
    }
    EXPECT_EQ(destroyed, 1);
    {
        NumericHistogram h(new TrackedTree(destroyed), config);
        h.BuildHistogram(Ages({20}));
    }
    EXPECT_EQ(destroyed, 2);
    // FIXED Если копирование правила прервалось, освобождаем переданный словарь.
    struct FailingRule : NumericRule {
        explicit FailingRule(const NumericRule& rule) : NumericRule(rule) {}
        NumericRule* Clone() const override { throw std::runtime_error("Ошибка копирования"); }
    };
    FailingRule broken{config};
    EXPECT_THROW(NumericHistogram(new TrackedTree(destroyed), broken), std::runtime_error);
    EXPECT_EQ(destroyed, 3);
}

namespace {
struct Book {
    int year;
    int pages;
};

// Меняем только признак, по которому считаем частоты.
int ByYear(const Book& book) { return book.year; }
int ByPages(const Book& book) { return book.pages; }
}

// Новый тип записей и две разные группировки без изменений класса Histogram.
TEST(Rules, BooksByYearOrPages) {
    MutableArraySequence<Book> books;
    books.append({2025, 120});
    books.append({2024, 150});
    books.append({2024, 120});

    using BookRule = CategoryRule<Book, int>;
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Create(storage, BookRule{ByYear});
        h.BuildHistogram(books);
        ASSERT_EQ(h.GetCount(), 2);
        EXPECT_EQ(h.GetGroup(0), 2024);
        EXPECT_EQ(h.GetStats(2024).count, 2);
        EXPECT_EQ(h.GetStats(2025).count, 1);
        h.Configure(HistogramFactory::Create(storage, BookRule{ByPages}));
        h.BuildHistogram(books);
        EXPECT_EQ(h.GetStats(120).count, 2);
        EXPECT_EQ(h.GetStats(150).count, 1);
        EXPECT_THROW(h.GetStats(2024), std::out_of_range);
    }
    EXPECT_THROW(BookRule{nullptr}, std::invalid_argument);
}

// Ошибка после первой вставки не должна оставлять частичную гистограмму.
TEST(Rules, NoPartialResultOnError) {
    struct FailingTable : AvlDictionary<std::string, Frequency> {
        void Add(const std::string& key, const Frequency& value) override {
            if (key == "Ошибка") throw std::runtime_error("Ошибка тестового словаря");
            AvlDictionary<std::string, Frequency>::Add(key, value);
        }
    };
    SurnameHistogram h(new FailingTable, SurnameRule{BySurname});
    Surnames input;
    input.append("Петров");
    input.append("Ошибка");
    EXPECT_THROW(h.BuildHistogram(input), std::runtime_error);
    EXPECT_EQ(h.GetCount(), 0);
    EXPECT_EQ(h.Skipped(), 0);
    Surnames valid;
    valid.append("Иванов");
    h.BuildHistogram(valid);
    EXPECT_EQ(h.GetGroup(0), "Иванов");
    EXPECT_EQ(h.GetStats("Иванов").count, 1);
}

TEST(Rules, AlphabetRangesAndExactNames) {
    static_assert(std::is_abstract_v<IRule<std::string, std::string, Frequency>>);
    Surnames input;
    for (auto name : {"А", "Горин", "Д", "ёлкин", "Й", "К", "я", "Lee", ""})
        input.append(name);
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Surnames(storage);
        h.BuildHistogram(input);
        EXPECT_EQ(h.GetCount(), 9);
        h.Configure(HistogramFactory::Create(storage, AlphabetRanges()));
        h.BuildHistogram(input);
        EXPECT_EQ(h.GetCount(), 3);
        EXPECT_EQ(h.GetStats("А").count, 2);
        EXPECT_EQ(h.GetStats("Д").count, 3);
        EXPECT_EQ(h.GetStats("К").count, 2);
        EXPECT_EQ(h.Skipped(), 2);
        h.BuildHistogram(Surnames{});
        EXPECT_EQ(h.GetCount(), 3);
        EXPECT_EQ(h.GetStats("Д").count, 0);
        EXPECT_EQ(h.Skipped(), 0);
    }
}

TEST(Rules, EnumerableWithoutIndex) {
    struct Source : IEnumerable<Participant> {
        People people = Ages({18, 19, 99});
        IEnumerator<Participant>* get_enumerator() const override {
            return people.get_enumerator();
        }
    };
    auto h = HistogramFactory::Create(DictionaryType::Avl, UniformRule(18, 28, 3));
    h.BuildHistogram(Source{});
    EXPECT_EQ(h.GetStats(18).count, 2);
    EXPECT_EQ(h.Skipped(), 1);
}

TEST(Rules, FullStringRanges) {
    static_assert(!std::is_constructible_v<NumericHistogram, IDictionary<int, Stats>*, int>);
    EXPECT_THROW(SurnameRangeRule({"К", "К"}, BySurname), std::invalid_argument);
    EXPECT_THROW(SurnameRangeRule({"К", "А"}, BySurname), std::invalid_argument);
    EXPECT_THROW(SurnameRangeRule({"А"}, BySurname), std::invalid_argument);
    Surnames input;
    for (auto s : {"А", "Иванов", "Иванов", "Ивлев", "Петров", "Яшин", "Яшина"})
        input.append(s);
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) for (bool closed : {false,true}) {
        SurnameRangeRule rule({"Иванов","Ивлев","Котов","Петров","Яшин"}, BySurname, closed);
        const IRule<std::string, std::string, Frequency>& base = rule;
        auto h = HistogramFactory::Create(storage, base);
        h.BuildHistogram(input);
        EXPECT_EQ(rule.Bounds().IndexOf("Ивлев"), 1);
        EXPECT_EQ(h.GetGroup(1), "Ивлев");
        EXPECT_EQ(h.GetStats("Иванов").count, 2);
        EXPECT_EQ(h.GetStats("Котов").count, 0);
        EXPECT_EQ(h.GetStats("Петров").count, closed ? 2 : 1);
        EXPECT_EQ(h.Skipped(), closed ? 2 : 3);
        EXPECT_EQ(RangeLabel(h.GetInterval(0)), "[Иванов, Ивлев)");
        VerifyRanges(h, input, rule);
    }
}

TEST(Rules, NonNumericKeyFromRecord) {
    struct Product { std::string code; int price; };
    MutableArraySequence<Product> data;
    data.append({"AB", 12});
    data.append({"MA", 24});
    data.append({"XY", 31});
    RangeRule<Product, std::string> rule({"AA","MA","ZZ"},
        [](const Product& item) { return item.code; });
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Create(storage, rule);
        h.BuildHistogram(data);
        VerifyRanges(h, data, rule);
        EXPECT_EQ(h.GetStats("MA").count, 2);
    }
}

TEST(Rules, CompositeKeyWithoutStandardHash) {
    struct Code {
        std::string section;
        int number = 0;
        auto operator<=>(const Code&) const = default;
    };
    RangeRule<Code, Code> rule({{"A", 1}, {"B", 2}, {"C", 3}},
        [](const Code& code) { return code; }, true,
        [](const Code& code) { return std::hash<std::string>{}(code.section); });
    MutableArraySequence<Code> items;
    items.append({"B", 1});
    items.append({"B", 2});
    items.append({"C", 3});
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Create(storage, rule);
        h.BuildHistogram(items);
        EXPECT_EQ(h.GetStats({"A", 1}).count, 1);
        EXPECT_EQ(h.GetStats({"B", 2}).count, 2);
        VerifyRanges(h, items, rule);
    }
}

TEST(Groups, SharedPartitionForNumbersAndStrings) {
    for (bool closed : {true, false}) {
        Partition<int> numbers({10, 20, 40}, closed);
        Partition<std::string> strings({"10", "20", "40"}, closed);
        auto settings = CustomRule({10, 20, 40}, closed);
        for (int x : {9, 10, 19, 20, 21, 39, 40, 41}) {
            const std::string key = x == 9 ? "09" : std::to_string(x);
            EXPECT_EQ(strings.IndexOf(key), numbers.IndexOf(x));
            EXPECT_EQ(settings.Bounds().IndexOf(x), numbers.IndexOf(x));
        }
        EXPECT_FALSE(strings.Group(0).closed);
        EXPECT_EQ(strings.Group(1).closed, closed);
        EXPECT_THROW(strings.Group(2), std::out_of_range);
        EXPECT_THROW(strings.Group(-1), std::out_of_range);
    }
}

TEST(Rules, VerifyExactCategories) {
    Surnames names;
    names.append("Иванов");
    names.append("Петров");
    names.append("Иванов");
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Surnames(storage);
        h.BuildHistogram(names);
        VerifyCategories(h, names, BySurname);
        EXPECT_THROW(VerifyCategories(h, Surnames{}, BySurname), std::logic_error);
        h.BuildHistogram(Surnames{});
        VerifyCategories(h, Surnames{}, BySurname);
    }
}

// FIXED Дата без операторов сравнения и без std::hash. Порядок задаётся снаружи.
TEST(Comparator, DateKeyAndStatefulOrder) {
    struct Date { int day, month, year; };
    struct DateLess {
        bool reverse;
        bool operator()(const Date& a, const Date& b) const {
            auto date = [](const Date& x) { return x.year * 10000 + x.month * 100 + x.day; };
            return reverse ? date(a) > date(b) : date(a) < date(b);
        }
    };
    using Rule = RangeRule<Date, Date, DateLess>;
    auto select = [](const Date& d) { return d; };
    auto hashDate = [](const Date& d) { return static_cast<std::size_t>(d.year); };
    const Date start{1,1,2010}, middle{1,1,2005}, end{1,1,2000};
    MutableArraySequence<Date> data;
    for (auto d : {start, Date{15,3,2007}, middle, end, Date{31,12,1999}}) data.append(d);
    Rule rule({start, middle, end}, select, true, hashDate, DateLess{true});
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Create(storage, rule);
        h.BuildHistogram(data);
        VerifyRanges(h, data, rule);
        EXPECT_EQ(h.GetStats(start).count, 2);
        EXPECT_EQ(h.GetStats(middle).count, 2);
        EXPECT_EQ(h.Skipped(), 1);
    }
    Rule plain({end, middle, start}, select);
    auto tree = HistogramFactory::Create(DictionaryType::Avl, plain);
    tree.BuildHistogram(data);
    EXPECT_EQ(tree.GetStats(middle).count, 3);
    EXPECT_THROW(HistogramFactory::Create(DictionaryType::Hash, plain), std::invalid_argument);
}

TEST(Comparator, CaseInsensitiveCategoriesAndBoundaries) {
    using Key = std::string;
    const auto fold = [](Key text) {
        for (char& c : text) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        return text;
    };
    auto less = [fold](const Key& a, const Key& b) { return fold(a) < fold(b); };
    // Длина одинакова для эквивалентных ключей. Остальные коллизии проверяют цепочки.
    auto hash = [](const Key& s) { return s.size(); };
    using Ranges = RangeRule<Key, Key, decltype(less)>;
    EXPECT_THROW(Ranges({"A","a"}, BySurname, true, hash, less), std::invalid_argument);
    Surnames input;
    for (auto s : {"Bee","Ant","ANT","bee","CAT"}) input.append(s);
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        CategoryRule<Key, Key, decltype(less)> exact(BySurname, hash, less);
        auto h = HistogramFactory::Create(storage, exact);
        h.BuildHistogram(input);
        VerifyCategories(h, input, BySurname);
        EXPECT_EQ(h.GetCount(), 3);
        EXPECT_EQ(h.GetGroup(0), "Ant");
        EXPECT_EQ(h.GetStats("aNt").count, 2);
        EXPECT_EQ(h.GetStats("BEE").count, 2);
        for (bool closed : {false,true}) {
            Ranges ranges({"ant","BEE","cat"}, BySurname, closed, hash, less);
            h.Configure(HistogramFactory::Create(storage, ranges));
            h.BuildHistogram(input);
            VerifyRanges(h, input, ranges);
            EXPECT_EQ(h.GetStats("Bee").count, closed ? 3 : 2);
            EXPECT_EQ(h.Skipped(), closed ? 0 : 1);
        }
    }
}

TEST(Comparator, RussianLettersInExactAndRangeModes) {
    Surnames input;
    for (auto s : {"Жук","Ёлкин","Ежов","ёлкин"}) input.append(s);
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Surnames(storage);
        h.BuildHistogram(input);
        EXPECT_EQ(h.GetGroup(0), "Ежов");
        EXPECT_EQ(h.GetGroup(1), "Ёлкин");
        EXPECT_EQ(h.GetGroup(2), "ёлкин");
        EXPECT_EQ(h.GetGroup(3), "Жук");
        SurnameRangeRule rule({"Е", "Ё", "Ж", "З"}, BySurname);
        h.Configure(HistogramFactory::Create(storage, rule));
        h.BuildHistogram(input);
        VerifyRanges(h, input, rule);
        EXPECT_EQ(h.GetStats("Ё").count, 2);
    }
}

// FIXED Временные настройки и исходные участники уже уничтожены к моменту чтения.
TEST(Histogram, StandaloneNumericIntervals) {
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Create(storage, CustomRule({18, 21, 27, 28}, false));
        EXPECT_THROW(h.GetInterval(0), std::out_of_range);
        h.BuildHistogram(Ages({18, 20, 27, 28}));
        EXPECT_EQ(h.MeasureName(), "Возраст, лет");
        EXPECT_EQ(h.Total(), 4);
        EXPECT_EQ(h.Included(), 3);
        EXPECT_EQ(h.Skipped(), 1);
        EXPECT_EQ(h.GetInterval(0), (Interval{18, 20}));
        EXPECT_EQ(h.GetStats(Interval{18, 20}).sum, 38);
        EXPECT_EQ(h.GetStats(h.GetInterval(1)).count, 0);
        const auto old = h.GetInterval(2);
        EXPECT_EQ(old, (Interval{27, 27}));
        EXPECT_THROW(h.GetStats(Interval{27, 28}), std::out_of_range);
        EXPECT_THROW(h.GetStats(Interval{18, 20, false}), std::out_of_range);
        EXPECT_THROW(h.GetStats(Interval{19, 20}), std::out_of_range);
        EXPECT_THROW(h.GetInterval(-1), std::out_of_range);
        EXPECT_THROW(h.GetInterval(3), std::out_of_range);
        h.Configure(HistogramFactory::Create(storage, UniformRule(18, 28, 3)));
        EXPECT_EQ(h.Total(), 0);
        h.BuildHistogram(Ages({27}));
        EXPECT_THROW(h.GetStats(old), std::out_of_range);
        EXPECT_EQ(h.GetStats(Interval{27, 28}).count, 1);
        h.Clear();
        EXPECT_EQ(h.Total(), 0);
        EXPECT_THROW(h.GetStats(Interval{27, 28}), std::out_of_range);
    }
}

TEST(Histogram, StandaloneStringIntervalsAndCategories) {
    using Span = KeyInterval<std::string>;
    for (auto storage : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Create(storage, SurnameRangeRule({"А","Д","Я"}, BySurname));
        {
            Surnames data;
            for (auto s : {"А","Г","Д","Я"}) data.append(s);
            h.BuildHistogram(data);
        }
        EXPECT_TRUE(h.HasIntervals());
        EXPECT_EQ(h.GetInterval(0), (Span{"А","Д",false}));
        EXPECT_EQ(h.GetInterval(1), (Span{"Д","Я",true}));
        EXPECT_EQ(h.GetStats(Span{"А","Д",false}).count, 2);
        EXPECT_THROW(h.GetStats(Span{"А","Д",true}), std::out_of_range);
        h.Configure(HistogramFactory::Surnames(storage));
        Surnames data;
        data.append("Антонов");
        h.BuildHistogram(data);
        EXPECT_FALSE(h.HasIntervals());
        EXPECT_EQ(h.GetInterval(0), (Span{"Антонов","Антонов",true}));
        EXPECT_EQ(h.GetStats(h.GetInterval(0)).count, 1);
    }
}

// FIXED Граница принадлежит следующей группе, кроме конца всего диапазона.
TEST(Partition, FractionalStepsAndEndpoints) {
    for (bool closed : {false, true}) {
        Partition<double> grid(-0.5, 0.5, 0.25, closed);
        Partition<double> manual({-0.5, -0.25, 0., 0.25, 0.5}, closed);
        ASSERT_EQ(grid.Size(), 4);
        EXPECT_DOUBLE_EQ(grid.Step(), 0.25);
        EXPECT_EQ(grid.IndexOf(0.5), closed ? 3 : -1);
        for (int n = -55; n <= 55; ++n)
            EXPECT_EQ(grid.IndexOf(n / 100.), manual.IndexOf(n / 100.));
        EXPECT_EQ(grid.IndexOf(std::nextafter(0.25, 0.)), 2);
        EXPECT_EQ(grid.IndexOf(0.25), 3);
    }
}

TEST(Partition, FractionalRoundingAndInvalidValues) {
    Partition<double> grid(1e9, 1e9 + 1e-4, 1.5e-7);
    for (int i = 1; i < grid.Size(); ++i) {
        EXPECT_EQ(grid.IndexOf(grid.First(i)), i);
        EXPECT_EQ(grid.IndexOf(std::nextafter(grid.First(i), 0.)), i - 1);
    }
    const double nan = std::numeric_limits<double>::quiet_NaN();
    EXPECT_EQ(grid.IndexOf(nan), -1);
    EXPECT_THROW(Partition<double>(0., 2., nan), std::invalid_argument);
    EXPECT_THROW(Partition<double>({0., nan}, true), std::invalid_argument);
    EXPECT_THROW(Partition<double>(1., 2., 1e-25), std::invalid_argument);
}

TEST(Partition, SingleAndOpenIntegerIntervals) {
    Partition<int> one(2, 4, 8, false);
    EXPECT_EQ(one.Size(), 1);
    EXPECT_EQ(one.IndexOf(3), 0);
    EXPECT_EQ(one.IndexOf(4), -1);
    EXPECT_THROW(Partition<int>(4, 4, 2, false), std::invalid_argument);
    Partition<int> grid(0, 6, 2, false);
    EXPECT_EQ(grid.Size(), 3);
    EXPECT_EQ(grid.IndexOf(6), -1);
    Partition<int, std::greater<int>> reverse(6, 0, -2);
    EXPECT_EQ(reverse.IndexOf(3), 1);
    EXPECT_EQ(reverse.IndexOf(0), 3);
}

TEST(Partition, LargeSignedRange) {
    const int low = std::numeric_limits<int>::min(), high = std::numeric_limits<int>::max();
    Partition<int> grid(low, high, high);
    EXPECT_EQ(grid.IndexOf(low), 0);
    EXPECT_EQ(grid.IndexOf(-1), 1);
    EXPECT_EQ(grid.IndexOf(high), 2);
}

TEST(IntervalRule, FractionsEmptyGroupsAndScan) {
    MutableArraySequence<double> samples;
    for (double d : {-1., 0., 0.1, 0.5, 1.}) samples.append(d);
    for (bool closed : {true, false}) {
        RangeRule<double, double> rule(Partition<double>(0., 1., 0.25, closed),
                                     [](const double& x) { return x; });
        for (auto type : {DictionaryType::Avl, DictionaryType::Hash}) {
            auto h = HistogramFactory::Create(type, rule);
            h.BuildHistogram(samples);
            VerifyRanges(h, samples, rule);
            EXPECT_EQ(h.GetStats(0.25).count, 0);
            EXPECT_EQ(h.GetStats(0.75).count, closed ? 1 : 0);
            EXPECT_EQ(h.Skipped(), closed ? 1 : 2);
        }
    }
}

TEST(IntervalRule, SameRecordDifferentFeaturesAndStatistics) {
    Partition<int> years(2020, 2029, 5);
    IntervalRule<Book, int, Stats> stats(years, ByYear);
    RangeRule<Book, int> counts(years, ByYear);
    RangeRule<Book, int> byPages({50, 100, 200}, ByPages, false);
    Observation<int, Stats> a;
    Observation<int, Frequency> b;
    Book book{2027, 120};
    ASSERT_TRUE(stats.Map(book, a));
    ASSERT_TRUE(counts.Map(book, b));
    EXPECT_EQ(a.key, 2025);
    EXPECT_EQ(a.key, b.key);
    EXPECT_EQ(a.stats, (Stats{1, 2027, 2027, 2027}));
    EXPECT_EQ(a.stats.count, b.stats.count);
    ASSERT_TRUE(byPages.Map(book, b));
    EXPECT_EQ(b.key, 100);
    EXPECT_FALSE(stats.Map({2019, 120}, a));
    EXPECT_FALSE(counts.Map({2019, 120}, b));
}

TEST(IntervalRule, CustomStatisticsWithStringKeys) {
    struct Lengths {
        std::size_t sum = 0;
        static Lengths From(const std::string& value) { return {value.size()}; }
        void Merge(const Lengths& other) { sum += other.sum; }
    };
    IntervalRule<std::string, std::string, Lengths> rule({"A", "B", "Z"}, BySurname);
    Surnames input;
    for (auto s : {"A", "Alice", "Bob"}) input.append(s);
    for (auto type : {DictionaryType::Avl, DictionaryType::Hash}) {
        auto h = HistogramFactory::Create(type, rule);
        h.BuildHistogram(input);
        EXPECT_EQ(h.GetStats("A").sum, 6u);
        EXPECT_EQ(h.GetStats("B").sum, 3u);
    }
}
