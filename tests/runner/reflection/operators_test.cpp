#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

Variant eval(VariantOperator op, const Variant& a, const Variant& b = {}) {
	auto result = Variant::evaluate(op, a, b);
	EXPECT_TRUE(result.has_value()) << (result ? "" : result.error());
	return result ? *result : Variant();
}

bool fails(VariantOperator op, const Variant& a, const Variant& b = {}) {
	return !Variant::evaluate(op, a, b).has_value();
}

constexpr int64_t int_max = std::numeric_limits<int64_t>::max();
constexpr int64_t int_min = std::numeric_limits<int64_t>::min();

} // namespace

TEST(Reflection_Operators, IntegerArithmetic) {
	EXPECT_EQ(eval(VariantOperator::Add, Variant(2), Variant(3)).as<int64_t>().value(), 5);
	EXPECT_EQ(eval(VariantOperator::Subtract, Variant(2), Variant(3)).as<int64_t>().value(), -1);
	EXPECT_EQ(eval(VariantOperator::Multiply, Variant(4), Variant(3)).as<int64_t>().value(), 12);
	EXPECT_EQ(eval(VariantOperator::Divide, Variant(7), Variant(2)).as<int64_t>().value(), 3);
	EXPECT_EQ(eval(VariantOperator::Module, Variant(7), Variant(4)).as<int64_t>().value(), 3);
}

TEST(Reflection_Operators, IntegerOverflowIsAnError) {
	EXPECT_TRUE(fails(VariantOperator::Add, Variant(int_max), Variant(1)));
	EXPECT_TRUE(fails(VariantOperator::Subtract, Variant(int_min), Variant(1)));
	EXPECT_TRUE(fails(VariantOperator::Multiply, Variant(int_max), Variant(2)));
	EXPECT_TRUE(fails(VariantOperator::Negate, Variant(int_min)));
}

TEST(Reflection_Operators, IntegerDivisionErrors) {
	EXPECT_TRUE(fails(VariantOperator::Divide, Variant(1), Variant(0)));
	EXPECT_TRUE(fails(VariantOperator::Module, Variant(1), Variant(0)));
	EXPECT_TRUE(fails(VariantOperator::Divide, Variant(int_min), Variant(-1)));
}

TEST(Reflection_Operators, ShiftAmountMustBeInRange) {
	EXPECT_EQ(eval(VariantOperator::ShiftLeft, Variant(1), Variant(4)).as<int64_t>().value(), 16);
	EXPECT_TRUE(fails(VariantOperator::ShiftLeft, Variant(1), Variant(64)));
	EXPECT_TRUE(fails(VariantOperator::ShiftRight, Variant(1), Variant(-1)));
}

TEST(Reflection_Operators, IntegerPower) {
	EXPECT_EQ(eval(VariantOperator::Power, Variant(2), Variant(10)).as<int64_t>().value(), 1024);
	EXPECT_TRUE(fails(VariantOperator::Power, Variant(2), Variant(-1)));
	EXPECT_TRUE(fails(VariantOperator::Power, Variant(2), Variant(70)));
}

TEST(Reflection_Operators, MixedIntAndFloatPromotesToFloat) {
	Variant sum = eval(VariantOperator::Add, Variant(1), Variant(0.5));
	EXPECT_EQ(sum.get_type(), VariantType::FLOAT);
	EXPECT_DOUBLE_EQ(sum.as<real_t>().value(), 1.5);
}

TEST(Reflection_Operators, EqualityBetweenUnrelatedTypesIsFalseNotAnError) {
	EXPECT_FALSE(eval(VariantOperator::Equal, Variant(1), Variant("1")).booleanize());
	EXPECT_TRUE(eval(VariantOperator::NotEqual, Variant(1), Variant("1")).booleanize());
}

TEST(Reflection_Operators, Comparison) {
	EXPECT_TRUE(eval(VariantOperator::Less, Variant(1), Variant(2)).booleanize());
	EXPECT_FALSE(eval(VariantOperator::Greater, Variant(1), Variant(2)).booleanize());
	EXPECT_TRUE(eval(VariantOperator::LessEqual, Variant(2), Variant(2)).booleanize());
	EXPECT_TRUE(eval(VariantOperator::GreaterEqual, Variant(2), Variant(2)).booleanize());
}

TEST(Reflection_Operators, StringAndArrayConcatenation) {
	EXPECT_EQ(eval(VariantOperator::Add, Variant("ab"), Variant("cd")).to_string(), "abcd");
	Variant joined =
			eval(VariantOperator::Add, Variant(VariantArray { Variant(1) }), Variant(VariantArray { Variant(2) }));
	ASSERT_EQ(joined.get_type(), VariantType::ARRAY);
	EXPECT_EQ(joined.as<CowVector<int64_t>>().value().size(), 2u);
}

TEST(Reflection_Operators, InOperator) {
	EXPECT_TRUE(eval(VariantOperator::In, Variant("ell"), Variant("hello")).booleanize());
	EXPECT_FALSE(eval(VariantOperator::In, Variant("xyz"), Variant("hello")).booleanize());
	EXPECT_TRUE(eval(VariantOperator::In, Variant(2), Variant(VariantArray { Variant(1), Variant(2) })).booleanize());
}

TEST(Reflection_Operators, UnsupportedCombinationIsAnErrorAndInvalidReturnType) {
	EXPECT_TRUE(fails(VariantOperator::Subtract, Variant("a"), Variant("b")));
	EXPECT_EQ(
			Variant::get_operator_return_type(VariantOperator::Subtract, VariantType::STRING, VariantType::STRING),
			VariantType::INVALID
	);
	EXPECT_EQ(
			Variant::get_operator_return_type(VariantOperator::Add, VariantType::INT, VariantType::INT),
			VariantType::INT
	);
	EXPECT_EQ(
			Variant::get_operator_return_type(VariantOperator::Add, VariantType::INT, VariantType::FLOAT),
			VariantType::FLOAT
	);
}

TEST(Reflection_Operators, OperatorNamesAreNotEmpty) {
	EXPECT_FALSE(Variant::get_operator_name(VariantOperator::Add).empty());
}

TEST(Reflection_Operators, CppOperatorsOnVariants) {
	EXPECT_EQ((Variant(2) + Variant(3)).as<int64_t>().value(), 5);
	EXPECT_EQ((Variant(2) + 3).as<int64_t>().value(), 5);
}

#if BETA
TEST(Reflection_OperatorsDeathTest, CppOperatorAssertsOnUnsupportedCombination) {
	EXPECT_DEATH((void)(Variant("a") - Variant("b")), "");
}
#endif
