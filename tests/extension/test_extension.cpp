module feather.test_extension;

import std;
import feather.resources;

namespace feather {

extern "C" {

__attribute__((visibility("default"))) Extension* _load_extension() {
	return new Extension("test_extension", "feather_test_extension_entry");
}

__attribute__((visibility("default"))) void _destroy_extension(Extension* extension) {
	delete extension;
}

__attribute__((visibility("default"))) void feather_test_extension_entry() {
	register_test_extension_types();
}
}

} //namespace feather
