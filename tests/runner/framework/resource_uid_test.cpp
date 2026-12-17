#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Framework_ResourceUID, DefaultIsInvalid) {
	EXPECT_FALSE(ResourceUID {}.is_valid());
	EXPECT_EQ(ResourceUID {}, ResourceUID::invalid());
}

TEST(Framework_ResourceUID, InvalidIsUsableAtCompileTime) {
	constexpr ResourceUID invalid = ResourceUID::invalid();
	static_assert(invalid.id == 0);
	EXPECT_EQ(invalid.id, 0u);
}

TEST(Framework_ResourceUID, NonZeroIdIsValid) {
	EXPECT_TRUE(ResourceUID { 1 }.is_valid());
	EXPECT_TRUE(ResourceUID { std::numeric_limits<size_t>::max() }.is_valid());
}

TEST(Framework_ResourceUID, ComparisonAndHash) {
	EXPECT_EQ(ResourceUID { 3 }, ResourceUID { 3 });
	EXPECT_NE(ResourceUID { 3 }, ResourceUID { 4 });
	EXPECT_LT(ResourceUID { 3 }, ResourceUID { 4 });
	EXPECT_EQ(std::hash<ResourceUID> {}(ResourceUID { 9 }), 9u);
	std::unordered_set<ResourceUID> set { ResourceUID { 1 }, ResourceUID { 2 }, ResourceUID { 1 } };
	EXPECT_EQ(set.size(), 2u);
}
