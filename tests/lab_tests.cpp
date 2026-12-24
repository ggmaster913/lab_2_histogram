#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include "histogram.h"

#include <gtest/gtest.h>

#include <type_traits>

using Tree = AvlDictionary<Interval, int>;
using Table = HashDictionary<Interval, int, IntervalHash>;

static_assert(std::is_abstract_v<IDictionary<Interval, int>>);
static_assert(std::is_base_of_v<IDictionary<Interval, int>, Tree>);
static_assert(std::is_base_of_v<IDictionary<Interval, int>, Table>);

TEST(Groups, IncludesBothEndsAndShortensLastGroup) {
    const std::vector<Interval> expected{{18, 20}, {21, 23}, {24, 26}, {27, 28}};
    EXPECT_EQ(MakeGroups({18, 28, 3}), expected);
    EXPECT_EQ(MakeGroups({0, 120, 121}), (std::vector<Interval>{{0, 120}}));
    EXPECT_EQ(MakeGroups({20, 20, 5}), (std::vector<Interval>{{20, 20}}));
}

TEST(Groups, RejectsInvalidSettings) {
    EXPECT_THROW(MakeGroups({20, 18, 1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({18, 30, 0}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({18, 30, -1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({-1, 30, 1}), std::invalid_argument);
    EXPECT_THROW(MakeGroups({0, 121, 1}), std::invalid_argument);
}

void CheckDemo(IDictionary<Interval, int>& counts) {
    int input[] = {18, 20, 20, 21, 26, 27, 31};
    MutableArraySequence<int> ages(input, 7);

    EXPECT_EQ(BuildHistogram(ages, {18, 28, 3}, counts), 1);
    EXPECT_EQ(counts.GetCount(), 4);
    EXPECT_EQ(counts.Get({18, 20}), 3);
    EXPECT_EQ(counts.Get({21, 23}), 1);
    EXPECT_EQ(counts.Get({24, 26}), 1);
    EXPECT_EQ(counts.Get({27, 28}), 1);
}

TEST(HistogramTest, DemoThroughAbstractDictionary) {
    Tree tree;
    Table table;
    CheckDemo(tree);
    CheckDemo(table);
}

TEST(HistogramTest, EmptyDataAndRepeatedBuild) {
    Table table;
    CheckDemo(table);
    MutableArraySequence<int> empty;
    EXPECT_EQ(BuildHistogram(empty, {10, 14, 3}, table), 0);
    EXPECT_EQ(table.GetCount(), 2);
    EXPECT_EQ(table.Get({10, 12}), 0);
    EXPECT_EQ(table.Get({13, 14}), 0);
    EXPECT_FALSE(table.ContainsKey({18, 20}));
}

TEST(HistogramTest, BothOutsideEdgesAndEmptyMiddleGroup) {
    int input[] = {17, 18, 20, 24, 25};
    MutableArraySequence<int> ages(input, 5);
    Tree tree;
    EXPECT_EQ(BuildHistogram(ages, {18, 24, 3}, tree), 2);
    EXPECT_EQ(tree.Get({18, 20}), 2);
    EXPECT_EQ(tree.Get({21, 23}), 0);
    EXPECT_EQ(tree.Get({24, 24}), 1);
}

TEST(HistogramTest, UnitWidthAndIdenticalAges) {
    const auto ages = GenerateAges(30, 20, 20, 42);
    Table table;
    EXPECT_EQ(BuildHistogram(ages, {19, 21, 1}, table), 0);
    EXPECT_EQ(table.Get({19, 19}), 0);
    EXPECT_EQ(table.Get({20, 20}), 30);
    EXPECT_EQ(table.Get({21, 21}), 0);
}

TEST(HistogramTest, CountsAgreeWithIndependentScan) {
    const auto ages = GenerateAges(1500, 0, 120, 42);
    Tree tree;
    Table table;
    for (int width : {1, 3, 5, 12, 121}) {
        Settings settings{7, 105, width};
        int skipped = BuildHistogram(ages, settings, tree);
        ASSERT_EQ(BuildHistogram(ages, settings, table), skipped);
        int total = 0;
        for (Interval group : MakeGroups(settings)) {
            int expected = CountInGroup(ages, group);
            EXPECT_EQ(tree.Get(group), expected);
            EXPECT_EQ(table.Get(group), expected);
            total += expected;
        }
        EXPECT_EQ(total + skipped, ages.get_length());
        EXPECT_TRUE(tree.IsBalanced());
    }
}

TEST(Generation, FixedSeedAndWrongParameters) {
    EXPECT_EQ(GenerateAges(100, 0, 120, 31), GenerateAges(100, 0, 120, 31));
    EXPECT_THROW(GenerateAges(10, 30, 18, 1), std::invalid_argument);
    EXPECT_THROW(GenerateAges(-1, 0, 120, 1), std::invalid_argument);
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
