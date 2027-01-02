module feather.test_extension;

namespace feather {

extern "C" FEATHER_TEST_EXTENSION_API void register_test_extension() {
	register_test_extension_types();
}

} //namespace feather
