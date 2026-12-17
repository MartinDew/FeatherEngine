module;

#include <framework/singleton_helpers.h>

module feather.test_types;

import std;

namespace feather {

FSINGLETON_INSTANCE(TestSingleton);

TestSingleton::TestSingleton() { FSINGLETON_CONSTRUCT_INSTANCE() }

std::shared_ptr<Resource> TestFormatLoader::instantiate(const Path& path) {
	++instantiate_count();
	auto resource = std::make_shared<TestResource>();
	resource->set_path(path);
	return resource;
}

void TestFormatLoader::load(std::shared_ptr<Resource> resource, const Path& path) {
	++load_count();
	auto text = FileSystem::get()->read_text(path);
	static_cast<TestResource&>(*resource).set_text(text.value_or(String()));
}

std::atomic<int>& TestCounted::destroyed_count() {
	static std::atomic<int> value { 0 };
	return value;
}

std::atomic<int>& TestFormatLoader::instantiate_count() {
	static std::atomic<int> value { 0 };
	return value;
}

std::atomic<int>& TestFormatLoader::load_count() {
	static std::atomic<int> value { 0 };
	return value;
}

std::atomic<size_t>& TestRecordingRenderer::render_count() {
	static std::atomic<size_t> value { 0 };
	return value;
}

std::atomic<size_t>& TestRecordingRenderer::resize_count() {
	static std::atomic<size_t> value { 0 };
	return value;
}

std::mutex& TestRecordingRenderer::last_scene_mutex() {
	static std::mutex value;
	return value;
}

RenderScene& TestRecordingRenderer::last_scene() {
	static RenderScene value;
	return value;
}

std::atomic<int>& TestEcsModule::import_count() {
	static std::atomic<int> value { 0 };
	return value;
}

} //namespace feather
