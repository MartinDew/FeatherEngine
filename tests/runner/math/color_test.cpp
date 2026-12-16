#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Math_Color, DefaultIsOpaqueBlack) {
	const Color c;
	EXPECT_EQ(c.r, 0.0f);
	EXPECT_EQ(c.g, 0.0f);
	EXPECT_EQ(c.b, 0.0f);
	EXPECT_EQ(c.a, 1.0f);
	EXPECT_EQ(c, Color::black);
}

TEST(Math_Color, AlphaDefaultsToOpaque) {
	EXPECT_EQ(Color(0.1f, 0.2f, 0.3f).a, 1.0f);
	EXPECT_EQ(Color(0.1f, 0.2f, 0.3f, 0.5f).a, 0.5f);
}

TEST(Math_Color, Constants) {
	EXPECT_EQ(Color::white, (Color { 1, 1, 1, 1 }));
	EXPECT_EQ(Color::red, (Color { 1, 0, 0, 1 }));
	EXPECT_EQ(Color::green, (Color { 0, 1, 0, 1 }));
	EXPECT_EQ(Color::blue, (Color { 0, 0, 1, 1 }));
	EXPECT_EQ(Color::transparent, (Color { 0, 0, 0, 0 }));
}

TEST(Math_Color, ColorIsSinglePrecisionWhateverRealIs) {
	static_assert(std::is_same_v<Color, Colorf>);
	static_assert(sizeof(Colorf) == 4 * sizeof(float));
	SUCCEED();
}

TEST(Math_Color, FromBytesNormalizesToTheUnitRange) {
	EXPECT_EQ(Color::from_bytes(0, 0, 0, 0), Color::transparent);
	EXPECT_EQ(Color::from_bytes(255, 255, 255), Color::white);
	const Color c = Color::from_bytes(51, 102, 204, 128);
	EXPECT_NEAR(c.r, 0.2f, 1e-6f);
	EXPECT_NEAR(c.g, 0.4f, 1e-6f);
	EXPECT_NEAR(c.b, 0.8f, 1e-6f);
	EXPECT_NEAR(c.a, 128.0f / 255.0f, 1e-6f);
	constexpr Color constant = Color::from_bytes(255, 0, 0);
	static_assert(constant.r == 1.0f && constant.g == 0.0f);
	EXPECT_EQ(constant, Color::red);
}

TEST(Math_Color, Arithmetic) {
	const Color a { 0.5f, 0.25f, 1.0f, 1.0f };
	const Color b { 0.25f, 0.5f, 2.0f, 0.5f };
	EXPECT_EQ(a + b, (Color { 0.75f, 0.75f, 3.0f, 1.5f }));
	EXPECT_EQ(a - b, (Color { 0.25f, -0.25f, -1.0f, 0.5f }));
	EXPECT_EQ(a * b, (Color { 0.125f, 0.125f, 2.0f, 0.5f }));
	EXPECT_EQ(a * 2.0f, (Color { 1.0f, 0.5f, 2.0f, 2.0f }));
	EXPECT_EQ(2.0f * a, a * 2.0f);
	EXPECT_EQ(a / 2.0f, (Color { 0.25f, 0.125f, 0.5f, 0.5f }));
}

TEST(Math_Color, CompoundAssignment) {
	const Color a { 0.5f, 0.25f, 1.0f, 1.0f };
	const Color b { 0.25f, 0.5f, 2.0f, 0.5f };
	Color c = a;
	c += b;
	EXPECT_EQ(c, a + b);
	c = a;
	c -= b;
	EXPECT_EQ(c, a - b);
	c = a;
	c *= b;
	EXPECT_EQ(c, a * b);
	c = a;
	c *= 2.0f;
	EXPECT_EQ(c, a * 2.0f);
	c = a;
	c /= 2.0f;
	EXPECT_EQ(c, a / 2.0f);
}

TEST(Math_Color, SaturatedClampsEveryChannelIncludingAlpha) {
	const Color c = Color { -0.5f, 0.5f, 3.0f, 2.0f }.saturated();
	EXPECT_EQ(c, (Color { 0.0f, 0.5f, 1.0f, 1.0f }));
	EXPECT_EQ((Color { 0.2f, 0.3f, 0.4f, -1.0f }).saturated().a, 0.0f);
	EXPECT_EQ(Color::white.saturated(), Color::white);
}

TEST(Math_Color, WithAlphaOnlyReplacesAlpha) {
	const Color c = Color { 0.1f, 0.2f, 0.3f, 1.0f }.with_alpha(0.25f);
	EXPECT_EQ(c, (Color { 0.1f, 0.2f, 0.3f, 0.25f }));
}

TEST(Math_Color, Lerp) {
	EXPECT_TRUE(Color::black.lerp(Color::white, 0.0f).is_near(Color::black));
	EXPECT_TRUE(Color::black.lerp(Color::white, 1.0f).is_near(Color::white));
	EXPECT_TRUE(Color::red.lerp(Color::blue, 0.5f).is_near(Color { 0.5f, 0.0f, 0.5f, 1.0f }));
	EXPECT_TRUE(Color::transparent.lerp(Color::white, 0.25f).is_near(Color { 0.25f, 0.25f, 0.25f, 0.25f }));
}

TEST(Math_Color, EqualityAndIsNear) {
	const Color a { 0.1f, 0.2f, 0.3f, 0.4f };
	EXPECT_TRUE(a == a);
	EXPECT_TRUE(a != a.with_alpha(0.5f));
	EXPECT_TRUE(a.is_near(Color { 0.1f + 5e-5f, 0.2f, 0.3f, 0.4f }));
	EXPECT_FALSE(a.is_near(Color { 0.1f + 5e-4f, 0.2f, 0.3f, 0.4f }));
	EXPECT_TRUE(a.is_near(Color { 0.15f, 0.25f, 0.35f, 0.45f }, 0.1f));
	EXPECT_FALSE(a.is_near(a.with_alpha(0.9f)));
}

TEST(Math_Color, IndexingAddressesRgba) {
	Color c { 0.1f, 0.2f, 0.3f, 0.4f };
	const Color& constant = c;
	EXPECT_EQ(constant[0], 0.1f);
	EXPECT_EQ(constant[3], 0.4f);
	c[2] = 0.9f;
	EXPECT_EQ(c.b, 0.9f);
}

TEST(Math_Color, Formatter) {
	EXPECT_EQ(std::format("{}", Color { 1, 0.5f, 0, 1 }), "R=1, G=0.5, B=0, A=1");
}
