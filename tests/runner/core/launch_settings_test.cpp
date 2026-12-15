#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

// Parses a fake command line and undoes its effect on the shared singletons when destroyed.
class ParseScope {
	Path _previous_project = LaunchSettings::get()->get_project_path();
	std::vector<std::string> _touched;

public:
	LaunchSettings::ParseResult parse(std::vector<std::string> args, std::vector<std::string> touched = {}) {
		_touched.insert(_touched.end(), touched.begin(), touched.end());
		args.insert(args.begin(), "feather");
		std::vector<char*> argv;
		for (std::string& arg : args)
			argv.push_back(arg.data());
		return LaunchSettings::get()->parse(static_cast<int>(argv.size()), argv.data());
	}
	~ParseScope() {
		for (const std::string& name : _touched)
			(void)EngineSettings::get()->clear_setting(name, SettingSource::CommandLine);
		std::vector<std::string> args { "feather", _previous_project.string() };
		std::vector<char*> argv;
		for (std::string& arg : args)
			argv.push_back(arg.data());
		LaunchSettings::get()->parse(static_cast<int>(argv.size()), argv.data());
	}
};

} // namespace

TEST(Core_LaunchSettings, NoArgumentsIsOk) {
	ParseScope scope;
	EXPECT_EQ(scope.parse({}), LaunchSettings::ParseResult::Ok);
}

TEST(Core_LaunchSettings, PositionalIsTheProjectPath) {
	ParseScope scope;
	EXPECT_EQ(scope.parse({ "/some/project" }), LaunchSettings::ParseResult::Ok);
	EXPECT_EQ(LaunchSettings::get()->get_project_path(), Path("/some/project"));
}

TEST(Core_LaunchSettings, HelpExitsSuccessfully) {
	ParseScope scope;
	testing::internal::CaptureStdout();
	const auto result = scope.parse({ "--help" });
	const std::string out = testing::internal::GetCapturedStdout();
	EXPECT_EQ(result, LaunchSettings::ParseResult::ExitSuccess);
	EXPECT_NE(out.find("--set"), std::string::npos);
	EXPECT_NE(out.find("--renderer"), std::string::npos);
	EXPECT_NE(out.find("--window-mode"), std::string::npos);
}

TEST(Core_LaunchSettings, ListSettingsPrintsEverySettingAndExits) {
	ParseScope scope;
	testing::internal::CaptureStdout();
	const auto result = scope.parse({ "--list-settings" });
	const std::string out = testing::internal::GetCapturedStdout();
	EXPECT_EQ(result, LaunchSettings::ParseResult::ExitSuccess);
	EXPECT_NE(out.find("rendering/renderer"), std::string::npos);
	EXPECT_NE(out.find("display/window_mode"), std::string::npos);
	EXPECT_NE(out.find("[command_line]"), std::string::npos);
}

TEST(Core_LaunchSettings, FlagWritesTheCommandLineLayer) {
	ParseScope scope;
	EXPECT_EQ(scope.parse({ "--renderer", "NullRenderer" }, { "rendering/renderer" }), LaunchSettings::ParseResult::Ok);
	EXPECT_EQ(RenderingServer::renderer_setting.get(), "NullRenderer");
	EXPECT_EQ(RenderingServer::renderer_setting.get_source(), SettingSource::CommandLine);
}

TEST(Core_LaunchSettings, FlagWithEqualsSyntax) {
	ParseScope scope;
	EXPECT_EQ(scope.parse({ "--renderer=NullRenderer" }, { "rendering/renderer" }), LaunchSettings::ParseResult::Ok);
	EXPECT_EQ(RenderingServer::renderer_setting.get(), "NullRenderer");
}

TEST(Core_LaunchSettings, BooleanFlagIsImplicitTrue) {
	ParseScope scope;
	EXPECT_EQ(scope.parse({ "--single-thread" }, { "rendering/single_thread" }), LaunchSettings::ParseResult::Ok);
	EXPECT_TRUE(RenderingServer::single_thread_setting.get());
}

TEST(Core_LaunchSettings, BooleanFlagAcceptsExplicitValue) {
	ParseScope scope;
	EXPECT_EQ(scope.parse({ "--single-thread=false" }, { "rendering/single_thread" }), LaunchSettings::ParseResult::Ok);
	EXPECT_FALSE(RenderingServer::single_thread_setting.get());
	EXPECT_EQ(RenderingServer::single_thread_setting.get_source(), SettingSource::CommandLine);
}

TEST(Core_LaunchSettings, ShortFlag) {
	ParseScope scope;
	EXPECT_EQ(scope.parse({ "-w", "headless" }, { "display/window_mode" }), LaunchSettings::ParseResult::Ok);
	EXPECT_EQ(DisplayServer::window_mode_setting.get(), "headless");
}

TEST(Core_LaunchSettings, SetOverridesAnySetting) {
	ParseScope scope;
	EXPECT_EQ(
			scope.parse(
					{ "--set", "application/name=From Cli", "--set=application/organization=acme" },
					{ "application/name", "application/organization" }
			),
			LaunchSettings::ParseResult::Ok
	);
	EXPECT_EQ(ProjectSettings::name_setting.get(), "From Cli");
	EXPECT_EQ(ProjectSettings::organization_setting.get(), "acme");
}

TEST(Core_LaunchSettings, SetValueMayContainEquals) {
	ParseScope scope;
	EXPECT_EQ(
			scope.parse({ "--set", "application/name=a=b" }, { "application/name" }), LaunchSettings::ParseResult::Ok
	);
	EXPECT_EQ(ProjectSettings::name_setting.get(), "a=b");
}

TEST(Core_LaunchSettings, SetWithoutEqualsFails) {
	ParseScope scope;
	testing::internal::CaptureStderr();
	const auto result = scope.parse({ "--set", "application/name" });
	testing::internal::GetCapturedStderr();
	EXPECT_EQ(result, LaunchSettings::ParseResult::ExitFailure);
}

TEST(Core_LaunchSettings, SetWithInvalidValueFails) {
	ParseScope scope;
	testing::internal::CaptureStderr();
	const auto result = scope.parse({ "--set", "rendering/single_thread=maybe" });
	testing::internal::GetCapturedStderr();
	EXPECT_EQ(result, LaunchSettings::ParseResult::ExitFailure);
	EXPECT_FALSE(RenderingServer::single_thread_setting.get());
}

TEST(Core_LaunchSettings, InvalidAllowedValueFails) {
	ParseScope scope;
	testing::internal::CaptureStderr();
	const auto result = scope.parse({ "--renderer", "NoSuchRenderer" });
	testing::internal::GetCapturedStderr();
	EXPECT_EQ(result, LaunchSettings::ParseResult::ExitFailure);
}

TEST(Core_LaunchSettings, SetForUnregisteredNameIsKeptAsUnconsumed) {
	ParseScope scope;
	EXPECT_EQ(scope.parse({ "--set", "ext/unknown_key=1" }), LaunchSettings::ParseResult::Ok);
	EXPECT_TRUE(
			std::ranges::contains(EngineSettings::get()->get_unconsumed_overrides(), std::string("ext/unknown_key"))
	);

	// Registering the setting consumes it, which also clears the pending entry.
	EngineSettings::get()->register_setting({ .name = "ext/unknown_key", .default_value = Variant(int64_t(0)) });
	EXPECT_EQ(EngineSettings::get()->get_setting_value<int64_t>("ext/unknown_key"), 1);
	EXPECT_FALSE(
			std::ranges::contains(EngineSettings::get()->get_unconsumed_overrides(), std::string("ext/unknown_key"))
	);
	EngineSettings::get()->unregister_setting("ext/unknown_key");
}

TEST(Core_LaunchSettings, UnknownFlagIsSkippedWithAWarning) {
	ParseScope scope;
	testing::internal::CaptureStderr();
	const auto result = scope.parse({ "--no-such-flag" });
	const std::string err = testing::internal::GetCapturedStderr();
	EXPECT_EQ(result, LaunchSettings::ParseResult::Ok);
	EXPECT_NE(err.find("--no-such-flag"), std::string::npos);
}

TEST(Core_LaunchSettings, ProjectPathAfterDoubleDash) {
	ParseScope scope;
	EXPECT_EQ(scope.parse({ "--", "/after/dashes" }), LaunchSettings::ParseResult::Ok);
	EXPECT_EQ(LaunchSettings::get()->get_project_path(), Path("/after/dashes"));
}

TEST(Core_LaunchSettings, FlagsAndPositionalMix) {
	ParseScope scope;
	EXPECT_EQ(
			scope.parse(
					{ "/proj", "--single-thread", "--renderer", "NullRenderer" },
					{ "rendering/single_thread", "rendering/renderer" }
			),
			LaunchSettings::ParseResult::Ok
	);
	EXPECT_EQ(LaunchSettings::get()->get_project_path(), Path("/proj"));
	EXPECT_TRUE(RenderingServer::single_thread_setting.get());
}
