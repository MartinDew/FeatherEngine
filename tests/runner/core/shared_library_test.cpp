#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Core_SharedLibrary, StartsUnloaded) {
	SharedLibrary lib;
	EXPECT_FALSE(lib.is_loaded());
	EXPECT_FALSE(lib.get_symbol("anything").is_valid());
	EXPECT_EQ(lib.get_typed_symbol<void (*)()>("anything"), nullptr);
	lib.unload();
}

TEST(Core_SharedLibrary, LoadFailureReportsAnError) {
	SharedLibrary lib;
	EXPECT_FALSE(lib.load("/definitely/not/a/library.so"));
	EXPECT_FALSE(lib.is_loaded());
	EXPECT_FALSE(SharedLibrary::get_last_error().empty());
}

#ifdef __linux__
TEST(Core_SharedLibrary, LoadResolveAndUnload) {
	SharedLibrary lib;
	ASSERT_TRUE(lib.load("libm.so.6"));
	EXPECT_TRUE(lib.is_loaded());

	auto cosine = lib.get_typed_symbol<double (*)(double)>("cos");
	ASSERT_NE(cosine, nullptr);
	EXPECT_DOUBLE_EQ(cosine(0.0), 1.0);

	EXPECT_TRUE(lib.get_symbol("cos").is_valid());
	EXPECT_FALSE(lib.get_symbol("no_such_symbol_xyz").is_valid());
	EXPECT_EQ(lib.get_typed_symbol<void (*)()>("no_such_symbol_xyz"), nullptr);

	lib.unload();
	EXPECT_FALSE(lib.is_loaded());
	EXPECT_FALSE(lib.get_symbol("cos").is_valid());
	lib.unload();
}

TEST(Core_SharedLibrary, LoadingAgainReplacesTheHandle) {
	SharedLibrary lib;
	ASSERT_TRUE(lib.load("libm.so.6"));
	ASSERT_TRUE(lib.load("libm.so.6"));
	EXPECT_TRUE(lib.is_loaded());
	EXPECT_FALSE(lib.load("/no/such/library.so"));
	EXPECT_FALSE(lib.is_loaded());
}
#endif
