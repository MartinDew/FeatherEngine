#include <gtest/gtest.h>

import std;
import feather.test_types;

#include "../support/test_support.h"

using namespace feather;

TEST(Core_ProjectSettings, ProjectNameIsTheFprojStem) {
	ProjectScope project("my_game");
	auto& settings = *ProjectSettings::get();
	EXPECT_EQ(settings.get_project_name(), "my_game");
	EXPECT_EQ(settings.get_project_path(), project.get_path());
	EXPECT_EQ(settings.get_application_name(), "my_game");
}

TEST(Core_ProjectSettings, DefaultOrganizationIsFeather) {
	ProjectScope project;
	EXPECT_EQ(ProjectSettings::get()->get_organization(), "feather");
}

TEST(Core_ProjectSettings, NameSettingOverridesProjectName) {
	ProjectScope project("proj");
	auto& engine = *EngineSettings::get();
	ASSERT_TRUE(engine.set_setting("application/name", Variant(std::string("Shown")), SettingSource::Project));
	EXPECT_EQ(ProjectSettings::get()->get_application_name(), "Shown");
	engine.clear_setting("application/name", SettingSource::Project);
	EXPECT_EQ(ProjectSettings::get()->get_application_name(), "proj");
}

TEST(Core_ProjectSettings, OrganizationSetting) {
	auto& engine = *EngineSettings::get();
	ASSERT_TRUE(engine.set_setting("application/organization", Variant(std::string("acme")), SettingSource::Project));
	EXPECT_EQ(ProjectSettings::get()->get_organization(), "acme");
	engine.clear_setting("application/organization", SettingSource::Project);
}

TEST(Core_ProjectSettings, InitAcceptsRelativePathsAsAbsolute) {
	ProjectScope project;
	const Path previous = std::filesystem::current_path();
	std::filesystem::current_path(project.get_path().parent_path());
	ASSERT_TRUE(ProjectSettings::get()->init(project.get_path().filename()));
	EXPECT_TRUE(ProjectSettings::get()->get_project_path().is_absolute());
	EXPECT_EQ(ProjectSettings::get()->get_project_path(), project.get_path());
	std::filesystem::current_path(previous);
}

TEST(Core_ProjectSettings, InitFailsForMissingDirectory) {
	ProjectScope project;
	TempDir dir;
	EXPECT_FALSE(ProjectSettings::get()->init(dir / "does_not_exist"));
}

TEST(Core_ProjectSettings, InitFailsWithoutFprojAndForgetsTheOldName) {
	ProjectScope project("first");
	ASSERT_EQ(ProjectSettings::get()->get_project_name(), "first");
	TempDir empty;
	EXPECT_FALSE(ProjectSettings::get()->init(empty.get_path()));
	EXPECT_EQ(ProjectSettings::get()->get_project_name(), "");
	EXPECT_EQ(ProjectSettings::get()->get_application_name(), "untitled");
}

TEST(Core_ProjectSettings, FprojFileMustBeAFileWithTheExtension) {
	ProjectScope project;
	TempDir dir;
	std::filesystem::create_directories(dir / "dir.fproj");
	std::ofstream(dir / "notes.txt") << "x";
	EXPECT_FALSE(ProjectSettings::get()->init(dir.get_path()));
}

TEST(Core_ProjectSettings, InitLocalizesSchemePaths) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->create_directories("res://nested"));
	std::ofstream(project / "nested" / "inner.fproj") << "{}";
	ASSERT_TRUE(ProjectSettings::get()->init("res://nested"));
	EXPECT_EQ(ProjectSettings::get()->get_project_name(), "inner");
	EXPECT_EQ(ProjectSettings::get()->get_project_path(), project.get_path() / "nested");
}
