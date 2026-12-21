module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "test_values.gen.h"
#endif

export module feather.test_types:test_values;

import std.compat;
import feather.framework;
import feather.math;
import feather.reflection;

export namespace feather {

FENUM()
enum class TestEnum : int32_t {
	First,
	Second,
	Third
};

// Compares through operator==, so ValueBox equality takes that path.
struct FEATHER_TEST_TYPES_API TestValue {
	FSTRUCT();

	[[get, set]] int32_t number = 0;
	[[get, set]] std::string text;
	[[get, set]] Vector3 position = Vector3::zero;
	[[get, set]] TestEnum kind = TestEnum::First;

	bool operator==(const TestValue&) const = default;
};

// Has no operator==, so ValueBox equality falls back to comparing the readable properties.
struct FEATHER_TEST_TYPES_API TestPlainValue {
	FSTRUCT();

	[[get, set]] int32_t number = 0;
	[[get, set]] float scale = 1.0f;
};

} //namespace feather
