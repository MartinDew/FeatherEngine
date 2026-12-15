#include <gtest/gtest.h>

import std;
import feather.test_types;

#include "../support/test_support.h"

using namespace feather;

namespace {

ResourceLoader& loader() {
	return *ResourceLoader::get();
}

std::shared_ptr<ResourceFormatLoader> find_registered(std::string_view class_name) {
	return std::shared_ptr<ResourceFormatLoader>(
			ClassDB::create_object<ResourceFormatLoader>(StaticString(class_name))
	);
}

} // namespace

TEST(Resources_ResourceLoader, GenerateRidIsUniqueAndValid) {
	std::set<size_t> seen;
	for (int i = 0; i < 100; ++i) {
		const RID rid = ResourceLoader::generate_rid();
		EXPECT_TRUE(rid.is_valid());
		EXPECT_TRUE(seen.insert(rid.id).second);
	}
}

TEST(Resources_ResourceLoader, GenerateRidIsUniqueAcrossThreads) {
	std::vector<std::vector<size_t>> per_thread(4);
	{
		std::vector<std::jthread> threads;
		for (auto& ids : per_thread) {
			threads.emplace_back([&ids] {
				for (int i = 0; i < 200; ++i)
					ids.push_back(ResourceLoader::generate_rid().id);
			});
		}
	}
	std::set<size_t> all;
	for (const auto& ids : per_thread)
		all.insert(ids.begin(), ids.end());
	EXPECT_EQ(all.size(), 800u);
}

TEST(Resources_ResourceLoader, FormatLoadersRegisterThemselvesThroughClassDB) {
	const int before = TestFormatLoader::instantiate_count();
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://self_registered.ftest", "hello"));
	const auto resource = loader().load("res://self_registered.ftest");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(TestFormatLoader::instantiate_count(), before + 1);
}

TEST(Resources_ResourceLoader, LoadsThroughTheMatchingLoader) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://load_basic.ftest", "payload"));
	const auto resource = loader().load<TestResource>("res://load_basic.ftest");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(resource->get_text(), "payload");
	EXPECT_TRUE(resource->is_loaded());
	EXPECT_TRUE(resource->get_rid().is_valid());
	EXPECT_EQ(resource->get_path(), project / "load_basic.ftest");
}

TEST(Resources_ResourceLoader, LoadCachesByPath) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://cache_me.ftest", "x"));
	const int instantiated = TestFormatLoader::instantiate_count();
	const int loaded = TestFormatLoader::load_count();

	const auto first = loader().load("res://cache_me.ftest");
	const auto second = loader().load("res://cache_me.ftest");
	ASSERT_NE(first, nullptr);
	EXPECT_EQ(first, second);
	EXPECT_EQ(first->get_rid(), second->get_rid());
	EXPECT_EQ(TestFormatLoader::instantiate_count(), instantiated + 1);
	EXPECT_EQ(TestFormatLoader::load_count(), loaded + 1);
}

TEST(Resources_ResourceLoader, EverySpellingOfAPathSharesOneResource) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->create_directories("res://spelling"));
	ASSERT_TRUE(FileSystem::get()->write_text("res://spelling/one.ftest", "x"));
	const auto by_scheme = loader().load("res://spelling/one.ftest");
	const auto by_absolute = loader().load(project / "spelling" / "one.ftest");
	const auto by_dotdot = loader().load("res://spelling/../spelling/one.ftest");
	ASSERT_NE(by_scheme, nullptr);
	EXPECT_EQ(by_scheme, by_absolute);
	EXPECT_EQ(by_scheme, by_dotdot);
}

TEST(Resources_ResourceLoader, DistinctPathsGetDistinctResourcesAndRids) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://distinct_a.ftest", "a"));
	ASSERT_TRUE(FileSystem::get()->write_text("res://distinct_b.ftest", "b"));
	const auto a = loader().load<TestResource>("res://distinct_a.ftest");
	const auto b = loader().load<TestResource>("res://distinct_b.ftest");
	ASSERT_TRUE(a && b);
	EXPECT_NE(a, b);
	EXPECT_NE(a->get_rid(), b->get_rid());
	EXPECT_EQ(a->get_text(), "a");
	EXPECT_EQ(b->get_text(), "b");
}

TEST(Resources_ResourceLoader, PathWithoutExtensionFailsToLoad) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://no_extension", "x"));
	testing::internal::CaptureStderr();
	EXPECT_EQ(loader().load("res://no_extension"), nullptr);
	EXPECT_NE(testing::internal::GetCapturedStderr().find("without extension"), std::string::npos);
}

TEST(Resources_ResourceLoader, UnknownExtensionFailsToLoad) {
	ProjectScope project;
	testing::internal::CaptureStderr();
	EXPECT_EQ(loader().load("res://thing.zzz_unknown"), nullptr);
	EXPECT_NE(testing::internal::GetCapturedStderr().find("No loader"), std::string::npos);
}

TEST(Resources_ResourceLoader, RegisterResourceAssignsARid) {
	auto texture = std::make_shared<Texture>();
	EXPECT_FALSE(texture->get_rid().is_valid());
	ResourceLoader::register_resource(texture);
	EXPECT_TRUE(texture->get_rid().is_valid());

	auto other = std::make_shared<Texture>();
	ResourceLoader::register_resource(other);
	EXPECT_NE(texture->get_rid(), other->get_rid());
}

TEST(Resources_ResourceLoader, AddAndRemoveFormatLoader) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://manual_one.fman", "x"));
	testing::internal::CaptureStderr();
	EXPECT_EQ(loader().load("res://manual_one.fman"), nullptr);
	testing::internal::GetCapturedStderr();

	auto manual = std::make_shared<TestManualFormatLoader>(7);
	loader().add_resource_format_loader(manual);
	const auto resource = loader().load<TestResource>("res://manual_one.fman");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(resource->get_text(), "manual 7");

	loader().remove_resource_format_loader(manual);
	ASSERT_TRUE(FileSystem::get()->write_text("res://manual_two.fman", "x"));
	testing::internal::CaptureStderr();
	EXPECT_EQ(loader().load("res://manual_two.fman"), nullptr);
	testing::internal::GetCapturedStderr();
	// Already-cached resources stay reachable after the loader is removed.
	EXPECT_EQ(loader().load("res://manual_one.fman"), resource);
}

TEST(Resources_ResourceLoader, RemovingAnUnknownLoaderIsHarmless) {
	loader().remove_resource_format_loader(std::make_shared<TestManualFormatLoader>(1));
	loader().remove_resource_format_loader(nullptr);
}

TEST(Resources_ResourceLoader, FirstMatchingLoaderWins) {
	ProjectScope project;
	auto first = std::make_shared<TestManualFormatLoader>(1);
	auto second = std::make_shared<TestManualFormatLoader>(2);
	loader().add_resource_format_loader(first);
	loader().add_resource_format_loader(second);
	ASSERT_TRUE(FileSystem::get()->write_text("res://order.fman", "x"));
	const auto resource = loader().load<TestResource>("res://order.fman");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(resource->get_text(), "manual 1");
	loader().remove_resource_format_loader(first);
	loader().remove_resource_format_loader(second);
}

TEST(Resources_ResourceLoader, IndexProjectInstantiatesWithoutLoading) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->create_directories("res://index/deeper"));
	ASSERT_TRUE(FileSystem::get()->write_text("res://index/a.ftest", "a"));
	ASSERT_TRUE(FileSystem::get()->write_text("res://index/deeper/b.ftest", "b"));
	ASSERT_TRUE(FileSystem::get()->write_text("res://index/ignored.zzz_unknown", "c"));
	const int instantiated = TestFormatLoader::instantiate_count();
	const int loaded = TestFormatLoader::load_count();

	loader().index_project();
	EXPECT_EQ(TestFormatLoader::instantiate_count(), instantiated + 2);
	EXPECT_EQ(TestFormatLoader::load_count(), loaded);

	// A second pass finds everything indexed already.
	loader().index_project();
	EXPECT_EQ(TestFormatLoader::instantiate_count(), instantiated + 2);

	// Loading an indexed resource fills it in place instead of making another.
	const auto resource = loader().load<TestResource>("res://index/a.ftest");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(resource->get_text(), "a");
	EXPECT_EQ(TestFormatLoader::instantiate_count(), instantiated + 2);
	EXPECT_EQ(TestFormatLoader::load_count(), loaded + 1);
	EXPECT_EQ(loader().load("res://index/a.ftest"), resource);
	EXPECT_EQ(TestFormatLoader::load_count(), loaded + 1);
}

TEST(Resources_ResourceLoader, IndexProjectSkipsFilesAlreadyLoaded) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://preloaded.ftest", "x"));
	const auto resource = loader().load("res://preloaded.ftest");
	const int instantiated = TestFormatLoader::instantiate_count();
	loader().index_project();
	EXPECT_EQ(TestFormatLoader::instantiate_count(), instantiated);
	EXPECT_EQ(loader().load("res://preloaded.ftest"), resource);
}

TEST(Resources_ResourceLoader, IndexProjectOnMissingProjectDirectoryDoesNothing) {
	ProjectScope project;
	ProjectSettings::get()->init(project / "gone");
	loader().index_project();
}

TEST(Resources_ResourceLoader, MaterialLoaderHandlesMatFiles) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://shiny.mat", "{}"));
	const auto material = loader().load<Material>("res://shiny.mat");
	ASSERT_NE(material, nullptr);
	EXPECT_NE(dynamic_cast<PBRMaterial*>(material.get()), nullptr);
}

TEST(Resources_ResourceLoader, LoaderClassesAreInClassDB) {
	for (const char* name : { "ExtensionFormatLoader",
							  "MaterialFormatLoader",
							  "MeshFormatLoader",
							  "TextureFormatLoader",
							  "TestFormatLoader" })
	{
		EXPECT_TRUE(ClassDB::has_parent(StaticString(name), "ResourceFormatLoader"_ss)) << name;
		EXPECT_NE(find_registered(name), nullptr) << name;
	}
}

TEST(Resources_ResourceLoader, LoaderRecognizesExtensions) {
	EXPECT_TRUE(find_registered("MaterialFormatLoader")->recognize_extension("mat"));
	EXPECT_FALSE(find_registered("MaterialFormatLoader")->recognize_extension("png"));
	for (const char* ext : { "png", "jpg", "jpeg", "tga", "bmp" })
		EXPECT_TRUE(find_registered("TextureFormatLoader")->recognize_extension(ext)) << ext;
	EXPECT_FALSE(find_registered("TextureFormatLoader")->recognize_extension("mat"));
	EXPECT_TRUE(find_registered("MeshFormatLoader")->recognize_extension("obj"));
	EXPECT_FALSE(find_registered("MeshFormatLoader")->recognize_extension("ftest"));
}
