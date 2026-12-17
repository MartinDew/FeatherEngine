module;

#include <format>

export module feather.framework:singleton;

import std;
import :assert;

export namespace feather {

// CRTP base for engine services: the owner constructs the one instance, everything else reaches it through T::get().
template <class T>
class Singleton {
	static inline T* _instance = nullptr;

protected:
	Singleton() {
		fassert(!_instance, "Singleton is already initialized");
		_instance = static_cast<T*>(this);
	}
	~Singleton() {
		if (_instance == static_cast<T*>(this)) {
			_instance = nullptr;
		}
	}

public:
	Singleton(const Singleton&) = delete;
	Singleton& operator=(const Singleton&) = delete;

	static T* get() {
		fassert(_instance, "Singleton not instantiated but an attempt to get was made");
		return _instance;
	}
};

} // namespace feather
