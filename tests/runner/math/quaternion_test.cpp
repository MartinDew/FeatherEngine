#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

template <class Q>
struct Traits;
template <>
struct Traits<Quaternionf> {
	using R = float;
	using V = Vector3f;
	using M = Matrix4x4f;
	static constexpr float eps = 1e-4f;
};
template <>
struct Traits<Quaterniond> {
	using R = double;
	using V = Vector3d;
	using M = Matrix4x4d;
	static constexpr double eps = 1e-9;
};

} // namespace

template <class Q>
class Math_Quaternion : public testing::Test {};

using QuaternionTypes = testing::Types<Quaternionf, Quaterniond>;
TYPED_TEST_SUITE(Math_Quaternion, QuaternionTypes);

#define QUAT_TYPES                                                                                                     \
	using Q = TypeParam;                                                                                               \
	using R = typename Traits<Q>::R;                                                                                   \
	using V = typename Traits<Q>::V;                                                                                   \
	using M = typename Traits<Q>::M;                                                                                   \
	constexpr R eps = Traits<Q>::eps;                                                                                  \
	constexpr R half_pi = R(std::numbers::pi / 2);                                                                     \
	(void)eps;                                                                                                         \
	(void)half_pi

TYPED_TEST(Math_Quaternion, DefaultIsIdentity) {
	QUAT_TYPES;
	const Q q;
	EXPECT_EQ(q, Q::identity);
	EXPECT_EQ(q.x, R(0));
	EXPECT_EQ(q.w, R(1));
	EXPECT_TRUE(q.is_normalized());
	EXPECT_NEAR(q.length(), 1, eps);
	EXPECT_TRUE((q * V { 1, 2, 3 }).is_near(V { 1, 2, 3 }, eps));
}

TYPED_TEST(Math_Quaternion, AxisAngleRotatesRightHanded) {
	QUAT_TYPES;
	// A quarter turn about +Y carries +X to -Z (forward), and -Z to -X.
	const Q turn = Q::from_axis_angle(V::up, half_pi);
	EXPECT_TRUE((turn * V::right).is_near(V::forward, eps));
	EXPECT_TRUE((turn * V::forward).is_near(V::left, eps));
	EXPECT_TRUE((turn * V::up).is_near(V::up, eps));
	// A quarter turn about +X carries +Y to +Z.
	EXPECT_TRUE((Q::from_axis_angle(V::right, half_pi) * V::up).is_near(V::backward, eps));
	// A quarter turn about +Z carries +X to +Y.
	EXPECT_TRUE((Q::from_axis_angle(V::backward, half_pi) * V::right).is_near(V::up, eps));
}

TYPED_TEST(Math_Quaternion, RotationPreservesLength) {
	QUAT_TYPES;
	const Q q = Q::from_axis_angle(V { 1, 2, 3 }.normalized(), R(0.7));
	const V v { 3, -4, 12 };
	EXPECT_NEAR((q * v).length(), v.length(), eps * 100);
	EXPECT_TRUE(q.is_normalized());
}

TYPED_TEST(Math_Quaternion, ProductAppliesLeftOperandFirst) {
	QUAT_TYPES;
	const Q first = Q::from_axis_angle(V::up, half_pi);
	const Q second = Q::from_axis_angle(V::right, half_pi);
	const V v = V::right;
	const V expected = second * (first * v);
	EXPECT_TRUE(((first * second) * v).is_near(expected, eps));
	EXPECT_TRUE(expected.is_near(V::up, eps));
	EXPECT_FALSE(((second * first) * v).is_near(expected, eps));
}

TYPED_TEST(Math_Quaternion, CompoundMultiplyMatchesProduct) {
	QUAT_TYPES;
	const Q a = Q::from_axis_angle(V::up, R(0.3));
	const Q b = Q::from_axis_angle(V::right, R(0.5));
	Q c = a;
	c *= b;
	EXPECT_TRUE(c.is_near(a * b, eps));
}

TYPED_TEST(Math_Quaternion, EulerAnglesAreYawPitchRollAboutYXZ) {
	QUAT_TYPES;
	EXPECT_TRUE(Q::from_euler(R(0.4), 0, 0).is_near(Q::from_axis_angle(V::up, R(0.4)), eps));
	EXPECT_TRUE(Q::from_euler(0, R(0.4), 0).is_near(Q::from_axis_angle(V::right, R(0.4)), eps));
	EXPECT_TRUE(Q::from_euler(0, 0, R(0.4)).is_near(Q::from_axis_angle(V::backward, R(0.4)), eps));
	EXPECT_TRUE(Q::from_euler(0, 0, 0).is_near(Q::identity, eps));
}

TYPED_TEST(Math_Quaternion, EulerAnglesApplyRollThenPitchThenYaw) {
	QUAT_TYPES;
	const R yaw = R(0.5), pitch = R(-0.3), roll = R(0.8);
	const V v { 1, 2, 3 };
	const V step_by_step = Q::from_axis_angle(V::up, yaw) *
			(Q::from_axis_angle(V::right, pitch) * (Q::from_axis_angle(V::backward, roll) * v));
	EXPECT_TRUE((Q::from_euler(yaw, pitch, roll) * v).is_near(step_by_step, eps * 10));
}

TYPED_TEST(Math_Quaternion, ConjugateAndInverse) {
	QUAT_TYPES;
	const Q q = Q::from_axis_angle(V { 1, 1, 0 }.normalized(), R(1.1));
	EXPECT_TRUE((q * q.conjugate()).is_near(Q::identity, eps));
	EXPECT_TRUE((q * q.inverse()).is_near(Q::identity, eps));
	EXPECT_TRUE(q.inverse().is_near(q.conjugate(), eps));
	const V v { 1, 2, 3 };
	EXPECT_TRUE((q.inverse() * (q * v)).is_near(v, eps * 10));

	const Q scaled { q.x * 2, q.y * 2, q.z * 2, q.w * 2 };
	EXPECT_TRUE((scaled * scaled.inverse()).is_near(Q::identity, eps * 10));
	EXPECT_NEAR(scaled.inverse().length(), 0.5, eps * 10);
	EXPECT_EQ(q.conjugate().w, q.w);
	EXPECT_EQ(q.conjugate().x, -q.x);
}

TYPED_TEST(Math_Quaternion, NormalizeAndLength) {
	QUAT_TYPES;
	Q q { 1, 2, 3, 4 };
	EXPECT_NEAR(q.length_squared(), 30, eps * 10);
	EXPECT_NEAR(q.length(), std::sqrt(R(30)), eps * 10);
	EXPECT_FALSE(q.is_normalized());
	const Q n = q.normalized();
	EXPECT_TRUE(n.is_normalized());
	q.normalize();
	EXPECT_TRUE(q.is_near(n, eps));
	EXPECT_NEAR(Q(1, 2, 3, 4).dot(Q(1, 0, 0, 1)), 5, eps);
}

TYPED_TEST(Math_Quaternion, AxisAndAngleRoundTrip) {
	QUAT_TYPES;
	const V axis = V { 0, 1, 1 }.normalized();
	const Q q = Q::from_axis_angle(axis, R(0.9));
	EXPECT_NEAR(q.angle(), 0.9, eps * 10);
	EXPECT_TRUE(q.axis().is_near(axis, eps * 10));
}

TYPED_TEST(Math_Quaternion, EqualityAndNegation) {
	QUAT_TYPES;
	const Q q = Q::from_axis_angle(V::up, R(0.5));
	EXPECT_TRUE(q == q);
	EXPECT_TRUE(q != Q::identity);
	const Q negated = -q;
	EXPECT_EQ(negated.w, -q.w);
	// q and -q are the same rotation.
	const V v { 1, 2, 3 };
	EXPECT_TRUE((negated * v).is_near(q * v, eps * 10));
	EXPECT_TRUE(q.is_near(Q { q.x + eps / 2, q.y, q.z, q.w }, eps));
	EXPECT_FALSE(q.is_near(Q { q.x + eps * 100, q.y, q.z, q.w }, eps));
}

TYPED_TEST(Math_Quaternion, SlerpInterpolatesAlongTheArc) {
	QUAT_TYPES;
	const Q a = Q::identity;
	const Q b = Q::from_axis_angle(V::up, half_pi);
	EXPECT_TRUE(a.slerp(b, 0).is_near(a, eps));
	EXPECT_TRUE(a.slerp(b, 1).is_near(b, eps));
	const Q mid = a.slerp(b, R(0.5));
	EXPECT_TRUE(mid.is_near(Q::from_axis_angle(V::up, half_pi / 2), eps * 10));
	EXPECT_TRUE(mid.is_normalized());
	EXPECT_TRUE(a.slerp(b, R(0.25)).is_near(Q::from_axis_angle(V::up, half_pi / 4), eps * 10));
}

TYPED_TEST(Math_Quaternion, LerpEndpointsAndMidpoint) {
	QUAT_TYPES;
	const Q a = Q::identity;
	const Q b = Q::from_axis_angle(V::right, half_pi);
	EXPECT_TRUE(a.lerp(b, 0).is_near(a, eps));
	EXPECT_TRUE(a.lerp(b, 1).is_near(b, eps));
	const Q mid = a.lerp(b, R(0.5));
	EXPECT_TRUE(mid.is_normalized(eps * 10));
	// The normalized midpoint of a short arc agrees with slerp's.
	EXPECT_TRUE(mid.is_near(a.slerp(b, R(0.5)), R(1e-2)));
}

TYPED_TEST(Math_Quaternion, FromMatrixRoundTrips) {
	QUAT_TYPES;
	const Q rotations[] = {
		Q::identity,
		Q::from_axis_angle(V::up, R(0.7)),
		Q::from_axis_angle(V::right, R(-1.2)),
		Q::from_axis_angle(V { 1, 1, 1 }.normalized(), R(2.5)),
		Q::from_axis_angle(V::backward, R(std::numbers::pi * 0.99)),
		Q::from_euler(R(0.3), R(0.2), R(-0.9)),
	};
	for (const Q& q : rotations) {
		const Q back = Q::from_matrix(M::from_rotation(q));
		const V v { 1, -2, 3 };
		EXPECT_TRUE((back * v).is_near(q * v, eps * 100)) << std::format("{}", q);
	}
}

TYPED_TEST(Math_Quaternion, Formatter) {
	QUAT_TYPES;
	EXPECT_EQ(std::format("{}", Q { 1, 2, 3, 4 }), "X=1, Y=2, Z=3, W=4");
}
