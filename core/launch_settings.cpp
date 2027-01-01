module;

module feather.core;

import std;
import args;

namespace feather {

LaunchSettings::LaunchSettings() : _project_path(FileSystem::get_current_path()) {}

LaunchSettings::~LaunchSettings() {}

static String get_setting_help(const SettingInfo& info) {
	std::vector<String> notes;
	if (const String fallback = info.default_value.to_string(); !fallback.empty())
		notes.push_back(String::format("default: {}", fallback));
	if (info.get_allowed_values) {
		String list;
		for (const String& option : info.get_allowed_values()) {
			if (!list.empty())
				list += ", ";
			list += option;
		}
		notes.push_back(String::format("one of: {}", list));
	}

	String text = info.description;
	for (std::size_t i = 0; i < notes.size(); ++i) {
		text += i == 0 ? " (" : "; ";
		text += notes[i];
	}
	return notes.empty() ? text : text + ")";
}

static void print_settings(const EngineSettings& settings) {
	for (const String& name : settings.get_setting_names()) {
		const SettingInfo info = *settings.get_setting_info(name);
		std::println(
				"{} : {} = {} [{}]",
				name,
				Variant::get_type_name(info.get_type()),
				settings.get_setting(name).to_string(),
				EngineSettings::get_source_name(settings.get_setting_source(name))
		);
		std::println("    {}", get_setting_help(info));
	}
}

// argv is in the ANSI code page on Windows; everything read from it is UTF-8 from here on.
static std::string argument_to_utf8(const char* argument) {
#ifdef _WIN32
	const std::u8string utf8 = std::filesystem::path(argument).u8string();
	return std::string(utf8.begin(), utf8.end());
#else
	return argument;
#endif
}

LaunchSettings::ParseResult LaunchSettings::parse(int argc, char* argv[]) {
	EngineSettings& settings = *EngineSettings::get();

	args::ArgumentParser parser { "Feather Engine" };
	args::HelpFlag help { parser, "help", "Display this help menu", { 'h', "help" } };
	args::Positional<std::string> project_path {
		parser, "project path", "The path to the project directory", _project_path.to_std_string()
	};
	args::ValueFlagList<std::string> overrides {
		parser, "key=value", "Set any setting by name; see --list-settings", { "set" }
	};
	args::Flag list_settings {
		parser, "list settings", "Print every setting with its current value", { "list-settings" }
	};

	// ImplicitValueFlag derives from ValueFlag, so toggles and valued flags share one owner.
	std::vector<std::pair<std::string, std::unique_ptr<args::Group>>> groups;
	std::vector<std::pair<std::string, std::unique_ptr<args::ValueFlag<std::string>>>> flags;
	std::vector<std::string> known_long { "help", "set", "list-settings" };
	std::vector<char> known_short { 'h' };
	// A bare toggle must not swallow the next argument (the project path) as its value.
	std::vector<std::string> toggle_long;
	std::vector<char> toggle_short;

	for (const String& name : settings.get_setting_names()) {
		const SettingInfo info = *settings.get_setting_info(name);
		if (info.cli_long.empty())
			continue;

		const std::string category(info.get_category());
		auto group = std::ranges::find(groups, category, &decltype(groups)::value_type::first);
		if (group == groups.end()) {
			const std::string title = (category.empty() ? std::string("general") : category) + " settings";
			groups.emplace_back(category, std::make_unique<args::Group>(parser, title));
			group = std::prev(groups.end());
		}

		std::vector<char> shorts;
		if (info.cli_short)
			shorts.push_back(info.cli_short);
		args::Matcher matcher { shorts, std::vector<std::string> { info.cli_long.to_std_string() } };

		const std::string placeholder(info.get_key());
		std::unique_ptr<args::ValueFlag<std::string>> flag;
		if (info.get_type() == VariantType::BOOL) {
			toggle_long.push_back(info.cli_long.to_std_string());
			if (info.cli_short)
				toggle_short.push_back(info.cli_short);
			flag = std::make_unique<args::ImplicitValueFlag<std::string>>(
					*group->second,
					placeholder,
					get_setting_help(info).to_std_string(),
					std::move(matcher),
					std::string("true"),
					std::string()
			);
		}
		else
			flag = std::make_unique<args::ValueFlag<std::string>>(
					*group->second, placeholder, get_setting_help(info).to_std_string(), std::move(matcher)
			);
		flags.emplace_back(name.to_std_string(), std::move(flag));
		known_long.push_back(info.cli_long.to_std_string());
		if (info.cli_short)
			known_short.push_back(info.cli_short);
	}

	// Flags for settings no one registered (yet) are skipped; one that takes a separate value leaves it behind.
	std::vector<std::string> kept;
	for (int i = 1; i < argc; ++i) {
		const std::string utf8_argument = argument_to_utf8(argv[i]);
		const std::string_view arg = utf8_argument;
		if (arg == "--") {
			for (int rest = i; rest < argc; ++rest)
				kept.push_back(argument_to_utf8(argv[rest]));
			break;
		}
		const bool is_long = arg.starts_with("--");
		const bool is_flag = is_long || (arg.size() > 1 && arg[0] == '-');
		const bool known = !is_flag ||
				(is_long ? std::ranges::contains(known_long, arg.substr(2, arg.find('=') - 2))
						 : std::ranges::contains(known_short, arg[1]));
		if (known) {
			const bool is_toggle = is_long ? std::ranges::contains(toggle_long, arg.substr(2))
										   : arg.size() == 2 && std::ranges::contains(toggle_short, arg[1]);
			kept.emplace_back(is_toggle ? std::string(arg) + (is_long ? "=true" : "true") : std::string(arg));
		}
		else
			std::println(std::cerr, "warning: ignoring unknown flag '{}'", arg);
	}

	parser.ParseArgs(kept);

	switch (parser.GetError()) {
	case args::Error::None:
		break;
	case args::Error::Help:
		std::cout << parser;
		return ParseResult::ExitSuccess;
	default:
		std::println(std::cerr, "error: {}\nSee --help for usage.", parser.GetErrorMsg());
		return ParseResult::ExitFailure;
	}

	_project_path = project_path.Get();

	for (const auto& [name, flag] : flags) {
		if (!*flag)
			continue;
		if (auto applied = settings.set_setting_from_string(name, flag->Get(), SettingSource::CommandLine); !applied) {
			std::println(std::cerr, "error: {}", applied.error());
			return ParseResult::ExitFailure;
		}
	}

	for (const std::string& entry : overrides.Get()) {
		const std::size_t equals = entry.find('=');
		if (equals == std::string::npos) {
			std::println(std::cerr, "error: --set expects key=value, got '{}'", entry);
			return ParseResult::ExitFailure;
		}
		const std::string_view text(entry);
		if (auto applied = settings.set_setting_from_string(
					text.substr(0, equals), text.substr(equals + 1), SettingSource::CommandLine
			);
			!applied)
		{
			std::println(std::cerr, "error: {}", applied.error());
			return ParseResult::ExitFailure;
		}
	}

	if (list_settings) {
		print_settings(settings);
		return ParseResult::ExitSuccess;
	}

	return ParseResult::Ok;
}

const String& LaunchSettings::get_project_path() const {
	return _project_path;
}

} //namespace feather
