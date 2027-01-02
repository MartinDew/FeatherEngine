#include <flecs.h>
#include <gtest/gtest.h>

import std.compat;
import feather.test_types;

using namespace feather;

#include "../support/test_support.h"

namespace {

class World_SceneSerialization : public testing::Test {
protected:
	std::unique_ptr<ProjectScope> project;
	std::unique_ptr<DisplayServer> display;
	std::unique_ptr<RenderingServer> rendering;
	std::unique_ptr<WorldSim> sim;

	void SetUp() override {
		project = std::make_unique<ProjectScope>();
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
		(void)EngineSettings::get()->clear_setting("application/startup_scene", SettingSource::CommandLine);
		{
			std::lock_guard lock(TestRecordingRenderer::last_scene_mutex());
			TestRecordingRenderer::last_scene() = RenderScene();
		}
		project.reset();
	}

	World& get_world() { return *sim->get_world(); }

	// An entity with a mesh, a position and a health.
	Entity create_box(Entity parent, const char* name, Vector3 position, int32_t hp = 10) {
		Transform transform;
		transform.position = position;
		return get_world()
				.entity(parent, name)
				.set<Transform>(transform)
				.set<MeshInstance>({ make_ref<BoxMesh>() })
				.set<TestHealth>({ hp });
	}

	// res://lamp.fscene: a root with a Transform, and Pole/Bulb below it.
	void save_lamp() {
		Entity lamp = sim->create_scene("Lamp");
		lamp.set<Transform>(Transform());
		lamp.set<TestHealth>({ 5 });
		Entity pole = create_box(lamp, "Pole", Vector3(1, 2, 3));
		create_box(pole, "Bulb", Vector3(4, 5, 6), 1);
		ASSERT_TRUE(sim->save_scene(lamp, "res://lamp.fscene"));
		lamp.destruct();
	}

	static String read(const String& path) { return FileSystem::get()->read_text(path).value_or(String()); }

	RenderScene render() {
		sim->update(0.016);
		std::lock_guard lock(TestRecordingRenderer::last_scene_mutex());
		return TestRecordingRenderer::last_scene();
	}

	size_t count_rendered() { return render().get_entity_count(); }

	static size_t count_children(Entity entity) { return EntityHandle(entity).get_children().size(); }
};

} // namespace

TEST_F(World_SceneSerialization, SaveOpenSaveWritesTheSameText) {
	sim->init();
	Entity scene = sim->create_scene("Level");
	Entity box = create_box(scene, "Box", Vector3(1, 2, 3), 42);
	auto material = make_ref<PBRMaterial>();
	material->set_base_color_factor({ .7f, .7f, 0 });
	box.set<MaterialInstance>({ material });
	create_box(box, "Inner", Vector3(0, 1, 0)).set<MaterialInstance>({ material });
	Light light;
	light.type = LightType::Spot;
	light.intensity = 4;
	get_world().entity(scene, "Lamp").set<Light>(light);
	// Without names, their order in the file must not depend on the ids flecs gives them.
	get_world().entity().child_of(scene).set<TestHealth>({ 7 });
	get_world().entity().child_of(scene).set<TestHealth>({ 8 });
	get_world().entity().child_of(scene).set<MeshInstance>({ make_ref<BoxMesh>() });

	ASSERT_TRUE(sim->save_scene(scene, "res://level.fscene"));
	const String first = read("res://level.fscene");
	scene.destruct();

	const Entity opened = sim->open_scene("res://level.fscene");
	ASSERT_TRUE(opened);
	EXPECT_TRUE(opened.has<Scene>());
	EXPECT_FALSE(opened.has<ActiveScene>());
	EXPECT_STREQ(opened.name().c_str(), "Level");
	EXPECT_EQ(count_children(opened), 5u);
	const Entity opened_box = opened.lookup("Box");
	ASSERT_TRUE(opened_box);
	EXPECT_EQ(opened_box.get<TestHealth>().hp, 42);
	EXPECT_EQ(opened_box.get<Transform>().position, Vector3(1, 2, 3));
	const auto opened_material = opened_box.get<MaterialInstance>().material;
	EXPECT_EQ(opened_material.ref_cast<PBRMaterial>()->get_base_color_factor(), Color(.7f, .7f, 0));
	EXPECT_EQ(opened_material, opened_box.lookup("Inner").get<MaterialInstance>().material);
	EXPECT_EQ(opened.lookup("Lamp").get<Light>().type, LightType::Spot);

	ASSERT_TRUE(sim->save_scene(opened, "res://again.fscene"));
	EXPECT_EQ(read("res://again.fscene"), first);
}

TEST_F(World_SceneSerialization, AnOpenedSceneRendersLikeTheOriginal) {
	sim->init();
	Entity scene = sim->create_scene("Level");
	auto material = make_ref<PBRMaterial>();
	material->set_base_color_factor(Color(1, 0, 0, 1));
	for (int i = 0; i < 3; ++i)
		create_box(scene, std::format("Box{}", i).c_str(), Vector3(real_t(i), 0, 0))
				.set<MaterialInstance>({ material });
	const auto describe = [](const RenderScene& rendered) {
		std::vector<std::tuple<real_t, size_t, Color>> entities;
		for (const auto& entity : rendered.get_entities())
			entities.emplace_back(
					entity.transform.position.x,
					entity.triangle_mesh->get_vertices().size(),
					entity.material.ref_cast<PBRMaterial>()->get_base_color_factor()
			);
		std::ranges::sort(entities, {}, [](const auto& entity) { return std::get<0>(entity); });
		return entities;
	};

	sim->set_active_scene(scene);
	const auto original = describe(render());
	ASSERT_EQ(original.size(), 3u);
	ASSERT_TRUE(sim->save_scene(scene, "res://level.fscene"));
	sim->set_active_scene(sim->open_scene("res://level.fscene"));
	EXPECT_EQ(describe(render()), original);
}

TEST_F(World_SceneSerialization, AnInstanceIsRenderedButItsPrefabIsNot) {
	sim->init();
	save_lamp();
	EXPECT_EQ(count_rendered(), 0u);
	const Entity instance = sim->instantiate_scene("res://lamp.fscene", sim->get_current_scene());
	ASSERT_TRUE(instance);
	EXPECT_STREQ(instance.name().c_str(), "Lamp");
	EXPECT_FALSE(instance.has<Scene>());
	EXPECT_FALSE(instance.has<ScenePrefab>() && instance.owns<ScenePrefab>());
	EXPECT_EQ(instance.get<TestHealth>().hp, 5);
	const Entity bulb = instance.lookup("Pole::Bulb");
	ASSERT_TRUE(bulb);
	EXPECT_EQ(bulb.get<Transform>().position, Vector3(4, 5, 6));
	EXPECT_EQ(count_rendered(), 2u);

	const Entity prefab = instance.target(flecs::IsA);
	EXPECT_TRUE(prefab.has(flecs::Prefab));
	EXPECT_TRUE(prefab.lookup("Pole::Bulb").has(flecs::Prefab));
	EXPECT_FALSE(bulb.has(flecs::Prefab));
}

TEST_F(World_SceneSerialization, InstancesGetFreeNames) {
	sim->init();
	save_lamp();
	const EntityHandle scene = sim->get_current_scene();
	EXPECT_EQ(sim->instantiate_scene("res://lamp.fscene", scene).get_name(), "Lamp");
	EXPECT_EQ(sim->instantiate_scene("res://lamp.fscene", scene).get_name(), "Lamp 2");
	EXPECT_EQ(sim->instantiate_scene("res://lamp.fscene", scene, "Left").get_name(), "Left");
	EXPECT_EQ(sim->instantiate_scene("res://lamp.fscene").get_parent(), scene);
	EXPECT_EQ(count_children(scene), 4u);
}

TEST_F(World_SceneSerialization, AnInstanceIsSavedAsAReferenceWithItsRootChanges) {
	sim->init();
	save_lamp();
	Entity level = sim->create_scene("Level");
	Entity instance = sim->instantiate_scene("res://lamp.fscene", level, "Left");
	Transform transform;
	transform.position = Vector3(9, 0, 0);
	instance.set<Transform>(transform);
	testing::internal::CaptureStderr();
	ASSERT_TRUE(sim->save_scene(level, "res://level.fscene"));
	EXPECT_EQ(testing::internal::GetCapturedStderr(), "");

	const auto record = ResourceLoader::get()->load<SceneResource>("res://level.fscene")->get_root();
	ASSERT_EQ(record.children.size(), 1u);
	const SceneEntity& saved = record.children[0];
	EXPECT_EQ(saved.scene.path, "res://lamp.fscene");
	EXPECT_TRUE(saved.children.empty());
	ASSERT_EQ(saved.components.size(), 1u);
	EXPECT_EQ(saved.components[0].class_name, "Transform");
	ASSERT_EQ(saved.components[0].properties.size(), 1u);
	EXPECT_EQ(saved.components[0].properties[0].first, "position");

	level.destruct();
	const Entity opened = sim->open_scene("res://level.fscene");
	const Entity left = opened.lookup("Left");
	ASSERT_TRUE(left);
	EXPECT_EQ(left.get<Transform>().position, Vector3(9, 0, 0));
	EXPECT_EQ(left.get<TestHealth>().hp, 5);
	EXPECT_EQ(count_children(left), 1u);
	EXPECT_TRUE(left.lookup("Pole::Bulb"));
}

TEST_F(World_SceneSerialization, ChangesInsideAnInstanceWarn) {
	sim->init();
	save_lamp();
	Entity level = sim->create_scene("Level");
	Entity instance = sim->instantiate_scene("res://lamp.fscene", level);
	instance.lookup("Pole").set<TestHealth>({ 99 });
	instance.remove<TestHealth>();
	testing::internal::CaptureStderr();
	EXPECT_TRUE(sim->save_scene(level, "res://level.fscene"));
	const std::string warnings = testing::internal::GetCapturedStderr();
	EXPECT_NE(warnings.find("changes to the children"), std::string::npos) << warnings;
	EXPECT_NE(warnings.find("removing TestHealth"), std::string::npos) << warnings;
}

TEST_F(World_SceneSerialization, NestedInstancesDontDuplicateChildren) {
	sim->init();
	save_lamp();
	Entity room = sim->create_scene("Room");
	(void)sim->instantiate_scene("res://lamp.fscene", room, "A");
	(void)sim->instantiate_scene("res://lamp.fscene", room, "B");
	ASSERT_TRUE(sim->save_scene(room, "res://room.fscene"));
	room.destruct();

	const Entity house = sim->get_current_scene();
	for (const char* name : { "First", "Second" }) {
		const Entity instance = sim->instantiate_scene("res://room.fscene", house, name);
		ASSERT_TRUE(instance);
		EXPECT_EQ(count_children(instance), 2u);
		for (const char* lamp : { "A", "B" }) {
			ASSERT_TRUE(instance.lookup(lamp));
			EXPECT_EQ(count_children(instance.lookup(lamp)), 1u);
			EXPECT_EQ(count_children(instance.lookup(lamp).lookup("Pole")), 1u);
		}
	}
	EXPECT_EQ(count_rendered(), 8u);

	testing::internal::CaptureStderr();
	EXPECT_TRUE(sim->save_scene(house, "res://house.fscene"));
	EXPECT_EQ(testing::internal::GetCapturedStderr(), "");
}

TEST_F(World_SceneSerialization, InstancesMadeAfterASaveUseTheSavedScene) {
	sim->init();
	save_lamp();
	Entity room = sim->create_scene("Room");
	(void)sim->instantiate_scene("res://lamp.fscene", room, "A");
	ASSERT_TRUE(sim->save_scene(room, "res://room.fscene"));
	const Entity level = sim->get_current_scene();
	const Entity before = sim->instantiate_scene("res://room.fscene", level, "Before");

	Entity lamp = sim->open_scene("res://lamp.fscene");
	lamp.set<TestHealth>({ 77 });
	ASSERT_TRUE(sim->save_scene(lamp, "res://lamp.fscene"));

	const Entity after = sim->instantiate_scene("res://room.fscene", level, "After");
	EXPECT_EQ(before.lookup("A").get<TestHealth>().hp, 5);
	EXPECT_EQ(after.lookup("A").get<TestHealth>().hp, 77);
}

TEST_F(World_SceneSerialization, ASceneCantContainItself) {
	sim->init();
	save_lamp();
	Entity room = sim->create_scene("Room");
	(void)sim->instantiate_scene("res://lamp.fscene", room, "A");
	ASSERT_TRUE(sim->save_scene(room, "res://room.fscene"));

	Entity lamp = sim->open_scene("res://lamp.fscene");
	(void)sim->instantiate_scene("res://room.fscene", lamp, "Room");
	const String before = read("res://lamp.fscene");
	testing::internal::CaptureStderr();
	EXPECT_FALSE(sim->save_scene(lamp, "res://lamp.fscene"));
	EXPECT_NE(testing::internal::GetCapturedStderr().find("contain itself"), std::string::npos);
	EXPECT_EQ(read("res://lamp.fscene"), before);

	ASSERT_TRUE(FileSystem::get()->write_text("res://loop.fscene", "{\"version\": 1}"));
	const RID rid = ResourceLoader::get()->load("res://loop.fscene")->get_rid();
	ASSERT_TRUE(
			FileSystem::get()->write_text(
					"res://loop.fscene",
					std::format("{{\"version\": 1, \"entities\": [{{\"scene\": {{\"rid\": {}}}}}]}}", rid.id)
			)
	);
	testing::internal::CaptureStderr();
	EXPECT_FALSE(sim->open_scene("res://loop.fscene").is_valid());
	EXPECT_FALSE(sim->instantiate_scene("res://loop.fscene").is_valid());
	EXPECT_NE(testing::internal::GetCapturedStderr().find("contains itself"), std::string::npos);
}

TEST_F(World_SceneSerialization, ScenesCantContainEachOther) {
	sim->init();
	const auto write = [](const char* path, const char* other) {
		ASSERT_TRUE(
				FileSystem::get()->write_text(
						path,
						std::format(
								R"({{ "version": 1, "entities": [{{ "name": "Other", "scene": {{ "rid": {}, "path": "{}" }} }}] }})",
								std::string_view(other) == "res://a.fscene" ? 81 : 82,
								other
						)
				)
		);
	};
	write("res://a.fscene", "res://b.fscene");
	write("res://b.fscene", "res://a.fscene");
	testing::internal::CaptureStderr();
	EXPECT_FALSE(sim->open_scene("res://a.fscene").is_valid());
	EXPECT_FALSE(sim->instantiate_scene("res://b.fscene").is_valid());
	EXPECT_NE(testing::internal::GetCapturedStderr().find("contains itself"), std::string::npos);
}

TEST_F(World_SceneSerialization, ASceneCantReplaceAMissingOneItContains) {
	sim->init();
	ASSERT_TRUE(FileSystem::get()->write_text("res://level.fscene", R"({ "version": 1, "entities": [
		{ "name": "Lamp", "scene": { "rid": 72, "path": "res://gone.fscene" } } ] })"));
	testing::internal::CaptureStderr();
	const EntityHandle level = sim->open_scene("res://level.fscene");
	EXPECT_FALSE(sim->save_scene(level, "res://gone.fscene"));
	EXPECT_NE(testing::internal::GetCapturedStderr().find("contain itself"), std::string::npos);
	EXPECT_FALSE(FileSystem::get()->is_file("res://gone.fscene"));
}

TEST_F(World_SceneSerialization, AnInstanceOfAMissingSceneKeepsItsChanges) {
	sim->init();
	// 10 is the default health, but not what the missing file says.
	ASSERT_TRUE(FileSystem::get()->write_text("res://level.fscene", R"({ "version": 1, "entities": [
		{ "name": "Lamp", "scene": { "rid": 72, "path": "res://gone.fscene" },
		  "components": { "TestHealth": { "hp": 10 } } } ] })"));
	testing::internal::CaptureStderr();
	const EntityHandle level = sim->open_scene("res://level.fscene");
	ASSERT_TRUE(sim->save_scene(level, "res://level.fscene"));
	(void)testing::internal::GetCapturedStderr();
	EXPECT_NE(read("res://level.fscene").view().find("\"hp\": 10"), std::string_view::npos)
			<< read("res://level.fscene").c_str();
}

TEST_F(World_SceneSerialization, AnOpenedSceneDoesntShareResourcesWithInstances) {
	sim->init();
	Entity lamp = sim->create_scene("Lamp");
	create_box(lamp, "Box", Vector3::zero).set<MaterialInstance>({ make_ref<PBRMaterial>() });
	ASSERT_TRUE(sim->save_scene(lamp, "res://lamp.fscene"));
	lamp.destruct();

	const Entity first = sim->instantiate_scene("res://lamp.fscene", {}, "First");
	const Entity second = sim->instantiate_scene("res://lamp.fscene", {}, "Second");
	const Entity opened = sim->open_scene("res://lamp.fscene");
	const auto get_material = [](Entity scene) { return scene.lookup("Box").get<MaterialInstance>().material; };
	ASSERT_NE(get_material(first), nullptr);
	EXPECT_EQ(get_material(first), get_material(second));
	ASSERT_NE(get_material(opened), nullptr);
	EXPECT_NE(get_material(opened), get_material(first));
}

TEST_F(World_SceneSerialization, AnInstanceOfASceneOutsideTheProjectCantBeSaved) {
	sim->init();
	TempDir outside;
	ASSERT_TRUE(FileSystem::get()->write_text(outside / "lamp.fscene", R"({ "version": 1, "name": "Lamp" })"));
	Entity level = sim->create_scene("Level");
	ASSERT_TRUE(sim->instantiate_scene(outside / "lamp.fscene", level).is_valid());
	testing::internal::CaptureStderr();
	EXPECT_FALSE(sim->save_scene(level, "res://level.fscene"));
	EXPECT_NE(testing::internal::GetCapturedStderr().find("outside the project"), std::string::npos);
}

TEST_F(World_SceneSerialization, ComponentsThatCantBeCopiedWarn) {
	sim->init();
	Entity level = sim->create_scene("Level");
	get_world().entity(level, "Box").add<TestMoveOnlyValue>();
	testing::internal::CaptureStderr();
	EXPECT_TRUE(sim->save_scene(level, "res://level.fscene"));
	EXPECT_NE(testing::internal::GetCapturedStderr().find("TestMoveOnlyValue"), std::string::npos);

	ASSERT_TRUE(
			FileSystem::get()->write_text(
					"res://level.fscene",
					R"({ "version": 1, "components": { "TestMoveOnlyValue": {}, "ActiveScene": {} } })"
			)
	);
	testing::internal::CaptureStderr();
	const Entity opened = sim->open_scene("res://level.fscene");
	const std::string warnings = testing::internal::GetCapturedStderr();
	ASSERT_TRUE(opened);
	EXPECT_FALSE(opened.has<TestMoveOnlyValue>());
	EXPECT_FALSE(opened.has<ActiveScene>());
	EXPECT_NE(warnings.find("TestMoveOnlyValue"), std::string::npos);
	EXPECT_NE(warnings.find("ActiveScene"), std::string::npos);
}

TEST_F(World_SceneSerialization, AComponentThatIsSwitchedOffWarns) {
	sim->init();
	Entity level = sim->create_scene("Level");
	get_world().component<TestHealth>().add(flecs::CanToggle);
	get_world().entity(level, "Box").set<TestHealth>({ 3 }).disable<TestHealth>();
	testing::internal::CaptureStderr();
	EXPECT_TRUE(sim->save_scene(level, "res://level.fscene"));
	EXPECT_NE(testing::internal::GetCapturedStderr().find("TestHealth"), std::string::npos);
	EXPECT_NE(read("res://level.fscene").view().find("\"hp\": 3"), std::string_view::npos);
}

TEST_F(World_SceneSerialization, AMeshFileThatCantBeReadIsNotRendered) {
	sim->init();
	ASSERT_TRUE(FileSystem::get()->write_text("res://broken.gltf", "{"));
	ASSERT_TRUE(
			FileSystem::get()->write_text(
					"res://level.fscene", R"({ "version": 1, "entities": [
		{ "components": { "Transform": {}, "MeshInstance": { "mesh": { "rid": 73, "path": "res://broken.gltf" } } } } ] })"
			)
	);
	testing::internal::CaptureStderr();
	const Entity level = sim->open_scene("res://level.fscene");
	(void)testing::internal::GetCapturedStderr();
	ASSERT_TRUE(level);
	const EntityHandle box = EntityHandle(level).get_children().at(0);
	const auto mesh = Entity(box).get<MeshInstance>().mesh;
	ASSERT_NE(mesh, nullptr);
	ASSERT_EQ(mesh->get_mesh_data(), nullptr);
	sim->set_active_scene(level);
	EXPECT_EQ(count_rendered(), 0u);
}

TEST_F(World_SceneSerialization, ScenesCantBeUsedFromASystem) {
	sim->init();
	save_lamp();
	const EntityHandle scene = sim->get_current_scene();
	int runs = 0;
	get_world().system("Use scenes").run([&](flecs::iter&) {
		++runs;
		EXPECT_FALSE(sim->save_scene(scene, "res://level.fscene"));
		EXPECT_FALSE(sim->open_scene("res://lamp.fscene").is_valid());
		EXPECT_FALSE(sim->instantiate_scene("res://lamp.fscene").is_valid());
	});
	testing::internal::CaptureStderr();
	sim->update(0.016);
	EXPECT_NE(testing::internal::GetCapturedStderr().find("while systems are running"), std::string::npos);
	EXPECT_GT(runs, 0);
}

TEST_F(World_SceneSerialization, MissingFilesKeepTheirReference) {
	sim->init();
	ASSERT_TRUE(FileSystem::get()->write_text("res://level.fscene", R"({ "version": 1, "name": "Level", "entities": [
		{ "name": "Box", "components": { "Transform": {}, "MeshInstance": { "mesh": { "rid": 71, "path": "res://gone.obj" } } } },
		{ "name": "Lamp", "scene": { "rid": 72, "path": "res://gone.fscene" } } ] })"));
	testing::internal::CaptureStderr();
	const Entity level = sim->open_scene("res://level.fscene");
	const std::string messages = testing::internal::GetCapturedStderr();
	ASSERT_TRUE(level);
	EXPECT_NE(messages.find("gone.obj"), std::string::npos);
	EXPECT_NE(messages.find("gone.fscene"), std::string::npos);
	EXPECT_EQ(level.lookup("Box").get<MeshInstance>().mesh, nullptr);
	sim->set_active_scene(level);
	EXPECT_EQ(count_rendered(), 0u);

	ASSERT_TRUE(sim->save_scene(level, "res://level.fscene"));
	EXPECT_NE(read("res://level.fscene").view().find("\"path\": \"res://gone.fscene\""), std::string_view::npos);
}

TEST_F(World_SceneSerialization, WhatCantBeSavedLeavesTheFileAlone) {
	sim->init();
	save_lamp();
	const String before = read("res://lamp.fscene");
	Entity scene = sim->create_scene("Bad");
	get_world().entity(scene, "Mesh").set<MeshInstance>({ make_ref<ComplexMesh>() });
	testing::internal::CaptureStderr();
	EXPECT_FALSE(sim->save_scene(scene, "res://lamp.fscene"));
	EXPECT_FALSE(sim->save_scene(get_world().entity("not_a_scene"), "res://lamp.fscene"));
	EXPECT_FALSE(sim->save_scene({}, "res://lamp.fscene"));
	EXPECT_FALSE(sim->save_scene(scene, "res://lamp.json"));
	EXPECT_NE(testing::internal::GetCapturedStderr().find("ComplexMesh"), std::string::npos);
	EXPECT_EQ(read("res://lamp.fscene"), before);
}

TEST_F(World_SceneSerialization, ComponentsWithoutReflectionWarn) {
	struct Unreflected {};
	sim->init();
	Entity scene = sim->create_scene("Level");
	get_world().entity(scene, "Box").add<Unreflected>();
	testing::internal::CaptureStderr();
	EXPECT_TRUE(sim->save_scene(scene, "res://level.fscene"));
	EXPECT_NE(testing::internal::GetCapturedStderr().find("Unreflected"), std::string::npos);
}

TEST_F(World_SceneSerialization, NamesWithSeparatorsSurvive) {
	sim->init();
	Entity scene = sim->create_scene("Level");
	get_world().entity().child_of(scene).set_name("a.b::c");
	ASSERT_TRUE(sim->save_scene(scene, "res://level.fscene"));
	scene.destruct();
	const auto children = sim->open_scene("res://level.fscene").get_children();
	ASSERT_EQ(children.size(), 1u);
	EXPECT_EQ(children[0].get_name(), "a.b::c");
}

TEST_F(World_SceneSerialization, TheStartupSceneReplacesTheEmptyOne) {
	ASSERT_TRUE(
			FileSystem::get()->write_text(
					"res://start.fscene",
					R"({ "version": 1, "name": "new scene", "entities": [ { "name": "Box", "components": { "TestHealth": { "hp": 3 } } } ] })"
			)
	);
	ASSERT_TRUE(
			EngineSettings::get()->set_setting(
					"application/startup_scene", Variant(String("res://start.fscene")), SettingSource::CommandLine
			)
	);
	sim->init();
	Entity scene = sim->get_current_scene();
	EXPECT_STREQ(scene.name().c_str(), "new scene");
	EXPECT_TRUE(scene.has<ActiveScene>());
	ASSERT_TRUE(scene.lookup("Box"));
	EXPECT_EQ(scene.lookup("Box").get<TestHealth>().hp, 3);
	EXPECT_EQ(get_world().count<Scene>(), 1);
}

TEST_F(World_SceneSerialization, AMissingStartupSceneLeavesTheEmptyOne) {
	ASSERT_TRUE(
			EngineSettings::get()->set_setting(
					"application/startup_scene", Variant(String("res://gone.fscene")), SettingSource::CommandLine
			)
	);
	testing::internal::CaptureStderr();
	sim->init();
	EXPECT_NE(testing::internal::GetCapturedStderr().find("gone.fscene"), std::string::npos);
	EXPECT_STREQ(sim->get_current_scene().name().c_str(), "new scene");
	EXPECT_TRUE(sim->get_current_scene().has<ActiveScene>());
}
