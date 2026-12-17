module;

#include <framework/reflection_macros.h>
#include <framework/singleton_helpers.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "engine.gen.h"
#endif

export module feather.core:engine;

import std;
import :engine_settings;

export namespace feather {

// Engine-wide state every module can read. A concrete engine owns the servers and runs the loop.
class FEATHER_CORE_API Engine {
	FCLASS(novtable);

	FDECLARE_SINGLETON(Engine);

	[[method]]
	static void _register_settings();

protected:
	double _current_dt = 0.0;

	Engine();

public:
	// Registered only in editor builds (editor) and non-production builds (demo, dump_db).
	static constexpr Setting<bool> editor_setting { "engine/editor" };
	static constexpr Setting<bool> demo_setting { "engine/demo" };
	static constexpr Setting<bool> dump_db_setting { "engine/dump_db" };

	virtual ~Engine();

	virtual bool run() = 0;

	static bool is_editor();
	static bool is_demo();
	static bool is_dump_db();

	double get_current_delta_time() const;

	static constexpr double simulation_time = 1.0 / 60.0;
};

} //namespace feather
