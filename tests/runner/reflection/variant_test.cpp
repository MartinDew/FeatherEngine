#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Reflection_Variant, DefaultIsNil) {
	Variant v;
	EXPECT_TRUE(v.is_nil());
	EXPECT_EQ(v.get_type(), VariantType::NIL);
}

TEST(Reflection_Variant, TypeMapping) {
	EXPECT_EQ(Variant(true).get_type(), VariantType::BOOL);
	EXPECT_EQ(Variant(3).get_type(), VariantType::INT);
	EXPECT_EQ(Variant(int64_t { 3 }).get_type(), VariantType::INT);
	EXPECT_EQ(Variant('c').get_type(), VariantType::INT);
	EXPECT_EQ(Variant(TestEnum::Second).get_type(), VariantType::INT);
	EXPECT_EQ(Variant(1.5f).get_type(), VariantType::FLOAT);
	EXPECT_EQ(Variant(1.5).get_type(), VariantType::FLOAT);
	EXPECT_EQ(Variant("text").get_type(), VariantType::STRING);
	EXPECT_EQ(Variant(std::string("text")).get_type(), VariantType::STRING);
	EXPECT_EQ(Variant(std::string_view("text")).get_type(), VariantType::STRING);
	EXPECT_EQ(Variant(Vector3::zero).get_type(), VariantType::VECTOR3);
	EXPECT_EQ(Variant(VariantArray {}).get_type(), VariantType::ARRAY);
	EXPECT_EQ(Variant(ByteArray {}).get_type(), VariantType::BYTE_ARRAY);
	EXPECT_EQ(Variant(std::optional<int> {}).get_type(), VariantType::NIL);
	EXPECT_EQ(Variant(std::optional<int> { 4 }).get_type(), VariantType::INT);
}

TEST(Reflection_Variant, ObjectIsHeldByReference) {
	TestObj object;
	Variant v(object);
	EXPECT_EQ(v.get_type(), VariantType::OBJECT);
	auto pointer = v.as<TestObj*>();
	ASSERT_TRUE(pointer.has_value());
	EXPECT_EQ(*pointer, &object);
}

TEST(Reflection_Variant, ObjectAsWrongClassIsAnError) {
	TestObj object;
	Variant v(object);
	EXPECT_FALSE(v.as<TestSingleton*>().has_value());
	EXPECT_TRUE(v.as<TestBase*>().has_value());
}

TEST(Reflection_Variant, ValueTypeIsCopiedIntoABox) {
	TestValue value;
	value.number = 7;
	Variant v(value);
	EXPECT_EQ(v.get_type(), VariantType::VALUE);
	value.number = 99;
	auto read = v.as<TestValue>();
	ASSERT_TRUE(read.has_value());
	EXPECT_EQ(read->number, 7);
}

TEST(Reflection_Variant, AsIsStrictAboutTheType) {
	EXPECT_FALSE(Variant(1).as<double>().has_value());
	EXPECT_FALSE(Variant(1.0).as<int>().has_value());
	EXPECT_FALSE(Variant("1").as<int>().has_value());
	EXPECT_EQ(Variant(41).as<int>().value(), 41);
	EXPECT_EQ(Variant(true).as<bool>().value(), true);
}

TEST(Reflection_Variant, AsValueOfWrongClassIsAnError) {
	Variant v(TestValue {});
	EXPECT_FALSE(v.as<TestPlainValue>().has_value());
}

TEST(Reflection_Variant, AsArrayReportsElementErrors) {
	VariantArray mixed { Variant(1), Variant("two") };
	Variant v(mixed);
	EXPECT_FALSE(v.as<CowVector<int64_t>>().has_value());
	VariantArray ints { Variant(1), Variant(2) };
	auto converted = Variant(ints).as<CowVector<int64_t>>();
	ASSERT_TRUE(converted.has_value());
	EXPECT_EQ(converted->size(), 2u);
}

TEST(Reflection_Variant, EqualityIsStrict) {
	EXPECT_EQ(Variant(1), Variant(1));
	EXPECT_NE(Variant(1), Variant(2));
	EXPECT_FALSE(Variant(1) == Variant(1.0));
	EXPECT_EQ(Variant(), Variant());
	EXPECT_EQ(Variant("a"), Variant(std::string("a")));
	EXPECT_NE(Variant("a"), Variant("b"));
}

TEST(Reflection_Variant, ValueBoxEqualityUsesOperatorEqualWhenPresent) {
	TestValue a, b;
	a.number = b.number = 3;
	EXPECT_EQ(Variant(a), Variant(b));
	b.text = "different";
	EXPECT_NE(Variant(a), Variant(b));
}

TEST(Reflection_Variant, ValueBoxEqualityComparesPropertiesWithoutOperatorEqual) {
	TestPlainValue a, b;
	EXPECT_EQ(Variant(a), Variant(b));
	b.scale = 2.0f;
	EXPECT_NE(Variant(a), Variant(b));
}

TEST(Reflection_Variant, Booleanize) {
	EXPECT_FALSE(Variant().booleanize());
	EXPECT_FALSE(Variant(false).booleanize());
	EXPECT_TRUE(Variant(true).booleanize());
	EXPECT_FALSE(Variant(0).booleanize());
	EXPECT_TRUE(Variant(5).booleanize());
	EXPECT_FALSE(Variant("").booleanize());
	EXPECT_TRUE(Variant("x").booleanize());
}

TEST(Reflection_Variant, ToString) {
	EXPECT_EQ(Variant(12).to_string(), "12");
	EXPECT_EQ(Variant(true).to_string(), "true");
	EXPECT_EQ(Variant("hello").to_string(), "hello");
}

TEST(Reflection_Variant, TypeNames) {
	EXPECT_EQ(Variant::get_type_name(VariantType::INT), "int");
	EXPECT_FALSE(Variant::get_type_name(VariantType::STRING).empty());
}

TEST(Reflection_Variant, BuiltinClassInfoIsCachedAndNotRegistered) {
	const ClassInfo* a = Variant::get_builtin_class_info(VariantType::VECTOR3);
	const ClassInfo* b = Variant::get_builtin_class_info(VariantType::VECTOR3);
	ASSERT_NE(a, nullptr);
	EXPECT_EQ(a, b);
	EXPECT_EQ(Variant::get_builtin_class_info(VariantType::INT), nullptr);
	EXPECT_EQ(ClassDB::get_class_info("Vector3"_ss), nullptr);
}

TEST(Reflection_Variant, BuiltinPropertiesWorkThroughTheVariant) {
	Variant v(Vector3 { 1, 2, 3 });
	EXPECT_TRUE(v.set("x", Variant(5.0f)));
	EXPECT_EQ(v.get("x").as<real_t>().value(), 5.0f);
	EXPECT_EQ(v.as<Vector3>().value().y, 2.0f);
}

TEST(Reflection_Variant, StringMethodsUseDefaults) {
	Variant v("a,b,c");
	Variant parts = v.call("split", ",");
	ASSERT_EQ(parts.get_type(), VariantType::ARRAY);
	EXPECT_EQ(parts.as<CowVector<String>>().value().size(), 3u);
}

TEST(Reflection_Variant, GetAndSetOnObjects) {
	TestObj object;
	Variant v(object);
	EXPECT_EQ(v.get("count").as<int>().value(), 0);
	EXPECT_TRUE(v.set("count", Variant(9)));
	EXPECT_EQ(v.get("count").as<int>().value(), 9);
}

TEST(Reflection_Variant, SetFailsOnWrongTypeMissingAndReadOnly) {
	TestObj object;
	Variant v(object);
	EXPECT_FALSE(v.set("count", Variant("text")));
	EXPECT_FALSE(v.set("does_not_exist", Variant(1)));
	EXPECT_FALSE(v.set("read_only", Variant(1)));
	EXPECT_EQ(v.get("read_only").as<int>().value(), 9);
}

TEST(Reflection_Variant, GetOfMissingPropertyIsNil) {
	TestObj object;
	EXPECT_TRUE(Variant(object).get("does_not_exist").is_nil());
}

TEST(Reflection_Variant, AliasedPropertyUsesTheAlias) {
	TestObj object;
	Variant v(object);
	EXPECT_EQ(v.get("alias").as<int>().value(), 7);
	EXPECT_TRUE(v.get("renamed").is_nil());
}

TEST(Reflection_Variant, NonPublicAccessIsBlockedUnlessInternal) {
	TestObj object;
	Variant v(object);
	EXPECT_EQ(v.get("guarded").as<int>().value(), 5);
	EXPECT_FALSE(v.set("guarded", Variant(1)));
	EXPECT_TRUE(v.call("_hidden_method").is_nil());
	EXPECT_EQ(v.call_internal("_hidden_method").as<int>().value(), 42);
}

TEST(Reflection_Variant, DerivedPropertyShadowsTheBaseOne) {
	TestObj object;
	EXPECT_EQ(Variant(object).get("base_value").as<int>().value(), 100);
}

TEST(Reflection_Variant, InheritedMembersAreReachable) {
	TestObj object;
	Variant v(object);
	EXPECT_EQ(v.call("get_kind_id").as<int>().value(), 2);
	EXPECT_EQ(v.call("get_base_doubled").as<int>().value(), 2);
}

TEST(Reflection_Variant, CallOfMissingMethodReturnsNil) {
	TestObj object;
	EXPECT_TRUE(Variant(object).call("nope").is_nil());
}

TEST(Reflection_Variant, CallMutatesTheObject) {
	TestObj object;
	Variant v(object);
	EXPECT_EQ(v.call("increment").as<int>().value(), 1);
	EXPECT_EQ(v.call("increment").as<int>().value(), 2);
	EXPECT_EQ(v.get("count").as<int>().value(), 2);
}

TEST(Reflection_Variant, ValuePropertyRoundTrip) {
	TestObj object;
	Variant v(object);
	TestValue value;
	value.number = 12;
	value.text = "hi";
	EXPECT_TRUE(v.set("value", Variant(value)));
	auto read = v.get("value").as<TestValue>();
	ASSERT_TRUE(read.has_value());
	EXPECT_EQ(read->number, 12);
	EXPECT_EQ(read->text, "hi");
}

TEST(Reflection_Variant, EnumPropertyIsAnInt) {
	TestObj object;
	Variant v(object);
	EXPECT_TRUE(v.set("mode", Variant(TestEnum::Third)));
	EXPECT_EQ(v.get("mode").as<int64_t>().value(), static_cast<int64_t>(TestEnum::Third));
}

TEST(Reflection_Variant, FromValueAndDefaultValue) {
	const ClassInfo* info = ClassDB::get_class_info("TestValue"_ss);
	ASSERT_NE(info, nullptr);
	TestValue source;
	source.number = 4;
	Variant copy = Variant::from_value(*info, &source);
	EXPECT_EQ(copy.as<TestValue>().value().number, 4);
	Variant fresh = Variant::default_value(*info);
	EXPECT_EQ(fresh.as<TestValue>().value().number, 0);
	EXPECT_TRUE(Variant::default_value(*ClassDB::get_class_info("TestObj"_ss)).is_nil());
}

#if BETA
TEST(Reflection_VariantDeathTest, GetOnATypeWithoutMembersAsserts) {
	EXPECT_DEATH((void)Variant(1).get("x"), "");
}
#endif
