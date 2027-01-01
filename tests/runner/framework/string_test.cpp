#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

#include "../support/test_support.h"

namespace {

std::vector<std::string> to_std(const CowVector<String>& parts) {
	std::vector<std::string> out;
	for (const String& part : parts) {
		out.push_back(part.to_std_string());
	}
	return out;
}

using Parts = std::vector<std::string>;

} // namespace

TEST(Framework_String, IsOnePointerWide) {
	static_assert(sizeof(String) == sizeof(std::shared_ptr<char>));
	SUCCEED();
}

TEST(Framework_String, DefaultIsEmptyButNeverNull) {
	String s;
	EXPECT_TRUE(s.empty());
	EXPECT_TRUE(s.is_empty());
	EXPECT_EQ(s.size(), 0u);
	EXPECT_EQ(s.get_length(), 0u);
	EXPECT_EQ(s.capacity(), 0u);
	ASSERT_NE(s.c_str(), nullptr);
	EXPECT_EQ(s.c_str()[0], '\0');
	EXPECT_EQ(s[0], '\0');
	EXPECT_EQ(s.view(), "");
	EXPECT_TRUE(s.begin() == s.end());
}

TEST(Framework_String, SizeExcludesTheTerminator) {
	String s = "hello";
	EXPECT_EQ(s.size(), 5u);
	EXPECT_EQ(s.get_length(), 5u);
	EXPECT_EQ(s[5], '\0');
	EXPECT_EQ(std::strlen(s.c_str()), 5u);
	EXPECT_EQ(s.view(), "hello");
	EXPECT_EQ(s.data(), s.c_str());
}

TEST(Framework_String, ConstructionForms) {
	EXPECT_EQ(String("abc").view(), "abc");
	EXPECT_EQ(String("abcdef", 3).view(), "abc");
	EXPECT_EQ(String(std::string_view("xy")).view(), "xy");
	EXPECT_EQ(String(std::string("std")).view(), "std");
	EXPECT_EQ(String("static"_ss).view(), "static");
	EXPECT_TRUE(String("").empty());
	EXPECT_TRUE(String(std::string_view()).empty());
	EXPECT_EQ(String("a\0b", 3).size(), 3u);
	EXPECT_EQ(String("a\0b", 3)[1], '\0');
}

TEST(Framework_String, ConversionsToStdTypes) {
	String s = "text";
	std::string_view view = s;
	EXPECT_EQ(view, "text");
	EXPECT_EQ(s.to_std_string(), "text");
}

TEST(Framework_String, SetWritesACharacter) {
	String s = "abc";
	s.set(1, 'X');
	EXPECT_EQ(s.view(), "aXc");
	EXPECT_EQ(s.size(), 3u);
}

#if BETA
TEST(Framework_StringDeathTest, SetOutOfRangeAsserts) {
	String s = "abc";
	EXPECT_DEATH(s.set(3, 'x'), "Assertion failed");
	String empty;
	EXPECT_DEATH(empty.set(0, 'x'), "Assertion failed");
}
#endif

TEST(Framework_String, AppendGrowsAndKeepsTheTerminator) {
	String s;
	s.append("foo");
	s.append("");
	s.append("bar");
	EXPECT_EQ(s.view(), "foobar");
	EXPECT_EQ(s.size(), 6u);
	EXPECT_EQ(s[6], '\0');
	EXPECT_EQ(std::strlen(s.c_str()), 6u);
	s += "!";
	s += '?';
	EXPECT_EQ(s.view(), "foobar!?");
}

TEST(Framework_String, AppendReturnsSelf) {
	String s;
	EXPECT_EQ(&s.append("a").append("b"), &s);
	EXPECT_EQ(s.view(), "ab");
}

TEST(Framework_String, AppendOfAViewIntoItself) {
	String s = "a rather long string that will force reallocation when it grows";
	const std::string original = s.to_std_string();
	s.append(s.view());
	EXPECT_EQ(s.to_std_string(), original + original);
	s.append(std::string_view(s.c_str() + 2, 5));
	EXPECT_EQ(s.to_std_string(), original + original + original.substr(2, 5));
}

TEST(Framework_String, AppendOfAViewIntoItselfWhileShared) {
	String s = "shared content";
	String copy = s;
	s.append(std::string_view(s.c_str(), 6));
	EXPECT_EQ(
			s.view(),
			"shared content"
			"shared"
	);
	EXPECT_EQ(copy.view(), "shared content");
}

TEST(Framework_String, PushBack) {
	String s;
	s.push_back('a');
	s.push_back('b');
	EXPECT_EQ(s.view(), "ab");
	EXPECT_EQ(s[2], '\0');
	for (int i = 0; i < 100; ++i) {
		s.push_back('z');
	}
	EXPECT_EQ(s.size(), 102u);
	EXPECT_EQ(std::strlen(s.c_str()), 102u);
}

TEST(Framework_String, ReserveDoesNotChangeContent) {
	String s = "abc";
	s.reserve(100);
	EXPECT_GE(s.capacity(), 100u);
	EXPECT_EQ(s.view(), "abc");
	EXPECT_EQ(s[3], '\0');
	String empty;
	empty.reserve(10);
	EXPECT_TRUE(empty.empty());
	EXPECT_EQ(empty.c_str()[0], '\0');
	empty.append("x");
	EXPECT_EQ(empty.view(), "x");
}

TEST(Framework_String, ResizeTruncatesAndPads) {
	String s = "hello";
	s.resize(3);
	EXPECT_EQ(s.view(), "hel");
	EXPECT_EQ(s[3], '\0');
	s.resize(5, '.');
	EXPECT_EQ(s.view(), "hel..");
	EXPECT_EQ(s[5], '\0');
	s.resize(7);
	EXPECT_EQ(s.size(), 7u);
	EXPECT_EQ(s[5], '\0');
	s.resize(5);
	EXPECT_EQ(s.view(), "hel..");
	s.resize(0);
	EXPECT_TRUE(s.empty());
	EXPECT_EQ(s.c_str()[0], '\0');
	s.resize(2, 'q');
	EXPECT_EQ(s.view(), "qq");
}

TEST(Framework_String, ResizeToSameSizeKeepsTheTerminator) {
	String s = "abc";
	s.resize(3);
	EXPECT_EQ(s.view(), "abc");
	EXPECT_EQ(s[3], '\0');
}

TEST(Framework_String, ClearEmpties) {
	String s = "abc";
	s.clear();
	EXPECT_TRUE(s.empty());
	EXPECT_EQ(s.c_str()[0], '\0');
	s.append("again");
	EXPECT_EQ(s.view(), "again");
}

TEST(Framework_String, Find) {
	const String s = "abcabc";
	EXPECT_EQ(s.find("bc"), 1u);
	EXPECT_EQ(s.find("bc", 2), 4u);
	EXPECT_EQ(s.find("zz"), test_npos);
	EXPECT_EQ(s.rfind("bc"), 4u);
	EXPECT_EQ(s.rfind("bc", 3), 1u);
	EXPECT_EQ(s.find(""), 0u);
	EXPECT_TRUE(s.contains("ca"));
	EXPECT_FALSE(s.contains("cb"));
	EXPECT_TRUE(s.starts_with("abc"));
	EXPECT_FALSE(s.starts_with("bc"));
	EXPECT_TRUE(s.ends_with("abc"));
	EXPECT_TRUE(s.starts_with(""));
	EXPECT_EQ(String().find("a"), test_npos);
}

TEST(Framework_String, SubstrEdgeCases) {
	const String s = "hello";
	EXPECT_EQ(s.substr(0).view(), "hello");
	EXPECT_EQ(s.substr(1, 3).view(), "ell");
	EXPECT_EQ(s.substr(3, 100).view(), "lo");
	EXPECT_EQ(s.substr(4).view(), "o");
	EXPECT_TRUE(s.substr(5).empty());
	EXPECT_TRUE(s.substr(6).empty());
	EXPECT_TRUE(s.substr(100, 2).empty());
	EXPECT_TRUE(s.substr(2, 0).empty());
	EXPECT_TRUE(String().substr(0).empty());
	EXPECT_EQ(s.substr(1, 2)[2], '\0');
}

TEST(Framework_String, SplitBasics) {
	EXPECT_EQ(to_std(String("a,b,c").split(",")), (Parts { "a", "b", "c" }));
	EXPECT_EQ(to_std(String("a,,b").split(",")), (Parts { "a", "", "b" }));
	EXPECT_EQ(to_std(String("a,,b").split(",", false)), (Parts { "a", "b" }));
	EXPECT_EQ(to_std(String(",a,").split(",")), (Parts { "", "a", "" }));
	EXPECT_EQ(to_std(String(",a,").split(",", false)), (Parts { "a" }));
	EXPECT_EQ(to_std(String("a--b--c").split("--")), (Parts { "a", "b", "c" }));
	EXPECT_EQ(to_std(String("abc").split(",")), (Parts { "abc" }));
}

TEST(Framework_String, SplitOfEmptyString) {
	EXPECT_EQ(to_std(String().split(",")), (Parts { "" }));
	EXPECT_TRUE(String().split(",", false).empty());
	EXPECT_EQ(to_std(String(",").split(",")), (Parts { "", "" }));
	EXPECT_TRUE(String(",").split(",", false).empty());
}

TEST(Framework_String, SplitWithEmptyDelimiterReturnsWhole) {
	EXPECT_EQ(to_std(String("abc").split("")), (Parts { "abc" }));
	EXPECT_EQ(to_std(String("abc").split("", false)), (Parts { "abc" }));
	EXPECT_EQ(to_std(String().split("")), (Parts { "" }));
	EXPECT_TRUE(String().split("", false).empty());
}

TEST(Framework_String, SplitOverlappingDelimiterTakesLeftmost) {
	EXPECT_EQ(to_std(String("aaaa").split("aa")), (Parts { "", "", "" }));
}

TEST(Framework_String, Join) {
	CowVector<String> parts { "a", "b", "c" };
	EXPECT_EQ(String::join(parts, ", ").view(), "a, b, c");
	EXPECT_EQ(String::join(parts, "").view(), "abc");
	EXPECT_EQ(String::join(CowVector<String> { "only" }, "--").view(), "only");
	EXPECT_TRUE(String::join(CowVector<String> {}, ",").empty());
	EXPECT_EQ(String::join(CowVector<String> { "", "" }, "/").view(), "/");
}

TEST(Framework_String, SplitThenJoinRoundTrips) {
	const String text = "one two  three";
	EXPECT_EQ(String::join(text.split(" "), " ").view(), text.view());
}

TEST(Framework_String, Strip) {
	EXPECT_EQ(String("  \t\nab c \r\f\v").strip_edges().view(), "ab c");
	EXPECT_EQ(String("  ab  ").lstrip().view(), "ab  ");
	EXPECT_EQ(String("  ab  ").rstrip().view(), "  ab");
	EXPECT_TRUE(String("   ").strip_edges().empty());
	EXPECT_TRUE(String("   ").lstrip().empty());
	EXPECT_TRUE(String("   ").rstrip().empty());
	EXPECT_TRUE(String().strip_edges().empty());
	EXPECT_EQ(String("ab").strip_edges().view(), "ab");
	EXPECT_EQ(String("a b").strip_edges().view(), "a b");
}

TEST(Framework_String, StripOfNothingToStripSharesTheBuffer) {
	const String s = "clean";
	EXPECT_TRUE(s.lstrip().is_shared());
	EXPECT_TRUE(s.rstrip().is_shared());
}

TEST(Framework_String, Replace) {
	EXPECT_EQ(String("a-b-c").replace("-", "+").view(), "a+b+c");
	EXPECT_EQ(String("aaa").replace("a", "bb").view(), "bbbbbb");
	EXPECT_EQ(String("aaa").replace("aa", "b").view(), "ba");
	EXPECT_EQ(String("abc").replace("b", "").view(), "ac");
	EXPECT_EQ(String("abc").replace("zz", "y").view(), "abc");
	EXPECT_EQ(String().replace("a", "b").view(), "");
	EXPECT_EQ(String("abc").replace("abc", "x").view(), "x");
}

TEST(Framework_String, ReplaceWithEmptyFromIsUnchanged) {
	const String s = "abc";
	const String result = s.replace("", "x");
	EXPECT_EQ(result.view(), "abc");
	EXPECT_TRUE(result.is_shared());
}

TEST(Framework_String, ReplaceWhereTheReplacementContainsThePattern) {
	EXPECT_EQ(String("ab").replace("a", "aa").view(), "aab");
}

TEST(Framework_String, AsciiCaseConversion) {
	EXPECT_EQ(String("Hello, World 123").to_lower().view(), "hello, world 123");
	EXPECT_EQ(String("Hello, World 123").to_upper().view(), "HELLO, WORLD 123");
	EXPECT_EQ(String("\xc3\xa9").to_upper().view(), "\xc3\xa9");
	EXPECT_EQ(String("@[`{").to_lower().view(), "@[`{");
	EXPECT_EQ(String("@[`{").to_upper().view(), "@[`{");
	EXPECT_TRUE(String().to_lower().empty());
	EXPECT_EQ(String("ABC").to_lower()[3], '\0');
}

TEST(Framework_String, CaseConversionLeavesTheSourceUntouched) {
	const String original = "MiXed";
	const String lowered = original.to_lower();
	EXPECT_EQ(original.view(), "MiXed");
	EXPECT_EQ(lowered.view(), "mixed");
}

TEST(Framework_String, CaseInsensitiveCompare) {
	EXPECT_EQ(String("abc").casecmp_to("ABC"), 0);
	EXPECT_LT(String("abc").casecmp_to("ABD"), 0);
	EXPECT_GT(String("abd").casecmp_to("ABC"), 0);
	EXPECT_LT(String("ab").casecmp_to("ABC"), 0);
	EXPECT_GT(String("abc").casecmp_to("AB"), 0);
	EXPECT_EQ(String().casecmp_to(""), 0);
	EXPECT_LT(String().casecmp_to("a"), 0);
	EXPECT_GT(String("a").casecmp_to(""), 0);
	EXPECT_LT(String("a").casecmp_to("\xc3"), 0);
}

TEST(Framework_String, Format) {
	EXPECT_EQ(String::format("{}-{}", 1, "two").view(), "1-two");
	EXPECT_EQ(String::format("{:05.1f}", 3.14159).view(), "003.1");
	EXPECT_EQ(String::format("plain").view(), "plain");
	const String arg = "str";
	EXPECT_EQ(String::format("[{}]", arg).view(), "[str]");
}

TEST(Framework_String, Concatenation) {
	const String a = "foo";
	const String b = "bar";
	EXPECT_EQ((a + b).view(), "foobar");
	EXPECT_EQ((a + "baz").view(), "foobaz");
	EXPECT_EQ((a + std::string_view("!")).view(), "foo!");
	EXPECT_EQ((std::string_view("<") + a).view(), "<foo");
	EXPECT_EQ((String() + String()).view(), "");
	EXPECT_EQ((a + b)[6], '\0');
}

TEST(Framework_String, Comparison) {
	const String a = "abc";
	EXPECT_TRUE(a == String("abc"));
	EXPECT_TRUE(a == "abc");
	EXPECT_TRUE(a == std::string_view("abc"));
	EXPECT_TRUE(a == std::string("abc"));
	EXPECT_TRUE(a != "abd");
	EXPECT_TRUE(a < "abd");
	EXPECT_TRUE(a > "ab");
	EXPECT_TRUE(String() == "");
	EXPECT_EQ(a <=> String("abc"), std::strong_ordering::equal);
	EXPECT_TRUE(String("a") < String("b"));
}

TEST(Framework_String, HashAndFormatter) {
	EXPECT_EQ(std::hash<String> {}("abc"), std::hash<std::string_view> {}("abc"));
	std::unordered_set<String> set { "a", "b", "a" };
	EXPECT_EQ(set.size(), 2u);
	EXPECT_EQ(std::format("<{}>", String("fmt")), "<fmt>");
	EXPECT_EQ(std::format("[{:>5}]", String("ab")), "[   ab]");
}

TEST(Framework_String, IterationCoversTheChars) {
	const String s = "abc";
	std::string collected;
	for (char c : s) {
		collected += c;
	}
	EXPECT_EQ(collected, "abc");
}

TEST(Framework_String, SwapExchangesContent) {
	String a = "one";
	String b = "two";
	a.swap(b);
	EXPECT_EQ(a.view(), "two");
	swap(a, b);
	EXPECT_EQ(a.view(), "one");
}

TEST(Framework_String, CopiesShareUntilWritten) {
	String a = "shared";
	String b = a;
	EXPECT_TRUE(a.is_shared());
	EXPECT_TRUE(b.is_shared());
	EXPECT_EQ(a.c_str(), b.c_str());
}

TEST(Framework_String, ReadsNeverUnshare) {
	String a = "shared";
	const String b = a;
	(void)a.c_str();
	(void)a[0];
	(void)a.view();
	(void)a.find("h");
	(void)a.substr(1);
	(void)a.to_lower();
	(void)a.split("a");
	for (char c : a) {
		(void)c;
	}
	EXPECT_TRUE(a.is_shared());
	EXPECT_EQ(a.c_str(), b.c_str());
}

TEST(Framework_String, WritesUnshareAndLeaveTheOtherCopyAlone) {
	const String original = "abcdef";
	auto check = [&](auto mutate) {
		String copy = original;
		mutate(copy);
		EXPECT_NE(copy.c_str(), original.c_str());
		EXPECT_EQ(original.view(), "abcdef");
		EXPECT_FALSE(original.is_shared());
	};
	check([](String& s) { s.set(0, 'X'); });
	check([](String& s) { s.append("g"); });
	check([](String& s) { s += 'g'; });
	check([](String& s) { s.push_back('g'); });
	check([](String& s) { s.resize(2); });
	check([](String& s) { s.resize(10, 'x'); });
	check([](String& s) { s.reserve(500); });
}

TEST(Framework_String, ClearOnSharedLeavesTheOtherCopyAlone) {
	String a = "keep";
	String b = a;
	b.clear();
	EXPECT_EQ(a.view(), "keep");
	EXPECT_TRUE(b.empty());
}

TEST(Framework_String, EditingASharedStringAllocatesOneFittingBuffer) {
	const String original(std::string(100, 'a'));
	String appended = original;
	appended.append("bc");
	EXPECT_EQ(appended.view(), std::string(100, 'a') + "bc");
	EXPECT_EQ(appended.c_str()[102], '\0');

	String grown = original;
	grown.resize(103, 'z');
	EXPECT_EQ(grown.view(), std::string(100, 'a') + "zzz");
	EXPECT_EQ(grown.c_str()[103], '\0');

	String shrunk = original;
	shrunk.resize(3);
	EXPECT_EQ(shrunk.view(), "aaa");
	EXPECT_EQ(shrunk.c_str()[3], '\0');
	EXPECT_EQ(shrunk.capacity(), 3u);
	EXPECT_EQ(original.view(), std::string(100, 'a'));
}

TEST(Framework_String, ResizeToTheSameSizeStaysShared) {
	const String original = "shared";
	String copy = original;
	copy.resize(copy.size());
	EXPECT_TRUE(original.is_shared());
	EXPECT_EQ(copy.view(), "shared");
}

TEST(Framework_String, IsPath) {
	for (const char* path : { "res://a.png", "res://", "dir/a", "dir\\a", "/", "C:\\a", ".", ".." }) {
		EXPECT_TRUE(String(path).is_path()) << path;
	}
	for (const char* text : { "", "hello", "a.png", ".hidden", "C:", "..." }) {
		EXPECT_FALSE(String(text).is_path()) << text;
	}
}

TEST(Framework_String, IsAbsolutePath) {
	for (const char* path : { "/a", "res://a", "user://", "C:/a", "C:\\a", "\\\\host\\share" }) {
		EXPECT_TRUE(String(path).is_absolute_path()) << path;
	}
	for (const char* path : { "", "a", "a/b", "./a", "C:", "C:a", "a/res://b" }) {
		EXPECT_FALSE(String(path).is_absolute_path()) << path;
	}
}

TEST(Framework_String, GetFileAndBaseDir) {
	const auto check = [](const char* path, std::string_view dir, std::string_view file) {
		EXPECT_EQ(String(path).get_base_dir(), dir) << path;
		EXPECT_EQ(String(path).get_file(), file) << path;
	};
	check("", "", "");
	check("a", "", "a");
	check("a/b.txt", "a", "b.txt");
	check("a\\b", "a", "b");
	check("a//b", "a", "b");
	check("a/b/", "a/b", "");
	check("/a", "/", "a");
	check("/", "/", "");
	check("res://a", "res://", "a");
	check("res://a/b", "res://a", "b");
	check("res://", "res://", "");
	check("C:/a", "C:/", "a");
	check("//host/share", "//host/share", "");
	check("//host/share/a", "//host/share/", "a");
}

TEST(Framework_String, ExtensionAndBasename) {
	const auto check = [](const char* path, std::string_view basename, std::string_view extension) {
		EXPECT_EQ(String(path).get_basename(), basename) << path;
		EXPECT_EQ(String(path).get_extension(), extension) << path;
	};
	check("a.png", "a", "png");
	check("res://d/a.tar.gz", "res://d/a.tar", "gz");
	check("a.import", "a", "import");
	check("d.x/a", "d.x/a", "");
	check(".hidden", ".hidden", "");
	check("d/.hidden.txt", "d/.hidden", "txt");
	check("a.", "a", "");
	check("..", "..", "");
	check("", "", "");
}

TEST(Framework_String, PathJoin) {
	EXPECT_EQ(String("a").path_join("b"), "a/b");
	EXPECT_EQ(String("a//").path_join("//b"), "a/b");
	EXPECT_EQ(String("/").path_join("b"), "/b");
	EXPECT_EQ(String("res://").path_join("b"), "res://b");
	EXPECT_EQ(String("res://a/").path_join("b/c"), "res://a/b/c");
	EXPECT_EQ(String("").path_join("b"), "b");
	EXPECT_EQ(String("a").path_join(""), "a");
	EXPECT_EQ(String("C:").path_join("a"), "C:a");
	EXPECT_EQ(String("//host/share").path_join("a"), "//host/share/a");
}

TEST(Framework_String, SimplifyPath) {
	const auto check = [](const char* path, std::string_view expected) {
		EXPECT_EQ(String(path).simplify_path(), expected) << path;
	};
	check("", "");
	check("a//./b/", "a/b");
	check("a\\b\\..\\c", "a/c");
	check("a/..", ".");
	check("../../a", "../../a");
	check("a/../../b", "../b");
	check("/../a", "/a");
	check("res://../a/./b", "res://a/b");
	check("res://", "res://");
	check("C:\\a\\..", "C:/");
	check("dossier/é/../ü", "dossier/ü");
	check("C:../x", "C:../x");
	check("C:a/..", "C:");
	check("//host/share/..", "//host/share/");
	check("//host/share/../a", "//host/share/a");
	check("///a", "/a");
}

TEST(Framework_String, ConvertsImplicitlyToStdString) {
	const String text = "dir/file.txt";
	const std::string native = text;
	EXPECT_EQ(native, "dir/file.txt");
}
