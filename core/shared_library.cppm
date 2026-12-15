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

	bool load(const String& path);
	void unload();

	[[nodiscard]] static String get_last_error();

	[[nodiscard]] Callable get_symbol(const String& name) const;
	[[nodiscard]] bool is_loaded() const;

	template <typename Fn>
	[[nodiscard]] Fn get_typed_symbol(const String& name) const {
		if (!_handle)
			return nullptr;
		auto sym = SDL_LoadFunction(_handle, name.c_str());
		return reinterpret_cast<Fn>(sym);
	}
};

} // namespace feather
