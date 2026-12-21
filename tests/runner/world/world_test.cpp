#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

// A bare flecs world with every reflected value type registered, as WorldSim::init does.
struct ReflectedWorld {
	World world;
	ReflectedWorld() { world.register_reflected_components(); }
};

TestValue make_value() {
	TestValue value;
	value.number = 7;
	value.text = "seven";
	value.position = Vector3(1, 2, 3);
	value.kind = TestEnum::Third;
	return value;
}

} // namespace

TEST(World_World, ComponentsLiveUnderTheirModule) {
	ReflectedWorld w;
	const Entity value = w.world.lookup("feather.test_types.TestValue", ".");
	ASSERT_TRUE(value.is_valid());
	EXPECT_EQ(value.name().c_str(), std::string("TestValue"));
	EXPECT_EQ(value.parent().name().c_str(), std::string("test_types"));
	EXPECT_EQ(value.parent().parent().name().c_str(), std::string("feather"));

	EXPECT_TRUE(w.world.lookup("feather.rendering.Light", ".").is_valid());
	EXPECT_TRUE(w.world.lookup("feather.world.Scene", ".").is_valid());
	EXPECT_TRUE(w.world.lookup("feather.world.ActiveScene", ".").is_valid());
}

TEST(World_World, ComponentsAreLinkedToTheirClassInfo) {
	ReflectedWorld w;
	const Entity value = w.world.lookup("feather.test_types.TestValue", ".");
	ASSERT_TRUE(value.is_valid());
	const ClassInfo* info = w.world.get_component_class_info(value);
	ASSERT_NE(info, nullptr);
	EXPECT_EQ(info, ClassDB::get_class_info("TestValue"_ss));
	EXPECT_EQ(w.world.get_component_class_info(Entity {}), nullptr);
	EXPECT_EQ(w.world.get_component_class_info(w.world.entity("plain")), nullptr);
}

TEST(World_World, TypedUseResolvesToTheRegisteredComponent) {
	ReflectedWorld w;
	const Entity registered = w.world.lookup("feather.test_types.TestHealth", ".");
	ASSERT_TRUE(registered.is_valid());
	EXPECT_EQ(w.world.component<TestHealth>().id(), registered.id());

	Entity e = w.world.entity();
	e.set<TestHealth>({ 42 });
	EXPECT_EQ(e.get<TestHealth>().hp, 42);
}

TEST(World_World, RegisterComponentIsIdempotent) {
	ReflectedWorld w;
	const Entity first = w.world.register_component("TestHealth"_ss);
	const Entity second = w.world.register_component("TestHealth"_ss);
	ASSERT_TRUE(first.is_valid());
	EXPECT_EQ(first.id(), second.id());
	w.world.register_reflected_components();
	EXPECT_EQ(w.world.register_component("TestHealth"_ss).id(), first.id());
}

TEST(World_World, ClassesThatCannotBeComponentsAreNotRegistered) {
	ReflectedWorld w;
	EXPECT_FALSE(w.world.register_component("NoSuchClass"_ss).is_valid());
	// Not value types, abstract, singleton, or marked no_component.
	EXPECT_FALSE(w.world.register_component("TestObj"_ss).is_valid());
	EXPECT_FALSE(w.world.register_component("TestBase"_ss).is_valid());
	EXPECT_FALSE(w.world.register_component("TestSingleton"_ss).is_valid());
	EXPECT_FALSE(w.world.register_component("EntityHandle"_ss).is_valid());
	EXPECT_FALSE(w.world.register_component("Job"_ss).is_valid());
}

TEST(World_World, GetComponentByClassName) {
	ReflectedWorld w;
	const EntityHandle component = w.world.get_component("TestHealth");
	ASSERT_TRUE(component.is_valid());
	EXPECT_EQ(Entity(component).id(), w.world.component<TestHealth>().id());
	EXPECT_FALSE(w.world.get_component("NoSuchClass").is_valid());
	EXPECT_FALSE(w.world.get_component("TestObj").is_valid());
}

TEST(World_World, BuiltinComponentsAreFoundByName) {
	ReflectedWorld w;
	EXPECT_FALSE(w.world.get_component("Transform").is_valid());
	const Entity transform = w.world.register_builtin_component<Transform>();
	ASSERT_TRUE(transform.is_valid());
	EXPECT_EQ(transform.name().c_str(), std::string("Transform"));
	EXPECT_EQ(w.world.get_component_class_info(transform), Variant::get_builtin_class_info(VariantType::TRANSFORM));

	const EntityHandle by_name = w.world.get_component("Transform");
	ASSERT_TRUE(by_name.is_valid());
	EXPECT_EQ(Entity(by_name).id(), transform.id());
	EXPECT_EQ(w.world.register_builtin_component<Transform>().id(), transform.id());
}

TEST(World_World, CreateAndGetEntityByName) {
	ReflectedWorld w;
	EntityHandle named = w.world.create_entity("hero");
	ASSERT_TRUE(named.is_valid());
	EXPECT_EQ(named.get_name(), "hero");
	EXPECT_EQ(w.world.get_entity("hero"), named);
	EXPECT_FALSE(w.world.get_entity("nobody").is_valid());

	EntityHandle anonymous = w.world.create_entity("");
	EXPECT_TRUE(anonymous.is_valid());
	EXPECT_EQ(anonymous.get_name(), "");
	EXPECT_NE(anonymous, named);
}

TEST(World_World, GetEntityResolvesPaths) {
	ReflectedWorld w;
	EntityHandle parent = w.world.create_entity("parent");
	EntityHandle child = w.world.create_entity("child");
	child.set_parent(parent);
	const EntityHandle found = w.world.get_entity("parent::child");
	EXPECT_EQ(found, child);
}

TEST(World_World, CopiesViewTheSameWorld) {
	World a;
	World b(a);
	a.entity("shared");
	EXPECT_TRUE(b.get_entity("shared").is_valid());
}

TEST(World_World, ValueTypesRoundTripThroughEntityHandles) {
	ReflectedWorld w;
	const EntityHandle component = w.world.get_component("TestValue");
	EntityHandle entity = w.world.create_entity("holder");
	EXPECT_FALSE(entity.has(component));
	EXPECT_TRUE(entity.get_component(component).is_nil());

	ASSERT_TRUE(entity.set_component(component, Variant(make_value())));
	EXPECT_TRUE(entity.has(component));
	const auto back = entity.get_component(component).as<TestValue>();
	ASSERT_TRUE(back.has_value());
	EXPECT_EQ(*back, make_value());
}

TEST(World_World, ReflectedComponentsInteroperateWithTypedFlecs) {
	ReflectedWorld w;
	EntityHandle handle = w.world.create_entity("mixed");
	Entity entity(handle);
	entity.set<TestValue>(make_value());
	const EntityHandle component = w.world.get_component("TestValue");
	const auto seen = handle.get_component(component).as<TestValue>();
	ASSERT_TRUE(seen.has_value());
	EXPECT_EQ(seen->text, "seven");

	TestValue changed = make_value();
	changed.number = 99;
	ASSERT_TRUE(handle.set_component(component, Variant(changed)));
	EXPECT_EQ(entity.get<TestValue>().number, 99);
}

TEST(World_World, ComponentHooksRunForReflectedComponents) {
	ReflectedWorld w;
	Entity entity = w.world.entity();
	entity.set<TestValue>(make_value());
	Entity copy = w.world.entity();
	copy.set<TestValue>(entity.get<TestValue>());
	entity.destruct();
	EXPECT_EQ(copy.get<TestValue>().text, "seven");
	EXPECT_EQ(copy.get<TestValue>().position, Vector3(1, 2, 3));
}
