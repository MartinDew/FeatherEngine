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

// The array a Variant holds, read without copying it.
const VariantArray& held(const Variant& v) {
	return std::get<VariantArray>(v.internal());
}

Variant eval(VariantOperator op, const Variant& a, const Variant& b = {}) {
	auto result = Variant::evaluate(op, a, b);
	EXPECT_TRUE(result.has_value()) << (result ? "" : result.error());
	return result ? *result : Variant();
}

} // namespace

TEST(Reflection_VariantHoldingArray, EmptyArrayHoldsNoStorage) {
	const Variant v(VariantArray {});
	ASSERT_EQ(v.get_type(), VariantType::ARRAY);
	EXPECT_TRUE(held(v).empty());
	EXPECT_EQ(held(v).use_count(), 0u);
	EXPECT_EQ(held(v).begin(), held(v).end());
}

TEST(Reflection_VariantHoldingArray, ConstructFromLvalueSharesWithSource) {
	const VariantArray source = make_ints(3);
	const Variant v(source);
	ASSERT_EQ(v.get_type(), VariantType::ARRAY);
	EXPECT_EQ(held(v), source);
	EXPECT_EQ(source.use_count(), 2u);
	EXPECT_TRUE(held(v).is_shared());
}

TEST(Reflection_VariantHoldingArray, ConstructFromRvalueTakesTheElements) {
	VariantArray source = make_ints(3);
	const Variant v(std::move(source));
	EXPECT_TRUE(source.empty());
	EXPECT_EQ(source.use_count(), 0u);
	ASSERT_EQ(held(v).size(), 3u);
	EXPECT_EQ(held(v).use_count(), 1u);
	EXPECT_EQ(held(v)[2], Variant(int64_t(2)));
}

TEST(Reflection_VariantHoldingArray, ConstructFromTypedContainers) {
	const Variant from_vector(std::vector<int64_t> { 1, 2, 3 });
	ASSERT_EQ(from_vector.get_type(), VariantType::ARRAY);
	EXPECT_EQ(held(from_vector), (VariantArray { Variant(1), Variant(2), Variant(3) }));

	const Variant from_std_array(std::array<real_t, 2> { 0.5f, 1.5f });
	ASSERT_EQ(held(from_std_array).size(), 2u);
	EXPECT_EQ(held(from_std_array)[1].get_type(), VariantType::FLOAT);

	const Variant from_strings(std::vector<std::string> { "a", "b" });
	ASSERT_EQ(held(from_strings).size(), 2u);
	EXPECT_EQ(held(from_strings)[0], Variant(std::string("a")));

	const Variant from_empty(std::vector<int64_t> {});
	EXPECT_EQ(from_empty.get_type(), VariantType::ARRAY);
	EXPECT_TRUE(held(from_empty).empty());
}

TEST(Reflection_VariantHoldingArray, ConstructFromCowVectorLeavesItUnshared) {
	const CowVector<int64_t> source { 4, 5, 6 };
	const Variant v(source);
	EXPECT_EQ(source.use_count(), 1u);
	EXPECT_EQ(held(v), (VariantArray { Variant(4), Variant(5), Variant(6) }));
}

TEST(Reflection_VariantHoldingArray, AsVariantArraySharesUntilWritten) {
	const Variant v(make_ints(3));
	VariantArray copy = v.as<VariantArray>().value();
	EXPECT_EQ(copy, held(v));
	EXPECT_EQ(copy.use_count(), 2u);

	copy.set(0, Variant(std::string("changed")));
	EXPECT_EQ(copy.use_count(), 1u);
	EXPECT_EQ(held(v).use_count(), 1u);
	EXPECT_EQ(held(v)[0], Variant(int64_t(0)));
	EXPECT_EQ(copy[0], Variant(std::string("changed")));
}

TEST(Reflection_VariantHoldingArray, ImplicitConversionToVariantArray) {
	const Variant v(make_ints(2));
	const VariantArray array = v;
	EXPECT_EQ(array, make_ints(2));
}

TEST(Reflection_VariantHoldingArray, AsTypedCowVector) {
	const Variant v(make_ints(4));
	const auto ints = v.as<CowVector<int64_t>>();
	ASSERT_TRUE(ints.has_value());
	ASSERT_EQ(ints->size(), 4u);
	EXPECT_EQ((*ints)[3], 3);

	EXPECT_FALSE(v.as<CowVector<String>>().has_value());
	EXPECT_FALSE(v.as<int64_t>().has_value());
	EXPECT_FALSE(Variant(int64_t(1)).as<VariantArray>().has_value());

	const auto none = Variant(VariantArray {}).as<CowVector<int64_t>>();
	ASSERT_TRUE(none.has_value());
	EXPECT_TRUE(none->empty());
}

TEST(Reflection_VariantHoldingArray, TypedRoundTripOfLargeArray) {
	std::vector<int64_t> source(1000);
	std::iota(source.begin(), source.end(), -500);
	const Variant v(source);
	const auto back = v.as<CowVector<int64_t>>().value();
	ASSERT_EQ(back.size(), source.size());
	EXPECT_TRUE(std::equal(back.begin(), back.end(), source.begin()));
}

TEST(Reflection_VariantHoldingArray, CopiedVariantSharesTheArray) {
	const Variant original(make_ints(3));
	const Variant copy = original;
	EXPECT_EQ(copy, original);
	EXPECT_EQ(held(original).use_count(), 2u);
	EXPECT_EQ(held(copy).begin(), held(original).begin());
}

TEST(Reflection_VariantHoldingArray, CopyAssignedVariantSharesTheArray) {
	const Variant original(make_ints(3));
	Variant target(std::string("not an array"));
	target = original;
	ASSERT_EQ(target.get_type(), VariantType::ARRAY);
	EXPECT_EQ(target, original);
	EXPECT_EQ(held(original).use_count(), 2u);

	target = Variant(int64_t(5));
	EXPECT_EQ(held(original).use_count(), 1u);
}

TEST(Reflection_VariantHoldingArray, MovedVariantKeepsTheElements) {
	Variant source(make_ints(3));
	const Variant* first_element = &held(source)[0];

	const Variant moved(std::move(source));
	ASSERT_EQ(held(moved).size(), 3u);
	EXPECT_EQ(&held(moved)[0], first_element);
	EXPECT_EQ(held(moved).use_count(), 1u);
}

TEST(Reflection_VariantHoldingArray, MovedFromVariantHoldsAnEmptyUsableArray) {
	Variant source(make_ints(3));
	const Variant moved(std::move(source));

	// std::variant's move leaves the alternative in place, so the source still holds a (moved-from) array.
	ASSERT_EQ(source.get_type(), VariantType::ARRAY);
	EXPECT_TRUE(held(source).empty());
	EXPECT_EQ(held(source).use_count(), 0u);
	EXPECT_FALSE(source.booleanize());
	EXPECT_EQ(source, Variant(VariantArray {}));
	EXPECT_EQ(source.to_string(), "[Array]");
	EXPECT_TRUE(source.as<VariantArray>().value().empty());
	EXPECT_TRUE(source.as<CowVector<int64_t>>().value().empty());

	const Variant copy = source;
	EXPECT_TRUE(held(copy).empty());
	const Variant sum = eval(VariantOperator::Add, source, moved);
	EXPECT_EQ(held(sum), held(moved));

	source = Variant(make_ints(1));
	ASSERT_EQ(held(source).size(), 1u);
}

TEST(Reflection_VariantHoldingArray, MoveAssignBetweenTypes) {
	Variant target(std::string("text"));
	target = Variant(make_ints(2));
	ASSERT_EQ(target.get_type(), VariantType::ARRAY);
	EXPECT_EQ(held(target).size(), 2u);

	Variant array_target(make_ints(5));
	array_target = Variant(make_ints(1));
	EXPECT_EQ(held(array_target).size(), 1u);

	array_target = Variant(int64_t(9));
	EXPECT_EQ(array_target.get_type(), VariantType::INT);
}

TEST(Reflection_VariantHoldingArray, SelfAssignmentKeepsContents) {
	Variant v(make_ints(3));
	const Variant& alias = v;
	v = alias;
	EXPECT_EQ(held(v), make_ints(3));

	Variant& same = v;
	v = std::move(same);
	EXPECT_EQ(v.get_type(), VariantType::ARRAY);
}

TEST(Reflection_VariantHoldingArray, SwapExchangesArrays) {
	Variant a(make_ints(1));
	Variant b(make_ints(4));
	std::swap(a, b);
	EXPECT_EQ(held(a).size(), 4u);
	EXPECT_EQ(held(b).size(), 1u);

	Variant c(std::string("text"));
	std::swap(a, c);
	EXPECT_EQ(a.get_type(), VariantType::STRING);
	EXPECT_EQ(held(c).size(), 4u);
}

TEST(Reflection_VariantHoldingArray, SurvivesVectorReallocation) {
	std::vector<Variant> variants;
	for (int64_t i = 0; i < 200; ++i)
		variants.emplace_back(make_ints(i % 7));
	for (int64_t i = 0; i < 200; ++i) {
		ASSERT_EQ(variants[i].get_type(), VariantType::ARRAY);
		EXPECT_EQ(held(variants[i]), make_ints(i % 7)) << "index " << i;
	}

	variants.erase(variants.begin(), variants.begin() + 100);
	EXPECT_EQ(held(variants.front()), make_ints(100 % 7));
}

TEST(Reflection_VariantHoldingArray, Equality) {
	const Variant a(make_ints(3));
	EXPECT_EQ(a, Variant(make_ints(3)));
	EXPECT_EQ(a, a);
	EXPECT_NE(a, Variant(make_ints(2)));
	EXPECT_NE(a, Variant(VariantArray { Variant(0), Variant(2), Variant(1) }));
	EXPECT_NE(a, Variant(VariantArray { Variant(0.0f), Variant(1.0f), Variant(2.0f) }));
	EXPECT_NE(a, Variant(int64_t(3)));
	EXPECT_NE(Variant(VariantArray {}), Variant());
	EXPECT_EQ(Variant(VariantArray {}), Variant(std::vector<int64_t> {}));
	EXPECT_EQ(Variant(VariantArray { Variant() }), Variant(VariantArray { Variant() }));
}

TEST(Reflection_VariantHoldingArray, Booleanize) {
	EXPECT_FALSE(Variant(VariantArray {}).booleanize());
	EXPECT_TRUE(Variant(make_ints(1)).booleanize());
	EXPECT_TRUE(Variant(VariantArray { Variant() }).booleanize());
	EXPECT_TRUE(Variant(VariantArray { Variant(false) }).booleanize());
}

TEST(Reflection_VariantHoldingArray, TypeNameAndString) {
	const Variant v(make_ints(2));
	EXPECT_EQ(Variant::get_type_name(v.get_type()), "Array");
	EXPECT_EQ(v.to_string(), "[Array]");
}

TEST(Reflection_VariantHoldingArray, HasNoInstance) {
	const Variant::Instance instance = Variant(make_ints(2)).get_instance();
	EXPECT_EQ(instance.data, nullptr);
	EXPECT_EQ(instance.info, nullptr);
}

TEST(Reflection_VariantHoldingArray, ConcatenationLeavesOperandsUnchanged) {
	const Variant a(make_ints(2));
	const Variant b(VariantArray { Variant(std::string("x")) });
	const Variant sum = eval(VariantOperator::Add, a, b);
	ASSERT_EQ(held(sum).size(), 3u);
	EXPECT_EQ(held(sum)[2], Variant(std::string("x")));
	EXPECT_EQ(held(a), make_ints(2));
	EXPECT_EQ(held(b).size(), 1u);
	EXPECT_EQ(held(a).use_count(), 1u);

	const Variant with_empty = eval(VariantOperator::Add, a, Variant(VariantArray {}));
	EXPECT_EQ(with_empty, a);

	const Variant self_sum = a + a;
	EXPECT_EQ(held(self_sum).size(), 4u);
	EXPECT_EQ(held(a).size(), 2u);
}

TEST(Reflection_VariantHoldingArray, OperatorTypes) {
	EXPECT_EQ(
			Variant::get_operator_return_type(VariantOperator::Add, VariantType::ARRAY, VariantType::ARRAY),
			VariantType::ARRAY
	);
	EXPECT_EQ(
			Variant::get_operator_return_type(VariantOperator::Subtract, VariantType::ARRAY, VariantType::ARRAY),
			VariantType::INVALID
	);
	EXPECT_FALSE(
			Variant::evaluate(VariantOperator::Subtract, Variant(make_ints(1)), Variant(make_ints(1))).has_value()
	);
	EXPECT_FALSE(Variant::evaluate(VariantOperator::Add, Variant(make_ints(1)), Variant(int64_t(1))).has_value());
}

TEST(Reflection_VariantHoldingArray, EqualityOperators) {
	const Variant a(make_ints(2));
	EXPECT_TRUE(eval(VariantOperator::Equal, a, Variant(make_ints(2))).booleanize());
	EXPECT_FALSE(eval(VariantOperator::NotEqual, a, Variant(make_ints(2))).booleanize());
	EXPECT_TRUE(eval(VariantOperator::NotEqual, a, Variant(make_ints(3))).booleanize());
	EXPECT_FALSE(eval(VariantOperator::Equal, a, Variant(int64_t(2))).booleanize());
}

TEST(Reflection_VariantHoldingArray, InOperator) {
	const Variant inner(make_ints(2));
	const Variant outer(VariantArray { Variant(std::string("s")), inner });
	EXPECT_TRUE(eval(VariantOperator::In, Variant(std::string("s")), outer).booleanize());
	EXPECT_TRUE(eval(VariantOperator::In, inner, outer).booleanize());
	EXPECT_FALSE(eval(VariantOperator::In, Variant(make_ints(3)), outer).booleanize());
	EXPECT_FALSE(eval(VariantOperator::In, Variant(int64_t(0)), outer).booleanize());
	EXPECT_FALSE(eval(VariantOperator::In, Variant(int64_t(0)), Variant(VariantArray {})).booleanize());
}

TEST(Reflection_VariantHoldingArray, NestedArraysCopyIndependently) {
	const Variant inner(make_ints(2));
	VariantArray outer { inner, Variant(std::string("tail")) };
	const Variant original(outer);

	VariantArray edited = original.as<VariantArray>().value();
	edited.set(0, Variant(make_ints(5)));
	EXPECT_EQ(held(held(original)[0]).size(), 2u);
	EXPECT_EQ(held(edited[0]).size(), 5u);

	// The inner array is still shared by every Variant that holds it unchanged.
	EXPECT_EQ(held(held(original)[0]).begin(), held(inner).begin());
}

TEST(Reflection_VariantHoldingArray, DeeplyNested) {
	Variant v(make_ints(1));
	for (int depth = 0; depth < 64; ++depth)
		v = Variant(VariantArray { v });

	const Variant copy = v;
	EXPECT_EQ(copy, v);

	const Variant* level = &v;
	for (int depth = 0; depth < 64; ++depth) {
		ASSERT_EQ(level->get_type(), VariantType::ARRAY);
		ASSERT_EQ(held(*level).size(), 1u);
		level = &held(*level)[0];
	}
	EXPECT_EQ(held(*level), make_ints(1));
}

TEST(Reflection_VariantHoldingArray, ArrayContainingItself) {
	VariantArray array = make_ints(1);
	array.push_back(Variant(array));
	ASSERT_EQ(array.size(), 2u);
	ASSERT_EQ(array[1].get_type(), VariantType::ARRAY);
	EXPECT_EQ(held(array[1]), make_ints(1));

	// The copy taken before the push is not affected by it.
	array.push_back(array[1]);
	EXPECT_EQ(array.size(), 3u);
	EXPECT_EQ(array[2], array[1]);
}

TEST(Reflection_VariantHoldingArray, PushBackOwnElementWhileGrowing) {
	VariantArray array { Variant(make_ints(3)) };
	array.shrink_to_fit();
	for (int i = 0; i < 20; ++i)
		array.push_back(array[0]);
	ASSERT_EQ(array.size(), 21u);
	for (const Variant& element : array)
		EXPECT_EQ(held(element), make_ints(3));
}

TEST(Reflection_VariantHoldingArray, ResizeWithOwnElementWhileGrowing) {
	VariantArray array { Variant(make_ints(2)) };
	array.shrink_to_fit();
	array.resize(10, array[0]);
	ASSERT_EQ(array.size(), 10u);
	for (const Variant& element : array)
		EXPECT_EQ(held(element), make_ints(2));
}

TEST(Reflection_VariantHoldingArray, CallablePassesArraysThrough) {
	std::function<int64_t(VariantArray)> by_value = [](VariantArray array) {
		array.push_back(Variant(int64_t(99)));
		return static_cast<int64_t>(array.size());
	};
	const Variant argument(make_ints(3));
	EXPECT_EQ(Callable(by_value).call(argument).as<int64_t>().value(), 4);
	EXPECT_EQ(held(argument).size(), 3u);

	std::function<int64_t(const VariantArray&)> by_reference = [](const VariantArray& array) {
		return static_cast<int64_t>(array.size());
	};
	EXPECT_EQ(Callable(by_reference).call(argument).as<int64_t>().value(), 3);

	std::function<VariantArray(int64_t)> producer = [](int64_t count) { return make_ints(count); };
	const Variant produced = Callable(producer).call(int64_t(5));
	ASSERT_EQ(produced.get_type(), VariantType::ARRAY);
	EXPECT_EQ(held(produced), make_ints(5));

	std::function<int64_t(CowVector<int64_t>)> sum = [](CowVector<int64_t> values) {
		return std::accumulate(values.begin(), values.end(), int64_t(0));
	};
	EXPECT_EQ(Callable(sum).call(argument).as<int64_t>().value(), 3);
}
