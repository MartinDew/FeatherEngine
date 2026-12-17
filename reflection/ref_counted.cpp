module feather.reflection;

import std;

namespace feather {

void RefCounted::reference() noexcept {
	_refs.fetch_add(1, std::memory_order_relaxed);
}

void RefCounted::_destroy_self() noexcept {
	delete this;
}

bool RefCounted::try_reference() noexcept {
	uint32_t count = _refs.load(std::memory_order_relaxed);
	while (count != 0) {
		if (_refs.compare_exchange_weak(count, count + 1, std::memory_order_acquire, std::memory_order_relaxed))
			return true;
	}
	return false;
}

void RefCounted::unreference() noexcept {
	if (_refs.fetch_sub(1, std::memory_order_acq_rel) == 1)
		_destroy_self();
}

} // namespace feather
