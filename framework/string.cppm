module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "string.gen.h"
#endif

export module feather.framework:string;

import std.compat;
import :assert;
import :cow_vector;
import :ftype;
import :static_string;

namespace feather {

constexpr char ascii_to_lower(char c) noexcept {
	return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

constexpr char ascii_to_upper(char c) noexcept {
	return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
}

constexpr bool is_ascii_space(char c) noexcept {
	return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

} // namespace feather

export namespace feather {

// A byte string (UTF-8 by convention) in a copy-on-write buffer: copies share the characters and a write clones
// them only while shared. The buffer holds size() chars followed by '\0', or no chars at all while empty.
class FEATHER_FRAMEWORK_API String {
	FSTRUCT(builtin);

public:
	using value_type = char;
	using size_type = size_t;
	using const_iterator = const char*;
	static constexpr size_t npos = std::string_view::npos;

	String() noexcept = default;
	String(const char* str) : String(std::string_view(str)) {}
	String(const char* str, size_t length) : String(std::string_view(str, length)) {}
	String(std::string_view str) { append(str); }
	String(const std::string& str) : String(std::string_view(str)) {}
	String(StaticString str) : String(str.str()) {}
	String(std::nullptr_t) = delete;

	[[method]] [[nodiscard]] size_t get_length() const noexcept { return size(); }
	[[nodiscard]] size_t size() const noexcept { return _chars.empty() ? 0 : _chars.size() - 1; }
	[[method]] [[nodiscard]] bool is_empty() const noexcept { return size() == 0; }
	[[nodiscard]] bool empty() const noexcept { return is_empty(); }
	[[nodiscard]] size_t capacity() const noexcept { return _chars.capacity() == 0 ? 0 : _chars.capacity() - 1; }

	// Never null, and stays valid until this String is next modified.
	[[nodiscard]] const char* c_str() const noexcept { return _chars.empty() ? "" : _chars.data(); }
	[[nodiscard]] const char* data() const noexcept { return c_str(); }
	[[nodiscard]] std::string_view view() const noexcept { return { c_str(), size() }; }
	operator std::string_view() const noexcept { return view(); }
	[[nodiscard]] std::string to_std_string() const { return std::string(view()); }

	// Reads never clone a shared buffer, so there is no mutable operator[]; set() is the write.
	// index == size() reads the terminator, as with std::string.
	char operator[](size_t index) const noexcept { return c_str()[index]; }
	void set(size_t index, char c) {
		fassert(index < size(), "String::set index out of range");
		_chars.set(index, c);
	}

	const_iterator begin() const noexcept { return c_str(); }
	const_iterator end() const noexcept { return c_str() + size(); }

	String& append(std::string_view str) {
		if (str.empty()) {
			return *this;
		}
		// A view of this String's own chars would dangle once the buffer grows, so it is copied first.
		if (std::less_equal<const char*> {}(c_str(), str.data()) && std::less<const char*> {}(str.data(), end())) {
			return append(String(str).view());
		}
		const size_t old_size = size();
		_chars.resize(old_size + str.size() + 1);
		char* chars = _chars.data_w();
		std::memcpy(chars + old_size, str.data(), str.size());
		chars[old_size + str.size()] = '\0';
		return *this;
	}

	String& operator+=(std::string_view str) { return append(str); }
	String& operator+=(char c) {
		push_back(c);
		return *this;
	}

	void push_back(char c) {
		if (_chars.empty()) {
			_chars.reserve(2);
		}
		else {
			_chars.pop_back();
		}
		_chars.push_back(c);
		_chars.push_back('\0');
	}

	void clear() noexcept { _chars = CowVector<char>(); }
	void reserve(size_t new_capacity) { _chars.reserve(new_capacity + 1); }

	void resize(size_t new_size, char fill = '\0') {
		if (new_size == 0) {
			clear();
			return;
		}
		const size_t old_size = size();
		if (new_size == old_size) {
			return;
		}
		_chars.resize(new_size + 1, fill);
		char* chars = _chars.data_w();
		if (new_size > old_size) {
			// The old terminator sits where the first added char goes.
			chars[old_size] = fill;
		}
		chars[new_size] = '\0';
	}

	[[method]] [[nodiscard]] size_t find(std::string_view str, size_t from = 0) const noexcept {
		return view().find(str, from);
	}
	[[method]] [[nodiscard]] size_t rfind(std::string_view str, size_t from = npos) const noexcept {
		return view().rfind(str, from);
	}
	[[method]] [[nodiscard]] bool contains(std::string_view str) const noexcept { return view().contains(str); }
	[[method]] [[nodiscard]] bool starts_with(std::string_view str) const noexcept { return view().starts_with(str); }
	[[method]] [[nodiscard]] bool ends_with(std::string_view str) const noexcept { return view().ends_with(str); }

	// Clamps like std::string_view::substr, except that a start past the end gives an empty String.
	[[method]] [[nodiscard]] String substr(size_t from, size_t count = npos) const {
		return from >= size() ? String() : String(view().substr(from, count));
	}

	// An empty delimiter gives the whole string as the only part.
	[[method]] [[nodiscard]] CowVector<String> split(std::string_view delimiter, bool allow_empty = true) const {
		CowVector<String> parts;
		const std::string_view text = view();
		if (delimiter.empty()) {
			if (allow_empty || !text.empty()) {
				parts.push_back(*this);
			}
			return parts;
		}
		size_t from = 0;
		while (true) {
			const size_t at = text.find(delimiter, from);
			const std::string_view part = text.substr(from, at == npos ? npos : at - from);
			if (allow_empty || !part.empty()) {
				parts.emplace_back(part);
			}
			if (at == npos) {
				return parts;
			}
			from = at + delimiter.size();
		}
	}

	[[method]] [[nodiscard]] static String join(const CowVector<String>& parts, std::string_view separator) {
		size_t total = 0;
		for (const String& part : parts) {
			total += part.size() + separator.size();
		}
		String result;
		result.reserve(total);
		for (size_t i = 0; i < parts.size(); ++i) {
			if (i > 0) {
				result.append(separator);
			}
			result.append(parts[i].view());
		}
		return result;
	}

	[[method]] [[nodiscard]] String strip_edges() const { return lstrip().rstrip(); }

	[[method]] [[nodiscard]] String lstrip() const {
		const std::string_view text = view();
		size_t from = 0;
		while (from < text.size() && is_ascii_space(text[from])) {
			++from;
		}
		return from == 0 ? *this : String(text.substr(from));
	}

	[[method]] [[nodiscard]] String rstrip() const {
		const std::string_view text = view();
		size_t count = text.size();
		while (count > 0 && is_ascii_space(text[count - 1])) {
			--count;
		}
		return count == text.size() ? *this : String(text.substr(0, count));
	}

	// An empty `from` matches nothing, so the result is an unchanged copy.
	[[method]] [[nodiscard]] String replace(std::string_view from, std::string_view to) const {
		const std::string_view text = view();
		if (from.empty() || !text.contains(from)) {
			return *this;
		}
		String result;
		result.reserve(text.size());
		size_t start = 0;
		for (size_t at = text.find(from); at != npos; at = text.find(from, start)) {
			result.append(text.substr(start, at - start));
			result.append(to);
			start = at + from.size();
		}
		result.append(text.substr(start));
		return result;
	}

	[[method]] [[nodiscard]] String to_lower() const { return _map_ascii(ascii_to_lower); }
	[[method]] [[nodiscard]] String to_upper() const { return _map_ascii(ascii_to_upper); }

	// ASCII case-insensitive three-way comparison: negative, zero or positive.
	[[method]] [[nodiscard]] int casecmp_to(std::string_view other) const noexcept {
		const std::string_view text = view();
		const size_t common = std::min(text.size(), other.size());
		for (size_t i = 0; i < common; ++i) {
			const char a = ascii_to_lower(text[i]);
			const char b = ascii_to_lower(other[i]);
			if (a != b) {
				return static_cast<unsigned char>(a) < static_cast<unsigned char>(b) ? -1 : 1;
			}
		}
		return text.size() == other.size() ? 0 : (text.size() < other.size() ? -1 : 1);
	}

	template <class... TArgs>
	[[nodiscard]] static String format(std::format_string<TArgs...> fmt, TArgs&&... args) {
		return String(std::vformat(fmt.get(), std::make_format_args(args...)));
	}

	[[nodiscard]] bool is_shared() const noexcept { return _chars.is_shared(); }
	void swap(String& other) noexcept { _chars.swap(other._chars); }
	inline friend void swap(String& a, String& b) noexcept { a.swap(b); }

	inline friend String operator+(const String& a, std::string_view b) {
		String result;
		result.reserve(a.size() + b.size());
		result.append(a.view());
		result.append(b);
		return result;
	}
	inline friend String operator+(std::string_view a, const String& b) {
		String result;
		result.reserve(a.size() + b.size());
		result.append(a);
		result.append(b.view());
		return result;
	}
	inline friend String operator+(const String& a, const String& b) { return a + b.view(); }
	inline friend String operator+(const String& a, const char* b) { return a + std::string_view(b); }
	inline friend String operator+(const char* a, const String& b) { return std::string_view(a) + b; }

	inline friend std::ostream& operator<<(std::ostream& stream, const String& s) { return stream << s.view(); }
	// Reads one whitespace-delimited word, like std::string; a failed read leaves the String empty.
	inline friend std::istream& operator>>(std::istream& stream, String& s) {
		std::string word;
		stream >> word;
		s = String(word);
		return stream;
	}

	// The String operand is deduced, never converted, so a type convertible to both String and its own comparison
	// (Variant) keeps a single candidate; the other operand is anything that views as characters.
	template <std::same_as<String> S, class T>
		requires std::is_convertible_v<const T&, std::string_view>
	friend bool operator==(const S& a, const T& b) noexcept {
		return a.view() == std::string_view(b);
	}
	template <std::same_as<String> S, class T>
		requires std::is_convertible_v<const T&, std::string_view>
	friend std::strong_ordering operator<=>(const S& a, const T& b) noexcept {
		return a.view() <=> std::string_view(b);
	}

private:
	String _map_ascii(char (*map)(char) noexcept) const {
		String result;
		result._chars = CowVector<char>(_chars.begin(), _chars.end());
		for (char& c : result._chars.span_w()) {
			c = map(c);
		}
		return result;
	}

	CowVector<char> _chars;
};

static_assert(sizeof(String) == sizeof(std::shared_ptr<char>));

} // namespace feather

template <>
struct std::hash<feather::String> {
	inline size_t operator()(const feather::String& s) const noexcept {
		return std::hash<std::string_view> {}(s.view());
	}
};

template <>
struct std::formatter<feather::String, char> : std::formatter<std::string_view> {
	inline auto format(const feather::String& s, std::format_context& ctx) const {
		return std::formatter<std::string_view>::format(s.view(), ctx);
	}
};
