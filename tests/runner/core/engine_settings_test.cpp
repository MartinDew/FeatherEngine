#include <gtest/gtest.h>

import std;
import feather.test_types;

#include "../support/test_support.h"

using namespace feather;

namespace {

// Registers a throwaway setting and removes it when the test ends.
class ScopedSetting {
	std::string _name;

public:
	explicit ScopedSetting(SettingInfo info) : _name(info.name) {
		EngineSettings::get()->register_setting(std::move(info));
	}
	~ScopedSetting() { EngineSettings::get()->unregister_setting(_name); }
	ScopedSetting(const ScopedSetting&) = delete;
	ScopedSetting& operator=(const ScopedSetting&) = delete;
};

SettingInfo make_info(std::string name, Variant default_value, std::optional<SettingScope> scope = std::nullopt) {
	SettingInfo info;
	info.name = std::move(name);
	info.default_value = std::move(default_value);
	info.description = "test setting";
	info.user_scope = scope;
	return info;
}

EngineSettings& settings() {
	return *EngineSettings::get();
}

} // namespace

TEST(Core_EngineSettings, RegisterAndQuery) {
	ScopedSetting scoped(make_info("test/answer", Variant(int64_t(42))));
	EXPECT_TRUE(settings().has_setting("test/answer"));
	EXPECT_FALSE(settings().has_setting("test/missing"));
	EXPECT_EQ(settings().get_setting("test/answer"), Variant(int64_t(42)));
	EXPECT_EQ(settings().get_setting_value<int64_t>("test/answer"), 42);
	EXPECT_EQ(settings().get_setting_source("test/answer"), SettingSource::Default);

	const auto names = settings().get_setting_names();
	EXPECT_TRUE(std::ranges::contains(names, std::string("test/answer")));

	const auto info = settings().get_setting_info("test/answer");
	ASSERT_TRUE(info.has_value());
	EXPECT_EQ(info->get_category(), "test");
	EXPECT_EQ(info->get_key(), "answer");
	EXPECT_EQ(info->get_type(), VariantType::INT);
	EXPECT_FALSE(settings().get_setting_info("test/missing").has_value());
}

TEST(Core_EngineSettings, UnregisterRemovesSetting) {
	{
		ScopedSetting scoped(make_info("test/temp", Variant(true)));
		EXPECT_TRUE(settings().has_setting("test/temp"));
	}
	EXPECT_FALSE(settings().has_setting("test/temp"));
	settings().unregister_setting("test/never_existed");
}

TEST(Core_EngineSettings, CategoryAndKeyWithoutSlash) {
	SettingInfo info = make_info("flat", Variant(true));
	EXPECT_EQ(info.get_category(), "");
	EXPECT_EQ(info.get_key(), "flat");
}

TEST(Core_EngineSettings, LayerPrecedence) {
	ScopedSetting scoped(make_info("test/layers", Variant(int64_t(0)), SettingScope::Machine));
	auto& s = settings();

	ASSERT_TRUE(s.set_setting("test/layers", Variant(int64_t(1)), SettingSource::Project));
	EXPECT_EQ(s.get_setting_value<int64_t>("test/layers"), 1);
	EXPECT_EQ(s.get_setting_source("test/layers"), SettingSource::Project);

	ASSERT_TRUE(s.set_setting("test/layers", Variant(int64_t(2)), SettingSource::User));
	EXPECT_EQ(s.get_setting_value<int64_t>("test/layers"), 2);
	EXPECT_EQ(s.get_setting_source("test/layers"), SettingSource::User);

	ASSERT_TRUE(s.set_setting("test/layers", Variant(int64_t(3)), SettingSource::CommandLine));
	EXPECT_EQ(s.get_setting_value<int64_t>("test/layers"), 3);
	EXPECT_EQ(s.get_setting_source("test/layers"), SettingSource::CommandLine);

	// A lower layer written while a higher one is set does not change the value.
	ASSERT_TRUE(s.set_setting("test/layers", Variant(int64_t(10)), SettingSource::Project));
	EXPECT_EQ(s.get_setting_value<int64_t>("test/layers"), 3);

	ASSERT_TRUE(s.clear_setting("test/layers", SettingSource::CommandLine));
	EXPECT_EQ(s.get_setting_value<int64_t>("test/layers"), 2);
	ASSERT_TRUE(s.clear_setting("test/layers", SettingSource::User));
	EXPECT_EQ(s.get_setting_value<int64_t>("test/layers"), 10);
	ASSERT_TRUE(s.clear_setting("test/layers", SettingSource::Project));
	EXPECT_EQ(s.get_setting_value<int64_t>("test/layers"), 0);
	EXPECT_EQ(s.get_setting_source("test/layers"), SettingSource::Default);
}

TEST(Core_EngineSettings, DefaultLayerIsImmutable) {
	ScopedSetting scoped(make_info("test/fixed", Variant(int64_t(5))));
	EXPECT_FALSE(settings().set_setting("test/fixed", Variant(int64_t(6)), SettingSource::Default));
	EXPECT_FALSE(settings().clear_setting("test/fixed", SettingSource::Default));
	EXPECT_EQ(settings().get_setting_value<int64_t>("test/fixed"), 5);
}

TEST(Core_EngineSettings, ClearingAnUnsetLayerSucceeds) {
	ScopedSetting scoped(make_info("test/unset", Variant(int64_t(5))));
	EXPECT_TRUE(settings().clear_setting("test/unset", SettingSource::Project));
	EXPECT_EQ(settings().get_setting_value<int64_t>("test/unset"), 5);
}

TEST(Core_EngineSettings, UnknownSettingValueWaitsForRegistration) {
	EXPECT_FALSE(settings().set_setting("test/missing", Variant(true), SettingSource::Default));
	EXPECT_FALSE(settings().clear_setting("test/missing", SettingSource::Project));
	EXPECT_TRUE(settings().set_setting("test/missing", Variant(true), SettingSource::Project));
	EXPECT_TRUE(has_unconsumed_override("test/missing", SettingSource::Project));

	// Registering consumes the pending value so the name is not left behind for the next test.
	ScopedSetting scoped(make_info("test/missing", Variant(false)));
	EXPECT_TRUE(settings().get_setting_value<bool>("test/missing"));
	EXPECT_FALSE(has_unconsumed_override("test/missing", SettingSource::Project));
}

TEST(Core_EngineSettings, TypeValidation) {
	ScopedSetting scoped(make_info("test/typed", Variant(int64_t(1))));
	const auto bad = settings().set_setting("test/typed", Variant(std::string("one")), SettingSource::Project);
	ASSERT_FALSE(bad);
	EXPECT_NE(bad.error().find("test/typed"), std::string::npos);
	EXPECT_FALSE(settings().set_setting("test/typed", Variant(true), SettingSource::Project));
	EXPECT_EQ(settings().get_setting_value<int64_t>("test/typed"), 1);
	EXPECT_EQ(settings().get_setting_source("test/typed"), SettingSource::Default);
}

TEST(Core_EngineSettings, UserLayerNeedsUserScope) {
	ScopedSetting locked(make_info("test/locked", Variant(int64_t(1))));
	ScopedSetting open(make_info("test/open", Variant(int64_t(1)), SettingScope::Roaming));

	EXPECT_FALSE(settings().set_setting("test/locked", Variant(int64_t(2)), SettingSource::User));
	EXPECT_EQ(settings().get_setting_value<int64_t>("test/locked"), 1);
	EXPECT_FALSE(settings().clear_setting("test/locked", SettingSource::User));

	EXPECT_TRUE(settings().set_setting("test/open", Variant(int64_t(2)), SettingSource::User));
	EXPECT_EQ(settings().get_setting_value<int64_t>("test/open"), 2);
	EXPECT_TRUE(settings().set_setting("test/locked", Variant(int64_t(3)), SettingSource::Project));
	EXPECT_TRUE(settings().set_setting("test/locked", Variant(int64_t(4)), SettingSource::CommandLine));
}

TEST(Core_EngineSettings, AllowedValues) {
	SettingInfo info = make_info("test/mode", Variant(std::string()));
	info.get_allowed_values = [] { return std::vector<String> { "a", "b" }; };
	ScopedSetting scoped(std::move(info));

	EXPECT_TRUE(settings().set_setting("test/mode", Variant(std::string("a")), SettingSource::Project));
	const auto bad = settings().set_setting("test/mode", Variant(std::string("c")), SettingSource::CommandLine);
	ASSERT_FALSE(bad);
	EXPECT_NE(bad.error().find("a, b"), std::string::npos);
	EXPECT_EQ(settings().get_setting_value<std::string>("test/mode"), "a");

	// The default stays valid though it is outside the list.
	EXPECT_TRUE(settings().set_setting("test/mode", Variant(std::string()), SettingSource::CommandLine));
	EXPECT_EQ(settings().get_setting_value<std::string>("test/mode"), "");
}

TEST(Core_EngineSettings, AllowedValuesAreEvaluatedOnUse) {
	std::vector<String> allowed { "x" };
	SettingInfo info = make_info("test/dynamic", Variant(std::string("x")));
	info.get_allowed_values = [&allowed] { return allowed; };
	ScopedSetting scoped(std::move(info));

	EXPECT_FALSE(settings().set_setting("test/dynamic", Variant(std::string("y")), SettingSource::Project));
	allowed.push_back("y");
	EXPECT_TRUE(settings().set_setting("test/dynamic", Variant(std::string("y")), SettingSource::Project));
	const auto stored = settings().get_setting_info("test/dynamic");
	ASSERT_TRUE(stored && stored->get_allowed_values);
	EXPECT_EQ(stored->get_allowed_values().size(), 2u);
}

TEST(Core_EngineSettings, SetFromStringParsesEachType) {
	ScopedSetting b(make_info("test/b", Variant(false)));
	ScopedSetting i(make_info("test/i", Variant(int64_t(0))));
	ScopedSetting f(make_info("test/f", Variant(real_t(0))));
	ScopedSetting str(make_info("test/s", Variant(std::string())));
	ScopedSetting p(make_info("test/p", Variant(Path())));
	auto& s = settings();

	for (const char* truthy : { "true", "TRUE", "1", "on", "Yes" }) {
		ASSERT_TRUE(s.set_setting_from_string("test/b", "false", SettingSource::CommandLine));
		ASSERT_TRUE(s.set_setting_from_string("test/b", truthy, SettingSource::CommandLine)) << truthy;
		EXPECT_TRUE(s.get_setting_value<bool>("test/b")) << truthy;
	}
	for (const char* falsy : { "false", "0", "off", "No" }) {
		ASSERT_TRUE(s.set_setting_from_string("test/b", "true", SettingSource::CommandLine));
		ASSERT_TRUE(s.set_setting_from_string("test/b", falsy, SettingSource::CommandLine)) << falsy;
		EXPECT_FALSE(s.get_setting_value<bool>("test/b")) << falsy;
	}
	EXPECT_FALSE(s.set_setting_from_string("test/b", "maybe", SettingSource::CommandLine));

	ASSERT_TRUE(s.set_setting_from_string("test/i", "-17", SettingSource::CommandLine));
	EXPECT_EQ(s.get_setting_value<int64_t>("test/i"), -17);
	EXPECT_FALSE(s.set_setting_from_string("test/i", "12x", SettingSource::CommandLine));
	EXPECT_FALSE(s.set_setting_from_string("test/i", "", SettingSource::CommandLine));
	EXPECT_FALSE(s.set_setting_from_string("test/i", "1.5", SettingSource::CommandLine));

	ASSERT_TRUE(s.set_setting_from_string("test/f", "2.5", SettingSource::CommandLine));
	EXPECT_FLOAT_EQ(static_cast<float>(s.get_setting_value<real_t>("test/f")), 2.5f);
	EXPECT_FALSE(s.set_setting_from_string("test/f", "abc", SettingSource::CommandLine));

	ASSERT_TRUE(s.set_setting_from_string("test/s", "hello world", SettingSource::CommandLine));
	EXPECT_EQ(s.get_setting_value<std::string>("test/s"), "hello world");

	ASSERT_TRUE(s.set_setting_from_string("test/p", "/tmp/x", SettingSource::CommandLine));
	EXPECT_EQ(s.get_setting_value<Path>("test/p"), Path("/tmp/x"));
}

TEST(Core_EngineSettings, SetFromStringRejectsUnparsableTypes) {
	ScopedSetting scoped(make_info("test/vec", Variant(Vector3::zero)));
	EXPECT_FALSE(settings().set_setting_from_string("test/vec", "1,2,3", SettingSource::CommandLine));
}

TEST(Core_EngineSettings, PendingTextAppliesWhenSettingRegisters) {
	auto& s = settings();
	ASSERT_TRUE(s.set_setting_from_string("test/late", "7", SettingSource::CommandLine));
	ASSERT_TRUE(s.set_setting_from_string("test/late", "3", SettingSource::Project));
	EXPECT_FALSE(s.has_setting("test/late"));

	EXPECT_TRUE(has_unconsumed_override("test/late", SettingSource::CommandLine));
	EXPECT_TRUE(has_unconsumed_override("test/late", SettingSource::Project));

	{
		ScopedSetting scoped(make_info("test/late", Variant(int64_t(0))));
		EXPECT_EQ(s.get_setting_value<int64_t>("test/late"), 7);
		EXPECT_EQ(s.get_setting_source("test/late"), SettingSource::CommandLine);
		(void)s.clear_setting("test/late", SettingSource::CommandLine);
		EXPECT_EQ(s.get_setting_value<int64_t>("test/late"), 3);
		(void)s.clear_setting("test/late", SettingSource::Project);
	}
	EXPECT_FALSE(has_unconsumed_override("test/late", SettingSource::CommandLine));
	EXPECT_FALSE(has_unconsumed_override("test/late", SettingSource::Project));
}

TEST(Core_EngineSettings, UnconsumedOverridesListProjectValues) {
	auto& s = settings();
	ASSERT_TRUE(s.set_setting_from_string("test/proj_only", "1", SettingSource::Project));
	EXPECT_TRUE(has_unconsumed_override("test/proj_only", SettingSource::Project));
	EXPECT_FALSE(has_unconsumed_override("test/proj_only", SettingSource::CommandLine));
	// Registering consumes the pending text so the name is not left behind for the next test.
	ScopedSetting scoped(make_info("test/proj_only", Variant(int64_t(0))));
	s.clear_setting("test/proj_only", SettingSource::Project);
}

TEST(Core_EngineSettings, PendingTextWithBadValueIsDropped) {
	auto& s = settings();
	ASSERT_TRUE(s.set_setting_from_string("test/bad_pending", "nope", SettingSource::CommandLine));
	ScopedSetting scoped(make_info("test/bad_pending", Variant(int64_t(9))));
	EXPECT_EQ(s.get_setting_value<int64_t>("test/bad_pending"), 9);
	EXPECT_FALSE(has_unconsumed_override("test/bad_pending"));
}

TEST(Core_EngineSettings, ChangedCallbackFiresOnEffectiveChangeOnly) {
	ScopedSetting scoped(make_info("test/cb", Variant(int64_t(0)), SettingScope::Machine));
	auto& s = settings();
	std::vector<int64_t> seen;
	const auto id = s.connect_changed("test/cb", [&seen](const Variant& v) { seen.push_back(*v.as<int64_t>()); });

	s.set_setting("test/cb", Variant(int64_t(1)), SettingSource::Project);
	ASSERT_EQ(seen.size(), 1u);
	EXPECT_EQ(seen[0], 1);

	// Same value again: nothing changed.
	s.set_setting("test/cb", Variant(int64_t(1)), SettingSource::Project);
	EXPECT_EQ(seen.size(), 1u);

	// Hidden by a higher layer: the effective value stays.
	s.set_setting("test/cb", Variant(int64_t(5)), SettingSource::CommandLine);
	ASSERT_EQ(seen.size(), 2u);
	s.set_setting("test/cb", Variant(int64_t(2)), SettingSource::Project);
	EXPECT_EQ(seen.size(), 2u);

	// A higher layer set to the value already showing changes nothing either.
	s.set_setting("test/cb", Variant(int64_t(5)), SettingSource::User);
	EXPECT_EQ(seen.size(), 2u);

	s.clear_setting("test/cb", SettingSource::CommandLine);
	s.clear_setting("test/cb", SettingSource::User);
	ASSERT_EQ(seen.size(), 3u);
	EXPECT_EQ(seen.back(), 2);

	s.disconnect_changed("test/cb", id);
	s.clear_setting("test/cb", SettingSource::Project);
	EXPECT_EQ(seen.size(), 3u);
}

TEST(Core_EngineSettings, RejectedWriteDoesNotNotify) {
	ScopedSetting scoped(make_info("test/cb_bad", Variant(int64_t(0))));
	int calls = 0;
	settings().connect_changed("test/cb_bad", [&calls](const Variant&) { ++calls; });
	settings().set_setting("test/cb_bad", Variant(std::string("x")), SettingSource::Project);
	settings().set_setting("test/cb_bad", Variant(int64_t(1)), SettingSource::User);
	EXPECT_EQ(calls, 0);
}

TEST(Core_EngineSettings, CallbackRunsOutsideTheLock) {
	ScopedSetting scoped(make_info("test/reenter", Variant(int64_t(0))));
	auto& s = settings();
	int64_t read_back = -1;
	bool registered_inside = false;
	s.connect_changed("test/reenter", [&](const Variant&) {
		// Would deadlock on the registry's mutex if it were still held.
		read_back = s.get_setting_value<int64_t>("test/reenter");
		s.register_setting(make_info("test/reenter_child", Variant(true)));
		registered_inside = true;
	});
	s.set_setting("test/reenter", Variant(int64_t(4)), SettingSource::Project);
	EXPECT_EQ(read_back, 4);
	EXPECT_TRUE(registered_inside);
	s.unregister_setting("test/reenter_child");
}

TEST(Core_EngineSettings, MultipleCallbacksAndDisconnectById) {
	ScopedSetting scoped(make_info("test/multi", Variant(int64_t(0))));
	int first = 0;
	int second = 0;
	const auto a = settings().connect_changed("test/multi", [&first](const Variant&) { ++first; });
	const auto b = settings().connect_changed("test/multi", [&second](const Variant&) { ++second; });
	EXPECT_NE(a, b);
	settings().set_setting("test/multi", Variant(int64_t(1)), SettingSource::Project);
	settings().disconnect_changed("test/multi", a);
	settings().set_setting("test/multi", Variant(int64_t(2)), SettingSource::Project);
	EXPECT_EQ(first, 1);
	EXPECT_EQ(second, 2);
	// Unknown ids and names are ignored.
	settings().disconnect_changed("test/multi", 999999);
	settings().disconnect_changed("test/nope", a);
}

TEST(Core_EngineSettings, SettingHandle) {
	static constexpr Setting<int64_t> handle { "test/handle" };
	ScopedSetting scoped(make_info("test/handle", Variant(int64_t(8)), SettingScope::Machine));

	EXPECT_EQ(handle.get_name(), "test/handle");
	EXPECT_EQ(handle.get(), 8);
	EXPECT_EQ(handle.get_source(), SettingSource::Default);
	ASSERT_TRUE(handle.set(9));
	EXPECT_EQ(handle.get(), 9);
	EXPECT_EQ(handle.get_source(), SettingSource::User);
	ASSERT_TRUE(handle.set(10, SettingSource::CommandLine));
	EXPECT_EQ(handle.get(), 10);
	EXPECT_EQ(handle.get_source(), SettingSource::CommandLine);
}

TEST(Core_EngineSettings, SettingHandleSetFailsWithoutUserScope) {
	static constexpr Setting<bool> handle { "test/handle_locked" };
	ScopedSetting scoped(make_info("test/handle_locked", Variant(false)));
	EXPECT_FALSE(handle.set(true));
	EXPECT_FALSE(handle.get());
}

TEST(Core_EngineSettings, SourceNames) {
	EXPECT_EQ(EngineSettings::get_source_name(SettingSource::Default), "default");
	EXPECT_EQ(EngineSettings::get_source_name(SettingSource::Project), "project");
	EXPECT_EQ(EngineSettings::get_source_name(SettingSource::User), "user");
	EXPECT_EQ(EngineSettings::get_source_name(SettingSource::CommandLine), "command_line");
}

TEST(Core_EngineSettings, ClassSettingsRegisterThroughClassDB) {
	for (const char* name : { "application/organization",
							  "application/name",
							  "display/window_mode",
							  "rendering/renderer",
							  "rendering/single_thread" })
		EXPECT_TRUE(settings().has_setting(name)) << name;
}

TEST(Core_EngineSettings, ClassSettingsHaveExpectedDefaults) {
	EXPECT_EQ(settings().get_setting_value<std::string>("application/organization"), "feather");
	EXPECT_EQ(settings().get_setting_value<std::string>("application/name"), "");
	EXPECT_FALSE(settings().get_setting_value<bool>("rendering/single_thread"));
	const auto info = settings().get_setting_info("display/window_mode");
	ASSERT_TRUE(info && info->get_allowed_values);
	EXPECT_EQ(info->cli_long, "window-mode");
	EXPECT_EQ(info->cli_short, 'w');
	EXPECT_EQ(info->get_allowed_values().size(), 2u);
}

TEST(Core_EngineSettings, RendererAllowedValuesListConcreteRenderers) {
	const auto info = settings().get_setting_info("rendering/renderer");
	ASSERT_TRUE(info && info->get_allowed_values);
	EXPECT_TRUE(std::ranges::contains(info->get_allowed_values(), std::string("NullRenderer")));
	EXPECT_FALSE(std::ranges::contains(info->get_allowed_values(), std::string("Renderer")));
}

#if BETA
TEST(Core_EngineSettingsDeathTest, DuplicateRegistrationAsserts) {
	EXPECT_DEATH(
			{
				settings().register_setting(make_info("test/dup", Variant(true)));
				settings().register_setting(make_info("test/dup", Variant(true)));
			},
			""
	);
}

TEST(Core_EngineSettingsDeathTest, NilDefaultAsserts) {
	EXPECT_DEATH(settings().register_setting(make_info("test/nil", Variant())), "");
}

TEST(Core_EngineSettingsDeathTest, ReadingUnknownSettingAsserts) {
	EXPECT_DEATH((void)settings().get_setting("test/unknown"), "");
	EXPECT_DEATH((void)settings().get_setting_source("test/unknown"), "");
	EXPECT_DEATH(settings().connect_changed("test/unknown", [](const Variant&) {}), "");
}
#endif
