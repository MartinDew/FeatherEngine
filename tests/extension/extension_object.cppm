module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "extension_object.gen.h"
#endif

export module feather.test_extension:extension_object;

import std.compat;
import feather.framework;
import feather.reflection;

export namespace feather {

class FEATHER_TEST_EXTENSION_API ExtensionProvidedClass : public Reflected {
	FCLASS();

	[[get(public), set(public)]] int32_t _value = 3;

public:
	[[method]] int32_t get_answer() const { return 42; }
};

} //namespace feather
