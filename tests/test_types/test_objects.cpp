module;

#include <framework/singleton_helpers.h>

module feather.test_types;

import std;

namespace feather {

FSINGLETON_INSTANCE(TestSingleton);

TestSingleton::TestSingleton() { FSINGLETON_CONSTRUCT_INSTANCE() }

std::shared_ptr<Resource> TestFormatLoader::instantiate(const Path& path) {
	++instantiate_count;
	auto resource = std::make_shared<TestResource>();
	resource->set_path(path);
	return resource;
}

void TestFormatLoader::load(std::shared_ptr<Resource> resource, const Path& path) {
	++load_count;
	auto text = FileSystem::get()->read_text(path);
	static_cast<TestResource&>(*resource).set_text(text.value_or(std::string()));
}

} //namespace feather
