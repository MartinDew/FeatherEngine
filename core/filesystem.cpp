module;

#ifndef _WIN32
#include <pwd.h>
#include <unistd.h>
#endif

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#include <framework/singleton_helpers.h>

module feather.core;

import std.compat;

namespace feather {

FSINGLETON_INSTANCE(FileSystem);

FileSystem::FileSystem() {
	FSINGLETON_CONSTRUCT_INSTANCE()
}

namespace {

// Swaps the `scheme` prefix of `path` for `root`, joined by exactly one separator.
void replace_scheme(std::string& path, std::string_view scheme, std::string root) {
	std::string_view rest = std::string_view(path).substr(scheme.size());
	while (rest.starts_with('/') || rest.starts_with('\\'))
		rest.remove_prefix(1);
	if (!root.empty() && root.back() != '/' && root.back() != '\\')
		root += '/';
	path = root + std::string(rest);
}

// Whether `path` is `root` or below it; both must already be canonical.
bool is_under(const Path& path, const Path& root) {
	Path relative = path.lexically_relative(root);
	return !relative.empty() && *relative.begin() != "..";
}

// One path component SDL can create as-is: no separators, reserved characters or dot names.
bool is_folder_name(std::string_view name) {
	if (name.empty() || name == "." || name == "..")
		return false;
	return std::ranges::none_of(name, [](char c) {
		return static_cast<unsigned char>(c) < 0x20 || std::string_view(R"(/\:*?"<>|)").contains(c);
	});
}

std::string checked_folder_name(const std::string& name, std::string_view label, std::string_view fallback) {
	if (is_folder_name(name))
		return name;
	std::println(std::cerr, "{} '{}' is not a valid folder name, using '{}'", label, name, fallback);
	return std::string(fallback);
}

// Absolute, with symlinks and `..` resolved as far as the path exists; empty on failure.
Path resolve(const Path& path) {
	std::error_code ec;
	Path absolute = std::filesystem::absolute(path, ec);
	if (ec)
		return {};
	Path resolved = std::filesystem::weakly_canonical(absolute, ec);
	return ec ? Path() : resolved;
}

} //namespace

Path FileSystem::localize_path(const Path& path) const {
	std::string new_path = path.string();

	if (new_path.starts_with("res://")) {
		replace_scheme(new_path, "res://", ProjectSettings::get()->get_project_path().string());
	}
	else if (new_path.starts_with("engine://")) {
		// The directory holding the feather executable.
		const char* engine_path = SDL_GetBasePath();
		replace_scheme(new_path, "engine://", engine_path ? engine_path : std::filesystem::current_path().string());
	}
	else if (new_path.starts_with("sys://")) {
#ifdef _WIN32
		const char* drive = SDL_getenv("SystemDrive");
		replace_scheme(new_path, "sys://", std::string(drive ? drive : "C:") + "\\");
#else
		replace_scheme(new_path, "sys://", "/");
#endif
	}
	else if (new_path.starts_with("user://")) {
		replace_scheme(new_path, "user://", get_user_data_path().string());
	}
	else if (new_path.starts_with("home://")) {
		replace_scheme(new_path, "home://", get_home().string());
	}

	Path npath(new_path);
	npath.make_preferred();
	return npath;
}

bool FileSystem::exists(const Path& path) const {
	std::error_code ec;
	return std::filesystem::exists(localize_path(path), ec);
}

bool FileSystem::is_file(const Path& path) const {
	std::error_code ec;
	return std::filesystem::is_regular_file(localize_path(path), ec);
}

bool FileSystem::is_directory(const Path& path) const {
	std::error_code ec;
	return std::filesystem::is_directory(localize_path(path), ec);
}

std::optional<ByteArray> FileSystem::read_bytes(const Path& path) const {
	Path localized = localize_path(path);
	std::error_code ec;
	if (!std::filesystem::is_regular_file(localized, ec))
		return std::nullopt;

	std::ifstream file(localized, std::ios::binary | std::ios::ate);
	if (!file)
		return std::nullopt;

	std::streamsize size = file.tellg();
	if (size < 0)
		return std::nullopt;
	file.seekg(0);

	ByteArray data(static_cast<size_t>(size));
	if (size > 0 && !file.read(reinterpret_cast<char*>(data.data()), size))
		return std::nullopt;
	return data;
}

std::optional<std::string> FileSystem::read_text(const Path& path) const {
	auto bytes = read_bytes(path);
	if (!bytes)
		return std::nullopt;
	return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

bool FileSystem::write_bytes(const Path& path, std::span<const std::byte> data) const {
	std::ofstream file(localize_path(path), std::ios::binary | std::ios::trunc);
	if (!file)
		return false;
	file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
	return static_cast<bool>(file);
}

bool FileSystem::write_byte_array(const Path& path, const ByteArray& data) const {
	return write_bytes(path, std::span<const Byte>(data.data(), data.size()));
}

bool FileSystem::write_text(const Path& path, std::string_view text) const {
	return write_bytes(path, std::as_bytes(std::span(text)));
}

std::optional<std::uintmax_t> FileSystem::file_size(const Path& path) const {
	std::error_code ec;
	auto size = std::filesystem::file_size(localize_path(path), ec);
	if (ec)
		return std::nullopt;
	return size;
}

std::optional<std::int64_t> FileSystem::last_write_time(const Path& path) const {
	std::error_code ec;
	auto time = std::filesystem::last_write_time(localize_path(path), ec);
	if (ec)
		return std::nullopt;
	auto system_time = std::chrono::clock_cast<std::chrono::system_clock>(time);
	return std::chrono::floor<std::chrono::seconds>(system_time).time_since_epoch().count();
}

bool FileSystem::create_directories(const Path& path) const {
	std::error_code ec;
	std::filesystem::create_directories(localize_path(path), ec);
	return !ec;
}

bool FileSystem::remove(const Path& path) const {
	std::error_code ec;
	std::filesystem::remove(localize_path(path), ec);
	return !ec;
}

bool FileSystem::copy(const Path& from, const Path& to, bool overwrite) const {
	std::error_code ec;
	auto options = std::filesystem::copy_options::recursive;
	options |= overwrite ? std::filesystem::copy_options::overwrite_existing
						 : std::filesystem::copy_options::skip_existing;
	std::filesystem::copy(localize_path(from), localize_path(to), options, ec);
	return !ec;
}

bool FileSystem::rename(const Path& from, const Path& to) const {
	std::error_code ec;
	std::filesystem::rename(localize_path(from), localize_path(to), ec);
	return !ec;
}

bool FileSystem::remove_all(const Path& path) const {
	std::error_code ec;
	std::filesystem::remove_all(localize_path(path), ec);
	return !ec;
}

Path FileSystem::get_user_data_path() const {
	const ProjectSettings& project = *ProjectSettings::get();
	std::string organization = project.get_organization();
	std::string application = project.get_application_name();

	std::lock_guard lock(_cache_mutex);
	if (!_user_root || _user_root->organization != organization || _user_root->application != application) {
		// TODO: reject organization "feather" with application "editor": that pair is get_editor_data_path().
		Path path = get_pref(
				checked_folder_name(organization, "Organization", "feather"),
				checked_folder_name(application, "Application name", "untitled")
		);
		_user_root = UserRoot { std::move(organization), std::move(application), std::move(path) };
	}
	return _user_root->path;
}

Path FileSystem::get_editor_data_path() {
	return get_pref("feather", "editor");
}

std::array<FileSystem::SchemeRoot, 4> FileSystem::_get_scheme_roots() const {
	Path user_root = get_user_data_path();
	Path project_path = ProjectSettings::get()->get_project_path();

	std::lock_guard lock(_cache_mutex);
	if (_scheme_roots_key != std::pair(project_path, user_root)) {
		auto resolve_root = [](const Path& root) { return root.empty() ? Path() : resolve(root); };
		_scheme_roots = {
			SchemeRoot { "res://", resolve_root(project_path) },
			SchemeRoot { "user://", resolve_root(user_root) },
			SchemeRoot { "engine://", resolve_root(localize_path("engine://")) },
			SchemeRoot { "home://", resolve_root(get_home()) },
		};
		_scheme_roots_key = std::pair(std::move(project_path), std::move(user_root));
	}
	return _scheme_roots;
}

Path FileSystem::globalize_path(const Path& path) const {
	Path resolved = resolve(path);
	if (resolved.empty())
		return path;

	for (const auto& [scheme, root] : _get_scheme_roots()) {
		if (root.empty() || !is_under(resolved, root))
			continue;
		Path relative = resolved.lexically_relative(root);
		return Path(std::string(scheme) + (relative == "." ? std::string() : relative.generic_string()));
	}
	return path;
}

bool FileSystem::is_within_project(const Path& path) const {
	Path resolved = resolve(localize_path(path));
	Path root = resolve(ProjectSettings::get()->get_project_path());
	return !resolved.empty() && !root.empty() && is_under(resolved, root);
}

std::vector<Path> FileSystem::list_directory(const Path& path, bool recursive) const {
	std::vector<Path> result;
	std::error_code ec;
	Path root = localize_path(path);

	if (recursive) {
		for (std::filesystem::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
			result.push_back(it->path());
	}
	else {
		for (std::filesystem::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
			result.push_back(it->path());
	}
	return result;
}

Path FileSystem::get_home() {
	// SDL owns this UTF-8 string.
	const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
#ifndef _WIN32
	// SDL only reads $HOME, which stripped-down environments can lack.
	if (!home) {
		const struct passwd* pw = getpwuid(getuid());
		home = pw ? pw->pw_dir : nullptr;
	}
#endif
	return home ? Path(reinterpret_cast<const char8_t*>(home)) : get_current_path();
}

Path FileSystem::get_pref(std::string_view organization, std::string_view application) {
	char* pref = SDL_GetPrefPath(std::string(organization).c_str(), std::string(application).c_str());
	if (!pref)
		return {};
	Path result(pref);
	SDL_free(pref);
	return result;
}

} //namespace feather
