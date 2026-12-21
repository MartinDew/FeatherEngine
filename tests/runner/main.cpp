#include <gtest/gtest.h>

import std;
import feather.test_types;

#include "support/test_support.h"

std::optional<feather::ProjectSettings>& get_project_settings_slot() {
	static std::optional<feather::ProjectSettings> slot;
	return slot;
}

namespace {

// Owns the process-wide ProjectSettings through the slot that ProjectSettingsScope replaces.
struct ProjectSettingsSlot {
	ProjectSettingsSlot() { get_project_settings_slot().emplace(); }
	~ProjectSettingsSlot() { get_project_settings_slot().reset(); }
};

// ClassDB and the settings singletons can only be built once per process, so every test shares this one set.
class EngineEnvironment : public testing::Environment {
	struct Singletons {
		feather::ClassDB class_db;
		feather::EngineSettings engine_settings;
		feather::LaunchSettings launch_settings;
		ProjectSettingsSlot project_settings;
		feather::FileSystem filesystem;
		feather::JobScheduler job_scheduler;
		feather::ResourceLoader resource_loader;
	};
	std::unique_ptr<Singletons> _singletons;

public:
	void SetUp() override {
		_singletons = std::make_unique<Singletons>();
		feather::register_framework_types();
		feather::register_math_types();
		feather::register_reflection_types();
		feather::register_core_types();
		feather::register_resources_types();
		feather::register_rendering_types();
		feather::register_world_types();
		feather::register_test_types_types();
		// DisplayServer::is_headless() caches its first answer, so fix it before anything asks.
		(void)feather::EngineSettings::get()->set_setting(
				"display/window_mode", feather::Variant(std::string("headless")), feather::SettingSource::CommandLine
		);
	}

	// Clearing first keeps ClassInfo destructors from outliving anything they reference.
	void TearDown() override {
		feather::ClassDB::clear();
		_singletons.reset();
	}
};

} // namespace

int main(int argc, char** argv) {
	testing::InitGoogleTest(&argc, argv);
	// The job scheduler's workers are already running, which fork()-only death tests can't survive.
	GTEST_FLAG_SET(death_test_style, "threadsafe");
	testing::AddGlobalTestEnvironment(new EngineEnvironment);
	return RUN_ALL_TESTS();
}
