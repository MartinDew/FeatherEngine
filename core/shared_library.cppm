module;

#include <SDL3/SDL_loadso.h>

export module feather.core:shared_library;

import std;
import feather.reflection;

export namespace feather {

class FEATHER_CORE_API SharedLibrary {
	SDL_SharedObject* _handle;

public:
	SharedLibrary();
	~SharedLibrary();
	SharedLibrary(const SharedLibrary&) = delete;
	SharedLibrary& operator=(const SharedLibrary&) = delete;
	SharedLibrary(SharedLibrary&& other) noexcept;
	SharedLibrary& operator=(SharedLibrary&& other) noexcept;

	bool load(const String& path);
	void unload();

	[[nodiscard]] static String get_last_error();

	[[nodiscard]] Callable get_symbol(const char* name) const;
	[[nodiscard]] Callable get_symbol(const String& name) const { return get_symbol(name.c_str()); }
	[[nodiscard]] bool is_loaded() const;

	template <typename Fn>
	[[nodiscard]] Fn get_typed_symbol(const char* name) const {
		if (!_handle)
			return nullptr;
		auto sym = SDL_LoadFunction(_handle, name);
		return reinterpret_cast<Fn>(sym);
	}

	template <typename Fn>
	[[nodiscard]] Fn get_typed_symbol(const String& name) const {
		return get_typed_symbol<Fn>(name.c_str());
	}
};

} // namespace feather
