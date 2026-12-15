module feather.core;

import std;

namespace feather {

namespace {

using ParsedFile = std::expected<std::vector<TomlSerializer::Entry>, String>;

// A missing file is an empty one: nothing was configured yet.
ParsedFile parse_file(const Path& path) {
	const FileSystem& fs = *FileSystem::get();
	if (!fs.exists(path))
		return std::vector<TomlSerializer::Entry> {};

	auto text = fs.read_text(path);
	if (!text)
		return std::unexpected(std::format("can't read {}", path.string()));
	return TomlSerializer::parse(*text, path.string());
}

} // namespace

void SettingsLoader::_load(std::span<File> files) {
	// Fixed size, and every job is waited on below, so jobs may write their slot by reference.
	std::vector<ParsedFile> results(files.size());
	std::vector<Job> jobs;
	for (std::size_t i = 0; i < files.size(); ++i) {
		jobs.push_back(
				JobScheduler::get()->schedule(
						Callable(std::function<Variant()>([path = files[i].path, &result = results[i]] {
							result = parse_file(path);
							return Variant {};
						}))
				)
		);
	}

	EngineSettings& settings = *EngineSettings::get();
	for (std::size_t i = 0; i < files.size(); ++i) {
		File& file = files[i];
		jobs[i].wait();

		if (!results[i]) {
			std::println(std::cerr, "warning: ignoring settings file: {}", results[i].error());
			continue;
		}
		file.loaded = true;
		file.entries = std::move(*results[i]);

		for (const auto& [name, value] : file.entries) {
			const auto info = settings.get_setting_info(name);
			if (info && info->user_scope && file.scope && info->user_scope != file.scope) {
				std::println(
						std::cerr, "warning: {}: '{}' belongs in the other user settings file", file.path.string(), name
				);
				continue;
			}
			if (auto applied = settings.set_setting(name, value, file.source); !applied)
				std::println(std::cerr, "warning: {}: {}", file.path.string(), applied.error());
		}
	}
}

void SettingsLoader::load_project() {
	const String name = ProjectSettings::get()->get_project_name();
	if (name.empty())
		return;

	_project_files = { File { Path(std::format("res://{}.fproj", name)), SettingSource::Project, std::nullopt } };
	_load(_project_files);
}

void SettingsLoader::load_user() {
	_user_files = {
		File { Path("user://machine.fsettings"), SettingSource::User, SettingScope::Machine },
		File { Path("user://roaming.fsettings"), SettingSource::User, SettingScope::Roaming },
	};
	_load(_user_files);
}

std::vector<TomlSerializer::Entry> SettingsLoader::_get_values_to_save(const File& file) {
	const EngineSettings& settings = *EngineSettings::get();
	auto values = settings.get_layer_values(file.source, file.scope);
	for (const auto& entry : file.entries) {
		if (!settings.has_setting(entry.first))
			values.push_back(entry);
	}
	return values;
}

void SettingsLoader::_save(const File& file) {
	// A file that failed to parse is never saved over, so the author's text isn't lost to a typo.
	if (!file.loaded)
		return;

	const auto values = _get_values_to_save(file);
	if (values.empty() && !FileSystem::get()->exists(file.path))
		return;
	write_file(file.path, values);
}

void SettingsLoader::save_user() const {
	for (const File& file : _user_files)
		_save(file);
}

#if EDITOR_BUILD
bool SettingsLoader::create_project() const {
	const Path path(std::format("res://{}.fproj", ProjectSettings::get()->get_project_name()));
	if (FileSystem::get()->exists(path)) {
		std::println(std::cerr, "warning: {} already exists, not creating the project", path.string());
		return false;
	}
	return write_file(path, EngineSettings::get()->get_layer_values(SettingSource::Project));
}
#endif

void SettingsLoader::save_project() const {
	for (const File& file : _project_files)
		_save(file);
}

bool SettingsLoader::write_file(const Path& path, std::span<const TomlSerializer::Entry> values) {
	auto text = TomlSerializer::serialize(values);
	if (!text) {
		std::println(std::cerr, "warning: not saving {}: {}", path.string(), text.error());
		return false;
	}

	const FileSystem& fs = *FileSystem::get();
	if (fs.read_text(path) == *text)
		return true;

	// Written beside the file and renamed over it, so a crash mid-write leaves the old file whole.
	Path temporary = path;
	temporary += ".tmp";
	if (fs.write_text(temporary, *text) && fs.rename(temporary, path))
		return true;

	fs.remove(temporary);
	std::println(std::cerr, "warning: couldn't save {}", path.string());
	return false;
}

} // namespace feather
