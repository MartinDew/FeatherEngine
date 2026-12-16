#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

template <class T>
using Real = std::remove_cvref_t<decltype(std::declval<T>()[0])>;

template <class T>
constexpr size_t dims = sizeof(T) / sizeof(Real<T>);

// Looser than any single operation's rounding, tight enough to catch a wrong lane.
template <class T>
constexpr Real<T> eps = std::is_same_v<Real<T>, float> ? Real<T>(1e-4) : Real<T>(1e-9);

// Component i takes values[i]; extra values are ignored, missing ones stay zero.
template <class T>
T make(std::initializer_list<double> values) {
	T v {};
	size_t i = 0;
	for (double value : values) {
		if (i < dims<T>) {
			v[i] = static_cast<Real<T>>(value);
		}
		++i;
	}
	return v;
}

template <class T>
T filled(double value) {
	T v {};
	for (size_t i = 0; i < dims<T>; ++i) {
		v[i] = static_cast<Real<T>>(value);
	}
	return v;
}

template <class T>
T a_vec() {
	return make<T>({ 1.5, -2.0, 3.0, 4.0 });
}

template <class T>
T b_vec() {
	return make<T>({ 5.0, 6.0, -7.0, 8.0 });
}

template <class T>
void expect_components(const T& v, const T& expected) {
	for (size_t i = 0; i < dims<T>; ++i) {
		EXPECT_EQ(v[i], expected[i]) << "component " << i;
	}
}

} // namespace

template <class T>
class Math_Vector : public testing::Test {};

using VectorTypes = testing::Types<Vector2f, Vector2d, Vector3f, Vector3d, Vector4f, Vector4d>;
TYPED_TEST_SUITE(Math_Vector, VectorTypes);

TYPED_TEST(Math_Vector, DefaultIsZeroAndScalarConstructorFills) {
	using T = TypeParam;
	expect_components(T {}, filled<T>(0));
	expect_components(T { Real<T>(3) }, filled<T>(3));
	EXPECT_EQ(sizeof(T), dims<T> * sizeof(Real<T>));
}

TYPED_TEST(Math_Vector, ConstantsZeroAndOne) {
	using T = TypeParam;
	expect_components(T::zero, filled<T>(0));
	expect_components(T::one, filled<T>(1));
}

TYPED_TEST(Math_Vector, AddSubtractMultiplyDivide) {
	using T = TypeParam;
	const T a = a_vec<T>();
	const T b = b_vec<T>();
	T sum, diff, prod, quot;
	for (size_t i = 0; i < dims<T>; ++i) {
		sum[i] = a[i] + b[i];
		diff[i] = a[i] - b[i];
		prod[i] = a[i] * b[i];
		quot[i] = a[i] / b[i];
	}
	expect_components(a + b, sum);
	expect_components(a - b, diff);
	expect_components(a * b, prod);
	expect_components(a / b, quot);
}

TYPED_TEST(Math_Vector, ScalarArithmeticOnBothSides) {
	using T = TypeParam;
	using R = Real<T>;
	const T a = a_vec<T>();
	T times, divided;
	for (size_t i = 0; i < dims<T>; ++i) {
		times[i] = a[i] * R(2.5);
		divided[i] = a[i] / R(4);
	}
	expect_components(a * R(2.5), times);
	expect_components(R(2.5) * a, times);
	expect_components(a / R(4), divided);
}

TYPED_TEST(Math_Vector, UnaryOperators) {
	using T = TypeParam;
	const T a = a_vec<T>();
	T negated;
	for (size_t i = 0; i < dims<T>; ++i) {
		negated[i] = -a[i];
	}
	expect_components(-a, negated);
	expect_components(+a, a);
}

TYPED_TEST(Math_Vector, CompoundAssignment) {
	using T = TypeParam;
	using R = Real<T>;
	const T a = a_vec<T>();
	const T b = b_vec<T>();
	T v = a;
	v += b;
	expect_components(v, a + b);
	v = a;
	v -= b;
	expect_components(v, a - b);
	v = a;
	v *= b;
	expect_components(v, a * b);
	v = a;
	v /= b;
	expect_components(v, a / b);
	v = a;
	v *= R(3);
	expect_components(v, a * R(3));
	v = a;
	v /= R(2);
	expect_components(v, a / R(2));
	T chained = a;
	(chained += b) *= R(2);
	expect_components(chained, (a + b) * R(2));
}

TYPED_TEST(Math_Vector, DivisionByZeroFollowsIeee) {
	using T = TypeParam;
	const T v = filled<T>(1) / Real<T>(0);
	for (size_t i = 0; i < dims<T>; ++i) {
		EXPECT_TRUE(std::isinf(v[i]));
	}
}

TYPED_TEST(Math_Vector, EqualityIsExactAndIsNearIsTolerant) {
	using T = TypeParam;
	const T a = a_vec<T>();
	T b = a;
	EXPECT_TRUE(a == b);
	EXPECT_FALSE(a != b);
	for (size_t i = 0; i < dims<T>; ++i) {
		T c = a;
		c[i] += eps<T> * Real<T>(0.5);
		EXPECT_TRUE(a != c);
		EXPECT_TRUE(a.is_near(c, eps<T>)) << i;
		c[i] = a[i] + eps<T> * Real<T>(4);
		EXPECT_FALSE(a.is_near(c, eps<T>)) << i;
	}
	EXPECT_TRUE(a.is_near(a));
	EXPECT_FALSE(a.is_near(a + filled<T>(1)));
}

TYPED_TEST(Math_Vector, IndexingReadsAndWritesEachComponent) {
	using T = TypeParam;
	T v = make<T>({ 1, 2, 3, 4 });
	const T& constant = v;
	for (size_t i = 0; i < dims<T>; ++i) {
		EXPECT_EQ(constant[i], Real<T>(i + 1));
		v[i] = Real<T>(10 + i);
	}
	EXPECT_EQ(v.x, Real<T>(10));
	EXPECT_EQ(v.y, Real<T>(11));
}

TYPED_TEST(Math_Vector, LengthAndDot) {
	using T = TypeParam;
	using R = Real<T>;
	const T a = a_vec<T>();
	const T b = b_vec<T>();
	R expected_dot = 0;
	R expected_length_squared = 0;
	for (size_t i = 0; i < dims<T>; ++i) {
		expected_dot += a[i] * b[i];
		expected_length_squared += a[i] * a[i];
	}
	EXPECT_NEAR(a.dot(b), expected_dot, eps<T>);
	EXPECT_NEAR(a.length_squared(), expected_length_squared, eps<T>);
	EXPECT_NEAR(a.length(), std::sqrt(expected_length_squared), eps<T> * 10);
	EXPECT_EQ(T::zero.length(), R(0));
	EXPECT_NEAR(a.dot(a), a.length_squared(), eps<T>);
}

TYPED_TEST(Math_Vector, LengthIgnoresUnusedLanes) {
	using T = TypeParam;
	if constexpr (dims<T> == 2) {
		EXPECT_NEAR((T { 3, 4 }).length(), 5, eps<T>);
	}
	else if constexpr (dims<T> == 3) {
		EXPECT_NEAR((T { 2, 3, 6 }).length(), 7, eps<T>);
	}
	else {
		EXPECT_NEAR((T { 1, 2, 4, 10 }).length(), 11.0, eps<T>);
	}
}

TYPED_TEST(Math_Vector, Normalized) {
	using T = TypeParam;
	const T a = a_vec<T>();
	const T n = a.normalized();
	EXPECT_NEAR(n.length(), 1, eps<T>);
	for (size_t i = 0; i < dims<T>; ++i) {
		EXPECT_NEAR(n[i] * a.length(), a[i], eps<T> * 10);
	}
	T inplace = a;
	inplace.normalize();
	EXPECT_TRUE(inplace.is_near(n, eps<T>));
	// The source is untouched.
	expect_components(a, a_vec<T>());
}

TYPED_TEST(Math_Vector, Distance) {
	using T = TypeParam;
	const T a = a_vec<T>();
	const T b = b_vec<T>();
	EXPECT_NEAR(a.distance(b), (a - b).length(), eps<T>);
	EXPECT_EQ(a.distance(a), Real<T>(0));
	EXPECT_NEAR(a.distance(b), b.distance(a), eps<T>);
}

TYPED_TEST(Math_Vector, MinMaxAbs) {
	using T = TypeParam;
	const T a = a_vec<T>();
	const T b = b_vec<T>();
	T lo, hi, absolute;
	for (size_t i = 0; i < dims<T>; ++i) {
		lo[i] = std::min(a[i], b[i]);
		hi[i] = std::max(a[i], b[i]);
		absolute[i] = std::abs(a[i]);
	}
	expect_components(a.min(b), lo);
	expect_components(a.max(b), hi);
	expect_components(a.abs(), absolute);
}

TYPED_TEST(Math_Vector, Lerp) {
	using T = TypeParam;
	using R = Real<T>;
	const T a = a_vec<T>();
	const T b = b_vec<T>();
	EXPECT_TRUE(a.lerp(b, R(0)).is_near(a, eps<T>));
	EXPECT_TRUE(a.lerp(b, R(1)).is_near(b, eps<T>));
	EXPECT_TRUE(a.lerp(b, R(0.5)).is_near((a + b) * R(0.5), eps<T>));
	EXPECT_TRUE(a.lerp(b, R(2)).is_near(b + (b - a), eps<T> * 10));
	EXPECT_TRUE(a.lerp(b, R(-1)).is_near(a - (b - a), eps<T> * 10));
}

TYPED_TEST(Math_Vector, ArithmeticIsLaneIsolated) {
	using T = TypeParam;
	// Dividing by a vector with zero in its unused lanes must not leak NaNs into the result.
	const T v = filled<T>(4) / filled<T>(2);
	expect_components(v, filled<T>(2));
}

TYPED_TEST(Math_Vector, Formatter) {
	using T = TypeParam;
	const T v = make<T>({ 1, 2, 3, 4 });
	if constexpr (dims<T> == 2) {
		EXPECT_EQ(std::format("{}", v), "X=1, Y=2");
	}
	else if constexpr (dims<T> == 3) {
		EXPECT_EQ(std::format("{}", v), "X=1, Y=2, Z=3");
	}
	else {
		EXPECT_EQ(std::format("{}", v), "X=1, Y=2, Z=3, W=4");
	}
}

template <class T>
class Math_Vector3 : public testing::Test {};

using Vector3Types = testing::Types<Vector3f, Vector3d>;
TYPED_TEST_SUITE(Math_Vector3, Vector3Types);

TYPED_TEST(Math_Vector3, DirectionConstantsAreRightHandedYUp) {
	using T = TypeParam;
	expect_components(T::up, (T { 0, 1, 0 }));
	expect_components(T::down, (T { 0, -1, 0 }));
	expect_components(T::right, (T { 1, 0, 0 }));
	expect_components(T::left, (T { -1, 0, 0 }));
	expect_components(T::forward, (T { 0, 0, -1 }));
	expect_components(T::backward, (T { 0, 0, 1 }));
}

TYPED_TEST(Math_Vector3, CrossFollowsTheRightHandRule) {
	using T = TypeParam;
	expect_components(T::right.cross(T::up), T::backward);
	expect_components(T::up.cross(T::right), T::forward);
	expect_components(T::up.cross(T::backward), T::right);
	expect_components(T::forward.cross(T::up), T::right);
	EXPECT_TRUE(T::right.cross(T::right).is_near(T::zero));
}

TYPED_TEST(Math_Vector3, CrossIsPerpendicularAndMatchesTheFormula) {
	using T = TypeParam;
	const T a { 1, 2, 3 };
	const T b { -4, 5, 6 };
	const T c = a.cross(b);
	EXPECT_TRUE(c.is_near(T { 2 * 6 - 3 * 5, 3 * -4 - 1 * 6, 1 * 5 - 2 * -4 }));
	EXPECT_NEAR(c.dot(a), 0, eps<T>);
	EXPECT_NEAR(c.dot(b), 0, eps<T>);
	EXPECT_TRUE(b.cross(a).is_near(-c));
}

TYPED_TEST(Math_Vector3, CrossKeepsZeroW) {
	using T = TypeParam;
	const T c = T { 1, 0, 0 }.cross(T { 0, 1, 0 });
	EXPECT_EQ(c.length(), Real<T>(1));
}

TYPED_TEST(Math_Vector3, ReciprocalSafeZeroesSmallComponents) {
	using T = TypeParam;
	const T r = T { 2, 0, -4 }.reciprocal_safe();
	expect_components(r, (T { 0.5, 0, -0.25 }));
	const T tiny = T { eps<T> * Real<T>(0.5), 1, 1 }.reciprocal_safe();
	EXPECT_EQ(tiny.x, Real<T>(0));
	const T custom = T { 0.5, 1, 1 }.reciprocal_safe(Real<T>(0.5));
	EXPECT_EQ(custom.x, Real<T>(0));
	EXPECT_EQ(custom.y, Real<T>(1));
}

TYPED_TEST(Math_Vector3, AnyComponentLessEqual) {
	using T = TypeParam;
	EXPECT_TRUE((T { 1, 0, 1 }).any_component_less_equal(0));
	EXPECT_TRUE((T { 1, 1, -1 }).any_component_less_equal(0));
	EXPECT_TRUE((T { 0, 1, 1 }).any_component_less_equal(0));
	EXPECT_FALSE((T { 1, 1, 1 }).any_component_less_equal(0));
}

TEST(Math_Vector3, ConvertsBetweenPrecisions) {
	const Vector3d wide { 0.1, 0.2, 0.3 };
	const Vector3f narrow = wide;
	EXPECT_EQ(narrow.x, 0.1f);
	EXPECT_EQ(narrow.z, 0.3f);
	const Vector3d widened = narrow;
	EXPECT_EQ(widened.y, static_cast<double>(0.2f));
}

TEST(Math_Vector2, DirectionConstants) {
	EXPECT_EQ(Vector2f::right, (Vector2f { 1, 0 }));
	EXPECT_EQ(Vector2f::left, (Vector2f { -1, 0 }));
	EXPECT_EQ(Vector2f::up, (Vector2f { 0, 1 }));
	EXPECT_EQ(Vector2f::down, (Vector2f { 0, -1 }));
	EXPECT_EQ(Vector2d::up, (Vector2d { 0, 1 }));
}

TEST(Math_Vector2, ConvertsBetweenPrecisions) {
	const Vector2f narrow = Vector2d { 0.1, 0.2 };
	EXPECT_EQ(narrow.x, 0.1f);
	const Vector2d widened = narrow;
	EXPECT_EQ(widened.y, static_cast<double>(0.2f));
}

TEST(Math_Vector4, ConvertsBetweenPrecisions) {
	const Vector4f narrow = Vector4d { 0.1, 0.2, 0.3, 0.4 };
	EXPECT_EQ(narrow.w, 0.4f);
	const Vector4d widened = narrow;
	EXPECT_EQ(widened.z, static_cast<double>(0.3f));
}

TEST(Math_Vector4, LengthUsesAllFourLanes) {
	EXPECT_NEAR((Vector4f { 0, 0, 0, 5 }).length(), 5.0f, 1e-5f);
	EXPECT_NEAR((Vector4f { 1, 1, 1, 1 }).dot(Vector4f { 1, 2, 3, 4 }), 10.0f, 1e-5f);
}
