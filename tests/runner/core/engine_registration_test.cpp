#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Core_DisplayServer, RegistersWindowModeSetting) {
	const auto info = EngineSettings::get()->get_setting_info("display/window_mode");
	ASSERT_TRUE(info.has_value());
	EXPECT_EQ(info->default_value, Variant(std::string("windowed")));
	EXPECT_EQ(info->cli_long, "window-mode");
	EXPECT_EQ(info->cli_short, 'w');
	ASSERT_TRUE(info->user_scope.has_value());
	EXPECT_EQ(*info->user_scope, SettingScope::Machine);
}

TEST(Core_DisplayServer, WindowModeOnlyAllowsKnownModes) {
	auto& settings = *EngineSettings::get();
	EXPECT_FALSE(
			settings.set_setting("display/window_mode", Variant(std::string("fullscreen")), SettingSource::Project)
	);
	EXPECT_TRUE(settings.set_setting("display/window_mode", Variant(std::string("headless")), SettingSource::Project));
	(void)settings.clear_setting("display/window_mode", SettingSource::Project);
}

TEST(Core_DisplayServer, TestRunnerIsHeadless) {
	EXPECT_TRUE(DisplayServer::is_headless());
	EXPECT_EQ(EngineSettings::get()->get_setting_source("display/window_mode"), SettingSource::CommandLine);
}

TEST(Core_Engine, ModeFlagsFollowBuildConfiguration) {
	auto& settings = *EngineSettings::get();
	EXPECT_FALSE(Engine::is_editor());
#if BETA
	EXPECT_TRUE(settings.has_setting("engine/demo"));
	EXPECT_TRUE(settings.has_setting("engine/dump_db"));
	EXPECT_FALSE(Engine::is_demo());
	EXPECT_FALSE(Engine::is_dump_db());
	const auto dump = settings.get_setting_info("engine/dump_db");
	ASSERT_TRUE(dump.has_value());
	EXPECT_EQ(dump->cli_long, "dump-db");
	EXPECT_EQ(dump->get_type(), VariantType::BOOL);
#else
	EXPECT_FALSE(settings.has_setting("engine/demo"));
	EXPECT_FALSE(settings.has_setting("engine/dump_db"));
#endif
}

TEST(Core_Engine, SimulationTimeIsSixtyHertz) {
	EXPECT_DOUBLE_EQ(Engine::simulation_time, 1.0 / 60.0);
}

TEST(Core_RenderingSettings, RegisteredByRenderingServer) {
	const auto renderer = EngineSettings::get()->get_setting_info("rendering/renderer");
	ASSERT_TRUE(renderer.has_value());
	EXPECT_EQ(renderer->cli_long, "renderer");
	const auto single = EngineSettings::get()->get_setting_info("rendering/single_thread");
	ASSERT_TRUE(single.has_value());
	EXPECT_EQ(single->get_type(), VariantType::BOOL);
	EXPECT_EQ(single->cli_long, "single-thread");
}
