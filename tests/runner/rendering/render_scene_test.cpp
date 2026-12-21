#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

RenderScene::EntityRender make_entity(uint32_t id, Vector3 position = Vector3::zero) {
	Transform transform;
	transform.position = position;
	return { transform, std::make_shared<MeshData>(), nullptr, id };
}

Light make_light(float intensity, LightType type = LightType::Point) {
	Light light;
	light.type = type;
	light.intensity = intensity;
	return light;
}

} // namespace

TEST(Rendering_RenderScene, StartsEmpty) {
	RenderScene scene;
	EXPECT_EQ(scene.get_entity_count(), 0u);
	EXPECT_TRUE(scene.get_entities().empty());
}

TEST(Rendering_RenderScene, AddEntity) {
	RenderScene scene;
	scene.add_entity(make_entity(1, Vector3(1, 2, 3)));
	scene.add_entity(make_entity(2));
	ASSERT_EQ(scene.get_entity_count(), 2u);
	EXPECT_EQ(scene.get_entities()[0].entity_id, 1u);
	EXPECT_EQ(scene.get_entities()[0].transform.position, Vector3(1, 2, 3));
	EXPECT_EQ(scene.get_entities()[1].entity_id, 2u);
	EXPECT_TRUE(scene.get_entities()[0].cast_shadows);
	EXPECT_TRUE(scene.get_entities()[0].receive_shadows);
}

TEST(Rendering_RenderScene, EmptySceneStillHasADefaultLight) {
	RenderScene scene;
	EXPECT_EQ(scene.get_light_count(), 1u);
	ASSERT_EQ(scene.get_lights().size(), 1u);
	EXPECT_EQ(scene.get_lights()[0].type, LightType::Directional);
	EXPECT_FLOAT_EQ(scene.get_lights()[0].intensity, 10.0f);
}

TEST(Rendering_RenderScene, AddedLightsReplaceTheDefault) {
	RenderScene scene;
	scene.add_light(make_light(2.0f));
	scene.add_light(make_light(3.0f, LightType::Spot));
	ASSERT_EQ(scene.get_light_count(), 2u);
	EXPECT_FLOAT_EQ(scene.get_lights()[0].intensity, 2.0f);
	EXPECT_EQ(scene.get_lights()[1].type, LightType::Spot);
}

TEST(Rendering_RenderScene, ReserveDoesNotChangeCounts) {
	RenderScene scene;
	scene.reserve_entities(100);
	scene.reserve_lights(10);
	EXPECT_EQ(scene.get_entity_count(), 0u);
	EXPECT_EQ(scene.get_light_count(), 1u);
	scene.add_entity(make_entity(1));
	EXPECT_EQ(scene.get_entity_count(), 1u);
}

TEST(Rendering_RenderScene, ClearEmptiesEntitiesAndLights) {
	RenderScene scene;
	scene.add_entity(make_entity(1));
	scene.add_light(make_light(2.0f));
	scene.clear();
	EXPECT_EQ(scene.get_entity_count(), 0u);
	EXPECT_EQ(scene.get_light_count(), 1u);
	EXPECT_EQ(scene.get_lights()[0].type, LightType::Directional);
}

TEST(Rendering_RenderScene, ClearDropsViewsAndBlitsButKeepsEnvironment) {
	RenderScene scene;
	scene.add_view({ .target = RID { 1 } });
	scene.add_blit({ .source = RID { 2 }, .destination = RID { 1 } });
	RenderScene::EnvironmentSettings env;
	env.fog_density = 0.5f;
	scene.set_environment(env);
	scene.clear();
	EXPECT_EQ(scene.get_views().size(), 0u);
	EXPECT_EQ(scene.get_blits().size(), 0u);
	EXPECT_FLOAT_EQ(scene.get_environment().fog_density, 0.5f);
}

TEST(Rendering_RenderScene, ViewsKeepSubmissionOrderAndCopiesShare) {
	RenderScene scene;
	const Projection projection = Projection::create_perspective_fov(60.0f, 2.0f, 0.1f, 100.0f);
	scene.add_view({ .target = RID { 1 }, .projection = projection });
	RenderScene copy = scene;
	copy.add_view({ .target = RID { 2 } });

	ASSERT_EQ(scene.get_views().size(), 1u);
	ASSERT_EQ(copy.get_views().size(), 2u);
	EXPECT_EQ(copy.get_views()[0].projection, projection);
	EXPECT_EQ(copy.get_views()[1].target, RID { 2 });
}

TEST(Rendering_RenderScene, EnvironmentDefaultsAndSetter) {
	RenderScene scene;
	EXPECT_FLOAT_EQ(scene.get_environment().fog_density, 0.0f);
	EXPECT_FLOAT_EQ(scene.get_environment().fog_end, 1000.0f);
	RenderScene::EnvironmentSettings env;
	env.fog_start = 3.0f;
	env.ambient_color = Color(1, 0, 0, 1);
	scene.set_environment(env);
	EXPECT_FLOAT_EQ(scene.get_environment().fog_start, 3.0f);
	EXPECT_EQ(scene.get_environment().ambient_color, Color(1, 0, 0, 1));
}

TEST(Rendering_RenderScene, CopiesDoNotSeeLaterWrites) {
	RenderScene original;
	original.add_entity(make_entity(1));
	RenderScene copy = original;
	EXPECT_EQ(copy.get_entity_count(), 1u);

	copy.add_entity(make_entity(2));
	original.add_light(make_light(1.0f));
	EXPECT_EQ(original.get_entity_count(), 1u);
	EXPECT_EQ(copy.get_entity_count(), 2u);
	EXPECT_EQ(copy.get_light_count(), 1u);
	EXPECT_EQ(copy.get_lights()[0].type, LightType::Directional);
}

TEST(Rendering_RenderScene, ClearingACopyLeavesTheSourceIntact) {
	RenderScene original;
	original.add_entity(make_entity(1));
	original.add_light(make_light(4.0f));
	RenderScene copy = original;
	copy.clear();
	EXPECT_EQ(original.get_entity_count(), 1u);
	EXPECT_FLOAT_EQ(original.get_lights()[0].intensity, 4.0f);
	EXPECT_EQ(copy.get_entity_count(), 0u);
}

TEST(Rendering_RenderScene, CopyAssignmentShares) {
	RenderScene source;
	source.add_entity(make_entity(7));
	RenderScene target;
	target.add_entity(make_entity(1));
	target = source;
	ASSERT_EQ(target.get_entity_count(), 1u);
	EXPECT_EQ(target.get_entities()[0].entity_id, 7u);
	target.add_entity(make_entity(8));
	EXPECT_EQ(source.get_entity_count(), 1u);
}

TEST(Rendering_RenderScene, MoveConstructionTransfersContents) {
	RenderScene source;
	source.add_entity(make_entity(1));
	source.add_light(make_light(2.0f));
	RenderScene target(std::move(source));
	EXPECT_EQ(target.get_entity_count(), 1u);
	EXPECT_FLOAT_EQ(target.get_lights()[0].intensity, 2.0f);
}

TEST(Rendering_RenderScene, MoveAssignmentTransfersContents) {
	RenderScene source;
	source.add_entity(make_entity(1));
	source.add_entity(make_entity(2));
	RenderScene target;
	target = std::move(source);
	EXPECT_EQ(target.get_entity_count(), 2u);
}

TEST(Rendering_RenderScene, MovedFromSceneIsReusable) {
	RenderScene source;
	source.add_entity(make_entity(1));
	RenderScene target(std::move(source));
	source.clear();
	source.add_entity(make_entity(5));
	source.add_light(make_light(1.0f));
	EXPECT_EQ(source.get_entity_count(), 1u);
	EXPECT_EQ(target.get_entity_count(), 1u);
}

TEST(Rendering_Light, Defaults) {
	Light light;
	EXPECT_EQ(light.type, LightType::Directional);
	EXPECT_FLOAT_EQ(light.intensity, 1.0f);
	EXPECT_FLOAT_EQ(light.range, 100.0f);
	EXPECT_FLOAT_EQ(light.spot_angle, 45.0f);
	EXPECT_TRUE(light.cast_shadows);
}
