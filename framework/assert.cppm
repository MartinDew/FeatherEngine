export module feather.framework:assert;

import std;

export {
inline void fassert(
		bool condition,
		std::string_view message,
		std::source_location loc = std::source_location::current()
) {
#if BETA
	if (!condition) {
		std::println(std::cerr, "Assertion failed ({}:{}) : {}", loc.file_name(), loc.line(), message);
		std::terminate();
	}
#endif
}

inline void fassert(bool condition, std::source_location loc = std::source_location::current()) {
#if BETA
	if (!condition) {
		std::println(std::cerr, "Assertion failed ({}:{})", loc.file_name(), loc.line());
		std::terminate();
	}
#endif
}
}
