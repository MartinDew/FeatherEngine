#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

constexpr float eps = 1e-4f;

struct Ndc {
	Vector3 position;
	float w;
};

Ndc to_ndc(const Matrix& matrix, const Vector3& point) {
	const Vector4 clip = matrix * Vector4 { point.x, point.y, point.z, 1.0f };
	return { { clip.x / clip.w, clip.y / clip.w, clip.z / clip.w }, clip.w };
}

} // namespace

TEST(Math_Projection, DefaultIsAPerspectiveProjection) {
	const Projection projection;
	EXPECT_EQ(projection.get_type(), ProjectionType::Perspective);
	EXPECT_FALSE(projection.is_reverse_z());
}

TEST(Math_Projection, CreatePerspectiveStoresItsParametersAndBuildsTheMatrix) {
	const Projection p = Projection::create_perspective(1.0f, 2.0f, 0.5f, 50.0f);
	EXPECT_EQ(p.get_type(), ProjectionType::Perspective);
	EXPECT_EQ(p.get_fov_y(), 1.0f);
	EXPECT_EQ(p.get_aspect_ratio(), 2.0f);
	EXPECT_EQ(p.get_near_plane(), 0.5f);
	EXPECT_EQ(p.get_far_plane(), 50.0f);
	EXPECT_TRUE(p.get_matrix().is_near(Matrix::perspective(1.0f, 2.0f, 0.5f, 50.0f), 1e-6f));
}

TEST(Math_Projection, CreatePerspectiveFovTakesDegrees) {
	const Projection p = Projection::create_perspective_fov(90.0f, 1.0f, 1.0f, 10.0f);
	EXPECT_NEAR(p.get_fov_y(), std::numbers::pi_v<float> / 2, 1e-5f);
	EXPECT_TRUE(p.get_matrix().is_near(Projection::create_perspective(p.get_fov_y(), 1.0f, 1.0f, 10.0f).get_matrix()));
}

TEST(Math_Projection, PerspectiveMapsNearToZeroAndFarToOne) {
	const Projection p = Projection::create_perspective_fov(60.0f, 1.5f, 0.5f, 100.0f);
	EXPECT_NEAR(to_ndc(p.get_matrix(), { 0, 0, -0.5f }).position.z, 0.0f, eps);
	EXPECT_NEAR(to_ndc(p.get_matrix(), { 0, 0, -100.0f }).position.z, 1.0f, eps);
}

TEST(Math_Projection, FovXFollowsFovYAndAspect) {
	const Projection square = Projection::create_perspective(std::numbers::pi_v<float> / 2, 1.0f, 1.0f, 10.0f);
	EXPECT_NEAR(square.get_fov_x(), std::numbers::pi_v<float> / 2, 1e-5f);
	const Projection wide = Projection::create_perspective(std::numbers::pi_v<float> / 2, 2.0f, 1.0f, 10.0f);
	EXPECT_NEAR(wide.get_fov_x(), 2.0f * std::atan(2.0f), 1e-5f);
	EXPECT_GT(wide.get_fov_x(), wide.get_fov_y());
}

TEST(Math_Projection, FovXIsZeroForOrthographic) {
	EXPECT_EQ(Projection::create_orthographic(4, 2, 1, 10).get_fov_x(), 0.0f);
}

TEST(Math_Projection, CreateOrthographic) {
	const Projection p = Projection::create_orthographic(8.0f, 4.0f, 1.0f, 11.0f);
	EXPECT_EQ(p.get_type(), ProjectionType::Orthographic);
	EXPECT_EQ(p.get_width(), 8.0f);
	EXPECT_EQ(p.get_height(), 4.0f);
	EXPECT_EQ(p.get_aspect_ratio(), 2.0f);
	EXPECT_TRUE(p.get_matrix().is_near(Matrix::orthographic(8.0f, 4.0f, 1.0f, 11.0f)));
	EXPECT_NEAR(to_ndc(p.get_matrix(), { 4, 2, -1 }).position.z, 0.0f, eps);
	EXPECT_NEAR(to_ndc(p.get_matrix(), { 4, 2, -11 }).position.z, 1.0f, eps);
}

TEST(Math_Projection, OffCenterPerspective) {
	const Projection p = Projection::create_perspective_off_center(-1.0f, 3.0f, -2.0f, 2.0f, 1.0f, 20.0f);
	EXPECT_EQ(p.get_type(), ProjectionType::Perspective);
	EXPECT_EQ(p.get_aspect_ratio(), 1.0f);
	EXPECT_TRUE(p.get_matrix().is_near(Matrix::perspective_off_center(-1, 3, -2, 2, 1, 20)));
	EXPECT_TRUE(to_ndc(p.get_matrix(), { -1, -2, -1 }).position.is_near(Vector3 { -1, -1, 0 }, eps));
}

TEST(Math_Projection, OffCenterOrthographic) {
	const Projection p = Projection::create_orthographic_off_center(2.0f, 6.0f, -1.0f, 5.0f, 1.0f, 9.0f);
	EXPECT_EQ(p.get_type(), ProjectionType::Orthographic);
	EXPECT_EQ(p.get_width(), 4.0f);
	EXPECT_EQ(p.get_height(), 6.0f);
	EXPECT_NEAR(p.get_aspect_ratio(), 4.0f / 6.0f, 1e-6f);
	EXPECT_TRUE(to_ndc(p.get_matrix(), { 2, -1, -1 }).position.is_near(Vector3 { -1, -1, 0 }, eps));
	EXPECT_TRUE(to_ndc(p.get_matrix(), { 6, 5, -9 }).position.is_near(Vector3 { 1, 1, 1 }, eps));
}

TEST(Math_Projection, SetAspectRatioRebuildsAPerspectiveMatrix) {
	Projection p = Projection::create_perspective(1.0f, 1.0f, 0.1f, 100.0f);
	p.set_aspect_ratio(2.0f);
	EXPECT_EQ(p.get_aspect_ratio(), 2.0f);
	EXPECT_TRUE(p.get_matrix().is_near(Matrix::perspective(1.0f, 2.0f, 0.1f, 100.0f), 1e-6f));
}

TEST(Math_Projection, SetAspectRatioKeepsAnOrthographicWidth) {
	Projection p = Projection::create_orthographic(8.0f, 8.0f, 1.0f, 10.0f);
	p.set_aspect_ratio(2.0f);
	EXPECT_EQ(p.get_width(), 8.0f);
	EXPECT_EQ(p.get_height(), 4.0f);
	EXPECT_TRUE(p.get_matrix().is_near(Matrix::orthographic(8.0f, 4.0f, 1.0f, 10.0f)));
}

TEST(Math_Projection, SetNearFarRebuilds) {
	Projection perspective = Projection::create_perspective(1.0f, 1.0f, 0.1f, 100.0f);
	perspective.set_near_far_planes(1.0f, 10.0f);
	EXPECT_EQ(perspective.get_near_plane(), 1.0f);
	EXPECT_EQ(perspective.get_far_plane(), 10.0f);
	EXPECT_TRUE(perspective.get_matrix().is_near(Matrix::perspective(1.0f, 1.0f, 1.0f, 10.0f), 1e-6f));

	Projection ortho = Projection::create_orthographic(4.0f, 4.0f, 0.1f, 100.0f);
	ortho.set_near_far_planes(2.0f, 3.0f);
	EXPECT_TRUE(ortho.get_matrix().is_near(Matrix::orthographic(4.0f, 4.0f, 2.0f, 3.0f)));
}

TEST(Math_Projection, SetFovRebuildsAPerspectiveMatrix) {
	Projection p = Projection::create_perspective(1.0f, 1.5f, 0.1f, 100.0f);
	p.set_fov_y(0.5f);
	EXPECT_EQ(p.get_fov_y(), 0.5f);
	EXPECT_TRUE(p.get_matrix().is_near(Matrix::perspective(0.5f, 1.5f, 0.1f, 100.0f), 1e-6f));
	p.set_fov_y_degrees(90.0f);
	EXPECT_NEAR(p.get_fov_y(), std::numbers::pi_v<float> / 2, 1e-5f);
}

TEST(Math_Projection, SettersForTheOtherProjectionTypeAreNoOps) {
	Projection ortho = Projection::create_orthographic(4.0f, 4.0f, 0.1f, 100.0f);
	const Projection ortho_before = ortho;
	ortho.set_fov_y(0.3f);
	ortho.set_fov_y_degrees(30.0f);
	EXPECT_EQ(ortho.get_matrix(), ortho_before.get_matrix());
	EXPECT_EQ(ortho.get_fov_y(), ortho_before.get_fov_y());
	EXPECT_TRUE(ortho == ortho_before);

	Projection perspective = Projection::create_perspective(1.0f, 1.5f, 0.1f, 100.0f);
	const Projection perspective_before = perspective;
	perspective.set_orthographic_size(2.0f, 2.0f);
	EXPECT_EQ(perspective.get_matrix(), perspective_before.get_matrix());
	EXPECT_EQ(perspective.get_aspect_ratio(), perspective_before.get_aspect_ratio());
	EXPECT_TRUE(perspective == perspective_before);
}

TEST(Math_Projection, SetOrthographicSizeRebuilds) {
	Projection p = Projection::create_orthographic(4.0f, 4.0f, 1.0f, 10.0f);
	p.set_orthographic_size(10.0f, 5.0f);
	EXPECT_EQ(p.get_width(), 10.0f);
	EXPECT_EQ(p.get_height(), 5.0f);
	EXPECT_EQ(p.get_aspect_ratio(), 2.0f);
	EXPECT_TRUE(p.get_matrix().is_near(Matrix::orthographic(10.0f, 5.0f, 1.0f, 10.0f)));
}

TEST(Math_Projection, ProjectPointInFrontOfTheCameraLandsInsideTheViewVolume) {
	const Projection p = Projection::create_perspective_fov(60.0f, 1.0f, 0.1f, 100.0f);
	const Matrix view = Matrix::look_at({ 0, 0, 5 }, Vector3::zero, Vector3::up);
	const Vector3 ndc = p.project_point(Vector3::zero, view);
	EXPECT_NEAR(ndc.x, 0.0f, eps);
	EXPECT_NEAR(ndc.y, 0.0f, eps);
	EXPECT_GT(ndc.z, 0.0f);
	EXPECT_LT(ndc.z, 1.0f);
	const Vector3 up = p.project_point({ 0, 1, 0 }, view);
	EXPECT_GT(up.y, 0.0f);
	const Vector3 right = p.project_point({ 1, 0, 0 }, view);
	EXPECT_GT(right.x, 0.0f);
}

TEST(Math_Projection, UnprojectInvertsProject) {
	const Projection p = Projection::create_perspective_fov(70.0f, 16.0f / 9.0f, 0.1f, 100.0f);
	const Matrix view = Matrix::look_at({ 1, 2, 8 }, { 0, 1, 0 }, Vector3::up);
	const Vector2 viewport { 1600.0f, 900.0f };
	const Vector3 world { 0.5f, 1.5f, -2.0f };
	const Vector3 ndc = p.project_point(world, view);
	const Vector3 screen { (ndc.x + 1.0f) * 0.5f * viewport.x, (1.0f - ndc.y) * 0.5f * viewport.y, ndc.z };
	EXPECT_TRUE(p.unproject_point(screen, view, viewport).is_near(world, 1e-3f));
}

TEST(Math_Projection, UnprojectTheScreenCenterAtDepthZeroIsOnTheNearPlane) {
	const Projection p = Projection::create_perspective_fov(60.0f, 1.0f, 0.5f, 50.0f);
	const Vector3 point = p.unproject_point({ 100.0f, 100.0f, 0.0f }, Matrix::identity, { 200.0f, 200.0f });
	EXPECT_TRUE(point.is_near(Vector3 { 0, 0, -0.5f }, eps));
}

TEST(Math_Projection, ScreenYGrowsDownward) {
	const Projection p = Projection::create_perspective_fov(60.0f, 1.0f, 0.5f, 50.0f);
	const Vector3 top = p.unproject_point({ 100.0f, 0.0f, 0.0f }, Matrix::identity, { 200.0f, 200.0f });
	EXPECT_GT(top.y, 0.0f);
	const Vector3 left = p.unproject_point({ 0.0f, 100.0f, 0.0f }, Matrix::identity, { 200.0f, 200.0f });
	EXPECT_LT(left.x, 0.0f);
}

TEST(Math_Projection, FrustumCornersOfAPerspectiveProjection) {
	const Projection p = Projection::create_perspective(std::numbers::pi_v<float> / 2, 2.0f, 1.0f, 10.0f);
	const auto corners = p.get_frustum_corners();
	EXPECT_TRUE(corners[0].is_near(Vector3 { -2, -1, -1 }, 1e-3f));
	EXPECT_TRUE(corners[1].is_near(Vector3 { 2, -1, -1 }, 1e-3f));
	EXPECT_TRUE(corners[2].is_near(Vector3 { 2, 1, -1 }, 1e-3f));
	EXPECT_TRUE(corners[3].is_near(Vector3 { -2, 1, -1 }, 1e-3f));
	EXPECT_TRUE(corners[4].is_near(Vector3 { -20, -10, -10 }, 1e-2f));
	EXPECT_TRUE(corners[6].is_near(Vector3 { 20, 10, -10 }, 1e-2f));
}

TEST(Math_Projection, FrustumCornersOfAnOrthographicProjection) {
	const Projection p = Projection::create_orthographic(8.0f, 4.0f, 1.0f, 11.0f);
	const auto corners = p.get_frustum_corners();
	EXPECT_TRUE(corners[0].is_near(Vector3 { -4, -2, -1 }, 1e-3f));
	EXPECT_TRUE(corners[6].is_near(Vector3 { 4, 2, -11 }, 1e-3f));
}

TEST(Math_Projection, ReverseZSwapsTheDepthMapping) {
	const Projection p = Projection::create_perspective_fov(60.0f, 1.5f, 0.5f, 100.0f);
	const Projection reversed = p.create_reverse_z();
	EXPECT_TRUE(reversed.is_reverse_z());
	EXPECT_FALSE(p.is_reverse_z());
	EXPECT_NEAR(to_ndc(reversed.get_matrix(), { 0, 0, -0.5f }).position.z, 1.0f, eps);
	EXPECT_NEAR(to_ndc(reversed.get_matrix(), { 0, 0, -100.0f }).position.z, 0.0f, eps);
	// The original is left alone and x/y are unaffected.
	EXPECT_NEAR(to_ndc(p.get_matrix(), { 0, 0, -0.5f }).position.z, 0.0f, eps);
	EXPECT_NEAR(
			to_ndc(reversed.get_matrix(), { 1, 1, -10 }).position.x,
			to_ndc(p.get_matrix(), { 1, 1, -10 }).position.x,
			eps
	);
}

TEST(Math_Projection, ReverseZOrthographic) {
	const Projection reversed = Projection::create_orthographic(4.0f, 4.0f, 1.0f, 11.0f).create_reverse_z();
	EXPECT_NEAR(to_ndc(reversed.get_matrix(), { 0, 0, -1 }).position.z, 1.0f, eps);
	EXPECT_NEAR(to_ndc(reversed.get_matrix(), { 0, 0, -11 }).position.z, 0.0f, eps);
}

TEST(Math_Projection, EqualityComparesTheDefiningParameters) {
	const Projection a = Projection::create_perspective(1.0f, 1.5f, 0.1f, 100.0f);
	EXPECT_TRUE(a == Projection::create_perspective(1.0f, 1.5f, 0.1f, 100.0f));
	EXPECT_FALSE(a == Projection::create_perspective(1.1f, 1.5f, 0.1f, 100.0f));
	EXPECT_FALSE(a == Projection::create_perspective(1.0f, 1.6f, 0.1f, 100.0f));
	EXPECT_FALSE(a == Projection::create_perspective(1.0f, 1.5f, 0.2f, 100.0f));
	EXPECT_FALSE(a == Projection::create_perspective(1.0f, 1.5f, 0.1f, 200.0f));
	EXPECT_FALSE(a == a.create_reverse_z());
	EXPECT_TRUE(a == Projection::create_perspective(1.0f + 5e-5f, 1.5f, 0.1f, 100.0f));
}

TEST(Math_Projection, EqualityOfOrthographicAndOffCenterProjections) {
	const Projection a = Projection::create_orthographic(4.0f, 4.0f, 1.0f, 10.0f);
	EXPECT_TRUE(a == Projection::create_orthographic(4.0f, 4.0f, 1.0f, 10.0f));
	EXPECT_FALSE(a == Projection::create_orthographic(5.0f, 4.0f, 1.0f, 10.0f));
	EXPECT_FALSE(a == Projection::create_orthographic(4.0f, 5.0f, 1.0f, 10.0f));
	EXPECT_FALSE(a == Projection::create_perspective(1.0f, 1.0f, 1.0f, 10.0f));

	const Projection off = Projection::create_perspective_off_center(-1, 1, -1, 1, 1, 10);
	EXPECT_TRUE(off == Projection::create_perspective_off_center(-1, 1, -1, 1, 1, 10));
	EXPECT_FALSE(off == Projection::create_perspective_off_center(-1, 2, -1, 1, 1, 10));
	EXPECT_FALSE(off == Projection::create_perspective_off_center(-1, 1, -2, 1, 1, 10));
	EXPECT_FALSE(off == Projection::create_perspective(1.0f, 1.0f, 1.0f, 10.0f));
}
