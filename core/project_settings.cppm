module;

#include <framework/reflection_macros.h>

#include <framework/singleton_helpers.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "project_settings.gen.h"
#endif

export module feather.core:project_settings;

import std;
import feather.framework;
import feather.reflection;
import :engine_settings;

export namespace feather {

class FEATHER_CORE_API ProjectSettings final : public Reflected {
	FCLASS(singleton);

	[[get(public), set(public)]]
	Path _project_path;
	String _project_name;

	[[method]]
	static void _register_settings();

public:
	// Together they name the game's user:// directory, so changing either after release orphans player data.
	static constexpr Setting<String> organization_setting { "application/organization" };
	static constexpr Setting<String> name_setting { "application/name" };
#if EDITOR_BUILD
	static constexpr Setting<bool> create_setting { "application/create" };
	static constexpr Setting<String> new_project_name_setting { "application/new_project_name" };
#endif

	ProjectSettings();
	~ProjectSettings();
	bool init(const Path& project_path);

	inline Path get_project_path() const { return _project_path; }
	// The .fproj file's stem.
	String get_project_name() const;
#if EDITOR_BUILD
	// Read here, not through create_setting: a constexpr member of an exported class can't be linked from the
	// executable.
	bool is_create_requested() const;
#endif
	String get_organization() const;
	// The name setting, else the project name, else "untitled".
	String get_application_name() const;
};

} //namespace feather
