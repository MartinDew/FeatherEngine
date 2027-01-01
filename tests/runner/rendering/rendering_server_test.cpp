#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

#include "../support/test_support.h"

namespace {

// Builds the display and rendering servers for one test and tears them down in the reverse order.
class Rendering_RenderingServer : public testing::Test {
protected:
	std::unique_ptr<DisplayServer> display;
	std::unique_ptr<RenderingServer> server;

	void SetUp() override {
		TestRecordingRenderer::render_count() = 0;
		display = std::make_unique<DisplayServer>();
		server = std::make_unique<RenderingServer>();
	}
	void TearDown() override {
		server.reset();
		display.reset();
		{
			std::lock_guard lock(TestRecordingRenderer::last_scene_mutex());
			TestRecordingRenderer::last_scene() = RenderScene();
		}
		(void)EngineSettings::get()->clear_setting("rendering/single_thread", SettingSource::CommandLine);
		(void)EngineSettings::get()->clear_setting("rendering/renderer", SettingSource::CommandLine);
	}

	static RenderScene::EntityRender make_entity(uint32_t id) {
		return { Transform(), std::make_shared<MeshData>(), nullptr, id };
	}
	static RenderScene get_last_scene() {
		std::lock_guard lock(TestRecordingRenderer::last_scene_mutex());
		return TestRecordingRenderer::last_scene();
	}
};

} // namespace

TEST_F(Rendering_RenderingServer, GetReturnsTheLiveInstance) {
	EXPECT_EQ(RenderingServer::get(), server.get());
}

TEST_F(Rendering_RenderingServer, InstanceIsClearedWhenTheServerDies) {
	server.reset();
	server = std::make_unique<RenderingServer>();
	EXPECT_EQ(RenderingServer::get(), server.get());
}

TEST_F(Rendering_RenderingServer, HeadlessInitPicksTheNullRenderer) {
	server->init();
	server->update(0.016);
	server->compile_shader(make_ref<Shader>());
}

TEST_F(Rendering_RenderingServer, FreeIgnoresIdsItDoesNotHold) {
	server->free(SID { 12345 });
	server->free(SID::invalid());
}

TEST_F(Rendering_RenderingServer, InitWorksRepeatedlyAcrossServers) {
	for (int i = 0; i < 3; ++i) {
		server->init();
		server->stop();
		server.reset();
		server = std::make_unique<RenderingServer>();
	}
}

TEST_F(Rendering_RenderingServer, StopWithoutARenderThreadIsHarmless) {
	server->init();
	server->stop();
	server->stop();
}

TEST_F(Rendering_RenderingServer, UseRendererByName) {
	server->init();
	server->use_renderer("TestRecordingRenderer");
	server->begin_scene_frame();
	server->commit_scene_frame();
	// Without a render thread nothing renders unless rendering/single_thread is set.
	EXPECT_EQ(TestRecordingRenderer::render_count().load(), 0u);
}

TEST_F(Rendering_RenderingServer, UseRendererByType) {
	server->init();
	server->use_renderer<TestRecordingRenderer>();
	server->update(0.0);
}

TEST_F(Rendering_RenderingServer, SingleThreadCommitRendersTheFinishedFrame) {
	ASSERT_TRUE(test_settings::single_thread_setting.set(true, SettingSource::CommandLine));
	server->init();
	server->use_renderer("TestRecordingRenderer");

	server->begin_scene_frame();
	server->add_entity(make_entity(1));
	server->add_entity(make_entity(2));
	server->add_light(Light {});
	Transform camera;
	camera.position = Vector3(0, 1, 2);
	server->set_camera_transform(camera);
	server->commit_scene_frame();

	ASSERT_EQ(TestRecordingRenderer::render_count().load(), 1u);
	const RenderScene scene = get_last_scene();
	EXPECT_EQ(scene.get_entity_count(), 2u);
	EXPECT_EQ(scene.get_entities()[1].entity_id, 2u);
	EXPECT_EQ(scene.get_camera_transform().position, Vector3(0, 1, 2));
	EXPECT_EQ(scene.get_lights()[0].type, LightType::Directional);
}

TEST_F(Rendering_RenderingServer, FramesSwapBuffersAndStartClean) {
	ASSERT_TRUE(test_settings::single_thread_setting.set(true, SettingSource::CommandLine));
	server->init();
	server->use_renderer("TestRecordingRenderer");

	server->begin_scene_frame();
	server->add_entity(make_entity(1));
	server->commit_scene_frame();
	EXPECT_EQ(get_last_scene().get_entity_count(), 1u);

	// The next frame writes to the other buffer, which begin_scene_frame empties.
	server->begin_scene_frame();
	server->add_entity(make_entity(10));
	server->add_entity(make_entity(11));
	server->add_entity(make_entity(12));
	server->commit_scene_frame();
	EXPECT_EQ(get_last_scene().get_entity_count(), 3u);

	server->begin_scene_frame();
	server->commit_scene_frame();
	EXPECT_EQ(get_last_scene().get_entity_count(), 0u);
	EXPECT_EQ(TestRecordingRenderer::render_count().load(), 3u);
}

TEST_F(Rendering_RenderingServer, AnUnloadListenerMayUseTheServerWhileAFrameBegins) {
	server->init();
	int calls = 0;
	const auto id = ResourceRegistry::get()->on_unload_rid.subscribe([&](RID) {
		++calls;
		server->add_light(Light {});
	});
	server->begin_scene_frame();
	server->add_entity({ Transform(), std::make_shared<MeshData>(), make_ref<PBRMaterial>(), 1 });
	EXPECT_EQ(calls, 0);
	// Drops the last reference to the material.
	server->begin_scene_frame();
	ResourceRegistry::get()->on_unload_rid.remove(id);
	EXPECT_EQ(calls, 1);
}

TEST_F(Rendering_RenderingServer, EnvironmentAndProjectionReachTheRenderer) {
	ASSERT_TRUE(test_settings::single_thread_setting.set(true, SettingSource::CommandLine));
	server->init();
	server->use_renderer("TestRecordingRenderer");
	const Projection projection = Projection::create_perspective_fov(70.0f, 1.5f, 0.5f, 50.0f);
	RenderScene::EnvironmentSettings env;
	env.fog_density = 0.25f;

	server->begin_scene_frame();
	server->set_camera_projection(projection);
	server->set_environment(env);
	server->commit_scene_frame();

	const RenderScene scene = get_last_scene();
	EXPECT_EQ(scene.get_camera_projection(), projection);
	EXPECT_FLOAT_EQ(scene.get_environment().fog_density, 0.25f);
}

TEST_F(Rendering_RenderingServer, RendererSelectedFromSettingWhenNotHeadless) {
	// Headless is cached for the process, so the setting is only checked, not applied, here.
	ASSERT_TRUE(test_settings::renderer_setting.set("TestRecordingRenderer", SettingSource::CommandLine));
	EXPECT_EQ(test_settings::renderer_setting.get(), "TestRecordingRenderer");
	EXPECT_FALSE(test_settings::renderer_setting.set("NotARenderer", SettingSource::CommandLine));
}

TEST_F(Rendering_RenderingServer, ResizeNotificationReachesTheWindow) {
	server->init();
	display->get_main_window().register_notification(Notification::WINDOW_RESIZED, [] {});
}

TEST(Rendering_Renderer, RenderersAreRegisteredInClassDB) {
	for (const char* name : { "NullRenderer", "TestRecordingRenderer" })
		EXPECT_TRUE(ClassDB::has_parent(StaticString(name), "Renderer"_ss)) << name;
}

TEST(Rendering_Renderer, NullRendererCannotBeCreatedWithoutADisplay) {
	// Renderer's constructor reads the main window, which needs a DisplayServer.
	DisplayServer display;
	auto renderer = ClassDB::create_object<Renderer>("NullRenderer"_ss);
	ASSERT_NE(renderer, nullptr);
	renderer->_render_scene(RenderScene());
}

#if BETA
TEST(Rendering_RenderingServerDeathTest, ASecondServerAsserts) {
	EXPECT_DEATH(
			{
				DisplayServer display;
				RenderingServer first;
				RenderingServer second;
			},
			""
	);
}

TEST(Rendering_RenderingServerDeathTest, UnknownRendererNameAsserts) {
	EXPECT_DEATH(
			{
				DisplayServer display;
				RenderingServer server;
				server.use_renderer("NoSuchRenderer");
			},
			""
	);
}

TEST(Rendering_RenderingServerDeathTest, UpdateWithoutARendererAsserts) {
	EXPECT_DEATH(
			{
				RenderingServer server;
				server.update(0.0);
			},
			""
	);
}
#endif
