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

void write(const String& path, std::string_view text) {
	ASSERT_TRUE(FileSystem::get()->write_text(path, text));
}

// 0 when the file has no saved RID.
size_t read_saved_rid(const String& path) {
	const auto text = FileSystem::get()->read_text(path + ".import");
	if (!text)
		return 0;
	const auto entries = TomlSerializer::parse(*text, "test");
	if (!entries || entries->size() != 1 || entries->front().first != "resource/rid")
		return 0;
	return static_cast<size_t>(entries->front().second.as<int64_t>().value_or(0));
}

// Registers other loaders while it loads, as an extension's entry point can.
class RegisteringFormatLoader : public ResourceFormatLoader {
public:
	std::vector<std::shared_ptr<ResourceFormatLoader>> registered;

	bool recognize_extension(std::string_view extension) const override { return extension == "freg"; }

protected:
	std::expected<Ref<Resource>, String> instantiate(const String& path) override { return make_ref<TestResource>(); }
	std::expected<void, String> load(const Ref<Resource>& resource, const String& path) override {
		// Enough to make the loader list reallocate.
		for (int i = 0; i < 64; ++i) {
			registered.push_back(std::make_shared<TestManualFormatLoader>(i));
			loader().add_resource_format_loader(registered.back());
		}
		return {};
	}
};

// Loads `.ffail` files, and fails at the step a file names as its text.
class FailingFormatLoader : public ResourceFormatLoader {
	bool _is_immediate;

public:
	explicit FailingFormatLoader(bool is_immediate = false) : _is_immediate(is_immediate) {}

	bool recognize_extension(std::string_view extension) const override { return extension == "ffail"; }

protected:
	bool requires_immediate_load() const override { return _is_immediate; }
	std::expected<Ref<Resource>, String> instantiate(const String& path) override {
		if (FileSystem::get()->read_text(path) == String("instantiate"))
			return std::unexpected(String("instantiate failed"));
		auto resource = make_ref<TestResource>();
		resource->set_path(path);
		return resource;
	}
	std::expected<void, String> load(const Ref<Resource>& resource, const String& path) override {
		auto text = FileSystem::get()->read_text(path);
		if (!text || *text == String("load"))
			return std::unexpected(String("load failed"));
		static_cast<TestResource&>(*resource).set_text(*text);
		return {};
	}
};

// Keeps a format loader registered until the scope ends, including when an assertion returns early.
class FormatLoaderScope {
	std::shared_ptr<ResourceFormatLoader> _format_loader;

public:
	explicit FormatLoaderScope(std::shared_ptr<ResourceFormatLoader> format_loader)
			: _format_loader(std::move(format_loader)) {
		loader().add_resource_format_loader(_format_loader);
	}
	~FormatLoaderScope() { loader().remove_resource_format_loader(_format_loader); }
	FormatLoaderScope(const FormatLoaderScope&) = delete;
	FormatLoaderScope& operator=(const FormatLoaderScope&) = delete;
};

// Loads a file that is expected to fail and returns what was logged.
std::string capture_load_failure(const String& path) {
	testing::internal::CaptureStderr();
	EXPECT_EQ(loader().load(path), nullptr) << path.view();
	return testing::internal::GetCapturedStderr();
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
	const auto by_absolute = loader().load(project / "spelling/one.ftest");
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

TEST(Resources_ResourceLoader, CacheDoesNotKeepResourcesAlive) {
	ProjectScope project;
	ASSERT_TRUE(FileSystem::get()->write_text("res://dropped.ftest", "x"));
	const int instantiated = TestFormatLoader::instantiate_count();
	RID rid;
	{
		const auto first = loader().load("res://dropped.ftest");
		ASSERT_NE(first, nullptr);
		rid = first->get_rid();
	}
	EXPECT_EQ(ResourceRegistry::get()->get_by_rid(rid), nullptr);
	const auto second = loader().load("res://dropped.ftest");
	ASSERT_NE(second, nullptr);
	EXPECT_EQ(second->get_rid(), rid);
	EXPECT_EQ(TestFormatLoader::instantiate_count(), instantiated + 2);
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

TEST(Resources_ResourceLoader, LoadingMayRegisterMoreFormatLoaders) {
	ProjectScope project;
	write("res://registers.freg", "x");
	auto registering = std::make_shared<RegisteringFormatLoader>();
	loader().add_resource_format_loader(registering);
	EXPECT_NE(loader().load("res://registers.freg"), nullptr);
	EXPECT_EQ(registering->registered.size(), 64u);
	for (const auto& registered : registering->registered)
		loader().remove_resource_format_loader(registered);
	loader().remove_resource_format_loader(registering);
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

TEST(Resources_ResourceLoader, LoadingSavesTheRidBesideTheFile) {
	ProjectScope project;
	write("res://saved_new.ftest", "x");
	const auto resource = loader().load("res://saved_new.ftest");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(read_saved_rid("res://saved_new.ftest"), resource->get_rid().id);
	EXPECT_LE(resource->get_rid().id, static_cast<size_t>(std::numeric_limits<int64_t>::max()));
}

TEST(Resources_ResourceLoader, LoadingUsesTheSavedRid) {
	ProjectScope project;
	write("res://saved_old.ftest", "x");
	write("res://saved_old.ftest.import", "[resource]\nrid = 7001\n");
	const auto resource = loader().load("res://saved_old.ftest");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(resource->get_rid(), RID { 7001 });
	EXPECT_EQ(ResourceRegistry::get()->get_by_rid(RID { 7001 }), resource);
}

TEST(Resources_ResourceLoader, AnImportFileThatCantBeParsedIsKept) {
	ProjectScope project;
	const std::string_view conflict = "<<<<<<< HEAD\n[resource]\nrid = 7005\n=======\nrid = 7006\n>>>>>>> other\n";
	write("res://conflict.ftest", "x");
	write("res://conflict.ftest.import", conflict);
	testing::internal::CaptureStderr();
	loader().index_project();
	RID temporary;
	{
		const auto resource = loader().load("res://conflict.ftest");
		EXPECT_NE(testing::internal::GetCapturedStderr().find("conflict.ftest.import"), std::string::npos);
		ASSERT_NE(resource, nullptr);
		temporary = resource->get_rid();
		EXPECT_TRUE(temporary.is_valid());
	}
	EXPECT_EQ(FileSystem::get()->read_text("res://conflict.ftest.import"), String(conflict));

	// The saved RID is used as soon as the file is fixed.
	write("res://conflict.ftest.import", "[resource]\nrid = 7005\n");
	const auto fixed = loader().load("res://conflict.ftest");
	ASSERT_NE(fixed, nullptr);
	EXPECT_NE(temporary, RID { 7005 });
	EXPECT_EQ(fixed->get_rid(), RID { 7005 });
}

TEST(Resources_ResourceLoader, AnUnusableImportFileIsReplaced) {
	ProjectScope project;
	write("res://saved_bad.ftest", "x");
	write("res://saved_bad.ftest.import", "[resource]\nrid = -4\n");
	const auto resource = loader().load("res://saved_bad.ftest");
	ASSERT_NE(resource, nullptr);
	EXPECT_TRUE(resource->get_rid().is_valid());
	EXPECT_EQ(read_saved_rid("res://saved_bad.ftest"), resource->get_rid().id);
}

TEST(Resources_ResourceLoader, ACopiedImportFileGetsItsOwnRid) {
	ProjectScope project;
	write("res://copy_a.ftest", "a");
	write("res://copy_b.ftest", "b");
	write("res://copy_a.ftest.import", "[resource]\nrid = 7002\n");
	write("res://copy_b.ftest.import", "[resource]\nrid = 7002\n");
	RID first_rid;
	{
		const auto first = loader().load("res://copy_a.ftest");
		ASSERT_NE(first, nullptr);
		first_rid = first->get_rid();
	}
	// The first file owns the RID even though nothing holds its resource any more.
	const auto second = loader().load<TestResource>("res://copy_b.ftest");
	ASSERT_NE(second, nullptr);
	EXPECT_EQ(first_rid, RID { 7002 });
	EXPECT_NE(second->get_rid(), first_rid);
	EXPECT_EQ(second->get_text(), "b");
	EXPECT_EQ(read_saved_rid("res://copy_b.ftest"), second->get_rid().id);
}

TEST(Resources_ResourceLoader, AMovedFileKeepsItsRid) {
	ProjectScope project;
	write("res://move_from.ftest", "x");
	const RID rid = loader().load("res://move_from.ftest")->get_rid();
	ASSERT_TRUE(FileSystem::get()->rename("res://move_from.ftest", "res://move_to.ftest"));
	ASSERT_TRUE(FileSystem::get()->rename("res://move_from.ftest.import", "res://move_to.ftest.import"));
	const auto moved = loader().load("res://move_to.ftest");
	ASSERT_NE(moved, nullptr);
	EXPECT_EQ(moved->get_rid(), rid);
	EXPECT_EQ(ResourceRegistry::get()->get_path(rid), "res://move_to.ftest");
}

TEST(Resources_ResourceLoader, AFileMovedWhileHeldIsLoadedFromItsNewPath) {
	ProjectScope project;
	write("res://held_from.ftest", "old");
	auto held = loader().load<TestResource>("res://held_from.ftest");
	ASSERT_NE(held, nullptr);
	const RID rid = held->get_rid();
	ASSERT_TRUE(FileSystem::get()->rename("res://held_from.ftest", "res://held_to.ftest"));
	ASSERT_TRUE(FileSystem::get()->rename("res://held_from.ftest.import", "res://held_to.ftest.import"));
	write("res://held_to.ftest", "new");

	const auto moved = loader().load<TestResource>("res://held_to.ftest");
	ASSERT_NE(moved, nullptr);
	EXPECT_EQ(moved->get_text(), "new");
	EXPECT_EQ(moved->get_path().get_file(), "held_to.ftest");
	EXPECT_EQ(moved->get_rid(), rid);
	EXPECT_EQ(held->get_text(), "old");

	// Freeing the old resource leaves the RID with the new one.
	held.reset();
	EXPECT_EQ(ResourceRegistry::get()->get_by_rid(rid), moved);
	EXPECT_EQ(loader().load(rid), moved);
}

TEST(Resources_ResourceLoader, LoadsAnUnloadedFileByRid) {
	ProjectScope project;
	write("res://by_rid.ftest", "payload");
	write("res://by_rid.ftest.import", "[resource]\nrid = 7004\n");
	loader().index_project();
	ASSERT_EQ(ResourceRegistry::get()->get_by_rid(RID { 7004 }), nullptr);

	const auto resource = loader().load<TestResource>(RID { 7004 });
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(resource->get_text(), "payload");
	EXPECT_EQ(resource->get_rid(), RID { 7004 });
	EXPECT_EQ(loader().load(RID { 7004 }), resource);
	EXPECT_EQ(loader().load("res://by_rid.ftest"), resource);
}

TEST(Resources_ResourceLoader, ASymlinkSharesTheRidOfItsTarget) {
	ProjectScope project;
	// Directory order decides which of the two is indexed first, so each is created first once.
	for (const bool link_first : { true, false }) {
		const size_t id = link_first ? 7010 : 7020;
		const std::string target = std::format("target_{}.ftest", id);
		const std::string link = std::format("link_{}.ftest", id);
		std::error_code ec;
		if (link_first)
			std::filesystem::create_symlink(to_fs(project / target), to_fs(project / link), ec);
		write("res://" + target, "x");
		if (!link_first)
			std::filesystem::create_symlink(to_fs(project / target), to_fs(project / link), ec);
		if (ec)
			GTEST_SKIP() << "symlinks can't be created here: " << ec.message();
		write("res://" + target + ".import", std::format("[resource]\nrid = {}\n", id));
		write("res://" + link + ".import", std::format("[resource]\nrid = {}\n", id + 1));

		loader().index_project();
		const auto resource = loader().load(RID { id });
		ASSERT_NE(resource, nullptr);
		EXPECT_EQ(loader().load("res://" + link), resource);
		EXPECT_EQ(read_saved_rid("res://" + target), id);
	}
}

TEST(Resources_ResourceLoader, LoadByRidFindsAResourceMadeInCodeWhileItLives) {
	auto texture = make_ref<Texture>();
	const RID rid = texture->get_rid();
	EXPECT_EQ(loader().load(rid), texture);
	EXPECT_EQ(loader().load<TestResource>(rid), nullptr);
	texture.reset();
	testing::internal::CaptureStderr();
	EXPECT_EQ(loader().load(rid), nullptr);
	EXPECT_NE(testing::internal::GetCapturedStderr().find("No resource has RID"), std::string::npos);
}

TEST(Resources_ResourceLoader, LoadByInvalidRidFails) {
	testing::internal::CaptureStderr();
	EXPECT_EQ(loader().load(RID::invalid()), nullptr);
	EXPECT_NE(testing::internal::GetCapturedStderr().find("No resource has RID"), std::string::npos);
}

TEST(Resources_ResourceLoader, IndexProjectGivesUnloadedFilesTheirRid) {
	ProjectScope project;
	write("res://indexed_new.ftest", "new");
	write("res://indexed_old.ftest", "old");
	write("res://indexed_old.ftest.import", "[resource]\nrid = 7003\n");
	write("res://not_a_resource.zzz_unknown", "x");
	loader().index_project();

	auto& registry = *ResourceRegistry::get();
	EXPECT_EQ(registry.get_path(RID { 7003 }), "res://indexed_old.ftest");
	EXPECT_EQ(registry.get_by_rid(RID { 7003 }), nullptr);
	const RID created { read_saved_rid("res://indexed_new.ftest") };
	EXPECT_TRUE(created.is_valid());
	EXPECT_EQ(registry.get_path(created), "res://indexed_new.ftest");
	EXPECT_FALSE(FileSystem::get()->exists("res://not_a_resource.zzz_unknown.import"));

	const auto resource = loader().load(registry.get_path(created));
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(resource->get_rid(), created);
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

TEST(Resources_ResourceLoader, AFailedLoadReturnsNullAndLogsTheReason) {
	ProjectScope project;
	FormatLoaderScope scope(std::make_shared<FailingFormatLoader>());
	write("res://first.ffail", "instantiate");
	write("res://second.ffail", "load");
	EXPECT_EQ(
			capture_load_failure("res://first.ffail"),
			"ResourceLoader: Failed to load 'res://first.ffail': instantiate failed\n"
	);
	EXPECT_EQ(
			capture_load_failure("res://second.ffail"),
			"ResourceLoader: Failed to load 'res://second.ffail': load failed\n"
	);
}

TEST(Resources_ResourceLoader, ARepairedFileLoadsWithTheSameRid) {
	ProjectScope project;
	FormatLoaderScope scope(std::make_shared<FailingFormatLoader>());
	write("res://repaired.ffail", "load");
	capture_load_failure("res://repaired.ffail");
	const size_t saved = read_saved_rid("res://repaired.ffail");
	EXPECT_NE(saved, 0u);

	write("res://repaired.ffail", "good");
	const auto resource = loader().load<TestResource>("res://repaired.ffail");
	ASSERT_NE(resource, nullptr);
	EXPECT_EQ(resource->get_text(), "good");
	EXPECT_EQ(resource->get_rid().id, saved);
}

TEST(Resources_ResourceLoader, IndexProjectContinuesPastAFailedImmediateLoad) {
	ProjectScope project;
	FormatLoaderScope scope(std::make_shared<FailingFormatLoader>(true));
	write("res://a.ffail", "load");
	write("res://b.ftest", "b");
	write("res://c.ffail", "instantiate");
	testing::internal::CaptureStderr();
	loader().index_project();
	const std::string log = testing::internal::GetCapturedStderr();
	EXPECT_NE(log.find("load failed"), std::string::npos);
	EXPECT_NE(log.find("instantiate failed"), std::string::npos);
	EXPECT_NE(read_saved_rid("res://b.ftest"), 0u);
	// Nothing keeps the failed resource alive.
	const RID failed { read_saved_rid("res://a.ffail") };
	ASSERT_TRUE(failed.is_valid());
	EXPECT_EQ(ResourceRegistry::get()->get_by_rid(failed), nullptr);
}

TEST(Resources_ResourceLoader, BuiltInFormatLoadersReportFailure) {
	ProjectScope project;
	write("res://corrupt.glb", "not a mesh");
	write("res://picture.png", "not an image");
	EXPECT_NE(capture_load_failure("res://corrupt.glb").find("Assimp error"), std::string::npos);
	EXPECT_NE(capture_load_failure("res://missing.obj").find("Assimp error"), std::string::npos);
	EXPECT_NE(capture_load_failure("res://picture.png").find("not implemented"), std::string::npos);
	EXPECT_NE(capture_load_failure("res://missing.mat").find("does not exist"), std::string::npos);
}
