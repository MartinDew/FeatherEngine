#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

VariantArray make_ints(int64_t count) {
	VariantArray array;
	for (int64_t i = 0; i < count; ++i)
		array.push_back(Variant(i));
	return array;
}

} // namespace

TEST(Reflection_VariantArray, DefaultIsEmpty) {
	VariantArray array;
	EXPECT_TRUE(array.empty());
	EXPECT_EQ(array.size(), 0u);
	EXPECT_EQ(array.begin(), array.end());
}

TEST(Reflection_VariantArray, CountConstructors) {
	const VariantArray nils(3);
	ASSERT_EQ(nils.size(), 3u);
	EXPECT_TRUE(nils[0].is_nil());

	const VariantArray filled(4, Variant(int64_t(7)));
	ASSERT_EQ(filled.size(), 4u);
	for (const Variant& v : filled)
		EXPECT_EQ(v, Variant(int64_t(7)));
}

TEST(Reflection_VariantArray, InitializerList) {
	const VariantArray array { Variant(int64_t(1)), Variant(std::string("two")), Variant(true) };
	ASSERT_EQ(array.size(), 3u);
	EXPECT_EQ(array[0], Variant(int64_t(1)));
	EXPECT_EQ(array[1], Variant(std::string("two")));
	EXPECT_EQ(array[2], Variant(true));

	VariantArray assigned;
	assigned = { Variant(int64_t(5)) };
	ASSERT_EQ(assigned.size(), 1u);
	EXPECT_EQ(assigned.front(), Variant(int64_t(5)));
}

TEST(Reflection_VariantArray, IteratorRangeConstructor) {
	const std::vector<Variant> source { Variant(int64_t(1)), Variant(int64_t(2)), Variant(int64_t(3)) };
	const VariantArray array(source.begin(), source.end());
	ASSERT_EQ(array.size(), 3u);
	EXPECT_EQ(array.back(), Variant(int64_t(3)));

	const VariantArray empty(source.begin(), source.begin());
	EXPECT_TRUE(empty.empty());

	const VariantArray from_array(array.begin(), array.end());
	EXPECT_EQ(from_array, array);
}

TEST(Reflection_VariantArray, PushBackAndAccess) {
	VariantArray array;
	array.push_back(Variant(int64_t(1)));
	Variant second(int64_t(2));
	array.push_back(std::move(second));
	array.emplace_back(Variant(int64_t(3)));

	ASSERT_EQ(array.size(), 3u);
	EXPECT_EQ(array.front(), Variant(int64_t(1)));
	EXPECT_EQ(array.at(1), Variant(int64_t(2)));
	EXPECT_EQ(array[2], Variant(int64_t(3)));
	EXPECT_EQ(array.back(), Variant(int64_t(3)));

	array.set(1, Variant(std::string("changed")));
	EXPECT_EQ(array.at(1), Variant(std::string("changed")));
}

#if BETA
TEST(Reflection_VariantArrayDeathTest, AtOutOfRangeAborts) {
	VariantArray array = make_ints(2);
	EXPECT_DEATH((void)array.at(2), "");
	const VariantArray& view = array;
	EXPECT_DEATH((void)view.at(5), "");
	EXPECT_EQ(view.at(1), array[1]);
}
#endif

TEST(Reflection_VariantArray, PopBackResizeClear) {
	VariantArray array = make_ints(4);
	array.pop_back();
	EXPECT_EQ(array.size(), 3u);
	array.resize(5);
	ASSERT_EQ(array.size(), 5u);
	EXPECT_TRUE(array[4].is_nil());
	array.resize(6, Variant(true));
	EXPECT_EQ(array[5], Variant(true));
	array.resize(1);
	EXPECT_EQ(array.size(), 1u);
	array.clear();
	EXPECT_TRUE(array.empty());
}

TEST(Reflection_VariantArray, ReserveAndCapacity) {
	VariantArray array;
	array.reserve(32);
	EXPECT_GE(array.capacity(), 32u);
	EXPECT_TRUE(array.empty());
	array.push_back(Variant(int64_t(1)));
	array.shrink_to_fit();
	EXPECT_EQ(array.size(), 1u);
}

TEST(Reflection_VariantArray, Iteration) {
	VariantArray array = make_ints(5);
	int64_t sum = 0;
	for (const Variant& v : std::as_const(array))
		sum += *v.as<int64_t>();
	EXPECT_EQ(sum, 10);

	for (Variant& v : array.span_w())
		v = Variant(*v.as<int64_t>() * 2);
	EXPECT_EQ(array[4], Variant(int64_t(8)));

	EXPECT_EQ(array.end() - array.begin(), 5);
	EXPECT_EQ(*(array.begin() + 2), Variant(int64_t(4)));
	EXPECT_EQ(array.begin()[3], Variant(int64_t(6)));
	EXPECT_TRUE(array.begin() < array.end());
	EXPECT_EQ(std::distance(array.cbegin(), array.cend()), 5);
}

TEST(Reflection_VariantArray, EqualityComparesElements) {
	EXPECT_EQ(make_ints(3), make_ints(3));
	EXPECT_NE(make_ints(3), make_ints(4));
	VariantArray changed = make_ints(3);
	changed.set(0, Variant(int64_t(99)));
	EXPECT_NE(changed, make_ints(3));
}

TEST(Reflection_VariantArray, CopyIsIndependentAfterWrite) {
	VariantArray original = make_ints(3);
	VariantArray copy = original;
	EXPECT_EQ(copy, original);

	copy.set(0, Variant(int64_t(100)));
	copy.push_back(Variant(int64_t(4)));
	EXPECT_EQ(original.size(), 3u);
	EXPECT_EQ(original[0], Variant(int64_t(0)));
	EXPECT_EQ(copy.size(), 4u);
	EXPECT_EQ(copy[0], Variant(int64_t(100)));
}

TEST(Reflection_VariantArray, CopyShareStorageUntilWritten) {
	VariantArray original = make_ints(3);
	VariantArray copy = original;
	EXPECT_TRUE(original.is_shared());
	EXPECT_EQ(original.use_count(), 2u);
	copy.push_back(Variant(int64_t(9)));
	EXPECT_FALSE(original.is_shared());
	EXPECT_FALSE(copy.is_shared());
}

TEST(Reflection_VariantArray, CopyAssignment) {
	VariantArray source = make_ints(2);
	VariantArray target = make_ints(5);
	target = source;
	EXPECT_EQ(target, source);
	target.set(0, Variant(int64_t(50)));
	EXPECT_EQ(source[0], Variant(int64_t(0)));
	target = target;
	EXPECT_EQ(target.size(), 2u);
}

TEST(Reflection_VariantArray, MoveConstructorTransfersContents) {
	VariantArray source = make_ints(3);
	VariantArray target(std::move(source));
	EXPECT_EQ(target.size(), 3u);
	EXPECT_EQ(target[2], Variant(int64_t(2)));
}

TEST(Reflection_VariantArray, MoveAssignmentTransfersContents) {
	VariantArray source = make_ints(3);
	VariantArray target = make_ints(1);
	target = std::move(source);
	EXPECT_EQ(target.size(), 3u);
}

TEST(Reflection_VariantArray, MovedFromArrayIsEmptyAndUsable) {
	VariantArray source = make_ints(3);
	VariantArray target(std::move(source));

	// A moved-from array must stay a valid empty array.
	EXPECT_TRUE(source.empty());
	EXPECT_EQ(source.size(), 0u);
	EXPECT_EQ(source.begin(), source.end());
	EXPECT_FALSE(source.is_shared());
	source.push_back(Variant(int64_t(1)));
	EXPECT_EQ(source.size(), 1u);
}

TEST(Reflection_VariantArray, MovedFromArrayCanBeCopiedAndAssigned) {
	VariantArray source = make_ints(3);
	VariantArray taken = std::move(source);

	VariantArray copy(source);
	EXPECT_TRUE(copy.empty());
	VariantArray assigned = make_ints(2);
	assigned = source;
	EXPECT_TRUE(assigned.empty());

	source = make_ints(2);
	EXPECT_EQ(source.size(), 2u);

	VariantArray moved_twice = std::move(taken);
	VariantArray again = std::move(taken);
	EXPECT_TRUE(again.empty());
	EXPECT_EQ(moved_twice.size(), 3u);
}

TEST(Reflection_VariantArray, MovedFromArrayMutators) {
	VariantArray source = make_ints(3);
	VariantArray taken = std::move(source);
	source.clear();
	source.reserve(4);
	source.resize(2);
	EXPECT_EQ(source.size(), 2u);
	VariantArray other = std::move(taken);
	taken.emplace_back(Variant(true));
	EXPECT_EQ(taken.size(), 1u);
}

TEST(Reflection_VariantArray, SelfMoveAssignmentKeepsContents) {
	VariantArray array = make_ints(3);
	VariantArray& alias = array;
	array = std::move(alias);
	EXPECT_EQ(array.size(), 3u);
}

TEST(Reflection_VariantArray, HoldsNestedArrays) {
	VariantArray inner = make_ints(2);
	VariantArray outer;
	outer.push_back(Variant(inner));
	inner.push_back(Variant(int64_t(9)));
	const auto stored = outer[0].as<VariantArray>();
	ASSERT_TRUE(stored.has_value());
	EXPECT_EQ(stored->size(), 2u);
}

TEST(Reflection_VariantArray, ReadingANonConstArrayNeverClones) {
	VariantArray original = make_ints(3);
	VariantArray copy = original;
	static_assert(std::is_same_v<decltype(copy[0]), const Variant&>);
	(void)copy[0];
	(void)copy.at(1);
	(void)copy.front();
	(void)copy.back();
	(void)copy.begin();
	(void)copy.end();
	EXPECT_TRUE(copy.is_shared());
	copy.set(1, copy[2]);
	EXPECT_EQ(copy[1], Variant(int64_t(2)));
	EXPECT_EQ(original[1], Variant(int64_t(1)));
}
