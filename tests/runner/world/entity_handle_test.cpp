#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

class World_EntityHandle : public testing::Test {
protected:
	World world;
	EntityHandle health_component;
	EntityHandle value_component;
	EntityHandle tag_component;

	void SetUp() override {
		world.register_reflected_components();
		health_component = world.get_component("TestHealth");
		value_component = world.get_component("TestValue");
		tag_component = world.get_component("ActiveScene");
	}
};

} // namespace

TEST_F(World_EntityHandle, DefaultHandleIsInvalid) {
	EntityHandle handle;
	EXPECT_FALSE(handle.is_valid());
	EXPECT_EQ(handle.get_name(), "");
	EXPECT_FALSE(handle.get_parent().is_valid());
	EXPECT_TRUE(handle.get_children().empty());
	EXPECT_FALSE(handle.has(health_component));
	EXPECT_TRUE(handle.get_component(health_component).is_nil());
	handle.destroy();
	handle.set_name("x");
	handle.add(health_component);
	handle.remove(health_component);
	handle.set_parent(EntityHandle {});
	EXPECT_FALSE(handle.set_component(health_component, Variant(TestHealth {})));
}

TEST_F(World_EntityHandle, ValidUntilDestroyed) {
	EntityHandle handle = world.create_entity("temp");
	EXPECT_TRUE(handle.is_valid());
	handle.destroy();
	EXPECT_FALSE(handle.is_valid());
	handle.destroy();
	EXPECT_EQ(handle.get_name(), "");
}

TEST_F(World_EntityHandle, HandlesConvertToAndFromEntity) {
	Entity raw = world.entity("raw");
	EntityHandle handle(raw);
	EXPECT_EQ(Entity(handle).id(), raw.id());
	EXPECT_EQ(handle, EntityHandle(raw));
	EXPECT_NE(handle, EntityHandle {});
}

TEST_F(World_EntityHandle, Names) {
	EntityHandle handle = world.create_entity("before");
	EXPECT_EQ(handle.get_name(), "before");
	handle.set_name("after");
	EXPECT_EQ(handle.get_name(), "after");
	EXPECT_EQ(world.get_entity("after"), handle);
	EXPECT_FALSE(world.get_entity("before").is_valid());
}

TEST_F(World_EntityHandle, ParentAndChildren) {
	EntityHandle parent = world.create_entity("p");
	EntityHandle a = world.create_entity("a");
	EntityHandle b = world.create_entity("b");
	EXPECT_FALSE(a.get_parent().is_valid());

	a.set_parent(parent);
	b.set_parent(parent);
	EXPECT_EQ(a.get_parent(), parent);
	const auto children = parent.get_children();
	ASSERT_EQ(children.size(), 2u);
	EXPECT_TRUE(std::ranges::contains(children, a));
	EXPECT_TRUE(std::ranges::contains(children, b));
	EXPECT_TRUE(a.get_children().empty());
}

TEST_F(World_EntityHandle, InvalidParentUnparents) {
	EntityHandle parent = world.create_entity("p");
	EntityHandle child = world.create_entity("c");
	child.set_parent(parent);
	ASSERT_EQ(child.get_parent(), parent);
	child.set_parent(EntityHandle {});
	EXPECT_FALSE(child.get_parent().is_valid());
	EXPECT_TRUE(parent.get_children().empty());
}

TEST_F(World_EntityHandle, ReparentingMovesTheChild) {
	EntityHandle first = world.create_entity("first");
	EntityHandle second = world.create_entity("second");
	EntityHandle child = world.create_entity("c");
	child.set_parent(first);
	child.set_parent(second);
	EXPECT_EQ(child.get_parent(), second);
	EXPECT_TRUE(first.get_children().empty());
	EXPECT_EQ(second.get_children().size(), 1u);
}

TEST_F(World_EntityHandle, DestroyingTheParentDestroysChildren) {
	EntityHandle parent = world.create_entity("p");
	EntityHandle child = world.create_entity("c");
	child.set_parent(parent);
	parent.destroy();
	EXPECT_FALSE(child.is_valid());
}

TEST_F(World_EntityHandle, AddRemoveHasForDataComponents) {
	EntityHandle entity = world.create_entity("e");
	EXPECT_FALSE(entity.has(health_component));
	entity.add(health_component);
	EXPECT_TRUE(entity.has(health_component));
	// Adding default-constructs the value.
	EXPECT_EQ(entity.get_component(health_component).as<TestHealth>()->hp, 10);
	entity.remove(health_component);
	EXPECT_FALSE(entity.has(health_component));
	entity.remove(health_component);
}

TEST_F(World_EntityHandle, TagsHaveNoData) {
	EntityHandle entity = world.create_entity("t");
	entity.add(tag_component);
	EXPECT_TRUE(entity.has(tag_component));
	EXPECT_TRUE(entity.get_component(tag_component).is_nil());
	entity.remove(tag_component);
	EXPECT_FALSE(entity.has(tag_component));
}

TEST_F(World_EntityHandle, SettingATagComponentAddsIt) {
	EntityHandle entity = world.create_entity("t");
	ASSERT_TRUE(entity.set_component(tag_component, Variant(ActiveScene {})));
	EXPECT_TRUE(entity.has(tag_component));
}

TEST_F(World_EntityHandle, AnyEntityCanBeUsedAsATag) {
	EntityHandle marker = world.create_entity("marker");
	EntityHandle entity = world.create_entity("e");
	entity.add(marker);
	EXPECT_TRUE(entity.has(marker));
	EXPECT_TRUE(entity.get_component(marker).is_nil());
}

TEST_F(World_EntityHandle, SetComponentRejectsTheWrongType) {
	EntityHandle entity = world.create_entity("e");
	EXPECT_FALSE(entity.set_component(health_component, Variant(int64_t(5))));
	EXPECT_FALSE(entity.set_component(health_component, Variant(TestValue {})));
	EXPECT_FALSE(entity.set_component(health_component, Variant()));
	EXPECT_FALSE(entity.has(health_component));
}

TEST_F(World_EntityHandle, SetComponentRejectsAnEntityThatIsNotAComponent) {
	EntityHandle entity = world.create_entity("e");
	EntityHandle plain = world.create_entity("plain");
	EXPECT_FALSE(entity.set_component(plain, Variant(TestHealth {})));
	EXPECT_FALSE(entity.set_component(EntityHandle {}, Variant(TestHealth {})));
}

TEST_F(World_EntityHandle, SetComponentOverwrites) {
	EntityHandle entity = world.create_entity("e");
	ASSERT_TRUE(entity.set_component(health_component, Variant(TestHealth { 1 })));
	ASSERT_TRUE(entity.set_component(health_component, Variant(TestHealth { 2 })));
	EXPECT_EQ(entity.get_component(health_component).as<TestHealth>()->hp, 2);
}

TEST_F(World_EntityHandle, GetComponentReturnsACopy) {
	EntityHandle entity = world.create_entity("e");
	ASSERT_TRUE(entity.set_component(health_component, Variant(TestHealth { 5 })));
	Variant copy = entity.get_component(health_component);
	ASSERT_TRUE(entity.set_component(health_component, Variant(TestHealth { 6 })));
	EXPECT_EQ(copy.as<TestHealth>()->hp, 5);
}

TEST_F(World_EntityHandle, ComponentsOnDifferentEntitiesAreIndependent) {
	EntityHandle a = world.create_entity("a");
	EntityHandle b = world.create_entity("b");
	a.set_component(health_component, Variant(TestHealth { 1 }));
	b.set_component(health_component, Variant(TestHealth { 2 }));
	EXPECT_EQ(a.get_component(health_component).as<TestHealth>()->hp, 1);
	EXPECT_EQ(b.get_component(health_component).as<TestHealth>()->hp, 2);
}

TEST_F(World_EntityHandle, BuiltinComponentsCarryBuiltinVariants) {
	world.register_builtin_component<Vector3>();
	const EntityHandle vector_component = world.get_component("Vector3");
	ASSERT_TRUE(vector_component.is_valid());
	EntityHandle entity = world.create_entity("e");
	ASSERT_TRUE(entity.set_component(vector_component, Variant(Vector3(1, 2, 3))));
	const auto back = entity.get_component(vector_component).as<Vector3>();
	ASSERT_TRUE(back.has_value());
	EXPECT_EQ(*back, Vector3(1, 2, 3));
}

TEST_F(World_EntityHandle, HandlesAreReflected) {
	const ClassInfo* info = ClassDB::get_class_info("EntityHandle"_ss);
	ASSERT_NE(info, nullptr);
	EXPECT_FALSE(info->is_abstract);
}
