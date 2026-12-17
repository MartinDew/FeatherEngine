#pragma once

#include <concepts>
#include <type_traits>

namespace feather {

template <typename T>
concept is_singleton_v =
		requires {
			// Check for static get() method returning T* or T&
			{ T::get() } -> std::convertible_to<T*>;
		} &&
		// Ensure it cannot be copied (Singleton 101)
		!std::is_copy_constructible_v<T> && !std::is_copy_assignable_v<T>;

} // namespace feather

// The guard member holds the registration in _instance for the object's lifetime; get() is defined beside
// _instance (FSINGLETON_INSTANCE or generated code) so the data stays in the owning module.
#define FDECLARE_SINGLETON(_type)                                                                                      \
	static _type* _instance;                                                                                           \
	SingletonGuard<_type> _singleton_guard { _instance, this };                                                        \
                                                                                                                       \
public:                                                                                                                \
	_type(const _type&) = delete;                                                                                      \
	_type& operator=(const _type&) = delete;                                                                           \
	static _type* get();                                                                                               \
                                                                                                                       \
private:

#define FSINGLETON_INSTANCE(_name)                                                                                     \
	_name* _name::_instance = nullptr;                                                                                 \
	_name* _name::get() {                                                                                              \
		fassert(_instance, "Singleton " #_name " not instantiated but an attempt to get was made");                    \
		return _instance;                                                                                              \
	}
