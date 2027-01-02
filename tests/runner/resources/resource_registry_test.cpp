#include <gtest/gtest.h>

import std;
import feather.test_types;

#include "../support/test_support.h"

using namespace feather;

namespace {

ResourceRegistry& registry() {
	return *ResourceRegistry::get();
}

// Unsubscribes on scope exit, so a failed assertion never leaves a callback pointing at dead locals.
template <class T>
class Subscription {
	ThreadSafeDelegate<T>& _delegate;
	typename ThreadSafeDelegate<T>::id_t _id;

public:
	Subscription(ThreadSafeDelegate<T>& delegate, const std::function<void(T)>& callback)
			: _delegate { delegate }
			, _id { delegate.subscribe(callback) } {}
	~Subscription() { unsubscribe(); }
	Subscription(const Subscription&) = delete;
	Subscription& operator=(const Subscription&) = delete;
	void unsubscribe() { _delegate.remove(_id); }
};
template <class T, class TCallback>
Subscription(ThreadSafeDelegate<T>&, TCallback) -> Subscription<T>;

// Records every registry event as text, in order.
struct EventLog {
	std::vector<std::string> events;
	std::vector<RID> rids;

	Subscription<Ref<Resource>> preload { registry().on_preload, [this](const Ref<Resource>& resource) {
											 events.push_back(resource->is_loaded() ? "preload loaded" : "preload");
											 rids.push_back(resource->get_rid());
										 } };
	Subscription<Ref<Resource>> load { registry().on_load, [this](const Ref<Resource>& resource) {
										  events.push_back(resource->is_loaded() ? "load" : "load without data");
										  rids.push_back(resource->get_rid());
									  } };
	Subscription<RID> unload { registry().on_unload_rid, [this](RID rid) {
								  events.push_back("unload");
								  rids.push_back(rid);
							  } };
};

using Events = std::vector<std::string>;

} // namespace

TEST(Resources_ResourceRegistry, EveryResourceGetsADistinctRidWhenCreated) {
	auto texture = make_ref<Texture>();
	auto other = make_ref<Texture>();
	EXPECT_TRUE(texture->get_rid().is_valid());
	EXPECT_TRUE(other->get_rid().is_valid());
	EXPECT_NE(texture->get_rid(), other->get_rid());
}

TEST(Resources_ResourceRegistry, GetByRidFindsALiveResourceOnly) {
	auto texture = make_ref<Texture>();
	const RID rid = texture->get_rid();
	EXPECT_EQ(registry().get_by_rid(rid), texture);
	texture.reset();
	EXPECT_EQ(registry().get_by_rid(rid), nullptr);
}

TEST(Resources_ResourceRegistry, VariantKeepsAResourceAlive) {
	auto texture = make_ref<Texture>();
	const RID rid = texture->get_rid();
	Variant held { texture };
	texture.reset();
	EXPECT_NE(registry().get_by_rid(rid), nullptr);
	held = Variant();
	EXPECT_EQ(registry().get_by_rid(rid), nullptr);
}

TEST(Resources_ResourceRegistry, VariantNeverFreesAnObjectNoRefHolds) {
	Texture on_stack;
	{
		Variant held { on_stack };
		Variant copy = held;
	}
	EXPECT_TRUE(on_stack.get_rid().is_valid());
}

TEST(Resources_ResourceRegistry, OnUnloadReportsEachFreedResourceOnce) {
	std::vector<RID> freed;
	Subscription subscription(registry().on_unload_rid, [&freed](RID rid) { freed.push_back(rid); });
	RID first;
	{
		auto texture = make_ref<Texture>();
		first = texture->get_rid();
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

TEST(Resources_ResourceRegistry, OnUnloadReportsEachValidSidOnce) {
	std::vector<SID> freed;
	Subscription subscription(registry().on_unload, [&freed](SID sid) { freed.push_back(sid); });
	{
		auto texture = make_ref<Texture>();
		EXPECT_FALSE(texture->get_sid().is_valid());
		texture->set_sid(SID { 41 });
		EXPECT_EQ(texture->get_sid(), SID { 41 });
		auto without_sid = make_ref<Texture>();
		EXPECT_TRUE(freed.empty());
	}
	EXPECT_EQ(freed, (std::vector<SID> { SID { 41 } }));
}

TEST(Resources_ResourceRegistry, ResourcesSharingARidEachReportTheirSid) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://sid_from.mat", "{}"));
	auto held = ResourceLoader::get()->load<Material>("res://sid_from.mat");
	ASSERT_NE(held, nullptr);
	ASSERT_TRUE(FileSystem::get()->rename("res://sid_from.mat", "res://sid_to.mat"));
	ASSERT_TRUE(FileSystem::get()->rename("res://sid_from.mat.import", "res://sid_to.mat.import"));
	auto moved = ResourceLoader::get()->load<Material>("res://sid_to.mat");
	ASSERT_NE(moved, nullptr);
	ASSERT_NE(moved, held);
	const RID rid = held->get_rid();
	ASSERT_EQ(moved->get_rid(), rid);
	held->set_sid(SID { 51 });
	moved->set_sid(SID { 52 });

	std::vector<SID> sids;
	std::vector<RID> rids;
	Subscription sid_subscription(registry().on_unload, [&sids](SID sid) { sids.push_back(sid); });
	Subscription rid_subscription(registry().on_unload_rid, [&rids](RID freed) { rids.push_back(freed); });
	held.reset();
	EXPECT_EQ(sids, (std::vector<SID> { SID { 51 } }));
	EXPECT_TRUE(rids.empty());
	moved.reset();
	EXPECT_EQ(sids, (std::vector<SID> { SID { 51 }, SID { 52 } }));
	EXPECT_EQ(rids, (std::vector<RID> { rid }));
}

TEST(Resources_ResourceRegistry, OnUnloadCallbackMayUseTheRegistryAndUnsubscribe) {
	int calls = 0;
	bool found_after_free = true;
	ThreadSafeDelegate<RID>::id_t id = -1;
	id = registry().on_unload_rid.subscribe([&](RID rid) {
		++calls;
		found_after_free = registry().get_by_rid(rid) != nullptr;
		registry().on_unload_rid.remove(id);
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

TEST(Resources_ResourceRegistry, OnUnloadIsNotifiedForResourcesFreedOnOtherThreads) {
	std::atomic<int> freed { 0 };
	Subscription subscription(registry().on_unload_rid, [&freed](RID) { ++freed; });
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

TEST(Resources_ResourceRegistry, UnregisteringWaitsForACallbackAlreadyRunning) {
	std::atomic<bool> in_callback { false };
	std::atomic<bool> release { false };
	std::atomic<bool> finished { false };
	auto subscription = std::make_unique<Subscription<RID>>(registry().on_unload_rid, [&](RID) {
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

TEST(Resources_ResourceRegistry, LoadingFiresPreloadThenLoadThenUnload) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://events.ftest", "x"));
	EventLog log;
	auto resource = ResourceLoader::get()->load("res://events.ftest");
	ASSERT_NE(resource, nullptr);
	const RID rid = resource->get_rid();
	EXPECT_EQ(log.events, (Events { "preload", "load" }));
	resource.reset();
	EXPECT_EQ(log.events, (Events { "preload", "load", "unload" }));
	EXPECT_EQ(log.rids, (std::vector<RID> { rid, rid, rid }));
}

TEST(Resources_ResourceRegistry, ACachedResourceIsNeverLoadedAgain) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://events.mat", "{}"));
	EventLog log;
	const auto first = ResourceLoader::get()->load("res://events.mat");
	ASSERT_NE(first, nullptr);
	// Materials never report themselves as loaded, which must not make the loader run again.
	ASSERT_FALSE(first->is_loaded());
	EXPECT_EQ(ResourceLoader::get()->load("res://events.mat"), first);
	EXPECT_EQ(log.events, (Events { "preload", "load without data" }));
}

TEST(Resources_ResourceRegistry, ResourcesMadeInCodeHaveNoPath) {
	const auto texture = make_ref<Texture>();
	EXPECT_TRUE(registry().get_path(texture->get_rid()).empty());
	EXPECT_TRUE(registry().get_path(RID {}).empty());
}

// Run under ThreadSanitizer to catch unlocked access.
TEST(Resources_ResourceRegistry, ThreadsLoadingAndFreeingAFileAgreeOnItsRid) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://contended.ftest", "x"));
	std::atomic<size_t> rid { 0 };
	std::atomic<int> wrong { 0 };
	{
		std::vector<std::jthread> threads;
		for (int i = 0; i < 4; ++i)
			threads.emplace_back([&] {
				for (int j = 0; j < 50; ++j) {
					const auto resource = ResourceLoader::get()->load("res://contended.ftest");
					size_t first = 0;
					if (!resource)
						++wrong;
					else if (
							const size_t id = resource->get_rid().id;
							!rid.compare_exchange_strong(first, id) && first != id
					)
						++wrong;
				}
			});
	}
	EXPECT_EQ(wrong.load(), 0);
	EXPECT_EQ(registry().get_by_rid(RID { rid.load() }), nullptr);
}

TEST(Resources_ResourceRegistry, AResourceMadeInCodeOnlyFiresUnload) {
	EventLog log;
	{
		auto texture = make_ref<Texture>();
	}
	EXPECT_EQ(log.events, (Events { "unload" }));
}

TEST(Resources_ResourceRegistry, APrimitiveMeshFiresLoadOnItsFirstRefOnly) {
	EventLog log;
	auto box = make_ref<BoxMesh>();
	EXPECT_EQ(log.events, (Events { "load" }));
	Ref<Mesh> copy = box;
	EXPECT_EQ(log.events, (Events { "load" }));
	box.reset();
	copy.reset();
	EXPECT_EQ(log.events, (Events { "load", "unload" }));
}

TEST(Resources_ResourceRegistry, AResourceThatCantBeFilledIsNeverAnnouncedAsLoaded) {
	ProjectScope project;
	EventLog log;
	testing::internal::CaptureStderr();
	EXPECT_EQ(ResourceLoader::get()->load("res://missing.ftest"), nullptr);
	testing::internal::GetCapturedStderr();
	EXPECT_EQ(log.events, (Events { "preload", "unload" }));
}

TEST(Resources_ResourceRegistry, AFailureToCreateTheResourceFiresNothing) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://broken_events.so", "not a library"));
	EventLog log;
	testing::internal::CaptureStderr();
	EXPECT_EQ(ResourceLoader::get()->load("res://broken_events.so"), nullptr);
	EXPECT_EQ(ResourceLoader::get()->load("res://nothing.zzz_unknown"), nullptr);
	testing::internal::GetCapturedStderr();
	EXPECT_TRUE(log.events.empty());
}

TEST(Resources_ResourceRegistry, LoadingAFileFromItsOwnLoadReturnsTheSameResource) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://reentrant.ftest", "x"));
	int preloads = 0;
	Ref<Resource> by_path;
	Ref<Resource> by_rid;
	Subscription subscription(registry().on_preload, [&](const Ref<Resource>& resource) {
		// Bounded, so a regression fails instead of overflowing the stack.
		if (++preloads > 5)
			return;
		by_path = ResourceLoader::get()->load("res://reentrant.ftest");
		by_rid = ResourceLoader::get()->load(resource->get_rid());
	});
	const auto resource = ResourceLoader::get()->load("res://reentrant.ftest");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(preloads, 1);
	EXPECT_EQ(by_path, resource);
	EXPECT_EQ(by_rid, resource);
	EXPECT_TRUE(resource->is_loaded());
}

TEST(Resources_ResourceRegistry, ALoadListenerMayLoadAnotherResource) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://outer.ftest", "outer"));
	ASSERT_TRUE(FileSystem::get()->write_text("res://inner.ftest", "inner"));
	Ref<TestResource> inner;
	Subscription subscription(registry().on_load, [&inner](const Ref<Resource>& resource) {
		if (resource->get_path().get_file() == "outer.ftest")
			inner = ResourceLoader::get()->load<TestResource>("res://inner.ftest");
	});
	const auto outer = ResourceLoader::get()->load("res://outer.ftest");
	ASSERT_NE(outer, nullptr);
	ASSERT_NE(inner, nullptr);
	EXPECT_EQ(inner->get_text(), "inner");
}
