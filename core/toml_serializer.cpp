module;

#define TOML_EXCEPTIONS 0
#include <toml++/toml.hpp>

module feather.core;

import std;

namespace feather {

namespace {

String to_text(auto&& streamable) {
	std::ostringstream text;
	text << streamable;
	return text.str();
}

std::expected<Variant, String> to_variant(const toml::node& node) {
	switch (node.type()) {
	case toml::node_type::boolean:
		return Variant(node.as_boolean()->get());
	case toml::node_type::integer:
		return Variant(static_cast<int64_t>(node.as_integer()->get()));
	case toml::node_type::floating_point:
		return Variant(static_cast<real_t>(node.as_floating_point()->get()));
	case toml::node_type::string:
		return Variant(String(node.as_string()->get()));
	case toml::node_type::date:
		return Variant(to_text(node.as_date()->get()));
	case toml::node_type::time:
		return Variant(to_text(node.as_time()->get()));
	case toml::node_type::date_time:
		return Variant(to_text(node.as_date_time()->get()));
	case toml::node_type::array: {
		VariantArray array;
		for (const toml::node& element : *node.as_array()) {
			auto value = to_variant(element);
			if (!value)
				return value;
			array.push_back(std::move(*value));
		}
		return Variant(std::move(array));
	}
	default:
		return std::unexpected("tables inside arrays can't be held as Variants");
	}
}

std::expected<void, String> flatten(
		const toml::table& table,
		const String& prefix,
		std::vector<TomlSerializer::Entry>& out
) {
	for (const auto& [key, node] : table) {
		String name = prefix;
		if (!name.empty())
			name += '/';
		name += key.str();
		if (const toml::table* child = node.as_table()) {
			if (auto done = flatten(*child, name, out); !done)
				return done;
			continue;
		}
		auto value = to_variant(node);
		if (!value)
			return std::unexpected(std::format("'{}': {}", name, value.error()));
		out.emplace_back(std::move(name), std::move(*value));
	}
	return {};
}

// The shortest text that reads back as the same real_t, so a float 0.1 isn't saved as 0.10000000149.
double to_double(real_t value) {
	if constexpr (sizeof(real_t) < sizeof(double)) {
		const std::string text = std::format("{}", value);
		double result = value;
		std::from_chars(text.data(), text.data() + text.size(), result);
		return result;
	}
	else
		return value;
}

// Appends the TOML value for `value` to `out`: a scalar, or a toml::array for vectors and arrays.
std::expected<void, String> append_toml(const Variant& value, toml::array& out) {
	const auto append_floats = [&out](std::initializer_list<real_t> components) {
		toml::array array;
		for (real_t component : components)
			array.push_back(to_double(component));
		out.push_back(std::move(array));
	};

	switch (value.get_type()) {
	case VariantType::BOOL:
		out.push_back(value.as<bool>().value());
		break;
	case VariantType::INT:
		out.push_back(value.as<int64_t>().value());
		break;
	case VariantType::FLOAT:
		out.push_back(to_double(value.as<real_t>().value()));
		break;
	case VariantType::STRING:
		out.push_back(value.as<String>().value().view());
		break;
	case VariantType::PATH:
		out.push_back(String(value.as<Path>().value().generic_string()).view());
		break;
	case VariantType::VECTOR2: {
		const Vector2 v = value.as<Vector2>().value();
		append_floats({ v.x, v.y });
		break;
	}
	case VariantType::VECTOR3: {
		const Vector3 v = value.as<Vector3>().value();
		append_floats({ v.x, v.y, v.z });
		break;
	}
	case VariantType::VECTOR4: {
		const Vector4 v = value.as<Vector4>().value();
		append_floats({ v.x, v.y, v.z, v.w });
		break;
	}
	case VariantType::COLOR: {
		const Color c = value.as<Color>().value();
		append_floats({ c.r, c.g, c.b, c.a });
		break;
	}
	case VariantType::QUATERNION: {
		const Quaternion q = value.as<Quaternion>().value();
		append_floats({ q.x, q.y, q.z, q.w });
		break;
	}
	case VariantType::ARRAY: {
		const auto elements = value.as<VariantArray>().value();
		toml::array array;
		for (const Variant& element : elements) {
			if (auto done = append_toml(element, array); !done)
				return done;
		}
		out.push_back(std::move(array));
		break;
	}
	default:
		return std::unexpected(
				std::format("{} values can't be written as TOML", Variant::get_type_name(value.get_type()))
		);
	}
	return {};
}

} // namespace

std::expected<std::vector<TomlSerializer::Entry>, String> TomlSerializer::parse(
		std::string_view text,
		std::string_view source_name
) {
	toml::parse_result result = toml::parse(text, source_name);
	if (!result) {
		const toml::parse_error& error = result.error();
		return std::unexpected(
				std::format(
						"{}:{}:{}: {}",
						source_name,
						error.source().begin.line,
						error.source().begin.column,
						error.description()
				)
		);
	}

	std::vector<Entry> entries;
	if (auto done = flatten(result.table(), {}, entries); !done)
		return std::unexpected(std::format("{}: {}", source_name, done.error()));
	return entries;
}

std::expected<String, String> TomlSerializer::serialize(std::span<const Entry> entries) {
	toml::table root;
	for (const auto& [name, value] : entries) {
		toml::table* table = &root;
		std::string_view rest = name;
		for (std::size_t slash; (slash = rest.find('/')) != std::string_view::npos; rest.remove_prefix(slash + 1)) {
			const std::string_view segment = rest.substr(0, slash);
			if (segment.empty())
				return std::unexpected(std::format("'{}' has an empty path segment", name));
			auto it = table->find(segment);
			if (it == table->end())
				it = table->emplace<toml::table>(segment).first;
			table = it->second.as_table();
			if (!table)
				return std::unexpected(std::format("'{}': '{}' is already a value, not a table", name, segment));
		}
		if (rest.empty())
			return std::unexpected(std::format("'{}' has an empty path segment", name));
		if (table->contains(rest))
			return std::unexpected(std::format("'{}' is written twice or is also a table", name));

		toml::array converted;
		if (auto done = append_toml(value, converted); !done)
			return std::unexpected(std::format("'{}': {}", name, done.error()));
		table->insert(rest, converted.front());
	}

	// Flat output with double-quoted strings: no indentation or literal strings.
	toml::toml_formatter formatter { root,
									 toml::toml_formatter::default_flags &
											 ~(toml::format_flags::indentation |
											   toml::format_flags::allow_literal_strings) };
	String result = to_text(formatter);
	if (!result.empty() && result.view().back() != '\n')
		result += '\n';
	return result;
}

TomlBuilder& TomlBuilder::add_entry(const String& key, const Variant& value) {
	_entries.emplace_back(key, value);
	return *this;
}

String TomlBuilder::build() const {
	TomlSerializer serializer;
	auto result = serializer.serialize(_entries);
	// fassert compiles out in release, so the failure path still returns.
	fassert(result.has_value(), "Failed to build TOML from the added entries");
	return result.value_or(String());
}

} // namespace feather
