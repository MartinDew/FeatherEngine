#include <gtest/gtest.h>

import std.compat;
import feather.test_types;

#include "../support/test_support.h"

using namespace feather;

namespace {

Variant round_trip(const Variant& value) {
	const auto text = JsonSerializer::serialize(value);
	EXPECT_TRUE(text.has_value()) << (text ? "" : text.error().c_str());
	if (!text)
		return {};
	const auto parsed = JsonSerializer::parse(*text, "test");
	EXPECT_TRUE(parsed.has_value()) << text->c_str() << (parsed ? "" : parsed.error().c_str());
	return parsed.value_or(Variant());
}

std::string get_error(const Variant& value) {
	const auto text = JsonSerializer::serialize(value);
	return text ? "" : text.error().to_std_string();
}

std::string get_parse_error(std::string_view text) {
	const auto value = JsonSerializer::parse(text, "test");
	return value ? "" : value.error().to_std_string();
}

} // namespace

TEST(Resources_JsonSerializer, PlainValuesRoundTrip) {
	for (const Variant& value : { Variant(),
								  Variant(true),
								  Variant(false),
								  Variant(int64_t { 0 }),
								  Variant(std::numeric_limits<int64_t>::min()),
								  Variant(std::numeric_limits<int64_t>::max()),
								  Variant(real_t(0)),
								  Variant(real_t(2)),
								  Variant(real_t(0.1)),
								  Variant(real_t(-1e-20)),
								  Variant(std::numeric_limits<real_t>::max()),
								  Variant(std::numeric_limits<real_t>::denorm_min()),
								  Variant(String()),
								  Variant(String("line\n\t\"quoted\" \\ \xC3\xA9 \xF0\x9F\xAA\xB6")) })
	{
		EXPECT_EQ(round_trip(value), value) << value.to_string().c_str();
	}
}

TEST(Resources_JsonSerializer, MathValuesKeepTheirType) {
	const Transform transform(Vector3(1, 2, 3), Quaternion::from_euler(0.5f, 0.25f, 0), Vector3(2, 2, 2));
	const Matrix matrix(Vector4(1, 2, 3, 4), Vector4(5, 6, 7, 8), Vector4(9, 10, 11, 12), Vector4(13, 14, 15, 16));
	for (const Variant& value : { Variant(Vector2(1, 2)),
								  Variant(Vector3(1, 2, 3)),
								  Variant(Vector4(1, 2, 3, 4)),
								  Variant(Quaternion(0.1f, 0.2f, 0.3f, 0.4f)),
								  Variant(Color(0.1f, 0.2f, 0.3f, 0.4f)),
								  Variant(matrix),
								  Variant(transform),
								  Variant(Transform()),
								  Variant(Vertex(Vector3(1, 2, 3), Vector3(0, 1, 0), Vector2(0.5f, 1))),
								  Variant(RID { 1234567890123456789 }) })
	{
		const Variant read = round_trip(value);
		EXPECT_EQ(read.get_type(), value.get_type());
		EXPECT_EQ(read, value) << value.to_string().c_str();
	}
}

TEST(Resources_JsonSerializer, ArraysKeepTheTypeOfEachElement) {
	VariantArray inner;
	inner.push_back(Variant(Color(1, 0, 0, 1)));
	VariantArray array;
	array.push_back(Variant(int64_t { 1 }));
	array.push_back(Variant(real_t(1)));
	array.push_back(Variant(Vector3(1, 2, 3)));
	array.push_back(Variant());
	array.push_back(Variant(inner));
	EXPECT_EQ(round_trip(Variant(array)), Variant(array));
	EXPECT_EQ(round_trip(Variant(VariantArray())), Variant(VariantArray()));
}

TEST(Resources_JsonSerializer, ByteArraysRoundTrip) {
	ByteArray bytes;
	bytes.push_back(Byte { 0 });
	bytes.push_back(Byte { 255 });
	EXPECT_EQ(round_trip(Variant(bytes)), Variant(bytes));
}

TEST(Resources_JsonSerializer, ValueTypesKeepTheirClassAndWriteOnlyWhatChanged) {
	TestValue value;
	value.text = "hi";
	value.kind = TestEnum::Third;
	const auto text = JsonSerializer::serialize(Variant(value));
	ASSERT_TRUE(text);
	EXPECT_EQ(
			*text,
			"{\n\t\"class\": \"TestValue\",\n\t\"properties\": {\n\t\t\"text\": \"hi\",\n\t\t\"kind\": "
			"\"Third\"\n\t}\n}\n"
	);
	EXPECT_EQ(round_trip(Variant(value)), Variant(value));
}

TEST(Resources_JsonSerializer, FloatsAreWrittenAsTheShortestTextThatReadsBack) {
	const auto text = JsonSerializer::serialize(Variant(Vector3(0.1f, 0.7f, 1)));
	ASSERT_TRUE(text);
	EXPECT_NE(text->view().find("[0.1, 0.7, 1.0]"), std::string_view::npos) << text->c_str();
}

TEST(Resources_JsonSerializer, ValuesJsonCantHoldAreErrors) {
	const real_t infinity = std::numeric_limits<real_t>::infinity();
	EXPECT_NE(get_error(Variant(infinity)).find("infinity"), std::string::npos);
	EXPECT_NE(get_error(Variant(std::numeric_limits<real_t>::quiet_NaN())).find("NaN"), std::string::npos);
	EXPECT_NE(get_error(Variant(Vector3(0, infinity, 0))).find("infinity"), std::string::npos);
	EXPECT_NE(get_error(Variant(String("\xFF\xFE"))).find("UTF-8"), std::string::npos);
	EXPECT_NE(get_error(Variant(Callable())).find("Callable"), std::string::npos);
	TestObj object;
	EXPECT_NE(get_error(Variant(object)).find("isn't a resource"), std::string::npos);

	VariantArray array;
	array.push_back(Variant(int64_t { 1 }));
	array.push_back(Variant(infinity));
	EXPECT_TRUE(get_error(Variant(array)).starts_with("[1]: ")) << get_error(Variant(array));
}

TEST(Resources_JsonSerializer, ResourcesWithoutAFileNeedAScene) {
	EXPECT_NE(get_error(Variant(make_ref<BoxMesh>())).find("no file"), std::string::npos);
}

TEST(Resources_JsonSerializer, NullObjectsStayObjects) {
	const Variant null_object = Variant(Ref<Resource>());
	EXPECT_EQ(round_trip(null_object).get_type(), VariantType::OBJECT);
	VariantArray array;
	array.push_back(null_object);
	array.push_back(Variant());
	const auto read = round_trip(Variant(array)).as<VariantArray>();
	ASSERT_TRUE(read);
	ASSERT_EQ(read->size(), 2u);
	EXPECT_EQ((*read)[0].get_type(), VariantType::OBJECT);
	EXPECT_EQ((*read)[1].get_type(), VariantType::NIL);
}

TEST(Resources_JsonSerializer, VariantPropertiesKeepTheTypeTheyHold) {
	for (const Variant& held : { Variant(int64_t { 4 }), Variant(String("text")), Variant(Vector3(1, 2, 3)) }) {
		TestVariantValue value;
		value.held = held;
		const auto read = round_trip(Variant(value)).as<TestVariantValue>();
		ASSERT_TRUE(read);
		EXPECT_EQ(read->held.get_type(), held.get_type());
		EXPECT_EQ(read->held, held);
	}
}

TEST(Resources_JsonSerializer, WhatIsWrittenIsNeverTooDeepToRead) {
	Variant value = Variant(int64_t { 1 });
	size_t depth = 0;
	while (true) {
		VariantArray outer;
		outer.push_back(value);
		value = Variant(outer);
		const auto text = JsonSerializer::serialize(value);
		if (!text) {
			EXPECT_NE(text.error().view().find("levels deep"), std::string_view::npos) << text.error().c_str();
			break;
		}
		++depth;
		ASSERT_LT(depth, 1000u);
		ASSERT_TRUE(JsonSerializer::parse(*text, "test")) << depth;
	}
	EXPECT_GT(depth, 200u);
	EXPECT_NE(get_parse_error(std::string(100000, '[')), "");
}

TEST(Resources_JsonSerializer, MalformedTextIsAnErrorNamingTheSource) {
	for (std::string_view text : { "",
								   "{",
								   "[1, 2",
								   "nope",
								   "{\"type\": \"Vector3\"}",
								   "{\"type\": \"Vector3\", \"value\": [1, 2]}",
								   "{\"type\": \"Vector3\", \"value\": [1, 2, \"x\"]}",
								   "{\"type\": \"Nothing\", \"value\": 1}",
								   "{\"class\": \"NoSuchClass\"}",
								   "{\"class\": \"BoxMesh\"}",
								   "{\"embedded\": 0}",
								   "{\"rid\": 0}",
								   "{\"rid\": -4}",
								   "{}",
								   "99999999999999999999",
								   "1e400" })
	{
		EXPECT_TRUE(get_parse_error(text).starts_with("test: ")) << text << " -> " << get_parse_error(text);
	}
}

TEST(Resources_JsonSerializer, UnknownPropertiesAreSkippedWithAWarning) {
	testing::internal::CaptureStderr();
	const auto value =
			JsonSerializer::parse("{\"class\": \"TestValue\", \"properties\": {\"gone\": 3, \"number\": 7}}", "test");
	EXPECT_NE(testing::internal::GetCapturedStderr().find("gone"), std::string::npos);
	ASSERT_TRUE(value);
	EXPECT_EQ(value->as<TestValue>().value().number, 7);
}

TEST(Resources_JsonSerializer, PropertiesThatCantBeReadKeepTheirDefault) {
	testing::internal::CaptureStderr();
	const auto value = JsonSerializer::parse(
			"{\"class\": \"TestValue\", \"properties\": {\"kind\": \"Fourth\", \"number\": 1.5, \"text\": \"kept\"}}",
			"test"
	);
	const std::string warnings = testing::internal::GetCapturedStderr();
	EXPECT_NE(warnings.find("TestValue.kind"), std::string::npos);
	EXPECT_NE(warnings.find("TestValue.number"), std::string::npos);
	ASSERT_TRUE(value);
	TestValue expected;
	expected.text = "kept";
	EXPECT_EQ(*value, Variant(expected));
}

TEST(Resources_JsonSerializer, EnumsAreReadFromNamesAndNumbers) {
	for (std::string_view kind : { "\"Second\"", "1" }) {
		const auto value = JsonSerializer::parse(
				std::format("{{\"class\": \"TestValue\", \"properties\": {{\"kind\": {}}}}}", kind), "test"
		);
		ASSERT_TRUE(value);
		EXPECT_EQ(value->as<TestValue>().value().kind, TestEnum::Second);
	}
}
