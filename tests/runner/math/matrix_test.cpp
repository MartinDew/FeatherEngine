#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

template <class M>
struct Traits;
template <>
struct Traits<Matrix4x4f> {
	using R = float;
	using V3 = Vector3f;
	using V4 = Vector4f;
	using Q = Quaternionf;
	static constexpr float eps = 1e-4f;
};
template <>
struct Traits<Matrix4x4d> {
	using R = double;
	using V3 = Vector3d;
	using V4 = Vector4d;
	using Q = Quaterniond;
	static constexpr double eps = 1e-9;
};

} // namespace

template <class M>
class Math_Matrix : public testing::Test {};

using MatrixTypes = testing::Types<Matrix4x4f, Matrix4x4d>;
TYPED_TEST_SUITE(Math_Matrix, MatrixTypes);

#define MATRIX_TYPES                                                                                                   \
	using M = TypeParam;                                                                                               \
	using R [[maybe_unused]] = typename Traits<M>::R;                                                                  \
	using V [[maybe_unused]] = typename Traits<M>::V3;                                                                 \
	using V4 [[maybe_unused]] = typename Traits<M>::V4;                                                                \
	using Q [[maybe_unused]] = typename Traits<M>::Q;                                                                  \
	constexpr R eps = Traits<M>::eps;                                                                                  \
	constexpr R half_pi = R(std::numbers::pi / 2);                                                                     \
	(void)eps;                                                                                                         \
	(void)half_pi

TYPED_TEST(Math_Matrix, DefaultIsIdentity) {
	MATRIX_TYPES;
	const M m;
	EXPECT_EQ(m, M::identity);
	for (size_t row = 0; row < 4; ++row) {
		for (size_t col = 0; col < 4; ++col) {
			EXPECT_EQ(m[row][col], row == col ? R(1) : R(0));
		}
	}
	EXPECT_TRUE((m.transform_point(V { 1, 2, 3 })).is_near(V { 1, 2, 3 }, eps));
	EXPECT_EQ(m.determinant(), R(1));
}

TYPED_TEST(Math_Matrix, TranslationLivesInTheLastRow) {
	MATRIX_TYPES;
	const M m = M::from_translation(V { 1, 2, 3 });
	EXPECT_EQ(m.w_axis, (V4 { 1, 2, 3, 1 }));
	EXPECT_EQ(m.x_axis, (V4 { 1, 0, 0, 0 }));
	EXPECT_TRUE(m.translation().is_near(V { 1, 2, 3 }, eps));
	M copy = M::identity;
	copy.set_translation(V { 4, 5, 6 });
	EXPECT_EQ(copy.w_axis, (V4 { 4, 5, 6, 1 }));
}

TYPED_TEST(Math_Matrix, PointsTranslateButDirectionsDoNot) {
	MATRIX_TYPES;
	const M m = M::from_translation(V { 10, 20, 30 });
	EXPECT_TRUE(m.transform_point(V { 1, 2, 3 }).is_near(V { 11, 22, 33 }, eps));
	EXPECT_TRUE(m.transform_direction(V { 1, 2, 3 }).is_near(V { 1, 2, 3 }, eps));
}

TYPED_TEST(Math_Matrix, RowVectorTimesMatrix) {
	MATRIX_TYPES;
	const M m = M::from_scale(V { 2, 3, 4 }) * M::from_translation(V { 1, 1, 1 });
	const V4 result = m * V4 { 1, 1, 1, 1 };
	EXPECT_TRUE(result.is_near(V4 { 3, 4, 5, 1 }, eps));
	EXPECT_TRUE(m.transform_point(V { 1, 1, 1 }).is_near(V { 3, 4, 5 }, eps));
	// w = 0 drops the translation.
	EXPECT_TRUE((m * V4 { 1, 1, 1, 0 }).is_near(V4 { 2, 3, 4, 0 }, eps));
}

TYPED_TEST(Math_Matrix, ScaleMatrix) {
	MATRIX_TYPES;
	const M m = M::from_scale(V { 2, 3, 4 });
	EXPECT_TRUE(m.transform_point(V { 1, 1, 1 }).is_near(V { 2, 3, 4 }, eps));
	EXPECT_NEAR(m.determinant(), 24, eps * 10);
}

TYPED_TEST(Math_Matrix, RotationMatchesQuaternion) {
	MATRIX_TYPES;
	const Q q = Q::from_axis_angle(V { 1, 2, 3 }.normalized(), R(0.9));
	const M m = M::from_rotation(q);
	const V v { 1, -2, 3 };
	EXPECT_TRUE(m.transform_direction(v).is_near(q * v, eps * 10));
	EXPECT_NEAR(m.determinant(), 1, eps * 10);
	EXPECT_TRUE(m.translation().is_near(V::zero, eps));
}

TYPED_TEST(Math_Matrix, ProductAppliesLeftOperandFirst) {
	MATRIX_TYPES;
	const M translate = M::from_translation(V { 1, 0, 0 });
	const M scale = M::from_scale(V { 2, 2, 2 });
	EXPECT_TRUE((translate * scale).transform_point(V::zero).is_near(V { 2, 0, 0 }, eps));
	EXPECT_TRUE((scale * translate).transform_point(V::zero).is_near(V { 1, 0, 0 }, eps));
	M accumulated = translate;
	accumulated *= scale;
	EXPECT_EQ(accumulated, translate * scale);
}

TYPED_TEST(Math_Matrix, FromTransformScalesThenRotatesThenTranslates) {
	MATRIX_TYPES;
	const V t { 5, -6, 7 };
	const Q r = Q::from_axis_angle(V::up, half_pi);
	const V s { 2, 3, 4 };
	const M m = M::from_transform(t, r, s);
	const V p { 1, 1, 1 };
	const V expected = r * (p * s) + t;
	EXPECT_TRUE(m.transform_point(p).is_near(expected, eps * 10));
	const M composed = M::from_scale(s) * M::from_rotation(r) * M::from_translation(t);
	EXPECT_TRUE(m.is_near(composed, eps * 10));
	EXPECT_TRUE(m.translation().is_near(t, eps));
}

TYPED_TEST(Math_Matrix, TransposeAndIndexing) {
	MATRIX_TYPES;
	M m;
	for (size_t row = 0; row < 4; ++row) {
		for (size_t col = 0; col < 4; ++col) {
			m[row][col] = R(row * 4 + col);
		}
	}
	const M t = m.transposed();
	for (size_t row = 0; row < 4; ++row) {
		for (size_t col = 0; col < 4; ++col) {
			EXPECT_EQ(t[row][col], m[col][row]);
		}
	}
	EXPECT_EQ(t.transposed(), m);
}

TYPED_TEST(Math_Matrix, InverseUndoesTheTransform) {
	MATRIX_TYPES;
	const M m = M::from_transform(V { 1, 2, 3 }, Q::from_euler(R(0.4), R(-0.2), R(0.7)), V { 2, 3, 0.5 });
	const M product = m * m.inverse();
	EXPECT_TRUE(product.is_near(M::identity, eps * 100));
	const V p { 4, 5, 6 };
	EXPECT_TRUE(m.inverse().transform_point(m.transform_point(p)).is_near(p, eps * 100));
	EXPECT_TRUE(M::identity.inverse().is_near(M::identity, eps));
}

TYPED_TEST(Math_Matrix, DeterminantOfCompositions) {
	MATRIX_TYPES;
	EXPECT_NEAR(M::from_translation(V { 9, 9, 9 }).determinant(), 1, eps);
	const M m = M::from_transform(V { 1, 2, 3 }, Q::from_axis_angle(V::right, R(0.3)), V { 2, 3, 4 });
	EXPECT_NEAR(m.determinant(), 24, eps * 100);
	EXPECT_NEAR(M::from_scale(V { -1, 1, 1 }).determinant(), -1, eps);
}

TYPED_TEST(Math_Matrix, DecomposeRecoversTranslationRotationScale) {
	MATRIX_TYPES;
	const V t { 1, -2, 3 };
	const Q r = Q::from_euler(R(0.5), R(0.25), R(-0.75));
	const V s { 2, 3, 0.5 };
	const M m = M::from_transform(t, r, s);
	V out_t;
	Q out_r;
	V out_s;
	ASSERT_TRUE(m.decompose(out_t, out_r, out_s));
	EXPECT_TRUE(out_t.is_near(t, eps * 10));
	EXPECT_TRUE(out_s.is_near(s, eps * 10));
	const V probe { 1, 2, 3 };
	EXPECT_TRUE((out_r * probe).is_near(r * probe, eps * 100));
}

TYPED_TEST(Math_Matrix, DecomposeFailsOnAZeroLengthAxis) {
	MATRIX_TYPES;
	V t, s;
	Q r;
	EXPECT_FALSE(M::from_scale(V { 1, 0, 1 }).decompose(t, r, s));
	EXPECT_FALSE(M::from_scale(V { 0, 1, 1 }).decompose(t, r, s));
	EXPECT_FALSE(M::from_scale(V { 1, 1, 0 }).decompose(t, r, s));
	EXPECT_TRUE(M::identity.decompose(t, r, s));
}

TYPED_TEST(Math_Matrix, PerspectiveMapsNearToZeroAndFarToOne) {
	MATRIX_TYPES;
	const R near_plane = 0.5, far_plane = 100;
	const M m = M::perspective(half_pi, R(16) / R(9), near_plane, far_plane);
	const V4 near_clip = m * V4 { 0, 0, -near_plane, 1 };
	const V4 far_clip = m * V4 { 0, 0, -far_plane, 1 };
	EXPECT_NEAR(near_clip.z / near_clip.w, 0, eps);
	EXPECT_NEAR(far_clip.z / far_clip.w, 1, eps * 10);
	// Looking down -Z: the clip w is the positive distance.
	EXPECT_NEAR(near_clip.w, near_plane, eps);
	EXPECT_NEAR(far_clip.w, far_plane, eps * 10);
	const V4 behind = m * V4 { 0, 0, 5, 1 };
	EXPECT_LT(behind.w, 0);
}

TYPED_TEST(Math_Matrix, PerspectiveDepthIsMonotonicAndInsideTheUnitRange) {
	MATRIX_TYPES;
	const M m = M::perspective(R(1), R(1.5), R(0.1), R(50));
	R previous = -1;
	for (R distance = R(0.1); distance <= R(50); distance += R(0.7)) {
		const V4 clip = m * V4 { 0, 0, -distance, 1 };
		const R depth = clip.z / clip.w;
		EXPECT_GE(depth, -eps);
		EXPECT_LE(depth, 1 + eps);
		EXPECT_GT(depth, previous);
		previous = depth;
	}
}

TYPED_TEST(Math_Matrix, PerspectiveFieldOfViewAndAspect) {
	MATRIX_TYPES;
	const R aspect = 2;
	const M m = M::perspective(half_pi, aspect, R(1), R(10));
	// A 90 degree vertical fov puts y = -z on the top edge, and x = -z * aspect on the right edge.
	const V4 top = m * V4 { 0, 5, -5, 1 };
	EXPECT_NEAR(top.y / top.w, 1, eps);
	const V4 right = m * V4 { 10, 0, -5, 1 };
	EXPECT_NEAR(right.x / right.w, 1, eps);
}

TYPED_TEST(Math_Matrix, OrthographicMapsTheBoxToTheUnitCube) {
	MATRIX_TYPES;
	const M m = M::orthographic(8, 4, R(1), R(11));
	EXPECT_TRUE(m.transform_point(V { 4, 2, -1 }).is_near(V { 1, 1, 0 }, eps));
	EXPECT_TRUE(m.transform_point(V { -4, -2, -11 }).is_near(V { -1, -1, 1 }, eps));
	EXPECT_TRUE(m.transform_point(V { 0, 0, -6 }).is_near(V { 0, 0, 0.5 }, eps));
	EXPECT_NEAR((m * V4 { 0, 0, -3, 1 }).w, 1, eps);
}

TYPED_TEST(Math_Matrix, PerspectiveOffCenterMapsTheNearRectangleToTheScreen) {
	MATRIX_TYPES;
	const R n = 1, f = 20;
	const M m = M::perspective_off_center(R(-1), R(3), R(-2), R(2), n, f);
	auto ndc = [&](V p) {
		const V4 clip = m * V4 { p.x, p.y, p.z, 1 };
		return V { clip.x / clip.w, clip.y / clip.w, clip.z / clip.w };
	};
	EXPECT_TRUE(ndc({ -1, -2, -n }).is_near(V { -1, -1, 0 }, eps));
	EXPECT_TRUE(ndc({ 3, 2, -n }).is_near(V { 1, 1, 0 }, eps));
	EXPECT_TRUE(ndc({ 1, 0, -n }).is_near(V { 0, 0, 0 }, eps));
	EXPECT_NEAR(ndc({ 0, 0, -f }).z, 1, eps * 10);
	// The same frustum scaled out to the far plane covers the same screen rectangle.
	EXPECT_TRUE(ndc({ -f, -2 * f, -f }).is_near(V { -1, -1, 1 }, eps * 10));
}

TYPED_TEST(Math_Matrix, SymmetricPerspectiveIsTheOffCenterSpecialCase) {
	MATRIX_TYPES;
	const R fov = R(1.2), aspect = R(1.6), n = R(0.3), f = R(80);
	const R top = n * std::tan(fov / 2);
	const R right = top * aspect;
	EXPECT_TRUE(
			M::perspective(fov, aspect, n, f)
					.is_near(M::perspective_off_center(-right, right, -top, top, n, f), eps * 10)
	);
}

TYPED_TEST(Math_Matrix, OrthographicOffCenterMapsTheBoxToTheUnitCube) {
	MATRIX_TYPES;
	const M m = M::orthographic_off_center(R(2), R(6), R(-1), R(5), R(1), R(9));
	EXPECT_TRUE(m.transform_point(V { 2, -1, -1 }).is_near(V { -1, -1, 0 }, eps));
	EXPECT_TRUE(m.transform_point(V { 6, 5, -9 }).is_near(V { 1, 1, 1 }, eps));
	EXPECT_TRUE(m.transform_point(V { 4, 2, -5 }).is_near(V { 0, 0, 0.5 }, eps));
}

TYPED_TEST(Math_Matrix, SymmetricOrthographicIsTheOffCenterSpecialCase) {
	MATRIX_TYPES;
	EXPECT_TRUE(
			M::orthographic(8, 4, R(1), R(11))
					.is_near(M::orthographic_off_center(R(-4), R(4), R(-2), R(2), R(1), R(11)), eps)
	);
}

TYPED_TEST(Math_Matrix, LookAtPutsTheTargetStraightAheadAtItsDistance) {
	MATRIX_TYPES;
	const V eye { 1, 2, 3 };
	const V target { 4, 6, 15 };
	const M view = M::look_at(eye, target, V::up);
	EXPECT_TRUE(view.transform_point(eye).is_near(V::zero, eps * 10));
	const R distance = eye.distance(target);
	EXPECT_TRUE(view.transform_point(target).is_near(V { 0, 0, -distance }, eps * 10));
}

TYPED_TEST(Math_Matrix, LookAtKeepsUpPointingUp) {
	MATRIX_TYPES;
	const M view = M::look_at(V { 0, 0, 5 }, V::zero, V::up);
	EXPECT_TRUE(view.transform_point(V { 0, 1, 0 }).is_near(V { 0, 1, -5 }, eps));
	EXPECT_TRUE(view.transform_point(V { 1, 0, 0 }).is_near(V { 1, 0, -5 }, eps));
}

TYPED_TEST(Math_Matrix, LookAtDefaultCameraIsIdentityRotation) {
	MATRIX_TYPES;
	const M view = M::look_at(V::zero, V::forward, V::up);
	EXPECT_TRUE(view.is_near(M::identity, eps));
}

TYPED_TEST(Math_Matrix, ViewTimesProjectionPutsTheTargetOnTheScreenCenter) {
	MATRIX_TYPES;
	const M view = M::look_at(V { 3, 3, 3 }, V::zero, V::up);
	const M projection = M::perspective(R(1), R(1.5), R(0.1), R(100));
	const V4 clip = (view * projection) * V4 { 0, 0, 0, 1 };
	EXPECT_NEAR(clip.x / clip.w, 0, eps * 10);
	EXPECT_NEAR(clip.y / clip.w, 0, eps * 10);
	EXPECT_GT(clip.z / clip.w, 0);
	EXPECT_LT(clip.z / clip.w, 1);
}

TYPED_TEST(Math_Matrix, EqualityAndIsNear) {
	MATRIX_TYPES;
	M a = M::from_translation(V { 1, 2, 3 });
	M b = a;
	EXPECT_TRUE(a == b);
	b[3][0] += eps / 2;
	EXPECT_TRUE(a != b);
	EXPECT_TRUE(a.is_near(b, eps));
	b[3][0] += eps * 10;
	EXPECT_FALSE(a.is_near(b, eps));
}

TEST(Math_Matrix, ConvertsBetweenPrecisions) {
	const Matrix4x4d wide = Matrix4x4d::from_translation(Vector3d { 0.1, 0.2, 0.3 });
	const Matrix4x4f narrow = wide;
	EXPECT_EQ(narrow.w_axis.x, 0.1f);
	const Matrix4x4d back = narrow;
	EXPECT_EQ(back.w_axis.y, static_cast<double>(0.2f));
}

TEST(Math_Matrix, MatchesRtmLayout) {
	static_assert(sizeof(Matrix4x4f) == 64);
	static_assert(sizeof(Matrix4x4d) == 128);
	SUCCEED();
}
