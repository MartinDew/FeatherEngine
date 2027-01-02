#include <gtest/gtest.h>

import std;
import feather.test_types;

#include "../support/test_support.h"

using namespace feather;

namespace {

std::shared_ptr<ResourceFormatLoader> make_extension_loader() {
	return std::shared_ptr<ResourceFormatLoader>(
			ClassDB::create_object<ResourceFormatLoader>("ExtensionFormatLoader"_ss)
	);
}

bool contains(std::string_view text, std::string_view part) {
	return text.contains(part);
}

// What loading a .fextension file with this text prints to stderr; the load itself must fail.
std::string get_load_error(std::string_view text) {
	ProjectScope project;
	EXPECT_TRUE(FileSystem::get()->write_text("res://sample.fextension", text));
	testing::internal::CaptureStderr();
	EXPECT_EQ(ResourceLoader::get()->load("res://sample.fextension"), nullptr);
	return testing::internal::GetCapturedStderr();
}

constexpr std::string_view every_platform = R"(
[libraries]
linux.x86_64 = "{0}"
linux.arm64 = "{0}"
windows.x86_64 = "{0}"
windows.arm64 = "{0}"
macos.x86_64 = "{0}"
macos.arm64 = "{0}"
)";

std::string make_description(std::string_view extension_table, std::string_view library) {
	return std::format("[extension]\n{}\n", extension_table) +
			std::vformat(every_platform, std::make_format_args(library));
}

} // namespace

TEST(Resources_ExtensionFormatLoader, RecognizesOnlyFextensionFiles) {
	const auto extension_loader = make_extension_loader();
	ASSERT_NE(extension_loader, nullptr);
	EXPECT_TRUE(extension_loader->recognize_extension("fextension"));
	EXPECT_FALSE(extension_loader->recognize_extension("so"));
	EXPECT_FALSE(extension_loader->recognize_extension("dll"));
	EXPECT_FALSE(extension_loader->recognize_extension("dylib"));
	EXPECT_FALSE(extension_loader->recognize_extension(""));
}

TEST(Resources_ExtensionFormatLoader, InvalidTomlFails) {
	EXPECT_PRED2(contains, get_load_error("[extension"), "sample.fextension:1:");
}

TEST(Resources_ExtensionFormatLoader, MissingNameFails) {
	EXPECT_PRED2(contains, get_load_error(make_description("entry = 'e'", "a.so")), "no 'name'");
}

TEST(Resources_ExtensionFormatLoader, MissingEntryFails) {
	EXPECT_PRED2(contains, get_load_error(make_description("name = 'n'", "a.so")), "no 'entry'");
}

TEST(Resources_ExtensionFormatLoader, WrongValueTypeFails) {
	EXPECT_PRED2(contains, get_load_error("[extension]\nname = 3\n"), "'extension/name' must be a string");
}

TEST(Resources_ExtensionFormatLoader, UnknownTypeFails) {
	const std::string text = make_description("name = 'n'\nentry = 'e'\ntype = 'python'", "a.so");
	EXPECT_PRED2(contains, get_load_error(text), "unknown type 'python'");
}

TEST(Resources_ExtensionFormatLoader, CAbiTypeIsNotSupportedYet) {
	const std::string text = make_description("name = 'n'\nentry = 'e'\ntype = 'extension'", "a.so");
	EXPECT_PRED2(contains, get_load_error(text), "C ABI extensions are not supported yet");
}

TEST(Resources_ExtensionFormatLoader, MissingPlatformLibraryFails) {
	const std::string error = get_load_error("[extension]\nname = 'n'\nentry = 'e'\n[libraries]\nps9.mips = 'a.so'\n");
	EXPECT_PRED2(contains, error, "[libraries] has no");
}

// No type given: getting as far as opening the library shows that native is the default.
TEST(Resources_ExtensionFormatLoader, MissingLibraryFileFails) {
	const std::string error = get_load_error(make_description("name = 'n'\nentry = 'e'", "bin/missing.so"));
	EXPECT_PRED2(contains, error, "can't open library");
	EXPECT_PRED2(contains, error, "bin/missing.so");
}

#ifdef __linux__
TEST(Resources_ExtensionFormatLoader, MissingEntryFunctionFails) {
	std::filesystem::path libm;
	for (const char* candidate : { "/usr/lib/libm.so.6", "/usr/lib64/libm.so.6", "/lib/x86_64-linux-gnu/libm.so.6" }) {
		if (std::filesystem::exists(candidate)) {
			libm = candidate;
			break;
		}
	}
	if (libm.empty())
		GTEST_SKIP() << "no libm found";

	ProjectScope project;
	std::filesystem::copy_file(std::filesystem::canonical(libm), to_fs(project / "plain_lib.so"));
	const std::string text = make_description("name = 'n'\nentry = 'no_such_entry'", "plain_lib.so");
	ASSERT_TRUE(FileSystem::get()->write_text("res://sample.fextension", text));
	testing::internal::CaptureStderr();
	EXPECT_EQ(ResourceLoader::get()->load("res://sample.fextension"), nullptr);
	EXPECT_PRED2(contains, testing::internal::GetCapturedStderr(), "entry function 'no_such_entry' not found");
}
#endif

TEST(Resources_ExtensionFormatLoader, IndexingIgnoresLibraries) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://stray.so", "not a library"));
	testing::internal::CaptureStderr();
	ResourceLoader::get()->index_project();
	EXPECT_EQ(testing::internal::GetCapturedStderr(), "");
}

TEST(Resources_Extension, DefaultExtensionIsNotLoaded) {
	Extension extension;
	EXPECT_FALSE(extension.is_loaded());
	EXPECT_TRUE(extension.get_name().empty());
	EXPECT_TRUE(extension.get_entry_point().empty());
	EXPECT_EQ(extension.get_type(), ExtensionType::Native);
}

TEST(Resources_Extension, NamedConstructor) {
	Extension extension("my_extension", "my_entry", ExtensionType::Extension);
	EXPECT_EQ(extension.get_name(), "my_extension");
	EXPECT_EQ(extension.get_entry_point(), "my_entry");
	EXPECT_EQ(extension.get_type(), ExtensionType::Extension);
	EXPECT_FALSE(extension.is_loaded());
}
