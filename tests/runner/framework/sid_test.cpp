#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Framework_SID, DefaultIsInvalid) {
	EXPECT_FALSE(SID {}.is_valid());
	EXPECT_EQ(SID {}, SID::invalid());
}

TEST(Framework_SID, InvalidIsUsableAtCompileTime) {
	constexpr SID invalid = SID::invalid();
	static_assert(invalid.id == 0);
	EXPECT_EQ(invalid.id, 0u);
}

TEST(Framework_SID, NonZeroIdIsValid) {
	EXPECT_TRUE(SID { 1 }.is_valid());
	EXPECT_TRUE(SID { std::numeric_limits<size_t>::max() }.is_valid());
}

TEST(Framework_SID, ComparisonAndHash) {
	EXPECT_EQ(SID { 3 }, SID { 3 });
	EXPECT_NE(SID { 3 }, SID { 4 });
	EXPECT_LT(SID { 3 }, SID { 4 });
	EXPECT_EQ(std::hash<SID> {}(SID { 9 }), 9u);
	std::unordered_set<SID> set { SID { 1 }, SID { 2 }, SID { 1 } };
	EXPECT_EQ(set.size(), 2u);
}
