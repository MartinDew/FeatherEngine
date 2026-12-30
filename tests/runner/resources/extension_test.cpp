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

} // namespace

TEST(Resources_ExtensionFormatLoader, RecognizesLibraryExtensions) {
	const auto extension_loader = make_extension_loader();
	ASSERT_NE(extension_loader, nullptr);
	EXPECT_TRUE(extension_loader->recognize_extension("dll"));
	EXPECT_TRUE(extension_loader->recognize_extension("so"));
	EXPECT_TRUE(extension_loader->recognize_extension("dylib"));
	EXPECT_FALSE(extension_loader->recognize_extension("png"));
	EXPECT_FALSE(extension_loader->recognize_extension(""));
	EXPECT_FALSE(extension_loader->recognize_extension("SO"));
}

TEST(Resources_ExtensionFormatLoader, BrokenLibraryFailsToLoad) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://broken.so", "not an elf file"));
	testing::internal::CaptureStderr();
	EXPECT_EQ(ResourceLoader::get()->load("res://broken.so"), nullptr);
	EXPECT_NE(testing::internal::GetCapturedStderr().find("Failed to load library"), std::string::npos);
}

#ifdef __linux__
TEST(Resources_ExtensionFormatLoader, LibraryWithoutEntryPointIsSilentlyIgnored) {
	// libm is a real shared library that is not a feather extension.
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
	testing::internal::CaptureStderr();
	EXPECT_EQ(ResourceLoader::get()->load("res://plain_lib.so"), nullptr);
	EXPECT_EQ(testing::internal::GetCapturedStderr(), "");

	// Indexing declines the same library without noise or a resource.
	testing::internal::CaptureStderr();
	ResourceLoader::get()->index_project();
	EXPECT_EQ(testing::internal::GetCapturedStderr(), "");
}
#endif

TEST(Resources_Extension, DefaultExtensionIsNotLoaded) {
	Extension extension;
	EXPECT_FALSE(extension.is_loaded());
	EXPECT_TRUE(extension.get_name().empty());
	EXPECT_TRUE(extension.get_entry_point().empty());
}

TEST(Resources_Extension, NamedConstructor) {
	Extension extension("my_extension", "my_entry");
	EXPECT_EQ(extension.get_name(), "my_extension");
	EXPECT_EQ(extension.get_entry_point(), "my_entry");
	EXPECT_FALSE(extension.is_loaded());
}
