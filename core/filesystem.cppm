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
class FEATHER_CORE_API FileSystem final : public Reflected {
	FCLASS(singleton);

public:
	FileSystem();

	[[nodiscard]] Path localize_path(const Path& path) const;

	[[nodiscard]] bool exists(const Path& path) const;
	[[nodiscard]] bool is_file(const Path& path) const;
	[[nodiscard]] bool is_directory(const Path& path) const;

	std::optional<std::vector<std::byte>> read_bytes(const Path& path) const;
	std::optional<std::string> read_text(const Path& path) const;

	bool write_bytes(const Path& path, std::span<const std::byte> data) const;
	bool write_text(const Path& path, std::string_view text) const;

	std::optional<std::uintmax_t> file_size(const Path& path) const;
	std::optional<std::filesystem::file_time_type> last_write_time(const Path& path) const;

	bool create_directories(const Path& path) const;
	bool copy(const Path& from, const Path& to, bool overwrite = true) const;
	bool rename(const Path& from, const Path& to) const;
	bool remove(const Path& path) const;
	bool remove_all(const Path& path) const;

	// Inverse of localize_path: an absolute path under a scheme root becomes `scheme://rest`, anything else is
	// returned unchanged. Two spellings of one file globalize to the same string, so it works as a cache key.
	Path globalize_path(const Path& path) const;
	// True when `path` resolves (symlinks and `..` included) to somewhere inside the project directory.
	bool is_within_project(const Path& path) const;

	// Direct children of `path`, or every descendant file and directory when `recursive`.
	[[nodiscard]] std::vector<Path> list_directory(const Path& path, bool recursive = false) const;

	[[nodiscard]] static Path get_home();
	[[nodiscard]] static Path get_pref(std::string_view app_name = "Feather");
	[[nodiscard]] static Path get_current_path() { return std::filesystem::current_path(); };
};

} //namespace feather
