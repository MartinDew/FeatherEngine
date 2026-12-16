#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

constexpr float eps = 1e-4f;
constexpr float half_pi = std::numbers::pi_v<float> / 2;

Transform make(Vector3 position, Quaternion rotation, Vector3 scale) {
	return Transform { position, rotation, scale };
}

// The same mapping, for comparing transforms that may differ in representation.
void expect_same_mapping(const Transform& a, const Transform& b, float tolerance = 1e-3f) {
	const Matrix ma = a.to_matrix_with_scale();
	const Matrix mb = b.to_matrix_with_scale();
	for (const Vector3& p :
		 { Vector3 { 0, 0, 0 }, Vector3 { 1, 0, 0 }, Vector3 { 0, 1, 0 }, Vector3 { 0, 0, 1 }, Vector3 { 2, -3, 5 } })
	{
		EXPECT_TRUE(ma.transform_point(p).is_near(mb.transform_point(p), tolerance))
				<< std::format("{} vs {}", ma.transform_point(p), mb.transform_point(p));
	}
}

} // namespace

TEST(Math_Transform, DefaultIsIdentity) {
	const Transform t;
	EXPECT_EQ(t.position, Vector3::zero);
	EXPECT_EQ(t.rotation, Quaternion::identity);
	EXPECT_EQ(t.scale, Vector3::one);
	EXPECT_TRUE(t.is_rotation_normalized());
	EXPECT_TRUE(t.to_matrix_with_scale().is_near(Matrix::identity));
}

TEST(Math_Transform, AxesAreRightHandedYUpMinusZForward) {
	const Transform t;
	EXPECT_TRUE(t.get_forward_vector().is_near(Vector3::forward, eps));
	EXPECT_TRUE(t.get_up_vector().is_near(Vector3::up, eps));
	EXPECT_TRUE(t.get_right_vector().is_near(Vector3::right, eps));
	const Transform turned = make(Vector3::zero, Quaternion::from_axis_angle(Vector3::up, half_pi), Vector3::one);
	EXPECT_TRUE(turned.get_forward_vector().is_near(Vector3::left, eps));
	EXPECT_TRUE(turned.get_right_vector().is_near(Vector3::forward, eps));
	EXPECT_TRUE(turned.get_up_vector().is_near(Vector3::up, eps));
}

TEST(Math_Transform, GetAxisReturnsUpRightForward) {
	const Transform t = make(Vector3::zero, Quaternion::from_axis_angle(Vector3::right, half_pi), Vector3::one);
	const auto [up, right, forward] = t.get_axis();
	EXPECT_TRUE(up.is_near(t.get_up_vector(), eps));
	EXPECT_TRUE(right.is_near(t.get_right_vector(), eps));
	EXPECT_TRUE(forward.is_near(t.get_forward_vector(), eps));
}

TEST(Math_Transform, ConstructFromMatrixDecomposes) {
	const Vector3 position { 1, -2, 3 };
	const Quaternion rotation = Quaternion::from_euler(0.4f, 0.2f, -0.6f);
	const Vector3 scale { 2, 3, 0.5f };
	const Transform t { Matrix::from_transform(position, rotation, scale) };
	EXPECT_TRUE(t.position.is_near(position, eps));
	EXPECT_TRUE(t.scale.is_near(scale, eps));
	EXPECT_TRUE((t.rotation * Vector3 { 1, 2, 3 }).is_near(rotation * Vector3 { 1, 2, 3 }, 1e-3f));
}

TEST(Math_Transform, MatricesWithAndWithoutScale) {
	const Transform t = make({ 1, 2, 3 }, Quaternion::from_axis_angle(Vector3::up, 0.5f), { 2, 2, 2 });
	EXPECT_TRUE(t.to_matrix_with_scale().is_near(Matrix::from_transform(t.position, t.rotation, t.scale)));
	EXPECT_TRUE(t.to_matrix_no_scale().is_near(Matrix::from_transform(t.position, t.rotation, Vector3::one)));
	EXPECT_NEAR(t.to_matrix_with_scale().determinant(), 8.0f, 1e-3f);
	EXPECT_NEAR(t.to_matrix_no_scale().determinant(), 1.0f, 1e-3f);
}

TEST(Math_Transform, MultiplyAppliesTheLeftOperandFirst) {
	const Transform a = make({ 1, 0, 0 }, Quaternion::identity, { 2, 2, 2 });
	const Transform b = make({ 0, 5, 0 }, Quaternion::from_axis_angle(Vector3::up, half_pi), { 3, 3, 3 });
	const Transform product = Transform::multiply(a, b);
	const Vector3 p { 1, 1, 1 };
	const Vector3 expected = b.to_matrix_with_scale().transform_point(a.to_matrix_with_scale().transform_point(p));
	EXPECT_TRUE(product.to_matrix_with_scale().transform_point(p).is_near(expected, 1e-3f));
	EXPECT_TRUE(product.scale.is_near(Vector3 { 6, 6, 6 }, eps));
	EXPECT_FALSE(Transform::multiply(b, a).to_matrix_with_scale().transform_point(p).is_near(expected, 1e-3f));
}

TEST(Math_Transform, MultiplyOperatorsMatchMultiply) {
	const Transform a = make({ 1, 2, 3 }, Quaternion::from_axis_angle(Vector3::right, 0.3f), Vector3::one);
	const Transform b = make({ -1, 0, 4 }, Quaternion::from_axis_angle(Vector3::up, -0.8f), Vector3::one);
	EXPECT_EQ(a * b, Transform::multiply(a, b));
	Transform c = a;
	c *= b;
	EXPECT_EQ(c, a * b);
}

TEST(Math_Transform, MultiplyWithIdentityKeepsTheTransform) {
	const Transform a = make({ 1, 2, 3 }, Quaternion::from_axis_angle(Vector3::right, 0.3f), { 2, 3, 4 });
	expect_same_mapping(Transform::multiply(a, Transform {}), a);
	expect_same_mapping(Transform::multiply(Transform {}, a), a);
}

TEST(Math_Transform, MultiplyWithNegativeScaleFallsBackToMatrices) {
	const Transform a = make({ 1, 2, 3 }, Quaternion::from_axis_angle(Vector3::up, 0.5f), { -1, 1, 1 });
	const Transform b = make({ 0, 1, 0 }, Quaternion::from_axis_angle(Vector3::right, 0.4f), { 2, 2, 2 });
	const Transform product = Transform::multiply(a, b);
	EXPECT_TRUE(product.scale.is_near(Vector3 { -2, 2, 2 }, eps));
	const Matrix expected = a.to_matrix_with_scale() * b.to_matrix_with_scale();
	for (const Vector3& p : { Vector3 { 1, 0, 0 }, Vector3 { 0, 2, 1 }, Vector3 { -3, 1, 2 } }) {
		EXPECT_TRUE(product.to_matrix_with_scale().transform_point(p).is_near(expected.transform_point(p), 1e-3f));
	}
	EXPECT_TRUE(product.is_rotation_normalized());
}

TEST(Math_Transform, MultiplyWithZeroScaleTakesTheMatrixPath) {
	const Transform a = make({ 1, 2, 3 }, Quaternion::identity, { 0, 1, 1 });
	const Transform b = make({ 4, 5, 6 }, Quaternion::identity, Vector3::one);
	const Transform product = Transform::multiply(a, b);
	EXPECT_EQ(product.scale, (Vector3 { 0, 1, 1 }));
	EXPECT_TRUE(product.position.is_near(Vector3 { 5, 7, 9 }, eps));
	EXPECT_TRUE(product.rotation.is_normalized(1e-3f));
}

TEST(Math_Transform, MultiplyUsingMatrixAgreesWithTheFastPath) {
	const Transform a = make({ 1, 2, 3 }, Quaternion::from_axis_angle(Vector3::up, 0.5f), { 2, 2, 2 });
	const Transform b = make({ 0, 1, 0 }, Quaternion::from_axis_angle(Vector3::right, 0.4f), { 3, 3, 3 });
	expect_same_mapping(Transform::multiply_using_matrix_with_scale(a, b), Transform::multiply(a, b));
}

TEST(Math_Transform, InverseUndoesAUniformScaleTransform) {
	const Transform t = make({ 1, 2, 3 }, Quaternion::from_euler(0.4f, 0.1f, -0.3f), { 2, 2, 2 });
	const Transform inverse = t.inverse();
	expect_same_mapping(Transform::multiply(t, inverse), Transform {});
	expect_same_mapping(Transform::multiply(inverse, t), Transform {});
	EXPECT_TRUE(inverse.scale.is_near(Vector3 { 0.5f, 0.5f, 0.5f }, eps));
}

TEST(Math_Transform, InverseOfNonUniformScaleWithoutRotation) {
	const Transform t = make({ 1, 2, 3 }, Quaternion::identity, { 2, 4, 8 });
	expect_same_mapping(Transform::multiply(t, t.inverse()), Transform {});
}

TEST(Math_Transform, InverseOfIdentityIsIdentity) {
	const Transform inverse = Transform {}.inverse();
	EXPECT_TRUE(inverse.position.is_near(Vector3::zero, eps));
	EXPECT_TRUE(inverse.scale.is_near(Vector3::one, eps));
}

TEST(Math_Transform, RelativeTransformComposedWithTheParentGivesTheChild) {
	const Transform parent = make({ 1, 2, 3 }, Quaternion::from_euler(0.5f, -0.2f, 0.1f), { 2, 2, 2 });
	const Transform child = make({ -4, 0, 2 }, Quaternion::from_euler(-0.3f, 0.6f, 0.2f), { 3, 3, 3 });
	const Transform relative = child.get_relative_transform(parent);
	expect_same_mapping(Transform::multiply(relative, parent), child);
	EXPECT_TRUE(relative.scale.is_near(Vector3 { 1.5f, 1.5f, 1.5f }, eps));
}

TEST(Math_Transform, RelativeTransformToItselfIsIdentity) {
	const Transform t = make({ 1, 2, 3 }, Quaternion::from_euler(0.5f, -0.2f, 0.1f), { 2, 2, 2 });
	expect_same_mapping(t.get_relative_transform(t), Transform {});
}

TEST(Math_Transform, RelativeTransformToANonNormalizedRotationIsIdentity) {
	const Transform broken = make(Vector3::zero, Quaternion { 0, 0, 0, 3 }, Vector3::one);
	EXPECT_FALSE(broken.is_rotation_normalized());
	EXPECT_EQ(Transform {}.get_relative_transform(broken), Transform {});
}

TEST(Math_Transform, RelativeTransformReverseAndInPlaceForms) {
	const Transform a = make({ 1, 2, 3 }, Quaternion::from_euler(0.5f, 0.0f, 0.1f), { 2, 2, 2 });
	const Transform b = make({ -4, 0, 2 }, Quaternion::from_euler(-0.3f, 0.6f, 0.0f), { 3, 3, 3 });
	expect_same_mapping(a.get_relative_transform_reverse(b), b.get_relative_transform(a));
	Transform in_place = a;
	in_place.set_to_relative_transform(b);
	EXPECT_EQ(in_place, a.get_relative_transform(b));
}

TEST(Math_Transform, RelativeTransformUsingMatrixAgreesWithTheDirectOne) {
	const Transform parent = make({ 1, 2, 3 }, Quaternion::from_euler(0.5f, -0.2f, 0.1f), { 2, 2, 2 });
	const Transform child = make({ -4, 0, 2 }, Quaternion::from_euler(-0.3f, 0.6f, 0.2f), { 3, 3, 3 });
	expect_same_mapping(
			Transform::get_relative_transform_using_matrix_with_scale(child, parent),
			child.get_relative_transform(parent)
	);
}

TEST(Math_Transform, ConstructFromMatricesAndScale) {
	const Matrix a = Matrix::from_translation({ 1, 2, 3 });
	const Matrix b = Matrix::from_rotation(Quaternion::from_axis_angle(Vector3::up, 0.5f));
	const Transform t = Transform::construct_from_matrices_and_scale(a, b, Vector3::one);
	EXPECT_TRUE(t.to_matrix_with_scale().is_near(a * b, 1e-3f));
}

TEST(Math_Transform, TranslateAndScale) {
	Transform t = make({ 1, 2, 3 }, Quaternion::identity, { 1, 2, 3 });
	t.translate({ 1, 1, 1 });
	EXPECT_EQ(t.position, (Vector3 { 2, 3, 4 }));
	t.apply_scaling({ 2, 2, 2 });
	EXPECT_EQ(t.scale, (Vector3 { 2, 4, 6 }));
}

TEST(Math_Transform, RotateByQuaternionNormalizesItsArgument) {
	Transform t;
	t.rotate(Quaternion { 0, 2, 0, 2 });
	EXPECT_TRUE(t.is_rotation_normalized());
	EXPECT_TRUE(t.rotation.is_near(Quaternion::from_axis_angle(Vector3::up, half_pi), eps));
	t.rotate(Quaternion::from_axis_angle(Vector3::up, half_pi));
	EXPECT_TRUE(t.get_forward_vector().is_near(Vector3::backward, eps));
}

TEST(Math_Transform, RotateByMouseDeltaTurnsAboutUpForHorizontalMovement) {
	Transform t;
	t.rotate(500, 0);
	EXPECT_TRUE(t.rotation.is_near(Quaternion::from_axis_angle(Vector3::up, -0.5f), eps));
	EXPECT_TRUE(t.is_rotation_normalized());
}

TEST(Math_Transform, RotateByMouseDeltaPitchesAboutTheLocalRight) {
	Transform t;
	t.rotate(0, 500);
	EXPECT_TRUE(t.rotation.is_near(Quaternion::from_axis_angle(Vector3::right, -0.5f), eps));
	Transform none;
	none.rotate(0, 0);
	EXPECT_TRUE(none.rotation.is_near(Quaternion::identity, eps));
}

TEST(Math_Transform, RotateToEulerAngles) {
	Transform t = make(Vector3::zero, Quaternion::from_axis_angle(Vector3::up, 1.0f), Vector3::one);
	t.rotate_to({ 0.3f, 0.5f, -0.2f });
	const Quaternion expected = Quaternion::from_euler(0.5f, 0.3f, -0.2f);
	const Vector3 probe { 1, 2, 3 };
	EXPECT_TRUE((t.rotation * probe).is_near(expected * probe, 1e-3f));
}

TEST(Math_Transform, LookAtFacesTheTarget) {
	Transform t;
	t.look_at({ 1, 2, 3 }, { 1, 2, -7 }, Vector3::up);
	EXPECT_EQ(t.position, (Vector3 { 1, 2, 3 }));
	EXPECT_TRUE(t.get_forward_vector().is_near(Vector3::forward, eps));
	EXPECT_TRUE(t.get_up_vector().is_near(Vector3::up, eps));

	t.look_at({ 1, 2, 3 }, { 11, 2, 3 }, Vector3::up);
	EXPECT_TRUE(t.get_forward_vector().is_near(Vector3::right, eps));
	EXPECT_TRUE(t.get_up_vector().is_near(Vector3::up, eps));
	EXPECT_TRUE(t.get_right_vector().is_near(Vector3::backward, eps));
}

TEST(Math_Transform, LookAtWithoutAnEyeKeepsThePosition) {
	Transform t = make({ 5, 5, 5 }, Quaternion::identity, Vector3::one);
	t.look_at({ 5, 5, -5 }, Vector3::up);
	EXPECT_EQ(t.position, (Vector3 { 5, 5, 5 }));
	EXPECT_TRUE(t.get_forward_vector().is_near(Vector3::forward, eps));
}

TEST(Math_Transform, LookAtArbitraryDirection) {
	Transform t;
	const Vector3 eye { 1, 2, 3 };
	const Vector3 target { 4, 6, -2 };
	t.look_at(eye, target, Vector3::up);
	EXPECT_TRUE(t.get_forward_vector().is_near((target - eye).normalized(), eps));
	EXPECT_TRUE(t.is_rotation_normalized());
	EXPECT_NEAR(t.get_right_vector().dot(Vector3::up), 0.0f, eps);
}

TEST(Math_Transform, LookTowardsADirection) {
	Transform t = make({ 1, 1, 1 }, Quaternion::identity, Vector3::one);
	t.look_towards({ 0, 0, 5 }, Vector3::up);
	EXPECT_TRUE(t.get_forward_vector().is_near(Vector3::backward, eps));
	EXPECT_EQ(t.position, (Vector3 { 1, 1, 1 }));
}

TEST(Math_Transform, CreateLookAt) {
	const Transform t = Transform::create_look_at({ 0, 0, 10 }, Vector3::zero, Vector3::up);
	EXPECT_EQ(t.position, (Vector3 { 0, 0, 10 }));
	EXPECT_TRUE(t.get_forward_vector().is_near(Vector3::forward, eps));
}

TEST(Math_Transform, LookAtAgreesWithTheViewMatrix) {
	const Vector3 eye { 3, 4, 5 };
	const Vector3 target { -1, 0, 2 };
	const Transform t = Transform::create_look_at(eye, target, Vector3::up);
	const Matrix view = t.to_matrix_no_scale().inverse();
	EXPECT_TRUE(view.is_near(Matrix::look_at(eye, target, Vector3::up), 1e-3f));
}

TEST(Math_Transform, BillboardFacesTheCamera) {
	const Transform object = make({ 0, 0, 0 }, Quaternion::identity, { 2, 2, 2 });
	const Vector3 camera { 4, 3, 12 };
	const Transform billboard = make_transform_billboard(object, camera);
	EXPECT_TRUE(billboard.get_forward_vector().is_near((camera - object.position).normalized(), 1e-3f));
	EXPECT_EQ(billboard.position, object.position);
	EXPECT_EQ(billboard.scale, object.scale);
}

TEST(Math_Transform, ScreenSpaceSizedBillboardFacesTheCameraAndGrowsToTheMinimumSize) {
	const Transform object = make({ 0, 0, 0 }, Quaternion::identity, { 0.01f, 0.01f, 1 });
	const Vector3 camera { 0, 0, 10 };
	const Transform result = make_transform_screen_space_sized_billboard(
			object, camera, 60.0f, { 100.0f, 100.0f }, { 1000.0f, 1000.0f }
	);
	EXPECT_TRUE(result.get_forward_vector().is_near(Vector3::backward, 1e-3f));
	// 10% of a screen that spans 2 * tan(30 deg) * 10 world units.
	const float expected_size = 0.1f * 2.0f * std::tan(std::numbers::pi_v<float> / 6) * 10.0f;
	EXPECT_NEAR(result.scale.x, expected_size, 1e-3f);
	EXPECT_NEAR(result.scale.y, expected_size, 1e-3f);
	EXPECT_EQ(result.scale.z, 1.0f);
}

TEST(Math_Transform, EqualityComparesPositionRotationAndScale) {
	const Transform a = make({ 1, 2, 3 }, Quaternion::identity, Vector3::one);
	EXPECT_TRUE(a == make({ 1, 2, 3 }, Quaternion::identity, Vector3::one));
	EXPECT_FALSE(a == make({ 1, 2, 4 }, Quaternion::identity, Vector3::one));
	EXPECT_FALSE(a == make({ 1, 2, 3 }, Quaternion::from_axis_angle(Vector3::up, 0.1f), Vector3::one));
	EXPECT_FALSE(a == make({ 1, 2, 3 }, Quaternion::identity, { 1, 1, 2 }));
}

TEST(Math_Transform, IsRotationNormalizedHasATolerance) {
	Transform t;
	t.rotation = Quaternion { 0, 0, 0, 1.004f };
	EXPECT_TRUE(t.is_rotation_normalized());
	t.rotation = Quaternion { 0, 0, 0, 1.2f };
	EXPECT_FALSE(t.is_rotation_normalized());
}
