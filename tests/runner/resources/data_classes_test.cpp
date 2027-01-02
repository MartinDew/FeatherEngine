#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Resources_Resource, IsRefCounted) {
	auto resource = make_ref<TestResource>();
	EXPECT_TRUE(resource->is_ref_counted());
	EXPECT_TRUE(ClassDB::has_parent("Resource"_ss, "RefCounted"_ss));
	EXPECT_EQ(resource->get_reference_count(), 1u);
	Ref<Resource> base = resource;
	EXPECT_EQ(resource->get_reference_count(), 2u);
}

TEST(Resources_Resource, PathAndRid) {
	auto resource = make_ref<TestResource>();
	EXPECT_TRUE(resource->get_path().empty());
	resource->set_path("res://a.ftest");
	EXPECT_EQ(resource->get_path(), "res://a.ftest");
	EXPECT_TRUE(resource->get_rid().is_valid());
	EXPECT_FALSE(resource->is_loaded());
	resource->set_text("x");
	EXPECT_TRUE(resource->is_loaded());
}

TEST(Resources_Mesh, BoxMeshHasACubeOfTwelveTriangles) {
	BoxMesh box;
	const auto& data = box.get_mesh_data();
	ASSERT_NE(data, nullptr);
	EXPECT_EQ(data->get_vertices().size(), 24u);
	EXPECT_EQ(data->get_indices().size(), 36u);
	for (const Index index : data->get_indices())
		EXPECT_LT(index, 24u);
}

TEST(Resources_Mesh, BoxMeshesShareTheirData) {
	BoxMesh a;
	BoxMesh b;
	EXPECT_EQ(a.get_mesh_data(), b.get_mesh_data());
}

TEST(Resources_Mesh, ComplexMeshStartsWithoutData) {
	ComplexMesh mesh;
	EXPECT_EQ(mesh.get_mesh_data(), nullptr);
	EXPECT_TRUE(mesh.get_vertices().empty());
	EXPECT_TRUE(mesh.get_indices().empty());
}

TEST(Resources_Mesh, ComplexMeshSetMeshData) {
	ComplexMesh mesh;
	mesh.set_mesh_data({ Vertex { Vector3::zero, Vector3::up, Vector2(0, 0) } }, { 0 });
	ASSERT_NE(mesh.get_mesh_data(), nullptr);
	EXPECT_EQ(mesh.get_vertices().size(), 1u);
	EXPECT_EQ(mesh.get_indices().size(), 1u);
}

TEST(Resources_Mesh, ComplexMeshAddVerticesAndIndicesOnEmptyMesh) {
	ComplexMesh mesh;
	const Vertex vertex { Vector3(1, 2, 3), Vector3::up, Vector2(0, 1) };
	mesh.add_vertices(VariantArray { Variant(vertex), Variant(vertex) });
	mesh.add_indices(VariantArray { Variant(int64_t(0)), Variant(int64_t(1)), Variant(int64_t(0)) });
	EXPECT_EQ(mesh.get_vertices().size(), 2u);
	EXPECT_EQ(mesh.get_indices().size(), 3u);
}

TEST(Resources_Mesh, ComplexMeshAddAppendsToExistingData) {
	ComplexMesh mesh;
	const Vertex vertex { Vector3::zero, Vector3::up, Vector2(0, 0) };
	mesh.set_mesh_data({ vertex }, { 0 });
	mesh.add_vertices(VariantArray { Variant(vertex) });
	mesh.add_indices(VariantArray { Variant(int64_t(1)) });
	EXPECT_EQ(mesh.get_vertices().size(), 2u);
	EXPECT_EQ(mesh.get_indices().size(), 2u);
}

TEST(Resources_Mesh, ComplexMeshAddIgnoresValuesOfTheWrongType) {
	ComplexMesh mesh;
	mesh.add_vertices(VariantArray { Variant(int64_t(1)), Variant(std::string("no")) });
	mesh.add_indices(VariantArray { Variant(std::string("no")), Variant(int64_t(3)) });
	EXPECT_EQ(mesh.get_vertices().size(), 0u);
	EXPECT_EQ(mesh.get_indices().size(), 1u);
}

TEST(Resources_Material, PbrDefaults) {
	PBRMaterial material;
	EXPECT_FLOAT_EQ(material.get_metallic_factor(), 1.0f);
	EXPECT_FLOAT_EQ(material.get_roughness_factor(), 1.0f);
	EXPECT_EQ(material.get_base_color_factor(), Color(1, 1, 1, 1));
	EXPECT_EQ(material.get_emissive_factor(), Color(0, 0, 0, 1));
	EXPECT_EQ(material.get_base_color_texture(), nullptr);
	EXPECT_EQ(material.get_shader(), nullptr);
}

TEST(Resources_Material, PbrTexturesAndFactors) {
	PBRMaterial material;
	auto texture = make_ref<Texture>();
	material.set_base_color_texture(texture);
	material.set_normal_texture(texture);
	material.set_metallic_roughness_texture(texture);
	material.set_emissive_texture(texture);
	EXPECT_EQ(material.get_base_color_texture(), texture);
	EXPECT_EQ(material.get_normal_texture(), texture);
	EXPECT_EQ(material.get_metallic_roughness_texture(), texture);
	EXPECT_EQ(material.get_emissive_texture(), texture);
	material.set_base_color_factor(Color(0.5f, 0.25f, 0.0f, 1.0f));
	EXPECT_EQ(material.get_base_color_factor(), Color(0.5f, 0.25f, 0.0f, 1.0f));
}

TEST(Resources_Material, PlaceholderSharesOneShader) {
	PlaceholderMaterial a;
	PlaceholderMaterial b;
	ASSERT_NE(a.get_shader(), nullptr);
	EXPECT_EQ(a.get_shader(), b.get_shader());
}

TEST(Resources_Material, ShaderMaterialHoldsItsShader) {
	ShaderMaterial material;
	auto shader = make_ref<Shader>();
	material.set_shader(shader);
	EXPECT_EQ(material.get_shader(), shader);
}

TEST(Resources_Shader, SourceKinds) {
	Shader shader;
	EXPECT_FALSE(shader.is_valid());
	EXPECT_FALSE(shader.is_path_based());
	EXPECT_FALSE(shader.is_source_based());
	EXPECT_EQ(shader.get_vertex_entry(), "VSMain");
	EXPECT_EQ(shader.get_pixel_entry(), "PSMain");

	shader.set_shader_path("res://a.hlsl");
	EXPECT_TRUE(shader.is_valid());
	EXPECT_TRUE(shader.is_path_based());
	EXPECT_FALSE(shader.is_source_based());
	EXPECT_EQ(shader.get_source(), "res://a.hlsl");

	shader.set_shader_code("float4 main() { return 0; }");
	EXPECT_TRUE(shader.is_source_based());
	EXPECT_FALSE(shader.is_path_based());

	shader.set_vertex_entry("VS");
	shader.set_pixel_entry("PS");
	EXPECT_EQ(shader.get_vertex_entry(), "VS");
	EXPECT_EQ(shader.get_pixel_entry(), "PS");
}

TEST(Resources_Texture, DefaultsAndSetData) {
	Texture texture;
	EXPECT_FALSE(texture.is_loaded());
	EXPECT_TRUE(texture.get_pixel_data().empty());
	EXPECT_EQ(texture.get_format(), TextureFormat::RGBA8_UNORM);

	texture.set_data("res://t.png", std::vector<uint8_t>(16, 255), 2, 2, TextureFormat::RGBA8_UNORM);
	EXPECT_TRUE(texture.is_loaded());
	EXPECT_EQ(texture.get_pixel_data().size(), 16u);
	EXPECT_EQ(texture.get_path(), "res://t.png");
}

TEST(Resources_Texture, LoadFromFileNeedsAPath) {
	Texture texture;
	testing::internal::CaptureStderr();
	EXPECT_FALSE(texture.load_from_file());
	EXPECT_NE(testing::internal::GetCapturedStderr(), "");
	EXPECT_FALSE(texture.is_loaded());
}

TEST(Resources_Texture, BytesPerPixel) {
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::R8_UNORM), 1u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::RG8_UNORM), 2u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::RGBA8_UNORM), 4u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::RGBA8_SRGB), 4u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::R16_FLOAT), 2u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::RG16_FLOAT), 4u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::RGBA16_FLOAT), 8u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::R32_FLOAT), 4u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::RG32_FLOAT), 8u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::RGBA32_FLOAT), 16u);
	EXPECT_EQ(Texture::get_bytes_per_pixel(TextureFormat::INVALID), 0u);
}
