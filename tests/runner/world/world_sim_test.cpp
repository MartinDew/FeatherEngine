#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

#include "../support/test_support.h"

namespace {

// DisplayServer and RenderingServer outlive the WorldSim because its systems submit to the server.
class World_WorldSim : public testing::Test {
protected:
	std::unique_ptr<DisplayServer> display;
	std::unique_ptr<RenderingServer> rendering;
	std::unique_ptr<WorldSim> sim;

	void SetUp() override {
		TestRecordingRenderer::render_count() = 0;
		TestEcsModule::import_count() = 0;
		display = std::make_unique<DisplayServer>();
		rendering = std::make_unique<RenderingServer>();
		(void)test_settings::single_thread_setting.set(true, SettingSource::CommandLine);
		rendering->init();
		rendering->use_renderer("TestRecordingRenderer");
		sim = std::make_unique<WorldSim>();
	}
	void TearDown() override {
		sim.reset();
		rendering.reset();
		display.reset();
		(void)EngineSettings::get()->clear_setting("rendering/single_thread", SettingSource::CommandLine);
		std::lock_guard lock(TestRecordingRenderer::last_scene_mutex());
		TestRecordingRenderer::last_scene() = RenderScene();
	}

	static RenderScene get_last_scene() {
		std::lock_guard lock(TestRecordingRenderer::last_scene_mutex());
		return TestRecordingRenderer::last_scene();
	}
};

} // namespace

TEST_F(World_WorldSim, GetReturnsTheLiveInstanceAndItsWorld) {
	EXPECT_EQ(WorldSim::get(), sim.get());
	EXPECT_NE(sim->get_world(), nullptr);
}

TEST_F(World_WorldSim, InstanceIsClearedOnDestruction) {
	sim.reset();
	sim = std::make_unique<WorldSim>();
	EXPECT_EQ(WorldSim::get(), sim.get());
}

TEST_F(World_WorldSim, DestroyingWithoutInitIsHarmless) {
	sim.reset();
}

TEST_F(World_WorldSim, InitCreatesAnActiveScene) {
	sim->init();
	Entity scene = sim->get_current_scene();
	ASSERT_TRUE(scene.is_valid());
	EXPECT_TRUE(scene.has<Scene>());
	EXPECT_TRUE(scene.has<ActiveScene>());
}

TEST_F(World_WorldSim, InitRegistersReflectedComponentsAndModules) {
	sim->init();
	World& world = *sim->get_world();
	EXPECT_TRUE(world.lookup("feather.test_types.TestHealth", ".").is_valid());
	EXPECT_TRUE(world.lookup("feather.rendering.Light", ".").is_valid());
	// MathWorldModule registers the builtin math components.
	EXPECT_TRUE(world.lookup("feather.math.Transform", ".").is_valid());
	EXPECT_TRUE(world.get_component("Transform").is_valid());
	EXPECT_TRUE(world.get_component("Vector3").is_valid());
	EXPECT_TRUE(world.get_component("Color").is_valid());
}

TEST_F(World_WorldSim, InitImportsEveryEcsModuleOnce) {
	sim->init();
	EXPECT_EQ(TestEcsModule::import_count().load(), 1);
}

TEST_F(World_WorldSim, ModuleRegisteredBeforeInitDoesNotImportIntoAMissingWorld) {
	const int before = TestEcsModule::import_count();
	ClassDB::register_class<TestEcsModule>();
	EXPECT_EQ(TestEcsModule::import_count().load(), before);
	sim->init();
	EXPECT_EQ(TestEcsModule::import_count().load(), before + 1);
}

TEST_F(World_WorldSim, ModuleRegisteredAfterInitIsImportedOnce) {
	sim->init();
	ASSERT_EQ(TestEcsModule::import_count().load(), 1);
	// Registering again stands in for an extension loading a class later; flecs imports a module only once.
	ClassDB::register_class<TestEcsModule>();
	EXPECT_EQ(TestEcsModule::import_count().load(), 1);
}

TEST_F(World_WorldSim, ClassRegisteredAfterInitBecomesAComponent) {
	sim->init();
	ClassDB::register_class<TestHealth>();
	EXPECT_TRUE(sim->get_world()->get_component("TestHealth").is_valid());
}

TEST_F(World_WorldSim, ModuleImportAfterDestructionDoesNotTouchTheDeadSim) {
	sim->init();
	sim.reset();
	ClassDB::register_class<TestEcsModule>();
	ClassDB::register_class<TestHealth>();
}

TEST_F(World_WorldSim, ScenesAndActiveScene) {
	sim->init();
	Entity first = sim->get_current_scene();
	Entity second = sim->create_scene("second");
	ASSERT_TRUE(second.has<Scene>());
	EXPECT_FALSE(second.has<ActiveScene>());
	sim->set_active_scene(second);
	EXPECT_TRUE(second.has<ActiveScene>());
	EXPECT_FALSE(first.has<ActiveScene>());
	EXPECT_EQ(sim->get_current_scene().id(), second.id());
}

TEST_F(World_WorldSim, AddToSceneParentsTheEntity) {
	sim->init();
	Entity entity = sim->get_world()->entity("thing");
	sim->add_to_scene(entity);
	EXPECT_EQ(entity.parent().id(), sim->get_current_scene().id());
}

TEST_F(World_WorldSim, SceneQueryOnlySeesTheActiveScene) {
	sim->init();
	World& world = *sim->get_world();
	Entity in_active = world.entity("in_active").set<TestHealth>({ 1 });
	sim->add_to_scene(in_active);
	Entity other_scene = sim->create_scene("other");
	Entity in_other = world.entity("in_other").set<TestHealth>({ 2 });
	in_other.child_of(other_scene);
	world.entity("loose").set<TestHealth>({ 3 });

	auto query = sim->scene_query<const TestHealth>();
	std::vector<int32_t> seen;
	query.each([&seen](const TestHealth& health) { seen.push_back(health.hp); });
	EXPECT_EQ(seen, std::vector<int32_t> { 1 });
}

TEST_F(World_WorldSim, UpdateWithoutEntitiesCommitsAnEmptyFrame) {
	sim->init();
	sim->update(0.016);
	ASSERT_GE(TestRecordingRenderer::render_count().load(), 1u);
	EXPECT_EQ(get_last_scene().get_entity_count(), 0u);
}

TEST_F(World_WorldSim, RenderingModulePushesMeshesAndLights) {
	sim->init();
	World& world = *sim->get_world();

	Transform transform;
	transform.position = Vector3(1, 2, 3);
	Entity mesh_entity = world.entity("mesh_entity");
	mesh_entity.set<Transform>(transform);
	mesh_entity.set<MeshInstance>({ std::make_shared<BoxMesh>() });
	sim->add_to_scene(mesh_entity);

	Entity light_entity = world.entity("light_entity");
	Light light;
	light.type = LightType::Point;
	light.intensity = 3.0f;
	light_entity.set<Light>(light);
	sim->add_to_scene(light_entity);

	sim->update(0.016);

	const RenderScene scene = get_last_scene();
	ASSERT_EQ(scene.get_entity_count(), 1u);
	EXPECT_EQ(scene.get_entities()[0].transform.position, Vector3(1, 2, 3));
	ASSERT_NE(scene.get_entities()[0].triangle_mesh, nullptr);
	EXPECT_EQ(scene.get_entities()[0].triangle_mesh->get_vertices().size(), 24u);
	EXPECT_EQ(scene.get_entities()[0].material, nullptr);
	ASSERT_EQ(scene.get_light_count(), 1u);
	EXPECT_EQ(scene.get_lights()[0].type, LightType::Point);
	EXPECT_FLOAT_EQ(scene.get_lights()[0].intensity, 3.0f);
}

TEST_F(World_WorldSim, RenderingModuleSubmitsMaterials) {
	sim->init();
	World& world = *sim->get_world();
	auto material = std::make_shared<PBRMaterial>();
	Entity entity = world.entity("with_material");
	entity.set<Transform>(Transform());
	entity.set<MeshInstance>({ std::make_shared<BoxMesh>() });
	entity.set<MaterialInstance>({ material });
	sim->add_to_scene(entity);
	sim->update(0.016);
	const RenderScene scene = get_last_scene();
	ASSERT_EQ(scene.get_entity_count(), 1u);
	EXPECT_EQ(scene.get_entities()[0].material, material);
}

TEST_F(World_WorldSim, OnlyTheActiveScenesEntitiesAreRendered) {
	sim->init();
	World& world = *sim->get_world();
	Entity inactive_scene = sim->create_scene("inactive");
	Entity hidden = world.entity("hidden");
	hidden.set<Transform>(Transform());
	hidden.set<MeshInstance>({ std::make_shared<BoxMesh>() });
	hidden.child_of(inactive_scene);
	Entity loose = world.entity("loose");
	loose.set<Transform>(Transform());
	loose.set<MeshInstance>({ std::make_shared<BoxMesh>() });

	sim->update(0.016);
	EXPECT_EQ(get_last_scene().get_entity_count(), 0u);

	sim->set_active_scene(inactive_scene);
	sim->update(0.016);
	EXPECT_EQ(get_last_scene().get_entity_count(), 1u);
}

TEST_F(World_WorldSim, EntitiesWithoutAMeshAreNotRendered) {
	sim->init();
	Entity entity = sim->get_world()->entity("transform_only");
	entity.set<Transform>(Transform());
	sim->add_to_scene(entity);
	sim->update(0.016);
	EXPECT_EQ(get_last_scene().get_entity_count(), 0u);
}

TEST_F(World_WorldSim, EachUpdateStartsAFreshRenderScene) {
	sim->init();
	Entity entity = sim->get_world()->entity("once");
	entity.set<Transform>(Transform());
	entity.set<MeshInstance>({ std::make_shared<BoxMesh>() });
	sim->add_to_scene(entity);
	sim->update(0.016);
	sim->update(0.016);
	sim->update(0.016);
	EXPECT_EQ(get_last_scene().get_entity_count(), 1u);
}

TEST_F(World_WorldSim, SimulationInterface) {
	sim->init();
	sim->pre_update(0.0);
	sim->fixed_update(Engine::simulation_time);
	EXPECT_NE(sim->get_class_info(), nullptr);
}

TEST(World_WorldSimDeathTest, SettingANonSceneActiveAsserts) {
	EXPECT_DEATH(
			{
				WorldSim sim;
				sim.set_active_scene(sim.get_world()->entity("not_a_scene"));
			},
			""
	);
}

TEST(World_WorldSimDeathTest, TwoSimsAssert) {
	EXPECT_DEATH(
			{
				WorldSim first;
				WorldSim second;
			},
			""
	);
}

TEST(World_MathWorldModule, RegistersBuiltinComponentsOnImport) {
	World world;
	world.import<MathWorldModule>();
	for (const char* name : { "Transform", "Vector3", "Matrix", "Color" })
		EXPECT_TRUE(world.get_component(name).is_valid()) << name;
}

TEST(World_MathWorldModule, ImportingTwiceKeepsOneComponent) {
	World world;
	const Entity first = world.import<MathWorldModule>();
	const Entity second = world.import<MathWorldModule>();
	EXPECT_EQ(first.id(), second.id());
}

TEST(World_CoreWorldModule, IsAnEcsModule) {
	EXPECT_TRUE(ClassDB::has_parent("CoreWorldModule"_ss, "EcsModule"_ss));
	EXPECT_TRUE(ClassDB::has_parent("MathWorldModule"_ss, "EcsModule"_ss));
	EXPECT_TRUE(ClassDB::has_parent("RenderingWorldModule"_ss, "EcsModule"_ss));
	EXPECT_TRUE(ClassDB::has_parent("TestEcsModule"_ss, "EcsModule"_ss));
}
