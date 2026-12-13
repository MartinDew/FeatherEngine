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
	std::string _project_name;

	[[method]]
	static void _register_settings();

public:
	// Together they name the game's user:// directory, so changing either after release orphans player data.
	static constexpr Setting<std::string> organization_setting { "application/organization" };
	static constexpr Setting<std::string> name_setting { "application/name" };

	ProjectSettings();
	bool init(const Path& project_path);

	inline Path get_project_path() const { return _project_path; }
	// The .fproj file's stem.
	std::string get_project_name() const;
	std::string get_organization() const;
	// The name setting, else the project name, else "untitled".
	std::string get_application_name() const;
};

} //namespace feather
