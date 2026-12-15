module;

#include <framework/reflection_macros.h>
#include <framework/singleton_helpers.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "test_objects.gen.h"
#endif

export module feather.test_types:test_objects;

import std.compat;
import feather.framework;
import feather.math;
import feather.reflection;
import :test_values;

export namespace feather {

class FEATHER_TEST_TYPES_API TestBase : public Reflected {
	FCLASS(abstract);

	[[get(public), set(public)]] int32_t _base_value = 1;

public:
	[[method]] virtual int32_t get_kind_id() const = 0;
	[[method]] int32_t get_base_doubled() const { return _base_value * 2; }
};

class FEATHER_TEST_TYPES_API TestObj : public TestBase {
	FCLASS();

	[[get(public), set(public)]] int32_t _count = 0;
	[[get(public), set(public)]] std::string _label;
	[[get(public), set(protected)]] int32_t _guarded = 5;
	[[name(alias), get(public), set(public)]] int32_t _renamed = 7;
	[[get(public)]] int32_t _read_only = 9;
	[[get(public), set(public)]] TestEnum _mode = TestEnum::First;
	[[get(public), set(public)]] TestValue _value;
	// Same name as TestBase's property, so the derived one shadows it.
	[[get(public), set(public)]] int32_t _base_value = 100;

	[[method]] int32_t _hidden_method() const { return 42; }

public:
	[[method]] int32_t get_kind_id() const override { return 2; }
	[[method]] int32_t add(int32_t a, int32_t b = 10) const { return a + b; }
	[[method]] std::string describe(std::string_view prefix = "obj", char separator = ',', int32_t times = 2) const {
		std::string out { prefix };
		out += separator;
		out += std::to_string(times);
		return out;
	}
	[[method]] Vector3 offset(Vector3 by = {}) const { return by; }
	[[method]] int32_t increment() { return ++_count; }
	[[method]] static int32_t scaled(int32_t value, int32_t factor = 3) { return value * factor; }
	[[method]] static std::string greet(std::string_view who = "world") { return std::format("hello {}", who); }
};

class FEATHER_TEST_TYPES_API TestSingleton : public Reflected {
	FCLASS(singleton);

	[[get(public), set(public)]] int32_t _counter = 0;

public:
	TestSingleton();
	[[method]] int32_t bump() { return ++_counter; }
};

} //namespace feather
