module feather.resources;

import std;

namespace feather {

namespace {

#if defined(_WIN32)
constexpr std::string_view platform_name = "windows";
#elif defined(__APPLE__)
constexpr std::string_view platform_name = "macos";
#else
constexpr std::string_view platform_name = "linux";
#endif

#if defined(__aarch64__) || defined(_M_ARM64)
constexpr std::string_view arch_name = "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
constexpr std::string_view arch_name = "x86_64";
#else
constexpr std::string_view arch_name = "x86";
#endif

struct ExtensionDescription {
	String name;
	String entry_point;
	String library;
	ExtensionType type = ExtensionType::Native;
};

std::expected<ExtensionType, String> parse_type(std::string_view text) {
	if (text == "native")
		return ExtensionType::Native;
	if (text == "extension")
		return ExtensionType::Extension;
	return std::unexpected(String::format("unknown type '{}', expected \"native\" or \"extension\"", text));
}

std::expected<ExtensionDescription, String> read_description(const String& path) {
	const auto text = FileSystem::get()->read_text(path);
	if (!text)
		return std::unexpected(String("the file can't be read"));

	const auto entries = TomlSerializer::parse(*text, path.get_file());
	if (!entries)
		return std::unexpected(entries.error());

	const String library_key = String::format("libraries/{}/{}", platform_name, arch_name);
	ExtensionDescription description;
	String type = "native";
	const std::array<std::pair<std::string_view, String*>, 4> fields { {
			{ "extension/name", &description.name },
			{ "extension/entry", &description.entry_point },
			{ "extension/type", &type },
			{ library_key, &description.library },
	} };

	for (const auto& [key, value] : *entries) {
		const auto field =
				std::ranges::find(fields, std::string_view(key), &std::pair<std::string_view, String*>::first);
		if (field == fields.end())
			continue;
		if (value.get_type() != VariantType::STRING)
			return std::unexpected(String::format("'{}' must be a string", key));
		*field->second = value.as<String>().value();
	}

	if (description.name.empty())
		return std::unexpected(String("[extension] has no 'name'"));
	if (description.entry_point.empty())
		return std::unexpected(String("[extension] has no 'entry'"));

	const auto parsed_type = parse_type(type);
	if (!parsed_type)
		return std::unexpected(parsed_type.error());
	description.type = *parsed_type;
	if (description.type == ExtensionType::Extension)
		return std::unexpected(String("C ABI extensions are not supported yet"));

	if (description.library.empty())
		return std::unexpected(String::format("[libraries] has no '{}.{}'", platform_name, arch_name));
	return description;
}

void print_error(const String& path, std::string_view reason) {
	std::println(std::cerr, "ExtensionFormatLoader: Failed to load {}: {}", path, reason);
}

} // namespace

bool ExtensionFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "fextension";
}

Ref<Resource> ExtensionFormatLoader::instantiate(const String& path) {
	const auto description = read_description(path);
	if (!description) {
		print_error(path, description.error());
		return nullptr;
	}

	// Absolute: a bare file name would make the system search its own library directories.
	const String library_path =
			FileSystem::get()->get_absolute_path(path.get_base_dir().path_join(description->library));
	SharedLibrary library;
	if (!library.load(library_path)) {
		print_error(path, String::format("can't open library {}: {}", library_path, SharedLibrary::get_last_error()));
		return nullptr;
	}
	if (!library.get_symbol(description->entry_point).is_valid()) {
		print_error(path, String::format("entry function '{}' not found", description->entry_point));
		return nullptr;
	}

	auto extension = make_ref<Extension>(description->name, description->entry_point, description->type);
	extension->_library_handle = std::move(library);
	extension->set_path(path);
	return extension;
}

void ExtensionFormatLoader::load(const Ref<Resource>& resource, const String& path) {
	auto extension = resource.ref_cast<Extension>();
	extension->_library_handle->get_symbol(extension->get_entry_point()).call();
	std::println(std::cout, "ExtensionFormatLoader: Loaded extension '{}' from {}", extension->get_name(), path);
}

} // namespace feather
