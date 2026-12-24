#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include "histogram.h"

#include <gtest/gtest.h>

#include <type_traits>

People Ages(std::initializer_list<int> ages) {
    People people;
    for (int age : ages) people.append({age, 170});
    return people;
}

using Tree = AvlDictionary<Interval, int>;
using Table = HashDictionary<Interval, int, IntervalHash>;

static_assert(std::is_abstract_v<IDictionary<Interval, int>>);
static_assert(std::is_base_of_v<IDictionary<Interval, int>, Tree>);
static_assert(std::is_base_of_v<IDictionary<Interval, int>, Table>);

TEST(Groups, IncludesBothEndsAndShortensLastGroup) {
    const DynamicArray<Interval> expected{{18, 20}, {21, 23}, {24, 26}, {27, 28}};
    EXPECT_EQ(MakeGroups({18, 28, 3}), expected);
    EXPECT_EQ(MakeGroups({0, 120, 121}), (DynamicArray<Interval>{{0, 120}}));
    EXPECT_EQ(MakeGroups({20, 20, 5}), (DynamicArray<Interval>{{20, 20}}));
}

TEST(Groups, RejectsInvalidSettings) {
    EXPECT_THROW(MakeGroups({20, 18, 1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({18, 30, 0}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({18, 30, -1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({-1, 30, 1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({0, 121, 1}), std::invalid_argument);
}

void CheckDemo(Groups& counts) {
    People ages = Ages({18, 20, 20, 21, 26, 27, 31});

    EXPECT_EQ(BuildHistogram(ages, {18, 28, 3}, counts), 1);
    EXPECT_EQ(counts.GetCount(), 4);
    EXPECT_EQ(counts.Get({18, 20}).count, 3);
    EXPECT_EQ(counts.Get({21, 23}).count, 1);
    EXPECT_EQ(counts.Get({24, 26}).count, 1);
    EXPECT_EQ(counts.Get({27, 28}).count, 1);
}

TEST(HistogramTest, DemoThroughAbstractDictionary) {
    AvlGroups tree;
    HashGroups table;
    CheckDemo(tree);
    CheckDemo(table);
}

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

TEST(HistogramTest, BothOutsideEdgesAndEmptyMiddleGroup) {
    People ages = Ages({17, 18, 20, 24, 25});
    AvlGroups tree;
    EXPECT_EQ(BuildHistogram(ages, {18, 24, 3}, tree), 2);
    EXPECT_EQ(tree.Get({18, 20}).count, 2);
    EXPECT_EQ(tree.Get({21, 23}).count, 0);
    EXPECT_EQ(tree.Get({24, 24}).count, 1);
}

TEST(HistogramTest, UnitWidthAndIdenticalAges) {
    const auto ages = Generate(30, 20, 20, 42);
    HashGroups table;
    EXPECT_EQ(BuildHistogram(ages, {19, 21, 1}, table), 0);
    EXPECT_EQ(table.Get({19, 19}).count, 0);
    EXPECT_EQ(table.Get({20, 20}).count, 30);
    EXPECT_EQ(table.Get({21, 21}).count, 0);
}

TEST(HistogramTest, CountsAgreeWithIndependentScan) {
    const auto ages = Generate(1500, 0, 120, 42);
    AvlGroups tree;
    HashGroups table;
    for (int width : {1, 3, 5, 12, 121}) {
        Settings settings{7, 105, width};
        int skipped = BuildHistogram(ages, settings, tree);
        ASSERT_EQ(BuildHistogram(ages, settings, table), skipped);
        int total = 0;
        for (Interval group : MakeGroups(settings)) {
            int expected = CountInGroup(ages, group, Metric::Age).count;
            EXPECT_EQ(tree.Get(group).count, expected);
            EXPECT_EQ(table.Get(group).count, expected);
            total += expected;
        }
        EXPECT_EQ(total + skipped, ages.get_length());
        EXPECT_TRUE(tree.IsBalanced());
    }
}

TEST(Generation, FixedSeedAndWrongParameters) {
    EXPECT_EQ(Generate(100, 0, 120, 31), Generate(100, 0, 120, 31));
    EXPECT_THROW(Generate(10, 30, 18, 1), std::invalid_argument);
    EXPECT_THROW(Generate(-1, 0, 120, 1), std::invalid_argument);
}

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

TEST(Dictionary, SameContractForBothImplementations) {
    Tree tree;
    Table table;
    CheckDictionary(tree);
    CheckDictionary(table);
}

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
    int operator()(const Interval&) const {
        return 1;
    }
};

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

TEST(Groups, CustomBoundariesIncludeOrExcludeTheEnd) {
    auto inclusive = CustomSettings({18, 21, 27, 28}, true);
    auto exclusive = CustomSettings({18, 21, 27, 28}, false);
    EXPECT_EQ(MakeGroups(inclusive), (DynamicArray<Interval>{{18, 20}, {21, 26}, {27, 28}}));
    EXPECT_EQ(MakeGroups(exclusive), (DynamicArray<Interval>{{18, 20}, {21, 26}, {27, 27}}));
    EXPECT_EQ(MakeGroups(CustomSettings({0, 121}, false)), (DynamicArray<Interval>{{0, 120}}));
}

TEST(Groups, RejectsInvalidCustomBoundaries) {
    EXPECT_THROW(CustomSettings({}, false), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18}, true), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18, 18}, true), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18, 25, 23}, true), std::invalid_argument);
    EXPECT_THROW(CustomSettings({-1, 23}, false), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18, 121}, true), std::invalid_argument);
    EXPECT_THROW(CustomSettings({18, 122}, false), std::invalid_argument);
}

TEST(HistogramTest, UnequalGroupsMatchIndependentScanOnBothDictionaries) {
    People ages = Ages({17, 18, 20, 20, 21, 26, 27, 28, 31});
    AvlGroups tree;
    HashGroups table;
    for (bool includeLast : {true, false}) {
        auto settings = CustomSettings({18, 21, 22, 24, 27, 28}, includeLast);
        int skipped = includeLast ? 2 : 3;
        ASSERT_EQ(BuildHistogram(ages, settings, tree), skipped);
        ASSERT_EQ(BuildHistogram(ages, settings, table), skipped);
        for (auto group : MakeGroups(settings)) {
            int expected = CountInGroup(ages, group, Metric::Age).count;
            EXPECT_EQ(tree.Get(group).count, expected);
            EXPECT_EQ(table.Get(group).count, expected);
        }
        EXPECT_EQ(table.Get({22, 23}).count, 0);
        EXPECT_EQ(tree.Get({18, 20}).count, 3);
    }
}

TEST(Dictionary, TryGetDistinguishesMissingFromZero) {
    Tree tree;
    Table table;
    auto check = [](IDictionary<Interval, int>& dict) {
        const auto& readOnly = dict;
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
    };
    check(tree);
    check(table);
}

TEST(Avl, RemovingRootWithTwoChildrenKeepsAllOtherCounts) {
    Tree tree;
    for (int age : {4, 2, 6, 1, 3, 5, 7}) tree.Add({age, age}, age + 10);
    tree.Remove({4, 4});
    EXPECT_EQ(tree.GetCount(), 6);
    EXPECT_TRUE(tree.IsBalanced());
    EXPECT_FALSE(tree.ContainsKey({4, 4}));
    for (int age : {1, 2, 3, 5, 6, 7}) EXPECT_EQ(tree.Get({age, age}), age + 10);
}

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

TEST(StatsTest, EmptyAndMergedGroups) {
    Stats stats;
    EXPECT_THROW(stats.Average(), std::domain_error);
    stats.Merge({1, 18, 18, 18});
    stats.Merge({});
    stats.Merge({2, 40, 20, 20});
    EXPECT_EQ(stats, (Stats{3, 58, 18, 20}));
    EXPECT_DOUBLE_EQ(stats.Average(), 58.0 / 3);
}

TEST(Histogram, AgeHeightAndOutside) {
    const Participant input[] = {{18, 150}, {20, 175}, {20, 160}, {31, 180}};
    People people(input, 4);
    HashGroups table;
    EXPECT_EQ(BuildHistogram(people, {18, 28, 3}, table), 1);
    EXPECT_EQ(table.Get({18, 20}), (Stats{3, 58, 18, 20}));
    EXPECT_EQ(table.Get({21, 23}), Stats{});
    auto settings = CustomSettings({150, 160, 180}, true, Metric::Height);
    EXPECT_EQ(BuildHistogram(people, settings, table), 0);
    EXPECT_EQ(table.Get({150, 159}), (Stats{1, 150, 150, 150}));
    EXPECT_EQ(table.Get({160, 180}), (Stats{3, 515, 160, 180}));
    EXPECT_FALSE(table.ContainsKey({18, 20}));
    EXPECT_EQ(MakeGroups(CustomSettings({300,301}, false, Metric::Height)), (DynamicArray<Interval>{{300,300}}));
    EXPECT_THROW(CustomSettings({0,50}, true, Metric::Height), std::invalid_argument);
    EXPECT_THROW(CustomSettings({50,301}, true, Metric::Height), std::invalid_argument);
}

TEST(Histogram, RandomAgainstScan) {
    AvlGroups tree;
    HashGroups table;
    for (unsigned seed = 0; seed < 14; ++seed) {
        People people = Generate(300, 0, 120, seed);
        const Settings configs[] = {{0,120,1}, {10,90,7}, {145,205,8,{},Metric::Height},
                  CustomSettings({120,150,157,198,212}, false, Metric::Height), CustomSettings({0,1,5,40,55,120}, true)};
        for (const auto& settings : configs) {
            auto keys = MakeGroups(settings);
            auto expected = ScanAll(people, settings);
            Groups* dictionaries[] = {&tree, &table};
            for (Groups* dict : dictionaries) {
                int skipped = BuildHistogram(people, settings, *dict);
                EXPECT_NO_THROW(Verify(*dict, keys, expected, people.get_length(), skipped));
            }
            EXPECT_TRUE(tree.IsBalanced());
        }
    }
}

TEST(Histogram, VerifyRejectsIncorrectStatsOrSkipped) {
    auto people = Ages({18,20,25});
    Settings settings{18,20,3};
    AvlGroups tree;
    int skipped = BuildHistogram(people, settings, tree);
    auto expected = ScanAll(people, settings);
    auto keys = MakeGroups(settings);
    EXPECT_THROW(Verify(tree, keys, expected, 3, 0), std::logic_error);
    ++tree.At({18,20}).sum;
    EXPECT_THROW(Verify(tree, keys, expected, 3, skipped), std::logic_error);
    tree.Clear();
    EXPECT_THROW(Verify(tree, keys, expected, 3, skipped), std::logic_error);
}

TEST(Dictionary, Hash) {
    IntervalHash hash;
    EXPECT_GT(hash({0,0}), 0u);
    EXPECT_EQ(hash({0,0}) % 8, 0u);
    EXPECT_EQ(hash({18,20}) % 8, 2u);
    EXPECT_EQ(hash({21,23}) % 8, 3u);
    EXPECT_EQ(hash({24,26}) % 8, 4u);
    EXPECT_EQ(hash({27,28}) % 8, 3u);
    EXPECT_EQ(hash({21,23}) % 16, 11u);
    EXPECT_EQ(hash({27,28}) % 16, 3u);
    Table table;
    table.Add({21,23}, 10);
    table.Add({27,28}, 20);
    ++table.At({27,28});
    EXPECT_EQ(table.Get({21,23}), 10);
    EXPECT_EQ(table.Get({27,28}), 21);
}

struct Identity {
    int operator()(int value) const { return value; }
};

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

TEST(Containers, LinkedListRemovesHeadTailAndLastNode) {
    const int keys[] = {1, 9, 17};
    LinkedList<int> chain(keys, 3);
    auto remove = [&](int key) {
        return chain.RemoveFirst([&](int item) { return item == key; });
    };
    EXPECT_TRUE(remove(1));
    EXPECT_EQ(chain.GetFirst(), 9);
    EXPECT_TRUE(remove(17));
    EXPECT_EQ(chain.GetLast(), 9);
    EXPECT_FALSE(remove(17));
    EXPECT_TRUE(remove(9));
    EXPECT_EQ(chain.GetLength(), 0);
    EXPECT_THROW(chain.GetFirst(), std::out_of_range);
    EXPECT_THROW(chain.GetLast(), std::out_of_range);
    chain.Append(25);
    EXPECT_EQ(chain.GetFirst(), 25);
    EXPECT_EQ(chain.GetLast(), 25);
}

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
