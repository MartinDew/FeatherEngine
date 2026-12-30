module;

#include <SDL3/SDL_loadso.h>

module feather.core;

import std;

namespace feather {

SharedLibrary::SharedLibrary() : _handle(nullptr) {}

SharedLibrary::~SharedLibrary() {
	unload();
}

SharedLibrary::SharedLibrary(SharedLibrary&& other) noexcept : _handle(std::exchange(other._handle, nullptr)) {}

SharedLibrary& SharedLibrary::operator=(SharedLibrary&& other) noexcept {
	if (this != &other) {
		unload();
		_handle = std::exchange(other._handle, nullptr);
	}
	return *this;
}

bool SharedLibrary::load(const String& path) {
	unload();

#ifdef _WIN32
	// LoadLibrary only takes backslashes in a full path.
	_handle = SDL_LoadObject(path.replace("/", "\\").c_str());
#else
	_handle = SDL_LoadObject(path.c_str());
#endif

	return _handle != nullptr;
}

String SharedLibrary::get_last_error() {
	const char* err = SDL_GetError();
	return err ? err : "";
}

void SharedLibrary::unload() {
	if (!_handle) {
		return;
	}

	SDL_UnloadObject(_handle);
	_handle = nullptr;
}

Callable SharedLibrary::get_symbol(const char* name) const {
	if (!_handle) {
		return {};
	}

	auto sym = SDL_LoadFunction(_handle, name);
	if (!sym) {
		return {};
	}

	void (*sym_cpp)() = reinterpret_cast<void (*)()>(sym);
	return Callable(sym_cpp);
}

bool SharedLibrary::is_loaded() const {
	return _handle != nullptr;
}

} // namespace feather
