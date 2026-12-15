#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

// Tracks live instances so a test can see that every construction was paired with a destruction.
struct Counted {
	static inline int live = 0;
	static inline int copies = 0;
	int value = 0;

	Counted(int v = 0) : value(v) { ++live; }
	Counted(const Counted& o) : value(o.value) {
		++live;
		++copies;
	}
	Counted(Counted&& o) noexcept : value(o.value) {
		++live;
		o.value = -1;
	}
	Counted& operator=(const Counted&) = default;
	Counted& operator=(Counted&& o) noexcept {
		value = o.value;
		o.value = -1;
		return *this;
	}
	~Counted() { --live; }
	bool operator==(const Counted& o) const { return value == o.value; }
};

struct alignas(64) OverAligned {
	int value = 0;
	OverAligned(int v = 0) : value(v) {}
	bool operator==(const OverAligned& o) const { return value == o.value; }
};

class Framework_CowVectorLifetime : public testing::Test {
protected:
	void SetUp() override {
		Counted::live = 0;
		Counted::copies = 0;
	}
	void TearDown() override { EXPECT_EQ(Counted::live, 0); }
};

} // namespace

TEST(Framework_CowVector, DefaultHasNoBuffer) {
	CowVector<int> v;
	EXPECT_TRUE(v.empty());
	EXPECT_EQ(v.size(), 0u);
	EXPECT_EQ(v.capacity(), 0u);
	EXPECT_EQ(std::as_const(v).data(), nullptr);
	EXPECT_EQ(v.use_count(), 0u);
	EXPECT_FALSE(v.is_shared());
	EXPECT_TRUE(std::as_const(v).begin() == std::as_const(v).end());
}

TEST(Framework_CowVector, ConstructionForms) {
	EXPECT_EQ(CowVector<int>(3).size(), 3u);
	EXPECT_EQ(CowVector<int>(3)[2], 0);
	EXPECT_TRUE(CowVector<int>(0).empty());
	EXPECT_EQ(CowVector<int>(0).capacity(), 0u);

	CowVector<int> filled(4, 7);
	EXPECT_EQ(filled.size(), 4u);
	EXPECT_EQ(filled[3], 7);
	EXPECT_TRUE(CowVector<int>(0, 7).empty());

	CowVector<int> listed { 1, 2, 3 };
	EXPECT_EQ(listed.size(), 3u);
	EXPECT_EQ(listed.back(), 3);
	EXPECT_TRUE(CowVector<int>(std::initializer_list<int> {}).empty());

	const std::vector<int> source { 5, 6, 7 };
	CowVector<int> ranged(source.begin(), source.end());
	EXPECT_EQ(ranged.size(), 3u);
	EXPECT_EQ(ranged[0], 5);
	EXPECT_TRUE(CowVector<int>(source.begin(), source.begin()).empty());
}

TEST(Framework_CowVector, CopySharesTheBuffer) {
	CowVector<int> a { 1, 2, 3 };
	CowVector<int> b = a;
	EXPECT_TRUE(a.is_shared());
	EXPECT_TRUE(b.is_shared());
	EXPECT_EQ(a.use_count(), 2u);
	EXPECT_EQ(std::as_const(a).data(), std::as_const(b).data());
	CowVector<int> c;
	c = a;
	EXPECT_EQ(a.use_count(), 3u);
}

TEST(Framework_CowVector, ConstAccessNeverClones) {
	const CowVector<int> a { 1, 2, 3 };
	const CowVector<int> b = a;
	const int* original = a.data();
	(void)a[0];
	(void)a.at(1);
	(void)a.front();
	(void)a.back();
	(void)a.begin();
	(void)a.end();
	(void)a.cbegin();
	(void)a.cend();
	(void)a.data();
	(void)a.size();
	(void)a.capacity();
	(void)static_cast<std::span<const int>>(a);
	EXPECT_EQ(a.data(), original);
	EXPECT_EQ(b.data(), original);
	EXPECT_TRUE(a.is_shared());
}

// Every mutating accessor must detach from the sharer so the other copy keeps its values.
template <class Mutate>
static void expect_detaches(Mutate mutate) {
	CowVector<int> original { 1, 2, 3 };
	CowVector<int> copy = original;
	const int* shared_data = original.data();
	mutate(copy);
	EXPECT_EQ(original.data(), shared_data);
	EXPECT_NE(copy.data(), shared_data);
	EXPECT_FALSE(original.is_shared());
	EXPECT_EQ(original, (CowVector<int> { 1, 2, 3 }));
}

TEST(Framework_CowVector, EveryNonConstAccessorClonesWhenShared) {
	expect_detaches([](CowVector<int>& v) { v[0] = 9; });
	expect_detaches([](CowVector<int>& v) { v.at(0) = 9; });
	expect_detaches([](CowVector<int>& v) { v.front() = 9; });
	expect_detaches([](CowVector<int>& v) { v.back() = 9; });
	expect_detaches([](CowVector<int>& v) { *v.data() = 9; });
	expect_detaches([](CowVector<int>& v) { *v.begin() = 9; });
	expect_detaches([](CowVector<int>& v) { *(v.end() - 1) = 9; });
	expect_detaches([](CowVector<int>& v) { v.push_back(4); });
	expect_detaches([](CowVector<int>& v) { v.emplace_back(4); });
	expect_detaches([](CowVector<int>& v) { v.pop_back(); });
	expect_detaches([](CowVector<int>& v) { v.resize(1); });
	expect_detaches([](CowVector<int>& v) { v.resize(10, 4); });
	expect_detaches([](CowVector<int>& v) { v.reserve(100); });
}

TEST(Framework_CowVector, ShrinkToFitDetachesWhenShared) {
	CowVector<int> original;
	original.reserve(16);
	original.push_back(1);
	CowVector<int> copy = original;
	const int* shared_data = original.data();
	copy.shrink_to_fit();
	EXPECT_EQ(original.data(), shared_data);
	EXPECT_EQ(original.capacity(), 16u);
	EXPECT_EQ(copy.capacity(), 1u);
	EXPECT_EQ(copy[0], 1);
}

TEST(Framework_CowVector, ClearOnSharedLeavesTheOtherCopyIntact) {
	CowVector<int> a { 1, 2, 3 };
	CowVector<int> b = a;
	b.clear();
	EXPECT_TRUE(b.empty());
	EXPECT_EQ(a.size(), 3u);
	EXPECT_FALSE(a.is_shared());
}

TEST(Framework_CowVector, ClearOnUniqueKeepsCapacity) {
	CowVector<int> a { 1, 2, 3 };
	const size_t capacity = a.capacity();
	a.clear();
	EXPECT_TRUE(a.empty());
	EXPECT_EQ(a.capacity(), capacity);
	a.push_back(5);
	EXPECT_EQ(a[0], 5);
}

TEST(Framework_CowVector, GrowthKeepsElementsAndIsAmortized) {
	CowVector<int> v;
	size_t reallocations = 0;
	const int* last = nullptr;
	for (int i = 0; i < 1000; ++i) {
		v.push_back(i);
		if (std::as_const(v).data() != last) {
			++reallocations;
			last = std::as_const(v).data();
		}
	}
	EXPECT_EQ(v.size(), 1000u);
	EXPECT_LE(reallocations, 16u);
	for (int i = 0; i < 1000; ++i) {
		ASSERT_EQ(v[i], i);
	}
	EXPECT_GE(v.capacity(), v.size());
}

TEST(Framework_CowVector, PushBackOfAnElementOfItself) {
	CowVector<std::string> v;
	v.push_back("a string long enough to avoid the small string buffer");
	for (int i = 0; i < 40; ++i) {
		v.push_back(v[0]);
	}
	for (const auto& s : std::as_const(v)) {
		ASSERT_EQ(s, "a string long enough to avoid the small string buffer");
	}
}

TEST(Framework_CowVector, ResizeWithAnElementOfItself) {
	CowVector<std::string> v { "another string long enough to avoid the small string buffer" };
	v.resize(50, v[0]);
	EXPECT_EQ(v.size(), 50u);
	for (const auto& s : std::as_const(v)) {
		ASSERT_EQ(s, "another string long enough to avoid the small string buffer");
	}
}

TEST(Framework_CowVector, ReserveAndShrinkToFit) {
	CowVector<int> v { 1, 2, 3 };
	v.reserve(100);
	EXPECT_GE(v.capacity(), 100u);
	EXPECT_EQ(v.size(), 3u);
	EXPECT_EQ(v[2], 3);
	v.shrink_to_fit();
	EXPECT_EQ(v.capacity(), 3u);
	EXPECT_EQ(v[0], 1);

	v.clear();
	v.shrink_to_fit();
	EXPECT_EQ(v.capacity(), 0u);

	CowVector<int> empty;
	empty.shrink_to_fit();
	EXPECT_EQ(empty.capacity(), 0u);
}

TEST(Framework_CowVector, ReserveSmallerThanCapacityIsNoOp) {
	CowVector<int> v { 1, 2, 3 };
	const int* data = std::as_const(v).data();
	v.reserve(1);
	EXPECT_EQ(std::as_const(v).data(), data);
}

TEST(Framework_CowVector, ResizeGrowsWithValueAndShrinks) {
	CowVector<int> v { 1, 2 };
	v.resize(5);
	EXPECT_EQ(v, (CowVector<int> { 1, 2, 0, 0, 0 }));
	v.resize(7, 9);
	EXPECT_EQ(v, (CowVector<int> { 1, 2, 0, 0, 0, 9, 9 }));
	v.resize(2);
	EXPECT_EQ(v, (CowVector<int> { 1, 2 }));
	v.resize(2);
	EXPECT_EQ(v.size(), 2u);
	v.resize(0);
	EXPECT_TRUE(v.empty());

	CowVector<int> fresh;
	fresh.resize(3, 4);
	EXPECT_EQ(fresh, (CowVector<int> { 4, 4, 4 }));
}

TEST(Framework_CowVector, PopBack) {
	CowVector<int> v { 1, 2, 3 };
	v.pop_back();
	EXPECT_EQ(v.back(), 2);
	CowVector<int> empty;
	empty.pop_back();
	EXPECT_TRUE(empty.empty());
}

TEST(Framework_CowVector, EmplaceBackReturnsTheNewElement) {
	CowVector<std::pair<int, int>> v;
	auto& ref = v.emplace_back(1, 2);
	EXPECT_EQ(ref.second, 2);
	EXPECT_EQ(&ref, &v.back());
}

TEST(Framework_CowVector, SwapExchangesBuffers) {
	CowVector<int> a { 1 };
	CowVector<int> b { 2, 3 };
	a.swap(b);
	EXPECT_EQ(a.size(), 2u);
	EXPECT_EQ(b.size(), 1u);
	swap(a, b);
	EXPECT_EQ(a.size(), 1u);
	std::swap(a, b);
	EXPECT_EQ(a.size(), 2u);
}

TEST(Framework_CowVector, MovedFromIsEmpty) {
	CowVector<int> a { 1, 2, 3 };
	CowVector<int> b = std::move(a);
	EXPECT_TRUE(a.empty());
	EXPECT_EQ(a.size(), 0u);
	EXPECT_EQ(b.size(), 3u);
	CowVector<int> c;
	c = std::move(b);
	EXPECT_TRUE(b.empty());
	EXPECT_EQ(c.size(), 3u);
	a.push_back(1);
	EXPECT_EQ(a.size(), 1u);
}

TEST(Framework_CowVector, SelfAssignmentIsHarmless) {
	CowVector<int> a { 1, 2, 3 };
	auto& alias = a;
	a = alias;
	a = std::move(alias);
	EXPECT_EQ(a.size(), 3u);
}

TEST(Framework_CowVector, AssignInitializerList) {
	CowVector<int> v { 9, 9, 9, 9 };
	CowVector<int> other = v;
	v = { 1, 2 };
	EXPECT_EQ(v, (CowVector<int> { 1, 2 }));
	EXPECT_EQ(other.size(), 4u);
}

TEST(Framework_CowVector, AtThrowsOutOfRange) {
	CowVector<int> v { 1, 2, 3 };
	EXPECT_THROW(v.at(3), std::out_of_range);
	EXPECT_THROW(std::as_const(v).at(99), std::out_of_range);
	CowVector<int> empty;
	EXPECT_THROW(empty.at(0), std::out_of_range);
	EXPECT_EQ(v.at(2), 3);
}

TEST(Framework_CowVector, ComparisonOperators) {
	const CowVector<int> a { 1, 2, 3 };
	const CowVector<int> b { 1, 2, 3 };
	const CowVector<int> longer { 1, 2, 3, 4 };
	const CowVector<int> bigger { 1, 2, 4 };
	EXPECT_EQ(a, b);
	EXPECT_NE(a, longer);
	EXPECT_NE(a, bigger);
	EXPECT_LT(a, longer);
	EXPECT_LT(a, bigger);
	EXPECT_FALSE(a < b);
	EXPECT_FALSE(longer < a);
	EXPECT_EQ(CowVector<int> {}, CowVector<int> {});
	EXPECT_LT(CowVector<int> {}, a);
}

TEST(Framework_CowVector, ConvertsToSpan) {
	const CowVector<int> v { 4, 5, 6 };
	std::span<const int> view = v;
	EXPECT_EQ(view.size(), 3u);
	EXPECT_EQ(view[1], 5);
	const CowVector<int> empty;
	std::span<const int> none = empty;
	EXPECT_TRUE(none.empty());
}

TEST(Framework_CowVector, IteratorsAreRandomAccess) {
	CowVector<int> v { 5, 3, 1, 4 };
	static_assert(std::random_access_iterator<CowVector<int>::iterator>);
	static_assert(std::random_access_iterator<CowVector<int>::const_iterator>);
	std::sort(v.begin(), v.end());
	EXPECT_EQ(v, (CowVector<int> { 1, 3, 4, 5 }));
	EXPECT_EQ(v.end() - v.begin(), 4);
	EXPECT_EQ(*(v.begin() + 2), 4);
	auto it = v.end();
	--it;
	EXPECT_EQ(*it, 5);
	it -= 3;
	EXPECT_EQ(*it, 1);
	EXPECT_EQ(it[2], 4);
	CowVector<int>::const_iterator const_it = v.begin();
	EXPECT_EQ(*const_it, 1);
	int sum = 0;
	for (int x : std::as_const(v)) {
		sum += x;
	}
	EXPECT_EQ(sum, 13);
}

TEST(Framework_CowVector, NonConstBeginOnEmptyIsEmptyRange) {
	CowVector<int> v;
	EXPECT_TRUE(v.begin() == v.end());
	CowVector<int> shared_empty;
	CowVector<int> copy = shared_empty;
	EXPECT_TRUE(copy.begin() == copy.end());
}

TEST(Framework_CowVector, OverAlignedElements) {
	CowVector<OverAligned> v;
	for (int i = 0; i < 20; ++i) {
		v.emplace_back(i);
		ASSERT_EQ(reinterpret_cast<uintptr_t>(std::as_const(v).data()) % 64, 0u);
	}
	CowVector<OverAligned> copy = v;
	copy[0].value = 99;
	EXPECT_EQ(reinterpret_cast<uintptr_t>(std::as_const(copy).data()) % 64, 0u);
	EXPECT_EQ(v[0].value, 0);
	v.shrink_to_fit();
	EXPECT_EQ(reinterpret_cast<uintptr_t>(std::as_const(v).data()) % 64, 0u);
	EXPECT_EQ(v[19].value, 19);
}

TEST_F(Framework_CowVectorLifetime, ConstructAndDestroyBalance) {
	{
		CowVector<Counted> v;
		for (int i = 0; i < 25; ++i) {
			v.emplace_back(i);
		}
		EXPECT_EQ(Counted::live, 25);
		v.pop_back();
		EXPECT_EQ(Counted::live, 24);
		v.resize(10);
		EXPECT_EQ(Counted::live, 10);
		v.resize(30, Counted(7));
		EXPECT_EQ(Counted::live, 30);
		v.clear();
		EXPECT_EQ(Counted::live, 0);
	}
}

TEST_F(Framework_CowVectorLifetime, CopyOnWriteCopiesExactlyOnce) {
	CowVector<Counted> a;
	for (int i = 0; i < 5; ++i) {
		a.emplace_back(i);
	}
	Counted::copies = 0;
	CowVector<Counted> b = a;
	EXPECT_EQ(Counted::copies, 0);
	EXPECT_EQ(Counted::live, 5);
	b[0].value = 100;
	EXPECT_EQ(Counted::copies, 5);
	EXPECT_EQ(Counted::live, 10);
	b[1].value = 100;
	EXPECT_EQ(Counted::copies, 5);
	EXPECT_EQ(a[0].value, 0);
}

TEST_F(Framework_CowVectorLifetime, ReallocationMovesElements) {
	CowVector<Counted> v;
	for (int i = 0; i < 10; ++i) {
		v.emplace_back(i);
	}
	const int copies_before = Counted::copies;
	v.reserve(1000);
	v.shrink_to_fit();
	EXPECT_EQ(Counted::copies, copies_before);
	EXPECT_EQ(Counted::live, 10);
	for (int i = 0; i < 10; ++i) {
		EXPECT_EQ(v[i].value, i);
	}
}

TEST_F(Framework_CowVectorLifetime, SharedBufferIsDestroyedWithLastOwner) {
	CowVector<Counted> a { Counted(1), Counted(2) };
	{
		CowVector<Counted> b = a;
		EXPECT_EQ(Counted::live, 2);
	}
	EXPECT_EQ(Counted::live, 2);
	a.clear();
	EXPECT_EQ(Counted::live, 0);
}
