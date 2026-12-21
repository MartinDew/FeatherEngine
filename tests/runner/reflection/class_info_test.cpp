#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

const ClassInfo* get_info(StaticString name) {
	const ClassInfo* info = ClassDB::get_class_info(name);
	EXPECT_NE(info, nullptr);
	return info;
}

} // namespace

TEST(Reflection_ClassInfo, ConcreteClass) {
	const ClassInfo& info = (*get_info("TestObj"_ss));
	EXPECT_FALSE(info.is_abstract);
	EXPECT_FALSE(info.is_singleton);
	EXPECT_FALSE(info.is_value_type);
	EXPECT_EQ(info.parent, "TestBase"_ss);
}

TEST(Reflection_ClassInfo, AbstractClass) {
	const ClassInfo& info = (*get_info("TestBase"_ss));
	EXPECT_TRUE(info.is_abstract);
	EXPECT_FALSE(info.is_singleton);
	EXPECT_TRUE(info.has_modifier("abstract"_ss));
}

TEST(Reflection_ClassInfo, SingletonClass) {
	const ClassInfo& info = (*get_info("TestSingleton"_ss));
	EXPECT_TRUE(info.is_singleton);
	EXPECT_TRUE(info.has_modifier("singleton"_ss));
}

TEST(Reflection_ClassInfo, ValueTypes) {
	EXPECT_TRUE((*get_info("TestValue"_ss)).is_value_type);
	EXPECT_TRUE((*get_info("TestPlainValue"_ss)).is_value_type);
	EXPECT_FALSE((*get_info("TestObj"_ss)).is_value_type);
}

TEST(Reflection_ClassInfo, ParentLinksAreSetByTheDatabase) {
	const ClassInfo& info = (*get_info("TestObj"_ss));
	ASSERT_NE(info.parent_info, nullptr);
	EXPECT_EQ(info.parent_info->name, "TestBase"_ss);
	EXPECT_EQ((*get_info("Reflected"_ss)).parent_info, nullptr);
}

TEST(Reflection_ClassInfo, PropertiesAndMethodsAreListed) {
	const ClassInfo& info = (*get_info("TestObj"_ss));
	auto has_property = [&](std::string_view name) {
		return std::ranges::any_of(info.properties, [&](const auto& p) { return p.name.str() == name; });
	};
	auto has_method = [&](std::string_view name) {
		return std::ranges::any_of(info.methods, [&](const auto& m) { return m.name.str() == name; });
	};
	EXPECT_TRUE(has_property("count"));
	EXPECT_TRUE(has_property("alias"));
	EXPECT_FALSE(has_property("renamed"));
	EXPECT_TRUE(has_method("add"));
	EXPECT_TRUE(has_method("scaled"));
}

TEST(Reflection_ClassInfo, EnumPropertyKnowsItsEnum) {
	const EnumInfo* info = ClassDB::get_enum("TestEnum"_ss);
	ASSERT_NE(info, nullptr);
	EXPECT_EQ(info->name, "TestEnum"_ss);
}
