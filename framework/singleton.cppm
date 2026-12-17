export module feather.framework:singleton;

import :assert;

export namespace feather {

// Owns a singleton's registration for the object's lifetime: declared first in the class, so the slot is
// filled before any other member initializes and cleared after the destructor body has run.
template <typename T>
class SingletonGuard {
public:
	SingletonGuard(T*& slot, T* self) : _slot(slot) {
		fassert(!_slot, "Singleton is already initialized");
		_slot = self;
	}
	~SingletonGuard() { _slot = nullptr; }

	SingletonGuard(const SingletonGuard&) = delete;
	SingletonGuard& operator=(const SingletonGuard&) = delete;

private:
	T*& _slot;
};

} // namespace feather
