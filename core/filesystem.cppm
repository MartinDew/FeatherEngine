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
// which localize_path swaps for the real directory; every disk operation localizes first.
class FEATHER_CORE_API FileSystem final : public Reflected {
	FCLASS(singleton);

public:
	FileSystem();

	[[nodiscard]] Path localize_path(const Path& path) const;

	[[method]] [[nodiscard]] bool exists(const Path& path) const;
	[[method]] [[nodiscard]] bool is_file(const Path& path) const;
	[[method]] [[nodiscard]] bool is_directory(const Path& path) const;

	[[method]]
	std::optional<ByteArray> read_bytes(const Path& path) const;
	[[method]]
	std::optional<std::string> read_text(const Path& path) const;

	bool write_bytes(const Path& path, std::span<const Byte> data) const;
	// Reflected as write_bytes: Variant holds byte arrays as ByteArray.
	[[method(write_bytes)]]
	bool write_byte_array(const Path& path, const ByteArray& data) const;
	[[method]]
	bool write_text(const Path& path, std::string_view text) const;

	[[method]]
	std::optional<std::uintmax_t> file_size(const Path& path) const;
	// Seconds since the Unix epoch.
	[[method]]
	std::optional<std::int64_t> last_write_time(const Path& path) const;

	[[method]]
	bool create_directories(const Path& path) const;
	[[method]]
	bool copy(const Path& from, const Path& to, bool overwrite = true) const;
	[[method]]
	bool rename(const Path& from, const Path& to) const;
	// Both are true when nothing is left at `path`, including when nothing was there.
	[[method]]
	bool remove(const Path& path) const;
	[[method]]
	bool remove_all(const Path& path) const;

	// Inverse of localize_path: a path (relative ones against the working directory) under a scheme root becomes
	// `scheme://rest`, anything else is returned unchanged. Two spellings of one file under a root globalize alike.
	Path globalize_path(const Path& path) const;
	// True when `path` resolves (symlinks and `..` included) to somewhere inside the project directory.
	bool is_within_project(const Path& path) const;

	// Direct children of `path`, or every descendant file and directory when `recursive`.
	[[nodiscard]] std::vector<Path> list_directory(const Path& path, bool recursive = false) const;

	[[method]] [[nodiscard]] static Path get_home();
	[[method]] [[nodiscard]] static Path get_pref(std::string_view app_name = "Feather");
	[[method]] [[nodiscard]] static Path get_current_path() { return std::filesystem::current_path(); }

private:
	struct SchemeRoot {
		std::string_view scheme;
		Path root;
	};

	// Canonical roots, most specific first: the project and user directories commonly sit under home.
	// Resolved once, and again only when the project path changes.
	mutable std::array<SchemeRoot, 4> _scheme_roots;
	mutable std::optional<Path> _scheme_roots_project;
	// SDL_GetPrefPath creates the directory on every call, so it is asked once.
	mutable std::optional<Path> _user_root;
	mutable std::mutex _cache_mutex;

	const Path& _get_user_root() const;
	std::array<SchemeRoot, 4> _get_scheme_roots() const;
};

} //namespace feather
