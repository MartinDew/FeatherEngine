module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "filesystem.gen.h"
#endif

export module feather.core:filesystem;

import std.compat;
import feather.framework;
import feather.reflection;

export namespace feather {

// All disk access goes through here. Paths are UTF-8 and may start with a scheme (res://, user://, engine://),
// which to_disk_path swaps for the real directory. Paths handed back use forward slashes.
class FEATHER_CORE_API FileSystem final : public Reflected, public Singleton<FileSystem> {
	FCLASS();

public:
	FileSystem();

	[[nodiscard]] String to_disk_path(const String& path) const;

	[[method]] [[nodiscard]] bool exists(const String& path) const;
	[[method]] [[nodiscard]] bool is_file(const String& path) const;
	[[method]] [[nodiscard]] bool is_directory(const String& path) const;

	[[method]]
	std::optional<ByteArray> read_bytes(const String& path) const;
	[[method]]
	std::optional<String> read_text(const String& path) const;

	bool write_bytes(const String& path, std::span<const Byte> data) const;
	// Reflected as write_bytes: Variant holds byte arrays as ByteArray.
	[[method(write_bytes)]]
	bool write_byte_array(const String& path, const ByteArray& data) const;
	[[method]]
	bool write_text(const String& path, std::string_view text) const;

	[[method]]
	std::optional<uintmax_t> file_size(const String& path) const;
	// Seconds since the Unix epoch.
	[[method]]
	std::optional<int64_t> last_write_time(const String& path) const;

	[[method]]
	bool create_directories(const String& path) const;
	[[method]]
	bool copy(const String& from, const String& to, bool overwrite = true) const;
	[[method]]
	bool rename(const String& from, const String& to) const;
	// Both are true when nothing is left at `path`, including when nothing was there.
	[[method]]
	bool remove(const String& path) const;
	[[method]]
	bool remove_all(const String& path) const;

	// Inverse of to_disk_path: `scheme://rest` under a scheme root, else the resolved absolute path (unchanged if it
	// can't be resolved). Every spelling of one file maps to the same string, so it works as a cache key.
	String to_engine_path(const String& path) const;
	// True when `path` resolves (symlinks and `..` included) to somewhere inside the project directory.
	bool is_within_project(const String& path) const;

	// Direct children of `path`, or every descendant file and directory when `recursive`.
	[[nodiscard]] std::vector<String> list_directory(const String& path, bool recursive = false) const;

	[[method]] [[nodiscard]] static String get_home();
	// SDL's per-user data directory, created on demand; empty when the platform has none.
	[[method]] [[nodiscard]] static String get_pref(std::string_view organization, std::string_view application);
	[[method]] [[nodiscard]] static String get_current_path();
	// Absolute and lexically normalized disk path; `path` unchanged when it can't be made absolute.
	[[nodiscard]] String get_absolute_path(const String& path) const;

	// The game's user:// directory, named by the project's organization and application name.
	[[nodiscard]] String get_user_data_path() const;
	// The editor's own data, shared by every project and kept apart from any game's user:// directory.
	[[nodiscard]] static String get_editor_data_path();

private:
	struct SchemeRoot {
		std::string_view scheme;
		std::filesystem::path root;
	};

	struct UserRoot {
		String organization;
		String application;
		String path;
	};

	// Canonical roots, most specific first: a project can sit inside the engine directory.
	// Rebuilt only when the project path or the user directory changes.
	mutable std::array<SchemeRoot, 3> _scheme_roots;
	mutable std::optional<std::pair<String, String>> _scheme_roots_key;
	// SDL_GetPrefPath creates the directory on every call, so it is asked again only when a name changes.
	mutable std::optional<UserRoot> _user_root;
	mutable std::mutex _cache_mutex;

	std::array<SchemeRoot, 3> _get_scheme_roots() const;
};

} //namespace feather
