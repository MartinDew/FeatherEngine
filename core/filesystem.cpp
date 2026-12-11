module;

#if defined(_WIN32) || defined(_WIN64)
#include <shlobj.h>
#elif defined(__APPLE__) || defined(__linux__)
#include <pwd.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include <SDL3/SDL_filesystem.h>

#include <framework/singleton_helpers.h>

module feather.core;

import std.compat;

namespace feather {

FSINGLETON_INSTANCE(Filesystem);

Filesystem::Filesystem() {
	FSINGLETON_CONSTRUCT_INSTANCE()
}

// Swaps the `scheme` prefix of `path` for `root`, joined by exactly one separator.
static void replace_scheme(std::string& path, std::string_view scheme, std::string root) {
	std::string_view rest = std::string_view(path).substr(scheme.size());
	while (rest.starts_with('/') || rest.starts_with('\\'))
		rest.remove_prefix(1);
	if (!root.empty() && root.back() != '/' && root.back() != '\\')
		root += '/';
	path = root + std::string(rest);
}

Path Filesystem::localize_path(const Path& path) const {
	std::string new_path = path.string();

	if (new_path.starts_with("res://")) {
		replace_scheme(new_path, "res://", ProjectSettings::get()->get_project_path().string());
	}
	else if (new_path.starts_with("engine://")) {
		// The directory holding the feather executable.
		const char* engine_path = SDL_GetBasePath();
		replace_scheme(new_path, "engine://", engine_path ? engine_path : FileSystem::current_path().string());
	}
	else if (new_path.starts_with("sys://")) {
#if defined(_WIN32) || defined(_WIN64)
		char sys_root[MAX_PATH];
		GetSystemWindowsDirectoryA(sys_root, MAX_PATH);
		replace_scheme(new_path, "sys://", std::string(1, sys_root[0]) + ":\\");
#else
		replace_scheme(new_path, "sys://", "/");
#endif
	}
	else if (new_path.starts_with("user://")) {
		replace_scheme(new_path, "user://", get_pref().string());
	}
	else if (new_path.starts_with("home://")) {
		replace_scheme(new_path, "home://", get_home().string());
	}

	Path npath(new_path);
	npath.make_preferred();
	return npath;
}

bool Filesystem::exists(const Path& path) const {
	std::error_code ec;
	return FileSystem::exists(localize_path(path), ec);
}

bool Filesystem::is_file(const Path& path) const {
	std::error_code ec;
	return FileSystem::is_regular_file(localize_path(path), ec);
}

bool Filesystem::is_directory(const Path& path) const {
	std::error_code ec;
	return FileSystem::is_directory(localize_path(path), ec);
}

std::optional<std::vector<std::byte>> Filesystem::read_bytes(const Path& path) const {
	std::ifstream file(localize_path(path), std::ios::binary | std::ios::ate);
	if (!file)
		return std::nullopt;

	std::streamsize size = file.tellg();
	if (size < 0)
		return std::nullopt;
	file.seekg(0);

	std::vector<std::byte> data(static_cast<size_t>(size));
	if (size > 0 && !file.read(reinterpret_cast<char*>(data.data()), size))
		return std::nullopt;
	return data;
}

std::optional<std::string> Filesystem::read_text(const Path& path) const {
	auto bytes = read_bytes(path);
	if (!bytes)
		return std::nullopt;
	return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

bool Filesystem::write_bytes(const Path& path, std::span<const std::byte> data) const {
	std::ofstream file(localize_path(path), std::ios::binary | std::ios::trunc);
	if (!file)
		return false;
	file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
	return static_cast<bool>(file);
}

bool Filesystem::write_text(const Path& path, std::string_view text) const {
	return write_bytes(path, std::as_bytes(std::span(text)));
}

bool Filesystem::create_directories(const Path& path) const {
	std::error_code ec;
	FileSystem::create_directories(localize_path(path), ec);
	return !ec;
}

bool Filesystem::remove(const Path& path) const {
	std::error_code ec;
	return FileSystem::remove(localize_path(path), ec);
}

std::vector<Path> Filesystem::list_directory(const Path& path, bool recursive) const {
	std::vector<Path> result;
	std::error_code ec;
	Path root = localize_path(path);

	if (recursive) {
		for (FileSystem::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
			result.push_back(it->path());
	}
	else {
		for (FileSystem::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
			result.push_back(it->path());
	}
	return result;
}

Path Filesystem::get_home() {
#if defined(_WIN32) || defined(_WIN64)
	char home[MAX_PATH];
	return SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_PROFILE, NULL, 0, home)) ? Path(home) : Path("C:\\Users");
#else
	const char* home = std::getenv("HOME");
	if (!home) {
		const struct passwd* pw = getpwuid(getuid());
		home = pw ? pw->pw_dir : nullptr;
	}
	return home ? Path(home) : FileSystem::current_path();
#endif
}

// SDL creates the per-user directory on demand; an empty Path means the platform has none.
Path Filesystem::get_pref(std::string_view app_name) {
	char* pref = SDL_GetPrefPath("feather", std::string(app_name).c_str());
	if (!pref)
		return {};
	Path result(pref);
	SDL_free(pref);
	return result;
}

} //namespace feather
