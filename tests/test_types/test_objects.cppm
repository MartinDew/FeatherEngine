module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "test_objects.gen.h"
#endif

export module feather.test_types:test_objects;

import std.compat;
import feather.framework;
import feather.math;
import feather.reflection;
import feather.resources;
import feather.core;
import feather.rendering;
import feather.world;
import :test_values;

export namespace feather {

class FEATHER_TEST_TYPES_API TestBase : public Reflected {
	FCLASS(abstract);

	[[get(public), set(public)]] int32_t _base_value = 1;

public:
	[[method]] virtual int32_t get_kind_id() const = 0;
	[[method]] int32_t get_base_doubled() const { return _base_value * 2; }
};

// A RefCounted that counts how many instances have been destroyed.
class FEATHER_TEST_TYPES_API TestCounted : public RefCounted {
	FCLASS();

public:
	// Data members don't cross DLLs, so the state sits behind a function.
	static std::atomic<int>& destroyed_count();

	~TestCounted() override { ++destroyed_count(); }
};

// A second RefCounted class, for casts between unrelated ones.
class FEATHER_TEST_TYPES_API TestCountedOther : public RefCounted {
	FCLASS();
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

class FEATHER_TEST_TYPES_API TestSingleton : public Reflected, public Singleton<TestSingleton> {
	FCLASS();

	[[get(public), set(public)]] int32_t _counter = 0;

public:
	TestSingleton() = default;
	[[method]] int32_t bump() { return ++_counter; }
};

// A resource holding the text of the file it was loaded from.
class FEATHER_TEST_TYPES_API TestResource : public Resource {
	FCLASS();

	String _text;
	bool _loaded = false;

public:
	TestResource() = default;

	void set_text(String text) {
		_text = std::move(text);
		_loaded = true;
	}
	const String& get_text() const { return _text; }
	bool is_loaded() override { return _loaded; }
};

// Loads `.ftest` files into TestResource. Registers itself with ResourceLoader by being a ResourceFormatLoader.
class FEATHER_TEST_TYPES_API TestFormatLoader : public ResourceFormatLoader {
	FCLASS();

protected:
	Ref<Resource> instantiate(const Path& path) override;
	void load(const Ref<Resource>& resource, const Path& path) override;

public:
	// Data members don't cross DLLs, so the state sits behind a function.
	static std::atomic<int>& instantiate_count();
	static std::atomic<int>& load_count();

	TestFormatLoader() = default;
	[[method]] bool recognize_extension(std::string_view extension) const override { return extension == "ftest"; }
};

// Needs an argument, so ClassDB cannot create it and ResourceLoader never adds it by itself.
class FEATHER_TEST_TYPES_API TestManualFormatLoader : public ResourceFormatLoader {
	FCLASS();

	int _tag;

protected:
	Ref<Resource> instantiate(const Path& path) override {
		auto resource = make_ref<TestResource>();
		resource->set_path(path);
		return resource;
	}
	void load(const Ref<Resource>& resource, const Path& path) override {
		static_cast<TestResource&>(*resource).set_text(std::format("manual {}", _tag));
	}

public:
	explicit TestManualFormatLoader(int tag) : _tag(tag) {}
	[[method]] bool recognize_extension(std::string_view extension) const override { return extension == "fman"; }
};

// A renderer that keeps the last scene it was handed, for tests that check what the server submitted.
class FEATHER_TEST_TYPES_API TestRecordingRenderer final : public Renderer {
	FCLASS();

protected:
	void _create_target(RID target, const RenderTargetDesc& desc) override {
		record(std::format("create {} {}x{}", target.id, desc.width, desc.height));
	}
	void _resize_target(RID target, uint32_t width, uint32_t height) override {
		++resize_count();
		record(std::format("resize {} {}x{}", target.id, width, height));
	}
	void _destroy_target(RID target) override { record(std::format("destroy {}", target.id)); }
	void _read_back(RID target, const ReadbackRequest& request) override {
		record(std::format("read {}", target.id));
		request.complete({ .width = 1, .height = 1, .row_pitch = 4, .data = std::vector<std::byte>(4) });
	}

public:
	static std::vector<std::string>& target_log();
	static void record(std::string entry) {
		std::lock_guard lock(last_scene_mutex());
		target_log().push_back(std::move(entry));
	}

	// Data members don't cross DLLs, so the state sits behind a function.
	static std::atomic<size_t>& render_count();
	static std::atomic<size_t>& resize_count();
	static std::mutex& last_scene_mutex();
	static RenderScene& last_scene();

	TestRecordingRenderer() = default;
	void _render_scene(RenderScene capture) override {
		std::lock_guard lock(last_scene_mutex());
		last_scene() = std::move(capture);
		++render_count();
	}
};

// A value type used as an ECS component.
struct FEATHER_TEST_TYPES_API TestHealth {
	FSTRUCT();

	[[get, set]] int32_t hp = 10;

	bool operator==(const TestHealth&) const = default;
};

// Counts how often a world imports it, which is how tests see WorldSim's import order.
class FEATHER_TEST_TYPES_API TestEcsModule : public EcsModule {
	FCLASS(EcsModule);

public:
	// Data members don't cross DLLs, so the state sits behind a function.
	static std::atomic<int>& import_count();

	TestEcsModule() = default;
	TestEcsModule(World world) {
		++import_count();
		world.module<TestEcsModule>();
	}
};

} //namespace feather
