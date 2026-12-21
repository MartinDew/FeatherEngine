#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Math_MathDefs, RoundUpToNextPow2) {
	EXPECT_EQ(round_up_to_next_pow_2(0), 1u);
	EXPECT_EQ(round_up_to_next_pow_2(1), 2u);
	EXPECT_EQ(round_up_to_next_pow_2(2), 4u);
	EXPECT_EQ(round_up_to_next_pow_2(3), 4u);
	EXPECT_EQ(round_up_to_next_pow_2(4), 8u);
	EXPECT_EQ(round_up_to_next_pow_2(5), 8u);
	EXPECT_EQ(round_up_to_next_pow_2(255), 256u);
	EXPECT_EQ(round_up_to_next_pow_2(256), 512u);
	EXPECT_EQ(round_up_to_next_pow_2(257), 512u);
	EXPECT_EQ(round_up_to_next_pow_2(1000), 1024u);
	EXPECT_EQ(round_up_to_next_pow_2((1u << 30) - 1), 1u << 30);
	EXPECT_EQ(round_up_to_next_pow_2(1u << 30), 1u << 31);
	// No uint32_t power of two is greater than 2^31.
	EXPECT_EQ(round_up_to_next_pow_2(1u << 31), 0u);
}

TEST(Math_MathDefs, RoundUpToNextPow2IsTheSmallestPowerAboveTheInput) {
	for (uint32_t x = 1; x < 5000; ++x) {
		const uint32_t result = round_up_to_next_pow_2(x);
		ASSERT_TRUE(is_power_of_two(result)) << x;
		ASSERT_GT(result, x) << x;
		ASSERT_LE(result / 2, x) << x;
	}
}

TEST(Math_MathDefs, IsPowerOfTwo) {
	EXPECT_FALSE(is_power_of_two(0));
	EXPECT_TRUE(is_power_of_two(1));
	EXPECT_TRUE(is_power_of_two(2));
	EXPECT_FALSE(is_power_of_two(3));
	EXPECT_TRUE(is_power_of_two(4));
	EXPECT_FALSE(is_power_of_two(6));
	EXPECT_TRUE(is_power_of_two(1024));
	EXPECT_FALSE(is_power_of_two(1023));
	EXPECT_FALSE(is_power_of_two(-4));
	EXPECT_FALSE(is_power_of_two(std::numeric_limits<int>::min()));
}

TEST(Math_MathDefs, IsPowerOfTwoAgreesAcrossIntegerTypes) {
	EXPECT_FALSE(is_power_of_two(0u));
	EXPECT_FALSE(is_power_of_two(int64_t { 0 }));
	EXPECT_FALSE(is_power_of_two(uint64_t { 0 }));
	EXPECT_TRUE(is_power_of_two(8u));
	EXPECT_TRUE(is_power_of_two(int64_t { 1 } << 40));
	EXPECT_TRUE(is_power_of_two(uint64_t { 1 } << 63));
	EXPECT_FALSE(is_power_of_two((int64_t { 1 } << 40) + 1));
	EXPECT_FALSE(is_power_of_two(uint8_t { 255 }));
	EXPECT_TRUE(is_power_of_two(uint8_t { 128 }));
	EXPECT_FALSE(is_power_of_two(int64_t { -8 }));
}

TEST(Math_MathDefs, RaiseToNextMultipleOf) {
	EXPECT_EQ(raise_to_next_multiple_of(0, 4), 0u);
	EXPECT_EQ(raise_to_next_multiple_of(1, 4), 4u);
	EXPECT_EQ(raise_to_next_multiple_of(3, 4), 4u);
	EXPECT_EQ(raise_to_next_multiple_of(4, 4), 4u);
	EXPECT_EQ(raise_to_next_multiple_of(5, 4), 8u);
	EXPECT_EQ(raise_to_next_multiple_of(255, 256), 256u);
	EXPECT_EQ(raise_to_next_multiple_of(100, 1), 100u);
	EXPECT_EQ(raise_to_next_multiple_of(10, 3), 12u);
	EXPECT_EQ(raise_to_next_multiple_of(12, 3), 12u);
}

TEST(Math_MathDefs, RaiseToNextMultipleOfIsConstexpr) {
	static_assert(raise_to_next_multiple_of(5, 4) == 8);
	constexpr uint32_t value = raise_to_next_multiple_of(17, 16);
	EXPECT_EQ(value, 32u);
}

TEST(Math_MathDefs, DegreesAndRadians) {
	constexpr float pi = std::numbers::pi_v<float>;
	EXPECT_NEAR(deg_to_rad(180.0f), pi, 1e-5f);
	EXPECT_NEAR(deg_to_rad(90.0f), pi / 2, 1e-5f);
	EXPECT_NEAR(deg_to_rad(-360.0f), -2 * pi, 1e-5f);
	EXPECT_EQ(deg_to_rad(0.0f), 0.0f);
	EXPECT_NEAR(rad_to_deg(pi), 180.0f, 1e-3f);
	EXPECT_NEAR(rad_to_deg(pi / 4), 45.0f, 1e-3f);
	EXPECT_NEAR(rad_to_deg(deg_to_rad(37.0f)), 37.0f, 1e-3f);
}

TEST(Math_MathDefs, DegreesAndRadiansOfVectors) {
	const Vector3 radians = deg_to_rad(Vector3 { 90, 180, 270 });
	EXPECT_TRUE(radians.is_near(
			Vector3 { real_t(std::numbers::pi / 2), real_t(std::numbers::pi), real_t(3 * std::numbers::pi / 2) }, 1e-4f
	));
	const Vector3 degrees = rad_to_deg(radians);
	EXPECT_TRUE(degrees.is_near(Vector3 { 90, 180, 270 }, 1e-2f));
}

TEST(Math_MathDefs, IntegerVectorTypesDefaultToZero) {
	EXPECT_EQ(Vector2ui {}.x, 0u);
	EXPECT_EQ(Vector3ui {}.z, 0u);
	EXPECT_EQ(Vector4ui {}.w, 0u);
	EXPECT_EQ(Vector2i {}.y, 0);
	EXPECT_EQ(Vector3i {}.z, 0);
	EXPECT_EQ(Vector4i {}.w, 0);
	const Vector2i value { -3, 4 };
	EXPECT_EQ(value.x, -3);
}

TEST(Math_Vertex, ConstructorsFillTheFields) {
	const Vertex a { Vector3 { 1, 2, 3 }, Vector3 { 0, 1, 0 }, Vector2 { 0.25f, 0.75f } };
	EXPECT_EQ(a.position, (Vector3f { 1, 2, 3 }));
	EXPECT_EQ(a.normal, (Vector3f { 0, 1, 0 }));
	EXPECT_EQ(a.uv, (Vector2f { 0.25f, 0.75f }));
	const Vertex b { 1, 2, 3, 0, 1, 0, 0.25f, 0.75f };
	EXPECT_EQ(a, b);
	const Vertex defaulted { Vector3 { 1, 2, 3 }, Vector3 { 0, 1, 0 } };
	EXPECT_EQ(defaulted.uv, (Vector2f { 0, 0 }));
	EXPECT_EQ(Vertex {}.position, (Vector3f { 0, 0, 0 }));
}

TEST(Math_Vertex, AccessorsGoThroughRealT) {
	Vertex v;
	v.set_position({ 1, 2, 3 });
	v.set_normal({ 0, 0, 1 });
	v.set_uv({ 0.5f, 0.5f });
	EXPECT_TRUE(v.get_position().is_near(Vector3 { 1, 2, 3 }));
	EXPECT_TRUE(v.get_normal().is_near(Vector3 { 0, 0, 1 }));
	EXPECT_TRUE(v.get_uv().is_near(Vector2 { 0.5f, 0.5f }));
}

TEST(Math_Vertex, EqualityComparesEveryField) {
	const Vertex base { 1, 2, 3, 0, 1, 0, 0.25f, 0.75f };
	EXPECT_TRUE(base == (Vertex { 1, 2, 3, 0, 1, 0, 0.25f, 0.75f }));
	EXPECT_FALSE(base == (Vertex { 9, 2, 3, 0, 1, 0, 0.25f, 0.75f }));
	EXPECT_FALSE(base == (Vertex { 1, 2, 3, 1, 1, 0, 0.25f, 0.75f }));
	EXPECT_FALSE(base == (Vertex { 1, 2, 3, 0, 1, 0, 0.5f, 0.75f }));
	EXPECT_FALSE(base == (Vertex { 1, 2, 3, 0, 1, 0, 0.25f, 0.5f }));
}

TEST(Math_AABB, ConstructorsAndEquality) {
	const AABB a { Vector3 { 0, 0, 0 }, Vector3 { 1, 2, 3 } };
	const AABB b { 0, 0, 0, 1, 2, 3 };
	EXPECT_EQ(a, b);
	EXPECT_EQ(a.max, (Vector3 { 1, 2, 3 }));
	EXPECT_FALSE(a == (AABB { 0, 0, 0, 1, 2, 4 }));
	EXPECT_FALSE(a == (AABB { -1, 0, 0, 1, 2, 3 }));
	EXPECT_EQ(AABB {}, AABB {});
}

TEST(Math_AABB, BoxIntersection) {
	const AABB box { 0, 0, 0, 2, 2, 2 };
	EXPECT_TRUE(box.intersects(box));
	EXPECT_TRUE(box.intersects(AABB { 1, 1, 1, 3, 3, 3 }));
	EXPECT_TRUE(box.intersects(AABB { 0.5f, 0.5f, 0.5f, 1, 1, 1 }));
	EXPECT_TRUE((AABB { 0.5f, 0.5f, 0.5f, 1, 1, 1 }).intersects(box));
	EXPECT_FALSE(box.intersects(AABB { 3, 3, 3, 4, 4, 4 }));
}

TEST(Math_AABB, BoxIntersectionIsInclusiveOnTouchingFaces) {
	const AABB box { 0, 0, 0, 2, 2, 2 };
	EXPECT_TRUE(box.intersects(AABB { 2, 0, 0, 3, 2, 2 }));
	EXPECT_TRUE(box.intersects(AABB { 0, 2, 0, 2, 3, 2 }));
	EXPECT_TRUE(box.intersects(AABB { 0, 0, 2, 2, 2, 3 }));
	EXPECT_TRUE(box.intersects(AABB { -1, -1, -1, 0, 0, 0 }));
}

TEST(Math_AABB, BoxIntersectionRequiresOverlapOnEveryAxis) {
	const AABB box { 0, 0, 0, 2, 2, 2 };
	EXPECT_FALSE(box.intersects(AABB { 3, 0, 0, 4, 2, 2 }));
	EXPECT_FALSE(box.intersects(AABB { 0, 3, 0, 2, 4, 2 }));
	EXPECT_FALSE(box.intersects(AABB { 0, 0, 3, 2, 2, 4 }));
	EXPECT_FALSE(box.intersects(AABB { -4, 0, 0, -3, 2, 2 }));
	EXPECT_FALSE(box.intersects(AABB { 0, -4, 0, 2, -3, 2 }));
	EXPECT_FALSE(box.intersects(AABB { 0, 0, -4, 2, 2, -3 }));
}

TEST(Math_AABB, PointIntersectionIsInclusive) {
	const AABB box { -1, -1, -1, 1, 1, 1 };
	EXPECT_TRUE(box.intersects(Vector3 { 0, 0, 0 }));
	EXPECT_TRUE(box.intersects(Vector3 { 1, 1, 1 }));
	EXPECT_TRUE(box.intersects(Vector3 { -1, -1, -1 }));
	EXPECT_TRUE(box.intersects(Vector3 { 1, 0, -1 }));
	EXPECT_FALSE(box.intersects(Vector3 { 1.001f, 0, 0 }));
	EXPECT_FALSE(box.intersects(Vector3 { 0, -1.001f, 0 }));
	EXPECT_FALSE(box.intersects(Vector3 { 0, 0, 5 }));
}

TEST(Math_MatrixHelpers, AxisAccessors) {
	using namespace math::matrices;
	Matrix m = Matrix::from_rotation(Quaternion::from_axis_angle(Vector3::up, 0.5f));
	EXPECT_TRUE(get_axis(m, Axis::X).is_near(Vector3 { m[0].x, m[0].y, m[0].z }));
	EXPECT_TRUE(get_axis(m, Axis::Y).is_near(Vector3::up, 1e-4f));
	set_axis(m, 2, Vector3 { 7, 8, 9 });
	EXPECT_EQ(get_axis(m, Axis::Z), (Vector3 { 7, 8, 9 }));
	EXPECT_EQ(m[2].w, 0.0f);
	m.set_translation({ 1, 2, 3 });
	EXPECT_EQ(get_origin(m), (Vector3 { 1, 2, 3 }));
}

TEST(Math_MatrixHelpers, RemoveScalingKeepsTheRotationAndTranslation) {
	using namespace math::matrices;
	const Quaternion rotation = Quaternion::from_euler(0.3f, 0.2f, 0.1f);
	Matrix m = Matrix::from_transform({ 5, 6, 7 }, rotation, { 2, 3, 4 });
	remove_scaling(m);
	EXPECT_TRUE(m.is_near(Matrix::from_transform({ 5, 6, 7 }, rotation, Vector3::one), 1e-4f));
	EXPECT_NEAR(get_axis(m, Axis::X).length(), 1.0f, 1e-5f);
}

TEST(Math_MatrixHelpers, RemoveScalingLeavesAZeroAxisAlone) {
	using namespace math::matrices;
	Matrix m = Matrix::from_scale({ 0, 2, 2 });
	remove_scaling(m);
	EXPECT_EQ(get_axis(m, Axis::X), Vector3::zero);
	EXPECT_NEAR(get_axis(m, Axis::Y).length(), 1.0f, 1e-5f);
}

TEST(Math_MatrixHelpers, DirectionToRotationMatrixIsOrthonormalWithForwardInTheFirstRow) {
	for (const Vector3& direction :
		 { Vector3 { 1, 0, 0 }, Vector3 { 0, 0, -1 }, Vector3 { 1, 2, 3 }, Vector3 { 0, 5, 0 }, Vector3 { 0, -1, 0 } })
	{
		const Matrix m = convert_direction_vector_to_rotation_matrix(direction);
		const Vector3 forward = direction.normalized();
		const Vector3 x = math::matrices::get_axis(m, math::matrices::Axis::X);
		const Vector3 y = math::matrices::get_axis(m, math::matrices::Axis::Y);
		const Vector3 z = math::matrices::get_axis(m, math::matrices::Axis::Z);
		EXPECT_TRUE(x.is_near(forward, 1e-4f)) << std::format("{}", direction);
		EXPECT_NEAR(y.length(), 1.0f, 1e-4f);
		EXPECT_NEAR(z.length(), 1.0f, 1e-4f);
		EXPECT_NEAR(x.dot(y), 0.0f, 1e-4f);
		EXPECT_NEAR(x.dot(z), 0.0f, 1e-4f);
		EXPECT_NEAR(y.dot(z), 0.0f, 1e-4f);
		EXPECT_EQ(m[3], (Vector4 { 0, 0, 0, 1 }));
	}
}

TEST(Math_MeshData, StoresVerticesAndIndices) {
	const MeshData empty;
	EXPECT_TRUE(empty.get_vertices().empty());
	EXPECT_TRUE(empty.get_indices().empty());

	const MeshData mesh { { Vertex { 0, 0, 0, 0, 1, 0 }, Vertex { 1, 0, 0, 0, 1, 0 }, Vertex { 0, 0, 1, 0, 1, 0 } },
						  { 0, 1, 2 } };
	ASSERT_EQ(mesh.get_vertices().size(), 3u);
	EXPECT_EQ(mesh.get_vertices()[1].position, (Vector3f { 1, 0, 0 }));
	ASSERT_EQ(mesh.get_indices().size(), 3u);
	EXPECT_EQ(mesh.get_indices()[2], 2u);
}

TEST(Math_MeshData, SettersShareTheCallersBuffer) {
	MeshData mesh;
	const CowVector<Vertex> vertices { Vertex { 1, 2, 3, 0, 0, 1 } };
	const CowVector<Index> indices { 0, 0, 0 };
	mesh.set_vertices(vertices);
	mesh.set_indices(indices);
	EXPECT_EQ(mesh.get_vertices().size(), 1u);
	EXPECT_EQ(mesh.get_indices().size(), 3u);
	EXPECT_TRUE(vertices.is_shared());
}

TEST(Math_Rect2i, AZeroSizeMeansTheWholeTarget) {
	EXPECT_TRUE(Rect2i {}.is_full());
	EXPECT_TRUE((Rect2i { 1, 2, 3, 0 }).is_full());
	EXPECT_FALSE((Rect2i { 0, 0, 3, 4 }).is_full());
}
