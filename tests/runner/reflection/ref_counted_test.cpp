#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

class RefCounted_Fixture : public testing::Test {
protected:
	int destroyed_before = 0;
	void SetUp() override { destroyed_before = TestCounted::destroyed_count(); }
	int destroyed() const { return TestCounted::destroyed_count() - destroyed_before; }
};

using Events = std::vector<std::string>;

// Records its hooks and its destructor, in order.
class HookedCounted : public RefCounted {
	Events& _events;

protected:
	void _post_create() override { _events.push_back("post create"); }
	void _before_destroy() override { _events.push_back("before destroy"); }

public:
	explicit HookedCounted(Events& events) : _events { events } {}
	~HookedCounted() override { _events.push_back("destroyed"); }
};

} // namespace

TEST_F(RefCounted_Fixture, LastRefFreesTheObject) {
	auto first = make_ref<TestCounted>();
	EXPECT_EQ(first->get_reference_count(), 1u);
	{
		Ref<TestCounted> second = first;
		EXPECT_EQ(first->get_reference_count(), 2u);
		EXPECT_EQ(first, second);
	}
	EXPECT_EQ(destroyed(), 0);
	first.reset();
	EXPECT_EQ(destroyed(), 1);
	EXPECT_FALSE(first);
}

TEST_F(RefCounted_Fixture, HooksRunOnTheFirstAndLastReferenceOnly) {
	Events events;
	auto first = make_ref<HookedCounted>(events);
	EXPECT_EQ(events, (Events { "post create" }));
	{
		Ref<HookedCounted> second = first;
	}
	EXPECT_EQ(events, (Events { "post create" }));
	first.reset();
	EXPECT_EQ(events, (Events { "post create", "before destroy", "destroyed" }));
}

TEST_F(RefCounted_Fixture, HooksNeverRunForAnObjectNoRefHolds) {
	Events events;
	{
		HookedCounted on_stack { events };
	}
	EXPECT_EQ(events, (Events { "destroyed" }));
}

TEST_F(RefCounted_Fixture, MovingARefKeepsTheCount) {
	auto first = make_ref<TestCounted>();
	Ref<TestCounted> second = std::move(first);
	EXPECT_FALSE(first);
	EXPECT_EQ(second->get_reference_count(), 1u);
	second = nullptr;
	EXPECT_EQ(destroyed(), 1);
}

TEST_F(RefCounted_Fixture, AssigningARefItsOwnObjectKeepsItAlive) {
	auto ref = make_ref<TestCounted>();
	const Ref<TestCounted>& alias = ref;
	ref = alias;
	EXPECT_EQ(destroyed(), 0);
	EXPECT_EQ(ref->get_reference_count(), 1u);
}

TEST_F(RefCounted_Fixture, ReassigningReleasesTheOldObject) {
	auto first = make_ref<TestCounted>();
	auto second = make_ref<TestCounted>();
	first = second;
	EXPECT_EQ(destroyed(), 1);
	EXPECT_EQ(second->get_reference_count(), 2u);
}

TEST_F(RefCounted_Fixture, RefsConvertToBaseAndCastBack) {
	Ref<RefCounted> base = make_ref<TestCounted>();
	EXPECT_EQ(base->get_reference_count(), 1u);
	Ref<TestCounted> derived = base.ref_cast<TestCounted>();
	ASSERT_TRUE(derived);
	EXPECT_EQ(base->get_reference_count(), 2u);
	EXPECT_FALSE(base.ref_cast<TestCountedOther>());
	EXPECT_FALSE(Ref<RefCounted> {}.ref_cast<TestCounted>());
}

TEST_F(RefCounted_Fixture, TryReferenceFailsOnceTheCountIsZero) {
	TestCounted unowned;
	EXPECT_FALSE(unowned.try_reference());
	auto owned = make_ref<TestCounted>();
	EXPECT_TRUE(owned->try_reference());
	EXPECT_EQ(owned->get_reference_count(), 2u);
	owned->unreference();
	EXPECT_EQ(destroyed(), 0);
}

TEST_F(RefCounted_Fixture, RefsHashAndCompareByObject) {
	auto a = make_ref<TestCounted>();
	auto b = make_ref<TestCounted>();
	Ref<TestCounted> a2 = a;
	EXPECT_EQ(a, a2);
	EXPECT_NE(a, b);
	EXPECT_EQ(std::hash<Ref<TestCounted>> {}(a), std::hash<Ref<TestCounted>> {}(a2));
	EXPECT_EQ(Ref<TestCounted> {}, nullptr);
}

TEST_F(RefCounted_Fixture, ManyThreadsCopyingAndDroppingFreeTheObjectOnce) {
	auto shared = make_ref<TestCounted>();
	{
		std::vector<std::jthread> threads;
		for (int t = 0; t < 4; ++t) {
			threads.emplace_back([shared] {
				for (int i = 0; i < 1000; ++i) {
					Ref<TestCounted> copy = shared;
					Ref<TestCounted> moved = std::move(copy);
				}
			});
		}
		shared.reset();
	}
	EXPECT_EQ(destroyed(), 1);
}

TEST_F(RefCounted_Fixture, VariantKeepsAnObjectAlive) {
	auto ref = make_ref<TestCounted>();
	Variant held { ref };
	ref.reset();
	EXPECT_EQ(destroyed(), 0);
	Variant copy = held;
	held = Variant();
	EXPECT_EQ(destroyed(), 0);
	copy = Variant();
	EXPECT_EQ(destroyed(), 1);
}

TEST_F(RefCounted_Fixture, VariantGivesTheRefBack) {
	auto ref = make_ref<TestCounted>();
	const Variant held { ref };
	EXPECT_EQ(held.get_type(), VariantType::OBJECT);
	auto back = held.as<Ref<TestCounted>>();
	ASSERT_TRUE(back.has_value());
	EXPECT_EQ(*back, ref);
	EXPECT_EQ(ref->get_reference_count(), 3u);
	EXPECT_FALSE(held.as<Ref<TestCountedOther>>().has_value());
}

TEST_F(RefCounted_Fixture, VariantHoldingANullRefIsAnEmptyObject) {
	const Variant held { Ref<TestCounted> {} };
	EXPECT_EQ(held.get_type(), VariantType::OBJECT);
	EXPECT_FALSE(held.booleanize());
	auto back = held.as<Ref<TestCounted>>();
	ASSERT_TRUE(back.has_value());
	EXPECT_FALSE(*back);
}

TEST_F(RefCounted_Fixture, VariantNeverFreesAnObjectNoRefHolds) {
	{
		TestCounted on_stack;
		Variant held { on_stack };
		Variant copy = held;
		EXPECT_EQ(on_stack.get_reference_count(), 0u);
	}
	EXPECT_EQ(destroyed(), 1);
}

TEST_F(RefCounted_Fixture, ReadingAnUnheldObjectBackAsARefFailsInsteadOfDeletingIt) {
	{
		TestCounted on_stack;
		const Variant held { on_stack };
		auto back = held.as<Ref<TestCounted>>();
		EXPECT_FALSE(back.has_value());
		EXPECT_EQ(on_stack.get_reference_count(), 0u);
	}
	EXPECT_EQ(destroyed(), 1);
}

TEST_F(RefCounted_Fixture, VariantOfAPlainObjectIsAPointer) {
	TestObj object;
	{
		Variant held { object };
		Variant copy = held;
		EXPECT_EQ(copy.get_type(), VariantType::OBJECT);
	}
	EXPECT_EQ(object.get_kind_id(), 2);
}

TEST(Reflection_RefCounted, IsRegisteredBetweenReflectedAndItsSubclasses) {
	EXPECT_TRUE(ClassDB::has_parent("RefCounted"_ss, "Reflected"_ss));
	EXPECT_TRUE(ClassDB::has_parent("TestCounted"_ss, "RefCounted"_ss));
	EXPECT_TRUE(ClassDB::has_parent("TestCounted"_ss, "Reflected"_ss));
}

TEST(Reflection_RefCounted, ReportsItselfAsRefCounted) {
	auto counted = make_ref<TestCounted>();
	EXPECT_TRUE(counted->is_ref_counted());
	TestObj plain;
	EXPECT_FALSE(plain.is_ref_counted());
}
