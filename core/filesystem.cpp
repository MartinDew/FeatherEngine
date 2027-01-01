module;

#ifndef _WIN32
#include <pwd.h>
#include <unistd.h>
#endif

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

module feather.core;

import std.compat;

namespace feather {

FileSystem::FileSystem() {}

namespace {

// std::filesystem reads a plain char string in the ANSI code page on Windows, so both ways go through UTF-8.
std::filesystem::path to_std_path(const String& path) {
	return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(path.data()), path.size()));
}

String from_std_path(const std::filesystem::path& path) {
	const std::u8string utf8 = path.generic_u8string();
	return String(reinterpret_cast<const char*>(utf8.data()), utf8.size());
}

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
bool is_under(const std::filesystem::path& path, const std::filesystem::path& root) {
	std::filesystem::path relative = path.lexically_relative(root);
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

String checked_folder_name(const String& name, std::string_view label, std::string_view fallback) {
	if (is_folder_name(name))
		return name;
	std::println(std::cerr, "{} '{}' is not a valid folder name, using '{}'", label, name, fallback);
	return String(fallback);
}

// Absolute, with symlinks and `..` resolved as far as the path exists; empty on failure.
std::filesystem::path resolve(const String& path) {
	std::error_code ec;
	std::filesystem::path absolute = std::filesystem::absolute(to_std_path(path), ec);
	if (ec)
		return {};
	std::filesystem::path resolved = std::filesystem::weakly_canonical(absolute, ec);
	return ec ? std::filesystem::path() : resolved;
}

} //namespace

String FileSystem::to_disk_path(const String& path) const {
	std::string new_path = path.to_std_string();

	if (new_path.starts_with("res://")) {
		replace_scheme(new_path, "res://", ProjectSettings::get()->get_project_path().to_std_string());
	}
	else if (new_path.starts_with("engine://")) {
		// The directory holding the feather executable.
		const char* engine_path = SDL_GetBasePath();
		replace_scheme(
				new_path, "engine://", engine_path ? std::string(engine_path) : get_current_path().to_std_string()
		);
	}
	else if (new_path.starts_with("user://")) {
		replace_scheme(new_path, "user://", get_user_data_path().to_std_string());
	}

	return from_std_path(to_std_path(new_path));
}

bool FileSystem::exists(const String& path) const {
	std::error_code ec;
	return std::filesystem::exists(to_std_path(to_disk_path(path)), ec);
}

bool FileSystem::is_file(const String& path) const {
	std::error_code ec;
	return std::filesystem::is_regular_file(to_std_path(to_disk_path(path)), ec);
}

bool FileSystem::is_directory(const String& path) const {
	std::error_code ec;
	return std::filesystem::is_directory(to_std_path(to_disk_path(path)), ec);
}

std::optional<ByteArray> FileSystem::read_bytes(const String& path) const {
	const std::filesystem::path disk_path = to_std_path(to_disk_path(path));
	std::error_code ec;
	if (!std::filesystem::is_regular_file(disk_path, ec))
		return std::nullopt;

	std::ifstream file(disk_path, std::ios::binary | std::ios::ate);
	if (!file)
		return std::nullopt;

	std::streamsize size = file.tellg();
	if (size < 0)
		return std::nullopt;
	file.seekg(0);

	ByteArray data(size);
	if (size > 0 && !file.read(reinterpret_cast<char*>(data.data_w()), size))
		return std::nullopt;
	return data;
}

std::optional<String> FileSystem::read_text(const String& path) const {
	auto bytes = read_bytes(path);
	if (!bytes)
		return std::nullopt;
	return String(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

bool FileSystem::write_bytes(const String& path, std::span<const std::byte> data) const {
	std::ofstream file(to_std_path(to_disk_path(path)), std::ios::binary | std::ios::trunc);
	if (!file)
		return false;
	file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
	return static_cast<bool>(file);
}

bool FileSystem::write_byte_array(const String& path, const ByteArray& data) const {
	return write_bytes(path, std::span<const Byte>(data.data(), data.size()));
}

bool FileSystem::write_text(const String& path, std::string_view text) const {
	return write_bytes(path, std::as_bytes(std::span(text)));
}

std::optional<uintmax_t> FileSystem::file_size(const String& path) const {
	std::error_code ec;
	auto size = std::filesystem::file_size(to_std_path(to_disk_path(path)), ec);
	if (ec)
		return std::nullopt;
	return size;
}

std::optional<int64_t> FileSystem::last_write_time(const String& path) const {
	std::error_code ec;
	auto time = std::filesystem::last_write_time(to_std_path(to_disk_path(path)), ec);
	if (ec)
		return std::nullopt;
	auto system_time = std::chrono::clock_cast<std::chrono::system_clock>(time);
	return std::chrono::floor<std::chrono::seconds>(system_time).time_since_epoch().count();
}

bool FileSystem::create_directories(const String& path) const {
	std::error_code ec;
	std::filesystem::create_directories(to_std_path(to_disk_path(path)), ec);
	return !ec;
}

bool FileSystem::remove(const String& path) const {
	std::error_code ec;
	std::filesystem::remove(to_std_path(to_disk_path(path)), ec);
	return !ec;
}

bool FileSystem::copy(const String& from, const String& to, bool overwrite) const {
	std::error_code ec;
	auto options = std::filesystem::copy_options::recursive;
	options |= overwrite ? std::filesystem::copy_options::overwrite_existing
						 : std::filesystem::copy_options::skip_existing;
	std::filesystem::copy(to_std_path(to_disk_path(from)), to_std_path(to_disk_path(to)), options, ec);
	return !ec;
}

bool FileSystem::rename(const String& from, const String& to) const {
	std::error_code ec;
	std::filesystem::rename(to_std_path(to_disk_path(from)), to_std_path(to_disk_path(to)), ec);
	return !ec;
}

bool FileSystem::remove_all(const String& path) const {
	std::error_code ec;
	std::filesystem::remove_all(to_std_path(to_disk_path(path)), ec);
	return !ec;
}

String FileSystem::get_user_data_path() const {
	const ProjectSettings& project = *ProjectSettings::get();
	String organization = project.get_organization();
	String application = project.get_application_name();

	std::lock_guard lock(_cache_mutex);
	if (!_user_root || _user_root->organization != organization || _user_root->application != application) {
		// TODO: reject organization "feather" with application "editor": that pair is get_editor_data_path().
		String path = get_pref(
				checked_folder_name(organization, "Organization", "feather"),
				checked_folder_name(application, "Application name", "untitled")
		);
		_user_root = UserRoot { std::move(organization), std::move(application), std::move(path) };
	}
	return _user_root->path;
}

String FileSystem::get_editor_data_path() {
	return get_pref("feather", "editor");
}

std::array<FileSystem::SchemeRoot, 3> FileSystem::_get_scheme_roots() const {
	String user_root = get_user_data_path();
	String project_path = ProjectSettings::get()->get_project_path();

	std::lock_guard lock(_cache_mutex);
	if (_scheme_roots_key != std::pair(project_path, user_root)) {
		auto resolve_root = [](const String& root) { return root.empty() ? std::filesystem::path() : resolve(root); };
		_scheme_roots = {
			SchemeRoot { "res://", resolve_root(project_path) },
			SchemeRoot { "user://", resolve_root(user_root) },
			SchemeRoot { "engine://", resolve_root(to_disk_path("engine://")) },
		};
		_scheme_roots_key = std::pair(std::move(project_path), std::move(user_root));
	}
	return _scheme_roots;
}

String FileSystem::to_engine_path(const String& path) const {
	std::filesystem::path resolved = resolve(to_disk_path(path));
	if (resolved.empty())
		return path;

	for (const auto& [scheme, root] : _get_scheme_roots()) {
		if (root.empty() || !is_under(resolved, root))
			continue;
		const std::filesystem::path relative = resolved.lexically_relative(root);
		return String(scheme) + (relative == "." ? String() : from_std_path(relative));
	}
	return from_std_path(resolved);
}

bool FileSystem::is_within_project(const String& path) const {
	std::filesystem::path resolved = resolve(to_disk_path(path));
	std::filesystem::path root = resolve(ProjectSettings::get()->get_project_path());
	return !resolved.empty() && !root.empty() && is_under(resolved, root);
}

std::vector<String> FileSystem::list_directory(const String& path, bool recursive) const {
	std::vector<String> result;
	std::error_code ec;
	const std::filesystem::path root = to_std_path(to_disk_path(path));

	if (recursive) {
		for (std::filesystem::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
			result.push_back(from_std_path(it->path()));
	}
	else {
		for (std::filesystem::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
			result.push_back(from_std_path(it->path()));
	}
	return result;
}

String FileSystem::get_home() {
	// SDL owns this UTF-8 string.
	const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
#ifndef _WIN32
	// SDL only reads $HOME, which stripped-down environments can lack.
	if (!home) {
		const struct passwd* pw = getpwuid(getuid());
		home = pw ? pw->pw_dir : nullptr;
	}
#endif
	return home ? from_std_path(to_std_path(home)) : get_current_path();
}

String FileSystem::get_current_path() {
	return from_std_path(std::filesystem::current_path());
}

String FileSystem::get_absolute_path(const String& path) const {
	std::error_code ec;
	const std::filesystem::path absolute = std::filesystem::absolute(to_std_path(to_disk_path(path)), ec);
	return ec ? path : from_std_path(absolute.lexically_normal());
}

String FileSystem::get_pref(std::string_view organization, std::string_view application) {
	char* pref = SDL_GetPrefPath(std::string(organization).c_str(), std::string(application).c_str());
	if (!pref)
		return {};
	String result = from_std_path(to_std_path(pref));
	SDL_free(pref);
	return result;
}

} //namespace feather
