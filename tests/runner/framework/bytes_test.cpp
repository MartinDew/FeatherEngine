#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {
struct Pod {
	int32_t a;
	int32_t b;
};
} // namespace

TEST(Framework_Bytes, ObjectViewIsItsStorage) {
	Pod pod { 0x01020304, 0x05060708 };
	auto bytes = to_bytes(pod);
	static_assert(decltype(bytes)::extent == sizeof(Pod));
	EXPECT_EQ(bytes.size(), sizeof(Pod));
	EXPECT_EQ(static_cast<const void*>(bytes.data()), static_cast<const void*>(&pod));
}

TEST(Framework_Bytes, MutableViewWritesThrough) {
	int32_t value = 0;
	to_bytes(value)[0] = std::byte { 0x7f };
	EXPECT_EQ(value & 0xff, 0x7f);
}

TEST(Framework_Bytes, ConstViewIsReadOnly) {
	const int32_t value = 5;
	static_assert(std::is_const_v<std::remove_reference_t<decltype(to_bytes(value)[0])>>);
	EXPECT_EQ(to_bytes(value).size(), 4u);
}

TEST(Framework_Bytes, PointerOverloads) {
	int32_t value = 1;
	const int32_t* const_ptr = &value;
	EXPECT_EQ(to_bytes(&value).size(), sizeof(value));
	EXPECT_EQ(to_bytes(const_ptr).size(), sizeof(value));
	int32_t* null_ptr = nullptr;
	EXPECT_TRUE(to_bytes(null_ptr).empty());
	const int32_t* null_const = nullptr;
	EXPECT_TRUE(to_bytes(null_const).empty());
}

TEST(Framework_Bytes, ArrayOverloads) {
	uint16_t values[3] = { 1, 2, 3 };
	const uint16_t constants[2] = { 1, 2 };
	EXPECT_EQ(to_bytes(values).size(), 6u);
	EXPECT_EQ(to_bytes(constants).size(), 4u);
}

TEST(Framework_Bytes, ByteArrayIsACowVector) {
	ByteArray bytes { std::byte { 1 }, std::byte { 2 } };
	ByteArray copy = bytes;
	EXPECT_TRUE(bytes.is_shared());
	copy.set(0, std::byte { 9 });
	EXPECT_EQ(bytes[0], std::byte { 1 });
}
