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
	EXPECT_TRUE(resource->get_uid().is_valid());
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
	EXPECT_EQ(first->get_uid(), second->get_uid());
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

TEST(Resources_ResourceLoader, DistinctPathsGetDistinctResourcesAndUids) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://distinct_a.ftest", "a"));
	ASSERT_TRUE(FileSystem::get()->write_text("res://distinct_b.ftest", "b"));
	const auto a = loader().load<TestResource>("res://distinct_a.ftest");
	const auto b = loader().load<TestResource>("res://distinct_b.ftest");
	ASSERT_TRUE(a && b);
	EXPECT_NE(a, b);
	EXPECT_NE(a->get_uid(), b->get_uid());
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

TEST(Resources_ResourceLoader, EveryResourceGetsADistinctUidWhenCreated) {
	auto texture = make_ref<Texture>();
	auto other = make_ref<Texture>();
	EXPECT_TRUE(texture->get_uid().is_valid());
	EXPECT_TRUE(other->get_uid().is_valid());
	EXPECT_NE(texture->get_uid(), other->get_uid());
}

TEST(Resources_ResourceLoader, GetByUidFindsALiveResourceOnly) {
	auto texture = make_ref<Texture>();
	const ResourceUID uid = texture->get_uid();
	EXPECT_EQ(ResourceLoader::get_by_uid(uid), texture);
	texture.reset();
	EXPECT_EQ(ResourceLoader::get_by_uid(uid), nullptr);
}

TEST(Resources_ResourceLoader, CacheDoesNotKeepResourcesAlive) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://dropped.ftest", "x"));
	const int instantiated = TestFormatLoader::instantiate_count();
	ResourceUID uid;
	{
		const auto first = loader().load("res://dropped.ftest");
		ASSERT_NE(first, nullptr);
		uid = first->get_uid();
	}
	EXPECT_EQ(ResourceLoader::get_by_uid(uid), nullptr);
	const auto second = loader().load("res://dropped.ftest");
	ASSERT_NE(second, nullptr);
	EXPECT_NE(second->get_uid(), uid);
	EXPECT_EQ(TestFormatLoader::instantiate_count(), instantiated + 2);
}

TEST(Resources_ResourceLoader, VariantKeepsAResourceAlive) {
	auto texture = make_ref<Texture>();
	const ResourceUID uid = texture->get_uid();
	Variant held { texture };
	texture.reset();
	EXPECT_NE(ResourceLoader::get_by_uid(uid), nullptr);
	held = Variant();
	EXPECT_EQ(ResourceLoader::get_by_uid(uid), nullptr);
}

TEST(Resources_ResourceLoader, VariantNeverFreesAnObjectNoRefHolds) {
	Texture on_stack;
	{
		Variant held { on_stack };
		Variant copy = held;
	}
	EXPECT_TRUE(on_stack.get_uid().is_valid());
}

namespace {

// Unsubscribes on scope exit, so a failed assertion never leaves a callback pointing at dead locals.
class FreedSubscription {
	Resource::FreedListenerId _id;

public:
	explicit FreedSubscription(const Resource::FreedCallback& callback) : _id { Resource::on_freed(callback) } {}
	~FreedSubscription() { Resource::unregister_on_freed(_id); }
	FreedSubscription(const FreedSubscription&) = delete;
	FreedSubscription& operator=(const FreedSubscription&) = delete;
	void unsubscribe() { Resource::unregister_on_freed(_id); }
};

} // namespace

TEST(Resources_Resource, OnFreedReportsEachFreedResourceOnce) {
	std::vector<ResourceUID> freed;
	FreedSubscription subscription([&freed](ResourceUID uid) { freed.push_back(uid); });
	ResourceUID first;
	{
		auto texture = make_ref<Texture>();
		first = texture->get_uid();
		EXPECT_TRUE(freed.empty());
	}
	ASSERT_EQ(freed.size(), 1u);
	EXPECT_EQ(freed[0], first);
	subscription.unsubscribe();
	{
		auto unseen = make_ref<Texture>();
	}
	EXPECT_EQ(freed.size(), 1u);
}

TEST(Resources_Resource, OnFreedCallbackMayUseTheRegistryAndUnsubscribe) {
	int calls = 0;
	bool found_after_free = true;
	Resource::FreedListenerId id = -1;
	id = Resource::on_freed([&](ResourceUID uid) {
		++calls;
		found_after_free = ResourceLoader::get_by_uid(uid) != nullptr;
		Resource::unregister_on_freed(id);
	});
	{
		auto texture = make_ref<Texture>();
	}
	{
		auto second = make_ref<Texture>();
	}
	EXPECT_EQ(calls, 1);
	EXPECT_FALSE(found_after_free);
}

TEST(Resources_Resource, OnFreedIsNotifiedForResourcesFreedOnOtherThreads) {
	std::atomic<int> freed { 0 };
	FreedSubscription subscription([&freed](ResourceUID) { ++freed; });
	{
		std::vector<std::jthread> threads;
		for (int i = 0; i < 4; ++i)
			threads.emplace_back([] {
				for (int j = 0; j < 50; ++j)
					auto texture = make_ref<Texture>();
			});
	}
	EXPECT_EQ(freed.load(), 200);
}

TEST(Resources_Resource, UnregisteringWaitsForACallbackAlreadyRunning) {
	std::atomic<bool> in_callback { false };
	std::atomic<bool> release { false };
	std::atomic<bool> finished { false };
	auto subscription = std::make_unique<FreedSubscription>([&](ResourceUID) {
		in_callback = true;
		while (!release)
			std::this_thread::yield();
		finished = true;
	});
	std::jthread freer([] { auto texture = make_ref<Texture>(); });
	while (!in_callback)
		std::this_thread::yield();
	std::jthread releaser([&] {
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
		release = true;
	});
	subscription.reset();
	EXPECT_TRUE(finished.load());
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

TEST(Resources_ResourceLoader, IndexProjectLeavesOrdinaryResourcesUnloaded) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->create_directories("res://index/deeper"));
	ASSERT_TRUE(FileSystem::get()->write_text("res://index/a.ftest", "a"));
	ASSERT_TRUE(FileSystem::get()->write_text("res://index/deeper/b.ftest", "b"));
	const int instantiated = TestFormatLoader::instantiate_count();

	loader().index_project();
	EXPECT_EQ(TestFormatLoader::instantiate_count(), instantiated);

	const auto resource = loader().load<TestResource>("res://index/a.ftest");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(resource->get_text(), "a");
	EXPECT_EQ(TestFormatLoader::instantiate_count(), instantiated + 1);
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
