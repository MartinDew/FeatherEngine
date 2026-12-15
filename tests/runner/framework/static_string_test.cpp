#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Framework_StaticString, Crc32KnownValues) {
	static_assert(crc32("") == 0);
	EXPECT_EQ(crc32(""), 0u);
	EXPECT_EQ(crc32("123456789"), 0xCBF43926u);
	EXPECT_EQ(crc32("a"), 0xE8B7BE43u);
}

TEST(Framework_StaticString, Crc32IsConstexpr) {
	constexpr uint32_t hash = crc32("123456789");
	static_assert(hash == 0xCBF43926u);
	EXPECT_EQ(hash, 0xCBF43926u);
}

TEST(Framework_StaticString, Crc32HandlesBytesAboveSevenBits) {
	// chars >= 0x80 are negative when char is signed; the table index must not depend on that.
	const std::string_view high { "\xff\x80\xc3\xa9", 4 };
	uint32_t expected = 0xffffffff;
	for (const unsigned char c : high) {
		expected ^= c;
		for (int bit = 0; bit < 8; ++bit) {
			expected = (expected >> 1) ^ (0xEDB88320u & (0u - (expected & 1u)));
		}
	}
	expected ^= 0xffffffff;
	EXPECT_EQ(crc32(high), expected);
}

TEST(Framework_StaticString, EmbeddedNulIsHashed) {
	EXPECT_NE(crc32(std::string_view("a\0b", 3)), crc32("a"));
	EXPECT_EQ("a\0b"_ss.size(), 3u);
}

TEST(Framework_StaticString, HashAndViewAgreeAcrossConstructors) {
	const StaticString from_literal = "hello";
	const StaticString from_view { std::string_view("hello") };
	const StaticString from_len { "hello world", 5 };
	const StaticString from_ss = "hello"_ss;
	EXPECT_EQ(from_literal.hash(), crc32("hello"));
	EXPECT_EQ(from_literal.hash(), from_view.hash());
	EXPECT_EQ(from_literal.hash(), from_len.hash());
	EXPECT_EQ(from_literal.hash(), from_ss.hash());
	EXPECT_EQ(from_len.str(), "hello");
	EXPECT_EQ(from_len.size(), 5u);
}

TEST(Framework_StaticString, EqualityAgainstUint32ComparesHashOnly) {
	const StaticString name = "name"_ss;
	EXPECT_TRUE(name == crc32("name"));
	EXPECT_FALSE(name == crc32("other"));
}

TEST(Framework_StaticString, EqualityAgainstStaticStringComparesHashAndView) {
	EXPECT_TRUE("abc"_ss == "abc"_ss);
	EXPECT_FALSE("abc"_ss == "abd"_ss);
	EXPECT_FALSE("abc"_ss == ""_ss);
}

TEST(Framework_StaticString, EqualityAgainstViewAndCString) {
	const StaticString name = "abc"_ss;
	EXPECT_TRUE(name == std::string_view("abc"));
	EXPECT_FALSE(name == std::string_view("abcd"));
	EXPECT_TRUE(name == "abc");
	EXPECT_FALSE(name == "ab");
}

TEST(Framework_StaticString, OrderingFollowsHashThenView) {
	const StaticString a = "alpha"_ss;
	const StaticString b = "beta"_ss;
	EXPECT_EQ(a <=> b, a.hash() <=> b.hash());
	EXPECT_EQ(a < b, a.hash() < b.hash());
	EXPECT_EQ(a <=> a, std::strong_ordering::equal);
	std::set<StaticString> ordered { a, b, a };
	EXPECT_EQ(ordered.size(), 2u);
}

TEST(Framework_StaticString, ConversionsAndAccessors) {
	const StaticString name = "hello"_ss;
	EXPECT_EQ(std::string_view(name), "hello");
	EXPECT_EQ(std::string(name), "hello");
	EXPECT_EQ(name.str(), "hello");
	EXPECT_EQ(std::string_view(name.data(), name.size()), "hello");
	EXPECT_EQ(static_cast<size_t>(name), size_t { crc32("hello") });
}

TEST(Framework_StaticString, CopyAndAssign) {
	StaticString a = "one"_ss;
	StaticString b = "two"_ss;
	b = a;
	EXPECT_EQ(a, b);
	StaticString c = std::move(b);
	EXPECT_EQ(c, "one"_ss);
}

TEST(Framework_StaticString, EmptyString) {
	const StaticString empty = ""_ss;
	EXPECT_EQ(empty.hash(), 0u);
	EXPECT_EQ(empty.size(), 0u);
	EXPECT_EQ(empty.str(), "");
}

TEST(Framework_StaticString, StdHashIsTheCrc) {
	EXPECT_EQ(std::hash<StaticString> {}("abc"_ss), size_t { crc32("abc") });
	std::unordered_set<StaticString> set { "a"_ss, "b"_ss, "a"_ss };
	EXPECT_EQ(set.size(), 2u);
}

TEST(Framework_StaticString, Formatter) {
	EXPECT_EQ(std::format("{}", "hello"_ss), "hello");
	EXPECT_EQ(std::format("[{:>7}]", "hello"_ss), "[  hello]");
}
