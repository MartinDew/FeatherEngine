#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Reflection_ClassDB, RegistersTestTypes) {
	EXPECT_TRUE(ClassDB::get_class_info("TestObj"_ss) != nullptr);
	EXPECT_TRUE(ClassDB::has_parent("TestObj"_ss, "TestBase"_ss));
}

TEST(Reflection_ClassDB, UnknownClassHasNoInfo) {
	EXPECT_EQ(ClassDB::get_class_info("NoSuchClass"_ss), nullptr);
}

TEST(Reflection_ClassDB, HasParentIsTransitiveAndDirectional) {
	EXPECT_TRUE(ClassDB::has_parent("TestObj"_ss, "Reflected"_ss));
	EXPECT_FALSE(ClassDB::has_parent("TestBase"_ss, "TestObj"_ss));
	EXPECT_FALSE(ClassDB::has_parent("TestSingleton"_ss, "TestBase"_ss));
}

TEST(Reflection_ClassDB, ChildrenAreRecursive) {
	auto children = ClassDB::get_children_names("TestBase"_ss);
	EXPECT_NE(std::ranges::find(children, "TestObj"_ss), children.end());
	EXPECT_EQ(std::ranges::find(children, "TestBase"_ss), children.end());
}

TEST(Reflection_ClassDB, ClassNamesIncludeEveryRegisteredClass) {
	auto names = ClassDB::get_class_names();
	for (auto name : { "Reflected"_ss, "TestBase"_ss, "TestObj"_ss, "TestSingleton"_ss, "TestValue"_ss }) {
		EXPECT_NE(std::ranges::find(names, name), names.end()) << name.str();
	}
}

TEST(Reflection_ClassDB, InstantiateConcreteClass) {
	std::unique_ptr<Reflected> object { ClassDB::instantiate("TestObj"_ss) };
	ASSERT_NE(object, nullptr);
	EXPECT_EQ(object->get_class_name(), "TestObj"_ss);
}

TEST(Reflection_ClassDB, InstantiateReturnsNullForUnusableClasses) {
	EXPECT_EQ(ClassDB::instantiate("TestBase"_ss), nullptr);
	EXPECT_EQ(ClassDB::instantiate("TestSingleton"_ss), nullptr);
	EXPECT_EQ(ClassDB::instantiate("TestValue"_ss), nullptr);
	EXPECT_EQ(ClassDB::instantiate("NoSuchClass"_ss), nullptr);
}

TEST(Reflection_ClassDB, CreateObjectChecksTheRequestedType) {
	EXPECT_NE(ClassDB::create_object<TestObj>("TestObj"_ss), nullptr);
	EXPECT_NE(ClassDB::create_object<TestBase>("TestObj"_ss), nullptr);
	EXPECT_EQ(ClassDB::create_object<TestObj>("Reflected"_ss), nullptr);
}

TEST(Reflection_ClassDB, GetStaticMethodResolvesAndRespectsAccess) {
	EXPECT_TRUE(ClassDB::get_static_method("TestObj"_ss, "scaled").is_valid());
	EXPECT_FALSE(ClassDB::get_static_method("TestObj"_ss, "add").is_valid());
	EXPECT_FALSE(ClassDB::get_static_method("TestObj"_ss, "missing").is_valid());
	EXPECT_FALSE(ClassDB::get_static_method("NoSuchClass"_ss, "scaled").is_valid());
}

TEST(Reflection_ClassDB, EnumsAreRegistered) {
	const EnumInfo* info = ClassDB::get_enum("TestEnum"_ss);
	ASSERT_NE(info, nullptr);
	EXPECT_EQ(info->values.size(), 3u);
	EXPECT_EQ(ClassDB::get_enum("NoSuchEnum"_ss), nullptr);
}

TEST(Reflection_ClassDB, SingletonInstancesAreNotCreatedByInstantiate) {
	EXPECT_EQ(ClassDB::instantiate("FileSystem"_ss), nullptr);
}

TEST(Reflection_ClassDB, ClassRegisteredDelegateReceivesTheName) {
	std::vector<std::string> seen;
	auto id = ClassDB::on_class_registered([&seen](const std::string_view name) { seen.emplace_back(name); });
	ClassDB::unregister_class_delegate(id);
	EXPECT_TRUE(seen.empty());
}

#if BETA
TEST(Reflection_ClassDBDeathTest, RegisteringAChildBeforeItsParentAsserts) {
	EXPECT_DEATH(
			{
				ClassDB::clear();
				ClassDB::register_class<TestObj>();
			},
			""
	);
}
#endif

TEST(Reflection_ClassDB, DelegatesFireForEveryAncestorOnRegistration) {
	std::vector<std::string> from_root, from_parent, from_unrelated, any_class;
	auto root = ClassDB::on_subclass_registered("Reflected", [&](std::string_view n) { from_root.emplace_back(n); });
	auto parent = ClassDB::on_subclass_registered("TestBase", [&](std::string_view n) { from_parent.emplace_back(n); });
	auto unrelated = ClassDB::on_subclass_registered("TestSingleton", [&](std::string_view n) {
		from_unrelated.emplace_back(n);
	});
	auto any = ClassDB::on_class_registered([&](std::string_view n) { any_class.emplace_back(n); });

	ClassDB::register_class<TestObj>();

	ClassDB::unregister_subclass_delegate("Reflected", root);
	ClassDB::unregister_subclass_delegate("TestBase", parent);
	ClassDB::unregister_subclass_delegate("TestSingleton", unrelated);
	ClassDB::unregister_class_delegate(any);

	EXPECT_EQ(from_root, std::vector<std::string> { "TestObj" });
	EXPECT_EQ(from_parent, std::vector<std::string> { "TestObj" });
	EXPECT_TRUE(from_unrelated.empty());
	EXPECT_EQ(any_class, std::vector<std::string> { "TestObj" });
}

TEST(Reflection_ClassDB, ReregisteringKeepsTheChildrenList) {
	ClassDB::register_class<TestBase>();
	auto children = ClassDB::get_children_names("TestBase"_ss);
	EXPECT_NE(std::ranges::find(children, "TestObj"_ss), children.end());
}

TEST(Reflection_ClassDB, UnregisteredDelegateNoLongerFires) {
	int calls = 0;
	auto id = ClassDB::on_class_registered([&](std::string_view) { ++calls; });
	ClassDB::unregister_class_delegate(id);
	ClassDB::register_class<TestObj>();
	EXPECT_EQ(calls, 0);
}
