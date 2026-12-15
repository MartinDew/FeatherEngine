#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

template <class T>
std::vector<T> collect(StaticIndexedArray<T>& array) {
	std::vector<T> out;
	for (auto&& value : array) {
		out.push_back(value);
	}
	return out;
}

template <class T>
std::vector<T> collect_const(const StaticIndexedArray<T>& array) {
	std::vector<T> out;
	for (auto&& value : array) {
		out.push_back(value);
	}
	return out;
}

} // namespace

TEST(Framework_StaticIndexedArray, StartsEmpty) {
	StaticIndexedArray<int> array;
	EXPECT_TRUE(array.empty());
	EXPECT_EQ(array.size(), 0u);
	EXPECT_FALSE(array.has_value(0));
	EXPECT_TRUE(array.begin() == array.end());
}

TEST(Framework_StaticIndexedArray, AddReturnsSequentialIndices) {
	StaticIndexedArray<int> array;
	EXPECT_EQ(array.add(10), 0u);
	const int lvalue = 11;
	EXPECT_EQ(array.add(lvalue), 1u);
	EXPECT_EQ(array.emplace(12), 2u);
	EXPECT_EQ(array.size(), 3u);
	EXPECT_EQ(array[0], 10);
	EXPECT_EQ(array[1], 11);
	EXPECT_EQ(array[2], 12);
}

TEST(Framework_StaticIndexedArray, IndicesAreStableAcrossRemovals) {
	StaticIndexedArray<int> array;
	for (int i = 0; i < 5; ++i) {
		array.add(i * 10);
	}
	array.remove(1);
	array.remove(3);
	EXPECT_EQ(array[0], 0);
	EXPECT_EQ(array[2], 20);
	EXPECT_EQ(array[4], 40);
	EXPECT_FALSE(array.has_value(1));
	EXPECT_FALSE(array.has_value(3));
	EXPECT_EQ(array.size(), 3u);
}

TEST(Framework_StaticIndexedArray, LowestFreeIndexIsReusedFirst) {
	StaticIndexedArray<int> array;
	for (int i = 0; i < 6; ++i) {
		array.add(i);
	}
	array.remove(4);
	array.remove(1);
	array.remove(2);
	EXPECT_EQ(array.add(100), 1u);
	EXPECT_EQ(array.add(101), 2u);
	EXPECT_EQ(array.add(102), 4u);
	EXPECT_EQ(array.add(103), 6u);
}

TEST(Framework_StaticIndexedArray, TrailingFreeSlotsAreTrimmed) {
	StaticIndexedArray<int> array;
	for (int i = 0; i < 5; ++i) {
		array.add(i);
	}
	array.remove(3);
	array.remove(4);
	EXPECT_EQ(array.size(), 3u);
	EXPECT_EQ(array.add(7), 3u);

	array.remove(1);
	array.remove(3);
	// Removing the tail exposes the hole at 1 only if it too is trailing; here index 2 still holds a value.
	EXPECT_EQ(array.size(), 2u);
	EXPECT_EQ(array.add(8), 1u);
	EXPECT_EQ(array.add(9), 3u);
}

TEST(Framework_StaticIndexedArray, RemovingEverythingResetsIndexing) {
	StaticIndexedArray<int> array;
	array.add(1);
	array.add(2);
	array.add(3);
	array.remove(1);
	array.remove(0);
	array.remove(2);
	EXPECT_TRUE(array.empty());
	EXPECT_EQ(array.add(5), 0u);
}

TEST(Framework_StaticIndexedArray, IterationSkipsHoles) {
	StaticIndexedArray<int> array;
	for (int i = 0; i < 7; ++i) {
		array.add(i);
	}
	array.remove(0);
	array.remove(1);
	array.remove(3);
	array.remove(5);
	EXPECT_EQ(collect(array), (std::vector<int> { 2, 4, 6 }));
	EXPECT_EQ(collect_const(array), (std::vector<int> { 2, 4, 6 }));
}

TEST(Framework_StaticIndexedArray, IterationOfOneElementWithLeadingHole) {
	StaticIndexedArray<int> array;
	array.add(1);
	array.add(2);
	array.remove(0);
	EXPECT_EQ(collect(array), (std::vector<int> { 2 }));
}

TEST(Framework_StaticIndexedArray, IteratorsExposeIndexAndMembers) {
	StaticIndexedArray<std::string> array;
	array.add("a");
	array.add("b");
	array.add("c");
	array.remove(1);
	auto it = array.begin();
	EXPECT_EQ(it->size(), 1u);
	EXPECT_EQ(it.AbsoluteIndex(), 0u);
	++it;
	EXPECT_EQ(*it, "c");
	EXPECT_EQ(it.AbsoluteIndex(), 2u);
	auto post = it++;
	EXPECT_EQ(*post, "c");
	EXPECT_TRUE(it == array.end());
}

TEST(Framework_StaticIndexedArray, ConstIteratorReadsValues) {
	StaticIndexedArray<int> array;
	array.add(1);
	array.add(2);
	array.add(3);
	array.remove(1);
	const auto& constant = array;
	auto it = constant.begin();
	EXPECT_EQ(*it, 1);
	++it;
	EXPECT_EQ(*it, 3);
	EXPECT_EQ(it.absolute_index(), 2u);
	++it;
	EXPECT_TRUE(it == constant.end());
}

TEST(Framework_StaticIndexedArray, WorksWithMoveOnlyElements) {
	StaticIndexedArray<std::unique_ptr<int>> array;
	array.add(std::make_unique<int>(4));
	array.emplace(std::make_unique<int>(5));
	EXPECT_EQ(*array[0], 4);
	EXPECT_EQ(*array[1], 5);
	array.remove(0);
	EXPECT_EQ(array.add(std::make_unique<int>(6)), 0u);
}

TEST(Framework_StaticIndexedArray, HasValueIsBoundsSafe) {
	StaticIndexedArray<int> array;
	array.add(1);
	EXPECT_TRUE(array.has_value(0));
	EXPECT_FALSE(array.has_value(1));
	EXPECT_FALSE(array.has_value(std::numeric_limits<size_t>::max()));
}

TEST(Framework_StaticIndexedArray, RemoveOfInvalidIndexThrowsOutOfRange) {
	StaticIndexedArray<int> array;
	EXPECT_THROW(array.remove(0), std::out_of_range);
	array.add(1);
	array.add(2);
	array.remove(0);
	EXPECT_THROW(array.remove(0), std::out_of_range);
	EXPECT_THROW(array.remove(5), std::out_of_range);
}

TEST(Framework_StaticIndexedArray, ClearAndReserve) {
	StaticIndexedArray<int> array;
	array.reserve(32);
	array.add(1);
	array.add(2);
	array.remove(0);
	array.clear();
	EXPECT_TRUE(array.empty());
	EXPECT_EQ(array.add(3), 0u);
}

TEST(Framework_StaticIndexedArray, AtReturnsValidElements) {
	StaticIndexedArray<int> array;
	array.add(7);
	array.add(8);
	EXPECT_EQ(array.at(1), 8);
	array.at(0) = 70;
	EXPECT_EQ(array[0], 70);
	const auto& constant = array;
	EXPECT_EQ(constant.at(0), 70);
	EXPECT_EQ(constant.at(size_t { 1 }), 8);
}

TEST(Framework_StaticIndexedArrayDeathTest, AtOnFreeSlotAsserts) {
	StaticIndexedArray<int> array;
	array.add(1);
	array.add(2);
	array.remove(0);
	EXPECT_DEATH((void)array.at(0), "Assertion failed");
	EXPECT_DEATH((void)std::as_const(array).at(5), "Assertion failed");
}
