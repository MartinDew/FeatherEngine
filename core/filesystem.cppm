module;

#include <framework/reflection_macros.h>

#include <framework/singleton_helpers.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "filesystem.gen.h"
#endif

export module feather.core:filesystem;

import std;
import feather.framework;
import feather.reflection;

export namespace feather {

// All disk access goes through here. Paths may start with a scheme (res://, engine://, sys://, home://, user://),
// which localize_path swaps for the real directory; every other operation localizes first.
class FEATHER_CORE_API Filesystem final : public Reflected {
	FCLASS(singleton);

public:
	Filesystem();

	[[nodiscard]] Path localize_path(const Path& path) const;

	[[nodiscard]] bool exists(const Path& path) const;
	[[nodiscard]] bool is_file(const Path& path) const;
	[[nodiscard]] bool is_directory(const Path& path) const;

	std::optional<std::vector<std::byte>> read_bytes(const Path& path) const;
	std::optional<std::string> read_text(const Path& path) const;

	bool write_bytes(const Path& path, std::span<const std::byte> data) const;
	bool write_text(const Path& path, std::string_view text) const;

	bool create_directories(const Path& path) const;
	bool remove(const Path& path) const;

	// Direct children of `path`, or every descendant file and directory when `recursive`.
	[[nodiscard]] std::vector<Path> list_directory(const Path& path, bool recursive = false) const;

	[[nodiscard]] static Path get_home();
	[[nodiscard]] static Path get_pref(std::string_view app_name = "Feather");
};

} //namespace feather
