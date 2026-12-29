#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

// Tracks live instances so a test can see that every construction was paired with a destruction.
struct Counted {
	static inline int live = 0;
	static inline int copies = 0;
	static inline int moves = 0;
	int value = 0;

	Counted(int v = 0) : value(v) { ++live; }
	Counted(const Counted& o) : value(o.value) {
		++live;
		++copies;
	}
	Counted(Counted&& o) noexcept : value(o.value) {
		++live;
		++moves;
		o.value = -1;
	}
	Counted& operator=(const Counted&) = default;
	Counted& operator=(Counted&& o) noexcept {
		++moves;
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
		Counted::moves = 0;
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

// Every mutation must detach from the sharer so the other copy keeps its values.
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

TEST(Framework_CowVector, EveryMutationClonesWhenShared) {
	expect_detaches([](CowVector<int>& v) { v.set(0, 9); });
	expect_detaches([](CowVector<int>& v) { v.span_w()[0] = 9; });
	expect_detaches([](CowVector<int>& v) { v.data_w()[0] = 9; });
	expect_detaches([](CowVector<int>& v) { v.push_back(4); });
	expect_detaches([](CowVector<int>& v) { v.emplace_back(4); });
	expect_detaches([](CowVector<int>& v) { v.pop_back(); });
	expect_detaches([](CowVector<int>& v) { v.resize(1); });
	expect_detaches([](CowVector<int>& v) { v.resize(10, 4); });
	expect_detaches([](CowVector<int>& v) { v.reserve(100); });
}

TEST(Framework_CowVector, ReadingANonConstVectorNeverClones) {
	CowVector<int> a { 1, 2, 3 };
	CowVector<int> b = a;
	const int* original = std::as_const(a).data();
	static_assert(std::is_same_v<decltype(b[0]), const int&>);
	static_assert(std::is_same_v<decltype(b.data()), const int*>);
	(void)b[0];
	(void)b.at(1);
	(void)b.front();
	(void)b.back();
	(void)b.begin();
	(void)b.end();
	(void)b.cbegin();
	(void)b.cend();
	(void)b.rbegin();
	(void)b.rend();
	std::span<const int> direct(b);
	EXPECT_EQ(direct.data(), original);
	EXPECT_EQ(b.data(), original);
	EXPECT_TRUE(b.is_shared());
}

TEST(Framework_CowVector, SetFromAnElementOfItself) {
	CowVector<std::string> a { "first, too long for the small buffer", "second" };
	CowVector<std::string> b = a;
	b.set(1, b[0]);
	EXPECT_EQ(b[1], b[0]);
	EXPECT_EQ(a[1], "second");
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

namespace {

struct Node {
	CowVector<Node> children;
	int value = 0;
};

} // namespace

TEST(Framework_CowVector, AssignFromItsOwnElement) {
	CowVector<Node> copied { Node { { Node { {}, 2 } }, 1 } };
	copied = std::as_const(copied)[0].children;
	ASSERT_EQ(copied.size(), 1u);
	EXPECT_EQ(std::as_const(copied)[0].value, 2);

	CowVector<Node> moved { Node { { Node { {}, 3 } }, 1 } };
	moved = std::move(moved.span_w()[0].children);
	ASSERT_EQ(moved.size(), 1u);
	EXPECT_EQ(std::as_const(moved)[0].value, 3);
}

TEST_F(Framework_CowVectorLifetime, ShrinkingASharedBufferCopiesOnlyTheSurvivors) {
	CowVector<Counted> a { Counted(1), Counted(2), Counted(3) };
	CowVector<Counted> popped = a;
	CowVector<Counted> resized = a;
	Counted::copies = 0;
	popped.pop_back();
	EXPECT_EQ(Counted::copies, 2);
	resized.resize(1, Counted());
	EXPECT_EQ(Counted::copies, 3);
	EXPECT_EQ(a.size(), 3u);
}

// The call that produces the iterator finishes before begin() is read.
static ptrdiff_t offset_in(auto& v, auto it) {
	return it - v.begin();
}

// Runs an edit on a std::vector and on a CowVector that is unique, unique with spare room, and shared.
template <class Edit>
static void expect_matches_vector(Edit edit) {
	const std::vector<std::string> initial {
		"first element, too long for the small buffer", "b", "c", "b", "last element, also a long one"
	};
	std::vector<std::string> expected = initial;
	const auto expected_index = edit(expected);
	for (int state = 0; state < 3; ++state) {
		CowVector<std::string> actual(initial.begin(), initial.end());
		if (state == 1) {
			actual.reserve(64);
		}
		CowVector<std::string> other;
		if (state == 2) {
			other = actual;
		}
		EXPECT_EQ(edit(actual), expected_index) << "state " << state;
		EXPECT_TRUE(std::ranges::equal(std::as_const(actual), expected)) << "state " << state;
		if (state == 2) {
			EXPECT_TRUE(std::ranges::equal(std::as_const(other), initial));
		}
	}
}

TEST(Framework_CowVector, InsertMatchesVector) {
	expect_matches_vector([](auto& v) { return offset_in(v, v.insert(v.cbegin() + 2, "x")); });
	expect_matches_vector([](auto& v) { return offset_in(v, v.insert(v.cend(), "x")); });
	expect_matches_vector([](auto& v) { return offset_in(v, v.insert(v.cbegin() + 1, 3, "y")); });
	expect_matches_vector([](auto& v) { return offset_in(v, v.insert(v.cbegin() + 1, 0, "y")); });
	expect_matches_vector([](auto& v) { return offset_in(v, v.insert(v.cbegin() + 1, { "p", "q" })); });
	expect_matches_vector([](auto& v) { return offset_in(v, v.emplace(v.cbegin() + 3, 40, 'z')); });
}

TEST(Framework_CowVector, InsertOfItsOwnElements) {
	expect_matches_vector([](auto& v) { return offset_in(v, v.insert(v.cbegin(), std::as_const(v)[0])); });
	expect_matches_vector([](auto& v) { return offset_in(v, v.insert(v.cbegin(), 4, std::as_const(v)[4])); });

	CowVector<std::string> v { "a string that is too long for the small buffer", "b" };
	v.reserve(16);
	v.insert_range(v.cbegin() + 1, std::as_const(v));
	v.append_range(std::as_const(v));
	const CowVector<std::string> once { std::as_const(v)[0], std::as_const(v)[0], "b", "b" };
	ASSERT_EQ(v.size(), 8u);
	EXPECT_TRUE(std::equal(once.begin(), once.end(), std::as_const(v).begin()));
}

TEST(Framework_CowVector, InsertFromASinglePassRange) {
	std::istringstream words("one two three");
	CowVector<std::string> v { "a", "b" };
	v.insert(v.cbegin() + 1, std::istream_iterator<std::string>(words), std::istream_iterator<std::string>());
	EXPECT_EQ(v, (CowVector<std::string> { "a", "one", "two", "three", "b" }));
}

TEST(Framework_CowVector, EraseMatchesVector) {
	expect_matches_vector([](auto& v) { return offset_in(v, v.erase(v.cbegin())); });
	expect_matches_vector([](auto& v) { return offset_in(v, v.erase(v.cbegin() + 1, v.cbegin() + 3)); });
	expect_matches_vector([](auto& v) { return offset_in(v, v.erase(v.cbegin() + 2, v.cbegin() + 2)); });
	expect_matches_vector([](auto& v) { return offset_in(v, v.erase(v.cbegin(), v.cend())); });
	expect_matches_vector([](auto& v) { return erase(v, std::string("b")); });
	expect_matches_vector([](auto& v) { return erase_if(v, [](const std::string& s) { return s.size() > 1; }); });
}

TEST(Framework_CowVector, EraseWithNoMatchStaysShared) {
	CowVector<int> a { 1, 2, 3 };
	CowVector<int> b = a;
	EXPECT_EQ(erase(b, 9), 0u);
	EXPECT_TRUE(b.is_shared());
}

TEST(Framework_CowVector, AssignReplacesTheContents) {
	CowVector<int> v { 1, 2, 3 };
	v.reserve(32);
	CowVector<int> other = v;
	v.assign(2, 7);
	EXPECT_EQ(v, (CowVector<int> { 7, 7 }));
	v.assign({ 4, 5 });
	EXPECT_EQ(v, (CowVector<int> { 4, 5 }));
	const std::vector<int> source { 8, 9, 10 };
	v.assign(source.begin(), source.end());
	EXPECT_EQ(v, (CowVector<int> { 8, 9, 10 }));
	v.assign_range(std::views::iota(0, 3));
	EXPECT_EQ(v, (CowVector<int> { 0, 1, 2 }));
	v.assign(3, std::as_const(v)[2]);
	EXPECT_EQ(v, (CowVector<int> { 2, 2, 2 }));
	EXPECT_EQ(other, (CowVector<int> { 1, 2, 3 }));
}

TEST(Framework_CowVector, ReverseContiguousAndThreeWay) {
	static_assert(std::contiguous_iterator<CowVector<int>::iterator>);
	static_assert(std::contiguous_iterator<CowVector<int>::const_iterator>);
	static_assert(std::ranges::contiguous_range<CowVector<int>>);
	CowVector<int> v { 1, 2, 3 };
	EXPECT_TRUE(std::ranges::equal(std::views::reverse(std::as_const(v)), std::array { 3, 2, 1 }));
	EXPECT_EQ(*v.rbegin(), 3);
	EXPECT_EQ(v.crend() - v.crbegin(), 3);
	EXPECT_EQ(v.end() - v.cbegin(), 3);
	EXPECT_TRUE(v.cbegin() == v.begin());
	EXPECT_TRUE((v <=> CowVector<int> { 1, 2, 4 }) == std::strong_ordering::less);
	EXPECT_GT(v, (CowVector<int> { 1, 2 }));
	const CowVector<int> constant = v;
	std::span<const int> view = constant;
	EXPECT_EQ(view.size(), 3u);
}

TEST(Framework_CowVector, DetachingCallsBesideCbeginOnASharedBuffer) {
	const CowVector<int> original { 1, 2, 3, 4 };
	CowVector<int> erased = original;
	erased.erase(erased.cbegin() + 1, erased.end());
	EXPECT_EQ(erased, (CowVector<int> { 1 }));
	CowVector<int> inserted = original;
	inserted.insert(inserted.cbegin() + 1, inserted[2]);
	EXPECT_EQ(inserted, (CowVector<int> { 1, 3, 2, 3, 4 }));
	EXPECT_EQ(original, (CowVector<int> { 1, 2, 3, 4 }));
}

TEST(Framework_CowVector, PassingAsAReadOnlySpanStaysShared) {
	CowVector<int> a { 1, 2, 3 };
	CowVector<int> b = a;
	auto size_of = [](std::span<const int> view) { return view.size(); };
	EXPECT_EQ(size_of(b), 3u);
	std::span<const int> view = b;
	EXPECT_EQ(view.data(), std::as_const(a).data());
	EXPECT_TRUE(b.is_shared());
}

TEST(Framework_CowVector, EraseIfTestsEachElementOnce) {
	CowVector<int> v { 1, 2, 3, 4, 5, 6 };
	int calls = 0;
	EXPECT_EQ(erase_if(v, [&](int) { return ++calls % 2 == 0; }), 3u);
	EXPECT_EQ(calls, 6);
	EXPECT_EQ(v, (CowVector<int> { 1, 3, 5 }));
}

TEST(Framework_CowVector, ConstructsFromSinglePassAndRanges) {
	std::istringstream words("one two");
	const CowVector<std::string> v { std::istream_iterator<std::string>(words), std::istream_iterator<std::string>() };
	EXPECT_EQ(v, (CowVector<std::string> { "one", "two" }));
	const CowVector<int> ranged(std::from_range, std::views::iota(0, 3));
	EXPECT_EQ(ranged, (CowVector<int> { 0, 1, 2 }));
}

TEST(Framework_CowVector, EmptyEditsStayShared) {
	CowVector<int> a { 1, 2, 3 };
	CowVector<int> b = a;
	const std::vector<int> nothing;
	b.append_range(nothing);
	EXPECT_EQ(b.insert(b.begin() + 1, 0, 9) - b.begin(), 1);
	EXPECT_EQ(b.erase(b.begin() + 2, b.begin() + 2) - b.begin(), 2);
	EXPECT_TRUE(b.is_shared());
	EXPECT_EQ(b, a);
}

TEST(Framework_CowVector, AssignReusesAnUnsharedBuffer) {
	CowVector<std::string> v { "a", "b", "c" };
	v.reserve(8);
	const size_t capacity = v.capacity();
	const std::string* buffer = v.data();
	v = { "d", "e" };
	EXPECT_EQ(v, (CowVector<std::string> { "d", "e" }));
	v.assign(3, v[1]);
	EXPECT_EQ(v, (CowVector<std::string> { "e", "e", "e" }));
	EXPECT_EQ(v.data(), buffer);
	EXPECT_EQ(v.capacity(), capacity);
	v.assign_range(v);
	EXPECT_EQ(v, (CowVector<std::string> { "e", "e", "e" }));
	EXPECT_EQ(v.capacity(), capacity);
}

TEST(Framework_CowVector, LeavingALargeSharedBufferAllocatesOnlyWhatIsNeeded) {
	const CowVector<int> large(1000, 7);
	auto capacity_after = [&](auto edit) {
		CowVector<int> v = large;
		edit(v);
		return v.capacity();
	};
	EXPECT_EQ(capacity_after([](auto& v) { v = { 1, 2 }; }), 2u);
	EXPECT_EQ(capacity_after([](auto& v) { v.assign(2, 7); }), 2u);
	EXPECT_EQ(capacity_after([](auto& v) { v.assign_range(std::array { 1, 2 }); }), 2u);
	EXPECT_EQ(capacity_after([](auto& v) { v.resize(2); }), 2u);
	EXPECT_EQ(capacity_after([](auto& v) { v.erase(v.begin() + 2, v.end()); }), 2u);
	EXPECT_EQ(capacity_after([](auto& v) { v.resize(0); }), 0u);
	EXPECT_EQ(capacity_after([](auto& v) { v.erase(v.begin(), v.end()); }), 0u);
	EXPECT_EQ(large, (CowVector<int>(1000, 7)));
}

TEST(Framework_CowVector, ReserveGrowsGeometrically) {
	CowVector<int> v;
	v.reserve(100);
	EXPECT_EQ(v.capacity(), 100u);
	v.reserve(101);
	EXPECT_GE(v.capacity(), 200u);
}

namespace {

struct CountedNode {
	CowVector<CountedNode> children;
	Counted counted;
};

} // namespace

TEST_F(Framework_CowVectorLifetime, BuildingAnElementFromItsOwnVector) {
	auto check = [](auto add, size_t index) {
		CowVector<CountedNode> v;
		v.reserve(8);
		v.emplace_back(CowVector<CountedNode> {}, 1);
		v.emplace_back(CowVector<CountedNode> {}, 2);
		add(v);
		ASSERT_EQ(v.size(), 3u);
		EXPECT_FALSE(v.is_shared());
		EXPECT_EQ(v[index].counted.value, 3);
		ASSERT_EQ(v[index].children.size(), 2u);
		EXPECT_EQ(v[index].children[0].counted.value, 1);
		EXPECT_EQ(v[index].children[1].counted.value, 2);
		EXPECT_EQ(v[index == 0 ? 1 : 0].counted.value, 1);
	};
	check([](auto& v) { v.emplace_back(v, 3); }, 2);
	EXPECT_EQ(Counted::live, 0);
	check([](auto& v) { v.emplace(v.end(), v, 3); }, 2);
	EXPECT_EQ(Counted::live, 0);
	check([](auto& v) { v.emplace(v.begin(), v, 3); }, 0);
	EXPECT_EQ(Counted::live, 0);
	auto append_lazily = [](auto& v) {
		v.append_range(std::views::iota(3, 4) | std::views::transform([&v](int i) { return CountedNode { v, i }; }));
	};
	check(append_lazily, 2);
}

TEST_F(Framework_CowVectorLifetime, FrontInsertMovesEachElementOnce) {
	CowVector<Counted> v;
	v.reserve(101);
	for (int i = 0; i < 100; ++i) {
		v.emplace_back(i);
	}
	Counted::moves = 0;
	v.insert(v.begin(), Counted(-5));
	EXPECT_LE(Counted::moves, 103);
	EXPECT_EQ(Counted::copies, 0);
	EXPECT_EQ(v[0].value, -5);
	EXPECT_EQ(v[1].value, 0);
	EXPECT_EQ(v[100].value, 99);
}

TEST(Framework_CowVector, EraseByAnElementOfItself) {
	CowVector<int> v { 1, 2, 1 };
	EXPECT_EQ(erase(v, v[0]), 2u);
	EXPECT_EQ(v, (CowVector<int> { 2 }));
}

TEST(Framework_CowVector, SnapshotTakenWhileInsertingKeepsItsValues) {
	CowVector<int> v { 1, 2, 3 };
	v.reserve(16);
	CowVector<int> snapshot;
	v.insert_range(v.begin(), std::views::iota(8, 10) | std::views::transform([&](int i) {
								  snapshot = v;
								  return i;
							  }));
	EXPECT_EQ(v, (CowVector<int> { 8, 9, 1, 2, 3 }));
	EXPECT_EQ(snapshot, (CowVector<int> { 1, 2, 3 }));

	struct Snapshotting {
		int value;
		Snapshotting(int number) : value(number) {}
		Snapshotting(CowVector<Snapshotting>& from, CowVector<Snapshotting>& to) : value(0) { to = from; }
	};
	CowVector<Snapshotting> source;
	source.reserve(4);
	source.emplace_back(1);
	CowVector<Snapshotting> copy;
	source.emplace_back(source, copy);
	EXPECT_FALSE(source.is_shared());
	EXPECT_EQ(source.size(), 2u);
	EXPECT_EQ(copy.size(), 1u);
}

TEST(Framework_CowVector, EraseIfKeepsThePredicateState) {
	CowVector<int> v { 1, 2, 3, 4 };
	EXPECT_EQ(erase_if(v, [n = 0](int) mutable { return n++ == 1; }), 1u);
	EXPECT_EQ(v, (CowVector<int> { 1, 3, 4 }));
}

TEST_F(Framework_CowVectorLifetime, ConstructingFromASinglePassRangeAdoptsTheBuffer) {
	std::istringstream numbers("1 2 3 4");
	auto range = std::views::istream<int>(numbers) | std::views::transform([](int i) { return Counted(i); });
	const CowVector<Counted> v(std::from_range, range);
	ASSERT_EQ(v.size(), 4u);
	EXPECT_EQ(v[3].value, 4);
	EXPECT_EQ(Counted::copies, 0);
	// Four moves in, then three while growing through capacities 1, 2 and 4.
	EXPECT_EQ(Counted::moves, 7);
}

// These sizes wrap around once the header is added, so they have to be refused in every build mode.
TEST(Framework_CowVectorDeathTest, ImpossibleSizesTerminate) {
	constexpr size_t huge = std::numeric_limits<size_t>::max();
	CowVector<int> v { 1, 2, 3 };
	EXPECT_DEATH(v.reserve(huge), "");
	EXPECT_DEATH(v.resize(huge), "");
	EXPECT_DEATH(v.insert(v.begin(), huge, 7), "");
	EXPECT_DEATH(CowVector<char>().reserve(huge), "");
	EXPECT_DEATH(CowVector<int>().reserve(CowVector<int>().max_size() + 1), "");
}

#if BETA
TEST(Framework_CowVectorDeathTest, AtOutOfRangeAsserts) {
	CowVector<int> v { 1, 2, 3 };
	EXPECT_DEATH((void)v.at(3), "");
	EXPECT_DEATH((void)std::as_const(v).at(99), "");
	CowVector<int> empty;
	EXPECT_DEATH((void)empty.at(0), "");
	EXPECT_EQ(v.at(2), 3);
}
#endif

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
	std::ranges::sort(v.span_w());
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
	copy.span_w()[0].value = 99;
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
	b.span_w()[0].value = 100;
	EXPECT_EQ(Counted::copies, 5);
	EXPECT_EQ(Counted::live, 10);
	b.span_w()[1].value = 100;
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
