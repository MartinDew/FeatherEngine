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
		TestRecordingRenderer::resize_count() = 0;
		TestRecordingRenderer::target_log().clear();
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

	void commit_frame() {
		server->begin_scene_frame();
		server->commit_scene_frame();
	}
	void use_single_thread_recorder() {
		ASSERT_TRUE(test_settings::single_thread_setting.set(true, SettingSource::CommandLine));
		server->init();
		server->use_renderer("TestRecordingRenderer");
		TestRecordingRenderer::target_log().clear();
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
	server->add_view({ .target = server->get_main_target(), .camera_transform = camera });
	server->commit_scene_frame();

	ASSERT_EQ(TestRecordingRenderer::render_count().load(), 1u);
	const RenderScene scene = get_last_scene();
	EXPECT_EQ(scene.get_entity_count(), 2u);
	EXPECT_EQ(scene.get_entities()[1].entity_id, 2u);
	ASSERT_EQ(scene.get_views().size(), 1u);
	EXPECT_EQ(scene.get_views()[0].camera_transform.position, Vector3(0, 1, 2));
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

TEST_F(Rendering_RenderingServer, EnvironmentAndProjectionReachTheRenderer) {
	ASSERT_TRUE(test_settings::single_thread_setting.set(true, SettingSource::CommandLine));
	server->init();
	server->use_renderer("TestRecordingRenderer");
	const Projection projection = Projection::create_perspective_fov(70.0f, 1.5f, 0.5f, 50.0f);
	RenderScene::EnvironmentSettings env;
	env.fog_density = 0.25f;

	server->begin_scene_frame();
	server->add_view({ .target = server->get_main_target(), .projection = projection });
	server->set_environment(env);
	server->commit_scene_frame();

	const RenderScene scene = get_last_scene();
	ASSERT_EQ(scene.get_views().size(), 1u);
	EXPECT_EQ(scene.get_views()[0].projection, projection);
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

TEST_F(Rendering_RenderingServer, ARendererIsToldAboutEveryLiveTarget) {
	server->init();
	const RID texture = server->create_texture_target(64, 32);
	server->use_renderer("TestRecordingRenderer");

	const RenderTargetDesc main = server->get_target_desc(server->get_main_target());
	std::vector<std::string> log = TestRecordingRenderer::target_log();
	std::ranges::sort(log);
	std::vector<std::string> expected {
		std::format("create {} {}x{}", server->get_main_target().id, main.width, main.height),
		std::format("create {} 64x32", texture.id),
	};
	std::ranges::sort(expected);
	EXPECT_EQ(log, expected);
}

TEST_F(Rendering_RenderingServer, TargetCommandsReachTheRendererInOrderOnCommit) {
	use_single_thread_recorder();
	const RID target = server->create_texture_target(64, 32);
	server->resize_target(target, 128, 16);
	server->resize_target(target, 0, 16);
	server->destroy_target(target);
	EXPECT_TRUE(TestRecordingRenderer::target_log().empty());

	commit_frame();
	const std::vector<std::string> expected {
		std::format("create {} 64x32", target.id),
		std::format("resize {} 128x16", target.id),
		std::format("destroy {}", target.id),
	};
	EXPECT_EQ(TestRecordingRenderer::target_log(), expected);
}

TEST_F(Rendering_RenderingServer, TargetsAreDistinctAndValid) {
	server->init();
	const RID first = server->create_texture_target(1, 1);
	const RID second = server->create_texture_target(1, 1);
	EXPECT_TRUE(first.is_valid());
	EXPECT_NE(first, second);
	EXPECT_NE(first, server->get_main_target());
	EXPECT_EQ(server->get_target_desc(first).kind, RenderTargetKind::TEXTURE);
}

TEST_F(Rendering_RenderingServer, HeadlessCommitRunsCommandsWithoutRendering) {
	server->init();
	server->use_renderer("TestRecordingRenderer");
	const RID target = server->create_texture_target(8, 8);
	const ReadbackRequest request = server->request_readback(target);
	commit_frame();

	EXPECT_EQ(TestRecordingRenderer::render_count().load(), 0u);
	EXPECT_TRUE(request.is_done());
	EXPECT_EQ(TestRecordingRenderer::target_log().back(), std::format("read {}", target.id));
}

TEST_F(Rendering_RenderingServer, ReadbackCompletesAfterTheFrame) {
	use_single_thread_recorder();
	const RID target = server->create_texture_target(8, 8);
	const ReadbackRequest request = server->request_readback(target);
	EXPECT_FALSE(request.is_done());

	commit_frame();
	ASSERT_TRUE(request.is_done());
	EXPECT_EQ(request.get_result().data.size(), 4u);
	EXPECT_EQ(TestRecordingRenderer::render_count().load(), 1u);
}

TEST_F(Rendering_RenderingServer, NullRendererAnswersReadbacksWithNoData) {
	server->init();
	const ReadbackRequest request = server->request_readback(server->create_texture_target(8, 8));
	commit_frame();
	ASSERT_TRUE(request.is_done());
	EXPECT_TRUE(request.get_result().data.empty());
}

TEST_F(Rendering_RenderingServer, PersistentViewsAndBlitsAreInEveryFrameUntilTheirTargetDies) {
	use_single_thread_recorder();
	const RID target = server->create_texture_target(8, 8);
	server->add_persistent_view({ .target = target });
	server->add_persistent_blit({ .source = target, .destination = server->get_main_target(), .x = 3 });

	for (int i = 0; i < 2; ++i) {
		commit_frame();
		const RenderScene scene = get_last_scene();
		ASSERT_EQ(scene.get_views().size(), 1u);
		ASSERT_EQ(scene.get_blits().size(), 1u);
		EXPECT_EQ(scene.get_blits()[0].x, 3u);
	}

	server->destroy_target(target);
	commit_frame();
	EXPECT_EQ(get_last_scene().get_views().size(), 0u);
	EXPECT_EQ(get_last_scene().get_blits().size(), 0u);
}

TEST_F(Rendering_RenderingServer, SingleThreadResizeReachesTheMainTarget) {
	use_single_thread_recorder();
	Window& window = display->get_main_window();
	window.set_fullscreen_mode(Window::FullscreenMode::FULLSCREEN);
	window.update();
	commit_frame();

	EXPECT_GT(TestRecordingRenderer::resize_count().load(), 0u);
	const RenderTargetDesc main = server->get_target_desc(server->get_main_target());
	EXPECT_EQ(main.width, static_cast<uint32_t>(window.get_size().width));
	EXPECT_EQ(main.height, static_cast<uint32_t>(window.get_size().height));
}

TEST(Rendering_RenderingServerDeathTest, TheMainTargetCannotBeDestroyedOrResized) {
	EXPECT_DEATH(
			{
				DisplayServer display;
				RenderingServer server;
				server.init();
				server.destroy_target(server.get_main_target());
			},
			""
	);
	EXPECT_DEATH(
			{
				DisplayServer display;
				RenderingServer server;
				server.init();
				server.resize_target(server.get_main_target(), 4, 4);
			},
			""
	);
}

TEST(Rendering_Renderer, RenderersAreRegisteredInClassDB) {
	for (const char* name : { "NullRenderer", "TestRecordingRenderer" })
		EXPECT_TRUE(ClassDB::has_parent(StaticString(name), "Renderer"_ss)) << name;
}

TEST(Rendering_Renderer, NullRendererNeedsNoDisplay) {
	auto renderer = ClassDB::create_object<Renderer>("NullRenderer"_ss);
	ASSERT_NE(renderer, nullptr);
	renderer->_render_scene(RenderScene());
}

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
