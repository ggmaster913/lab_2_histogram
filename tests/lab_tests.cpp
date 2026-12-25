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

using Tree = AvlDictionary<Interval, int>;
using Table = HashDictionary<Interval, int, IntervalHash>;

// Проверяем при компиляции, что обе реализации наследуют абстрактный словарь.
static_assert(std::is_abstract_v<IDictionary<Interval, int>>);
static_assert(std::is_base_of_v<IDictionary<Interval, int>, Tree>);
static_assert(std::is_base_of_v<IDictionary<Interval, int>, Table>);

// Обе границы входят в диапазон. Последняя группа может оказаться короче шага.
TEST(Groups, IncludesBothEndsAndShortensLastGroup) {
    const DynamicArray<Interval> expected{{18, 20}, {21, 23}, {24, 26}, {27, 28}};
    EXPECT_EQ(MakeGroups({18, 28, 3}), expected);
    EXPECT_EQ(MakeGroups({0, 120, 121}), (DynamicArray<Interval>{{0, 120}}));
    EXPECT_EQ(MakeGroups({20, 20, 5}), (DynamicArray<Interval>{{20, 20}}));
}

// Отклоняем перевёрнутый диапазон, недопустимый возраст и неположительный шаг.
TEST(Groups, RejectsInvalidSettings) {
    EXPECT_THROW(MakeGroups({20, 18, 1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({18, 30, 0}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({18, 30, -1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({-1, 30, 1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({0, 121, 1}), std::invalid_argument);
}

// Проверяем частоты 3, 1, 1, 1 и один пропуск на семи возрастах из примера.
void CheckDemo(Groups& counts) {
    People ages = Ages({18, 20, 20, 21, 26, 27, 31});

    EXPECT_EQ(BuildHistogram(ages, {18, 28, 3}, counts), 1);
    EXPECT_EQ(counts.GetCount(), 4);
    EXPECT_EQ(counts.Get({18, 20}).count, 3);
    EXPECT_EQ(counts.Get({21, 23}).count, 1);
    EXPECT_EQ(counts.Get({24, 26}).count, 1);
    EXPECT_EQ(counts.Get({27, 28}).count, 1);
}

// Передаём дерево и таблицу в одну проверку через ссылку на общий словарь.
TEST(HistogramTest, DemoThroughAbstractDictionary) {
    AvlGroups tree;
    HashGroups table;
    CheckDemo(tree);
    CheckDemo(table);
}

// Повторное построение убирает старые ключи и создаёт новые группы даже без людей.
TEST(HistogramTest, EmptyDataAndRepeatedBuild) {
    HashGroups table;
    CheckDemo(table);
    People empty;
    EXPECT_EQ(BuildHistogram(empty, {10, 14, 3}, table), 0);
    EXPECT_EQ(table.GetCount(), 2);
    EXPECT_EQ(table.Get({10, 12}).count, 0);
    EXPECT_EQ(table.Get({13, 14}).count, 0);
    EXPECT_FALSE(table.ContainsKey({18, 20}));
}

// Проверяем пропуски с обеих сторон диапазона и пустую группу посередине.
TEST(HistogramTest, BothOutsideEdgesAndEmptyMiddleGroup) {
    People ages = Ages({17, 18, 20, 24, 25});
    AvlGroups tree;
    EXPECT_EQ(BuildHistogram(ages, {18, 24, 3}, tree), 2);
    EXPECT_EQ(tree.Get({18, 20}).count, 2);
    EXPECT_EQ(tree.Get({21, 23}).count, 0);
    EXPECT_EQ(tree.Get({24, 24}).count, 1);
}

// При шаге 1 все участники одного возраста должны попасть в одну группу.
TEST(HistogramTest, UnitWidthAndIdenticalAges) {
    const People ages = Generate(30, 20, 20, 42);
    HashGroups table;
    EXPECT_EQ(BuildHistogram(ages, {19, 21, 1}, table), 0);
    EXPECT_EQ(table.Get({19, 19}).count, 0);
    EXPECT_EQ(table.Get({20, 20}).count, 30);
    EXPECT_EQ(table.Get({21, 21}).count, 0);
}

// Для нескольких значений шага сверяем оба словаря с независимым перебором.
TEST(HistogramTest, CountsAgreeWithIndependentScan) {
    const People ages = Generate(1500, 0, 120, 42);
    AvlGroups tree;
    HashGroups table;
    for (int width : {1, 3, 5, 12, 121}) {
        Settings settings{7, 105, width};
        int skipped = BuildHistogram(ages, settings, tree);
        ASSERT_EQ(BuildHistogram(ages, settings, table), skipped);
        int total = 0;
        for (Interval group : MakeGroups(settings)) {
            int expected = CountInGroup(ages, group, settings.byAge).count;
            EXPECT_EQ(tree.Get(group).count, expected);
            EXPECT_EQ(table.Get(group).count, expected);
            total += expected;
        }
        EXPECT_EQ(total + skipped, ages.get_length());
        EXPECT_TRUE(tree.IsBalanced());
    }
}

// При одинаковом зерне список повторяется. Ошибочные параметры должны отклоняться.
TEST(Generation, FixedSeedAndWrongParameters) {
    EXPECT_EQ(Generate(100, 0, 120, 31), Generate(100, 0, 120, 31));
    EXPECT_THROW(Generate(10, 30, 18, 1), std::invalid_argument);
    EXPECT_THROW(Generate(-1, 0, 120, 1), std::invalid_argument);
}

// Проверяем поиск, обновление по ссылке, удаление, очистку и обработку ошибок.
void CheckDictionary(IDictionary<Interval, int>& counts) {
    const Interval group{18, 20};
    EXPECT_FALSE(counts.ContainsKey(group));
    EXPECT_THROW(counts.Get(group), std::out_of_range);
    EXPECT_THROW(counts.Remove(group), std::out_of_range);
    counts.Add(group, 1);
    EXPECT_THROW(counts.Add(group, 5), std::invalid_argument);
    ++counts.At(group);
    EXPECT_EQ(counts.Get(group), 2);
    counts.Add({18, 21}, 4);
    EXPECT_EQ(counts.GetCount(), 2);
    counts.Remove(group);
    EXPECT_FALSE(counts.ContainsKey(group));
    EXPECT_EQ(counts.Get({18, 21}), 4);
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

// Вставляем ключи по порядку и проверяем, что дерево сохраняет баланс и после удалений.
TEST(Avl, KeepsBalanceAfterOrderedInsertsAndRemovals) {
    Tree tree;
    for (int age = 0; age <= 120; ++age) {
        tree.Add({age, age}, age);
        ASSERT_TRUE(tree.IsBalanced());
    }
    for (int age = 0; age <= 120; age += 2) {
        tree.Remove({age, age});
        ASSERT_TRUE(tree.IsBalanced());
    }
    for (int age = 1; age <= 120; age += 2) {
        EXPECT_EQ(tree.Get({age, age}), age);
    }
}

struct ConstantHash {
    // Намеренно отправляем все интервалы в бакет 1 для проверки длинной цепочки.
    int operator()(const Interval&) const {
        return 1;
    }
};

// Удаляем средний узел цепочки и проверяем доступ к обоим соседям.
TEST(Hash, ThreeDifferentGroupsInOneBucket) {
    HashDictionary<Interval, int, ConstantHash> table;
    table.Add({0, 4}, 3);
    table.Add({5, 9}, 8);
    table.Add({10, 14}, 2);
    table.Remove({5, 9});
    EXPECT_FALSE(table.ContainsKey({5, 9}));
    EXPECT_EQ(table.Get({0, 4}), 3);
    EXPECT_EQ(table.Get({10, 14}), 2);
}

// После расширения и сжатия проверяем все оставшиеся ключи и значения.
TEST(Hash, GrowthAndShrinkKeepAllRemainingEntries) {
    Table table;
    EXPECT_EQ(table.GetCapacity(), 8);
    for (int i = 0; i < 32; ++i) {
        table.Add({i, i}, i + 1);
    }
    EXPECT_EQ(table.GetCapacity(), 64);
    for (int i = 0; i < 32; ++i) {
        EXPECT_EQ(table.Get({i, i}), i + 1);
    }
    for (int i = 0; i < 28; ++i) {
        table.Remove({i, i});
    }
    EXPECT_EQ(table.GetCapacity(), 8);
    EXPECT_EQ(table.GetCount(), 4);
    for (int i = 28; i < 32; ++i) {
        EXPECT_EQ(table.Get({i, i}), i + 1);
    }
}

// Меняем правило включения последней границы и сверяем последний интервал.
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

// Сверяем статистику групп разной ширины с перебором для каждого словаря.
TEST(HistogramTest, UnequalGroupsMatchIndependentScanOnBothDictionaries) {
    People ages = Ages({17, 18, 20, 20, 21, 26, 27, 28, 31});
    AvlGroups tree;
    HashGroups table;
    for (bool includeLast : {true, false}) {
        Settings settings = CustomSettings({18, 21, 22, 24, 27, 28}, includeLast);
        int skipped = includeLast ? 2 : 3;
        ASSERT_EQ(BuildHistogram(ages, settings, tree), skipped);
        ASSERT_EQ(BuildHistogram(ages, settings, table), skipped);
        for (Interval group : MakeGroups(settings)) {
            int expected = CountInGroup(ages, group, settings.byAge).count;
            EXPECT_EQ(tree.Get(group).count, expected);
            EXPECT_EQ(table.Get(group).count, expected);
        }
        EXPECT_EQ(table.Get({22, 23}).count, 0);
        EXPECT_EQ(tree.Get({18, 20}).count, 3);
    }
}

// Проверяем чтение и изменение значения через две версии TryGet.
static void CheckTryGet(IDictionary<Interval, int>& dict) {
    const IDictionary<Interval, int>& readOnly = dict;
    EXPECT_EQ(readOnly.TryGet({1, 2}), nullptr);
    EXPECT_THROW(dict.At({1, 2}), std::out_of_range);
    dict.Add({1, 2}, 0);
    int* count = dict.TryGet({1, 2});
    ASSERT_NE(count, nullptr);
    EXPECT_EQ(*count, 0);
    ++(*count);
    EXPECT_EQ(readOnly.Get({1, 2}), 1);
    dict.Remove({1, 2});
    EXPECT_EQ(dict.TryGet({1, 2}), nullptr);
}

// Отличаем существующую пару с нулевым значением от отсутствующего ключа.
TEST(Dictionary, TryGetDistinguishesMissingFromZero) {
    Tree tree;
    Table table;
    CheckTryGet(tree);
    CheckTryGet(table);
}

// После удаления корня с двумя детьми проверяем баланс и сохранность остальных записей.
TEST(Avl, RemovingRootWithTwoChildrenKeepsAllOtherCounts) {
    Tree tree;
    for (int age : {4, 2, 6, 1, 3, 5, 7}) tree.Add({age, age}, age + 10);
    tree.Remove({4, 4});
    EXPECT_EQ(tree.GetCount(), 6);
    EXPECT_TRUE(tree.IsBalanced());
    EXPECT_FALSE(tree.ContainsKey({4, 4}));
    for (int age : {1, 2, 3, 5, 6, 7}) EXPECT_EQ(tree.Get({age, age}), age + 10);
}

// После расширения, сжатия и очистки таблица должна помнить начальные три бакета.
TEST(Hash, CustomCapacitySurvivesRebuildAndClear) {
    EXPECT_THROW(Table(0), std::invalid_argument);
    EXPECT_THROW(Table(-1), std::invalid_argument);
    Table table(3);
    table.Add({0, 0}, 9);
    table.Add({1, 1}, 8);
    table.Add({2, 2}, table.At({0, 0}));
    EXPECT_EQ(table.GetCapacity(), 6);
    EXPECT_EQ(table.Get({2, 2}), 9);
    table.Remove({0, 0});
    table.Remove({1, 1});
    EXPECT_EQ(table.GetCapacity(), 3);
    EXPECT_EQ(table.Get({2, 2}), 9);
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

// На одних людях проверяем группировку по возрасту и росту с учётом пропусков.
TEST(Histogram, AgeHeightAndOutside) {
    const bool byAge = false; // Для проверки группировки по росту.
    const Participant input[] = {{18, 150}, {20, 175}, {20, 160}, {31, 180}};
    People people(input, 4);
    HashGroups table;
    EXPECT_EQ(BuildHistogram(people, {18, 28, 3}, table), 1);
    EXPECT_EQ(table.Get({18, 20}), (Stats{3, 58, 18, 20}));
    EXPECT_EQ(table.Get({21, 23}), Stats{});
    Settings settings = CustomSettings({150, 160, 180}, true, byAge);
    EXPECT_EQ(BuildHistogram(people, settings, table), 0);
    EXPECT_EQ(table.Get({150, 159}), (Stats{1, 150, 150, 150}));
    EXPECT_EQ(table.Get({160, 180}), (Stats{3, 515, 160, 180}));
    EXPECT_FALSE(table.ContainsKey({18, 20}));
    EXPECT_EQ(MakeGroups(CustomSettings({300,301}, false, byAge)), (DynamicArray<Interval>{{300,300}}));
    EXPECT_THROW(CustomSettings({0,50}, true, byAge), std::invalid_argument);
    EXPECT_THROW(CustomSettings({50,301}, true, byAge), std::invalid_argument);
}

// Сверяем результаты на сгенерированных данных с контрольным подсчётом.
TEST(Histogram, RandomAgainstScan) {
    const bool byAge = false; // Для проверки группировки по росту.
    AvlGroups tree;
    HashGroups table;
    for (unsigned seed = 0; seed < 14; ++seed) {
        People people = Generate(300, 0, 120, seed);
        const Settings configs[] = {{0,120,1}, {10,90,7}, {145,205,8,{},byAge},
                  CustomSettings({120,150,157,198,212}, false, byAge), CustomSettings({0,1,5,40,55,120}, true)};
        for (const Settings& settings : configs) {
            DynamicArray<Interval> keys = MakeGroups(settings);
            DynamicArray<Stats> expected = ScanAll(people, settings);
            Groups* dictionaries[] = {&tree, &table};
            for (Groups* dict : dictionaries) {
                int skipped = BuildHistogram(people, settings, *dict);
                EXPECT_NO_THROW(Verify(*dict, keys, expected, people.get_length(), skipped));
            }
            EXPECT_TRUE(tree.IsBalanced());
        }
    }
}

// Подставляем неверные пропуски, сумму и число групп, чтобы проверить саму функцию Verify.
TEST(Histogram, VerifyRejectsIncorrectStatsOrSkipped) {
    People people = Ages({18,20,25});
    Settings settings{18,20,3};
    AvlGroups tree;
    int skipped = BuildHistogram(people, settings, tree);
    DynamicArray<Stats> expected = ScanAll(people, settings);
    DynamicArray<Interval> keys = MakeGroups(settings);
    EXPECT_THROW(Verify(tree, keys, expected, 3, 0), std::logic_error);
    ++tree.At({18,20}).sum;
    EXPECT_THROW(Verify(tree, keys, expected, 3, skipped), std::logic_error);
    tree.Clear();
    EXPECT_THROW(Verify(tree, keys, expected, 3, skipped), std::logic_error);
}

// Бакет 0 допустим даже при положительном коде интервала.
TEST(Hash, PositiveCodeAndBucketZero) {
    IntervalHash hash;
    EXPECT_EQ(hash({0, 0}), 1);
    EXPECT_EQ(hash({1, 3}), 8);
    Table table;
    table.Add({0, 0}, 5);
    table.Add({1, 3}, 7);
    EXPECT_EQ(table.Get({0, 0}), 5);
    EXPECT_EQ(table.Get({1, 3}), 7);
}

// Нумеруем все допустимые интервалы по порядку, включая одноточечные.
TEST(Hash, CantorCodesForAllBounds) {
    IntervalHash hash;
    std::size_t expected = 1;
    for (int last = 0; last <= 300; ++last) {
        for (int first = 0; first <= last; ++first) {
            ASSERT_EQ(hash({first, last}), expected);
            ++expected;
        }
    }
}

// Два разных кода попадают в один бакет при 8 бакетах и в разные при 16.
TEST(Dictionary, Hash) {
    IntervalHash hash;
    EXPECT_EQ(hash({21,23}), 298);
    EXPECT_EQ(hash({27,28}), 434);
    EXPECT_EQ(hash({18,20}) % 8, 5);
    EXPECT_EQ(hash({21,23}) % 8, 2);
    EXPECT_EQ(hash({24,26}) % 8, 0);
    EXPECT_EQ(hash({27,28}) % 8, 2);
    EXPECT_EQ(hash({21,23}) % 16, 10);
    EXPECT_EQ(hash({27,28}) % 16, 2);
    Table table;
    table.Add({21,23}, 10);
    table.Add({27,28}, 20);
    ++table.At({27,28});
    EXPECT_EQ(table.Get({21,23}), 10);
    EXPECT_EQ(table.Get({27,28}), 21);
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

// Проверяем рост и сжатие, когда все ключи лежат в одной цепочке.
TEST(Dictionary, CollisionGrowthShrink) {
    HashDictionary<Interval,int,ConstantHash> table;
    for (int i = 0; i < 5; ++i) table.Add({i,i}, i);
    EXPECT_EQ(table.GetCapacity(), 8);
    table.Add({5,5}, 5);
    EXPECT_EQ(table.GetCapacity(), 16);
    for (int i = 6; i < 100; ++i) table.Add({i,i}, i);
    for (int i = 1; i <= 98; ++i) table.Remove({i,i});
    EXPECT_EQ(table.GetCapacity(), 8);
    EXPECT_EQ(table.GetCount(), 2);
    EXPECT_EQ(table.Get({0,0}), 0);
    EXPECT_EQ(table.Get({99,99}), 99);
    EXPECT_THROW(table.Get({77,77}), std::out_of_range);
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

// Изменения в копии таблицы должны оставлять исходные цепочки целыми.
TEST(Containers, CopyOfTableOwnsIndependentChains) {
    using CollisionTable = HashDictionary<Interval, int, ConstantHash>;
    CollisionTable original;
    for (int i = 0; i < 20; ++i) original.Add({i, i}, i * 10);
    CollisionTable copy = original;
    CollisionTable assigned;
    assigned.Add({99, 99}, 100);
    assigned = copy;
    copy.Remove({9, 9});
    ++assigned.At({9, 9});
    EXPECT_EQ(original.Get({9, 9}), 90);
    EXPECT_EQ(assigned.Get({9, 9}), 91);
    EXPECT_FALSE(assigned.ContainsKey({99, 99}));
    original.Clear();
    EXPECT_EQ(original.GetCapacity(), 8);
    EXPECT_EQ(copy.GetCount(), 19);
    EXPECT_EQ(copy.Get({19, 19}), 190);
    EXPECT_EQ(assigned.GetCount(), 20);
}
