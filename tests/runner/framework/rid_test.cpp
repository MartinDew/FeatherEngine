#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Framework_RID, DefaultIsInvalid) {
	EXPECT_FALSE(RID {}.is_valid());
	EXPECT_EQ(RID {}, RID::invalid());
}

TEST(Framework_RID, InvalidIsUsableAtCompileTime) {
	constexpr RID invalid = RID::invalid();
	static_assert(invalid.id == 0);
	EXPECT_EQ(invalid.id, 0u);
}

TEST(Framework_RID, NonZeroIdIsValid) {
	EXPECT_TRUE(RID { 1 }.is_valid());
	EXPECT_TRUE(RID { std::numeric_limits<size_t>::max() }.is_valid());
}

TEST(Framework_RID, ComparisonAndHash) {
	EXPECT_EQ(RID { 3 }, RID { 3 });
	EXPECT_NE(RID { 3 }, RID { 4 });
	EXPECT_LT(RID { 3 }, RID { 4 });
	EXPECT_EQ(std::hash<RID> {}(RID { 9 }), 9u);
	std::unordered_set<RID> set { RID { 1 }, RID { 2 }, RID { 1 } };
	EXPECT_EQ(set.size(), 2u);
}
