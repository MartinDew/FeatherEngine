#include <gtest/gtest.h>

import std.compat;
import feather.test_types;

#include "../support/test_support.h"

using namespace feather;

namespace {

FileSystem& get_fs() {
	return *FileSystem::get();
}

SceneComponent create_mesh_component(const Ref<Mesh>& mesh) {
	return { .class_name = "MeshInstance", .properties = { { "mesh", Variant(mesh) } } };
}

SceneEntity create_scene(std::vector<SceneEntity> children) {
	return { .name = "scene", .children = std::move(children) };
}

Ref<Resource> get_object(const SceneEntity& entity, size_t component = 0) {
	return entity.components.at(component).properties.at(0).second.as<Ref<Resource>>().value_or(nullptr);
}

Ref<SceneResource> load_scene(const String& path) {
	return ResourceLoader::get()->load<SceneResource>(path);
}

std::string get_scene_error(std::string_view text) {
	const auto scene = JsonSerializer::parse_scene(text, "test");
	return scene ? "" : scene.error().to_std_string();
}

} // namespace

TEST(Resources_SceneResource, EmbeddedResourcesAreWrittenOnceAndStayShared) {
	auto material = make_ref<PBRMaterial>();
	material->set_base_color_factor(Color(0.5f, 0.25f, 0, 1));
	const SceneComponent component { .class_name = "MaterialInstance",
									 .properties = { { "material", Variant(material) } } };
	const SceneEntity scene = create_scene(
			{ { .name = "a", .components = { component } }, { .name = "b", .components = { component } } }
	);

	const auto text = JsonSerializer::serialize_scene(scene);
	ASSERT_TRUE(text) << text.error().c_str();
	EXPECT_EQ(text->view().find("PBRMaterial"), text->view().rfind("PBRMaterial"));

	const auto read = JsonSerializer::parse_scene(*text, "test");
	ASSERT_TRUE(read) << read.error().c_str();
	ASSERT_EQ(read->children.size(), 2u);
	const auto first = get_object(read->children[0]);
	ASSERT_NE(first, nullptr);
	EXPECT_EQ(first, get_object(read->children[1]));
	EXPECT_NE(first.get(), material.get());
	EXPECT_EQ(first.ref_cast<PBRMaterial>()->get_base_color_factor(), Color(0.5f, 0.25f, 0, 1));
}

TEST(Resources_SceneResource, FilesAreReferredToByRidAndPath) {
	ProjectScope project;
	ASSERT_TRUE(get_fs().write_text("res://mesh.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n"));
	const auto mesh = ResourceLoader::get()->load<Mesh>("res://mesh.obj");
	ASSERT_NE(mesh, nullptr);
	const auto text = JsonSerializer::serialize_scene(
			create_scene({ { .name = "a", .components = { create_mesh_component(mesh) } } })
	);
	ASSERT_TRUE(text) << text.error().c_str();
	EXPECT_NE(text->view().find(std::to_string(mesh->get_rid().id)), std::string_view::npos);
	EXPECT_NE(text->view().find("\"path\": \"res://mesh.obj\""), std::string_view::npos);
	const auto read = JsonSerializer::parse_scene(*text, "test");
	ASSERT_TRUE(read);
	EXPECT_EQ(get_object(read->children[0]), mesh);
}

TEST(Resources_SceneResource, AnEmbeddedMaterialKeepsItsTextures) {
	ProjectScope project;
	ByteArray pixel;
	// An uncompressed 1x1 TGA.
	for (const int byte : { 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 24, 0, 10, 20, 30 })
		pixel.push_back(static_cast<Byte>(byte));
	ASSERT_TRUE(get_fs().write_bytes("res://pixel.tga", pixel));
	const auto texture = ResourceLoader::get()->load("res://pixel.tga");
	ASSERT_NE(texture, nullptr);

	Variant material(Ref<Resource>(make_ref<PBRMaterial>()));
	constexpr std::array names {
		"base_color_texture", "metallic_roughness_texture", "normal_texture", "emissive_texture"
	};
	for (const char* name : names)
		ASSERT_TRUE(material.set(name, Variant(texture))) << name;
	const SceneComponent component { .class_name = "MaterialInstance", .properties = { { "material", material } } };
	const auto text = JsonSerializer::serialize_scene(create_scene({ { .components = { component } } }));
	ASSERT_TRUE(text) << text.error().c_str();
	const auto read = JsonSerializer::parse_scene(*text, "test");
	ASSERT_TRUE(read);
	const Variant read_material(get_object(read->children[0]));
	for (const char* name : names)
		EXPECT_EQ(read_material.get(name).as<Ref<Resource>>().value_or(nullptr), texture) << name;
}

TEST(Resources_SceneResource, AResourceThatNoRefOwnsCanBeEmbedded) {
	PBRMaterial material;
	const SceneComponent component { .class_name = "MaterialInstance",
									 .properties = { { "material", Variant(material) } } };
	const auto text = JsonSerializer::serialize_scene(create_scene({ { .name = "a", .components = { component } } }));
	ASSERT_TRUE(text) << text.error().c_str();
	EXPECT_NE(text->view().find("\"embedded\": 0"), std::string_view::npos);
}

TEST(Resources_SceneResource, ScenesThatCantBeReadBackArentWritten) {
	ProjectScope project;
	const auto get_error = [](const SceneEntity& root) {
		const auto text = JsonSerializer::serialize_scene(root);
		return text ? "" : text.error().to_std_string();
	};
	const SceneEntity child { .name = "a" };
	const ResourceReference reference { RID { 4 }, "res://a.fscene" };
	EXPECT_NE(get_error(create_scene({ child, child })).find("'a'"), std::string::npos);
	EXPECT_NE(get_error({ .name = "root", .scene = reference }).find("instance"), std::string::npos);
	EXPECT_NE(
			get_error(create_scene({ { .name = "b", .scene = reference, .children = { child } } })).find("its file"),
			std::string::npos
	);
	EXPECT_NE(
			get_error(create_scene({ { .name = String(std::string("a\0b", 3)) } })).find("null character"),
			std::string::npos
	);
	EXPECT_EQ(get_error(create_scene({ {}, {} })), "");
}

TEST(Resources_SceneResource, AMeshBuiltInCodeCantBeSaved) {
	const auto text = JsonSerializer::serialize_scene(
			create_scene({ { .name = "Box", .components = { create_mesh_component(make_ref<ComplexMesh>()) } } })
	);
	ASSERT_FALSE(text);
	for (const char* part : { "Box", "MeshInstance.mesh", "ComplexMesh" })
		EXPECT_NE(text.error().view().find(part), std::string_view::npos) << text.error().c_str();
}

TEST(Resources_SceneResource, AFileOutsideTheProjectCantBeSaved) {
	TempDir outside;
	ASSERT_TRUE(get_fs().write_text(outside / "mesh.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n"));
	ProjectScope project;
	const auto mesh = ResourceLoader::get()->load<Mesh>(outside / "mesh.obj");
	const auto reference = ResourceReference::create_from_resource(*mesh);
	ASSERT_FALSE(reference);
	EXPECT_NE(reference.error().view().find("outside the project"), std::string_view::npos);
}

TEST(Resources_SceneResource, AMovedFileIsFoundByItsRid) {
	ProjectScope project;
	ASSERT_TRUE(get_fs().write_text("res://before.ftest", "moved"));
	const auto reference = ResourceReference::create_from_resource(*ResourceLoader::get()->load("res://before.ftest"));
	ASSERT_TRUE(reference);
	ASSERT_TRUE(get_fs().rename("res://before.ftest", "res://after.ftest"));
	ASSERT_TRUE(get_fs().rename("res://before.ftest.import", "res://after.ftest.import"));
	ResourceLoader::get()->index_project();

	testing::internal::CaptureStderr();
	EXPECT_EQ(reference->find_file(), "res://after.ftest");
	EXPECT_EQ(testing::internal::GetCapturedStderr(), "");
}

TEST(Resources_SceneResource, TheSavedPathIsUsedOnlyWhenNoFileHasTheRid) {
	ProjectScope project;
	ASSERT_TRUE(get_fs().write_text("res://right.ftest", "right"));
	ASSERT_TRUE(get_fs().write_text("res://other.ftest", "other"));
	const RID rid = ResourceLoader::get()->load("res://right.ftest")->get_rid();

	EXPECT_EQ((ResourceReference { rid, "res://other.ftest" }.find_file()), "res://right.ftest");

	testing::internal::CaptureStderr();
	EXPECT_EQ((ResourceReference { RID { 12345 }, "res://other.ftest" }.find_file()), "res://other.ftest");
	EXPECT_NE(testing::internal::GetCapturedStderr().find("12345"), std::string::npos);

	testing::internal::CaptureStderr();
	EXPECT_EQ((ResourceReference { RID { 12345 }, "res://gone.ftest" }.load()), nullptr);
	EXPECT_NE(testing::internal::GetCapturedStderr().find("gone.ftest"), std::string::npos);
}

TEST(Resources_SceneResource, FilesLoadThroughTheResourceLoaderAndKeepTheirRid) {
	ProjectScope project;
	const auto text = JsonSerializer::serialize_scene(create_scene({ { .name = "child" } }));
	ASSERT_TRUE(text);
	ASSERT_TRUE(get_fs().write_text("res://level.fscene", *text));
	ResourceLoader::get()->index_project();
	const auto import_text = get_fs().read_text("res://level.fscene.import");
	ASSERT_TRUE(import_text);

	const auto scene = load_scene("res://level.fscene");
	ASSERT_NE(scene, nullptr);
	EXPECT_TRUE(scene->is_loaded());
	EXPECT_EQ(scene->get_root(), create_scene({ { .name = "child" } }));
	EXPECT_NE(import_text->view().find(std::to_string(scene->get_rid().id)), std::string_view::npos);

	ResourceLoader::get()->index_project();
	EXPECT_EQ(get_fs().read_text("res://level.fscene.import"), import_text);
}

TEST(Resources_SceneResource, AFileThatCantBeParsedIsNotLoaded) {
	ProjectScope project;
	ASSERT_TRUE(get_fs().write_text("res://broken.fscene", "{ \"version\": 1, "));
	testing::internal::CaptureStderr();
	const auto scene = load_scene("res://broken.fscene");
	EXPECT_NE(testing::internal::GetCapturedStderr().find("broken.fscene"), std::string::npos);
	ASSERT_NE(scene, nullptr);
	EXPECT_FALSE(scene->is_loaded());
}

TEST(Resources_SceneResource, InvalidScenesAreErrors) {
	const std::pair<std::string_view, std::string_view> cases[] = {
		{ "[]", "object" },
		{ "{}", "version" },
		{ "{\"version\": 2}", "newer" },
		{ "{\"version\": 1, \"entities\": [{\"name\": \"a\"}, {\"name\": \"a\"}]}", "'a'" },
		{ "{\"version\": 1, \"entities\": [{\"name\": \"a\", \"children\": [3]}]}", "a/[0]" },
		{ "{\"version\": 1, \"entities\": [{\"scene\": {\"rid\": 4}, \"children\": []}]}", "its file" },
		{ "{\"version\": 1, \"scene\": {\"rid\": 4}}", "instance" },
		{ "{\"version\": 1, \"resources\": [{}]}", "class" },
		{ "{\"version\": 1, \"components\": {\"Transform\": 3}}", "Transform" },
		{ "{\"version\": 1, \"entities\": [{\"name\": \"a\\u0000b\"}]}", "null character" },
	};
	for (const auto& [text, part] : cases)
		EXPECT_NE(get_scene_error(text).find(part), std::string::npos) << text << " -> " << get_scene_error(text);
}

TEST(Resources_SceneResource, ComponentsTheEngineDoesntHaveAreSkipped) {
	testing::internal::CaptureStderr();
	const auto scene = JsonSerializer::parse_scene(
			"{\"version\": 1, \"components\": {\"Gone\": {}, \"BoxMesh\": {}, \"TestHealth\": {\"hp\": 3}}}", "test"
	);
	const std::string warnings = testing::internal::GetCapturedStderr();
	ASSERT_TRUE(scene);
	ASSERT_EQ(scene->components.size(), 1u);
	EXPECT_EQ(scene->components[0].class_name, "TestHealth");
	EXPECT_NE(warnings.find("Gone"), std::string::npos);
	EXPECT_NE(warnings.find("BoxMesh"), std::string::npos);
}
