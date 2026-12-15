#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Reflection_ClassDB, RegistersTestTypes) {
	EXPECT_TRUE(ClassDB::get_class_info("TestObj"_ss) != nullptr);
	EXPECT_TRUE(ClassDB::has_parent("TestObj"_ss, "TestBase"_ss));
}
