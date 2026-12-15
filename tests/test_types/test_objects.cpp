module;

#include <framework/singleton_helpers.h>

module feather.test_types;

import std;

namespace feather {

FSINGLETON_INSTANCE(TestSingleton);

TestSingleton::TestSingleton() {
	FSINGLETON_CONSTRUCT_INSTANCE()
}

} //namespace feather
