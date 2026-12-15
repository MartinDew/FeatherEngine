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

void SettingsLoader::save_user() const {
	const FileSystem& fs = *FileSystem::get();
	const EngineSettings& settings = *EngineSettings::get();
	for (const File& file : _user_files) {
		if (!file.loaded)
			continue;

		auto values = settings.get_layer_values(file.source, file.scope);
		for (const auto& entry : file.entries) {
			if (!settings.has_setting(entry.first))
				values.push_back(entry);
		}

		const std::optional<String> current = fs.read_text(file.path);
		if (values.empty() && !current)
			continue;

		auto text = TomlSerializer::serialize(values);
		if (!text) {
			std::println(std::cerr, "warning: not saving {}: {}", file.path.string(), text.error());
			continue;
		}
		if (current == *text)
			continue;

		// Written beside the file and renamed over it, so a crash mid-write leaves the old file whole.
		Path temporary = file.path;
		temporary += ".tmp";
		if (!fs.write_text(temporary, *text) || !fs.rename(temporary, file.path)) {
			fs.remove(temporary);
			std::println(std::cerr, "warning: couldn't save {}", file.path.string());
		}
	}
}

} // namespace feather
