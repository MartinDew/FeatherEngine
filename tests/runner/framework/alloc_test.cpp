#include <gtest/gtest.h>

import std;
import feather.test_types;

// The allocator entry points are plain C symbols from the framework's alloc.h.
extern "C" {
void* feather_alloc(std::size_t size);
void feather_free(void* ptr) noexcept;
void* feather_alloc_aligned(std::size_t size, std::size_t alignment);
void feather_free_aligned(void* ptr, std::size_t alignment) noexcept;
}

TEST(Framework_Alloc, AllocAndFree) {
	void* ptr = feather_alloc(64);
	ASSERT_NE(ptr, nullptr);
	std::memset(ptr, 0xab, 64);
	feather_free(ptr);
	feather_free(nullptr);
}

TEST(Framework_Alloc, AlignedAllocationHonoursAlignment) {
	for (const size_t alignment : { 16u, 32u, 64u, 128u, 4096u }) {
		void* ptr = feather_alloc_aligned(alignment, alignment);
		ASSERT_NE(ptr, nullptr) << alignment;
		EXPECT_EQ(reinterpret_cast<uintptr_t>(ptr) % alignment, 0u) << alignment;
		feather_free_aligned(ptr, alignment);
	}
}

TEST(Framework_Alloc, AlignedAllocationRoundsSizeUp) {
	// Not a multiple of the alignment: aligned_alloc alone would reject it.
	void* ptr = feather_alloc_aligned(100, 64);
	ASSERT_NE(ptr, nullptr);
	EXPECT_EQ(reinterpret_cast<uintptr_t>(ptr) % 64, 0u);
	std::memset(ptr, 0, 100);
	feather_free_aligned(ptr, 64);
}

TEST(Framework_Alloc, OperatorNewRoundTrips) {
	auto* value = new int64_t(42);
	EXPECT_EQ(*value, 42);
	delete value;
	struct alignas(64) Wide {
		char bytes[64];
	};
	auto* wide = new Wide;
	EXPECT_EQ(reinterpret_cast<uintptr_t>(wide) % 64, 0u);
	delete wide;
	auto* array = new std::byte[1000];
	delete[] array;
}
