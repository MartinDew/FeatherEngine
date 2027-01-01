module;

#ifdef __SSE2__
#include <xmmintrin.h>
#endif

#if defined(__arm__) || defined(__arm64__) || defined(__aarch64__)
#include <arm_acle.h>
#endif

export module feather.framework:spinlock;

import std;

export {
inline void Pause() {
#if defined(_MSC_VER) || defined(__SSE2__)
	_mm_pause();
#elif defined(__arm__) || defined(__arm64__) || defined(__aarch64__)
	__yield();
#else
	__builtin_ia32_pause();
#endif
}

struct FEATHER_FRAMEWORK_API spinlock {
	std::atomic<bool> lock_ = { 0 };

	// Using snake_case to allow use with std mecanisms
	inline void lock() noexcept {
		for (;;) {
			// Optimistically assume the lock is free on the first try
			if (!lock_.exchange(true, std::memory_order_acquire)) {
				return;
			}
			// Wait for lock to be released without generating cache misses
			while (lock_.load(std::memory_order_relaxed)) {
				// Issue X86 PAUSE or ARM YIELD instruction to reduce contention between
				// hyper-threads
				Pause();
			}
		}
	}

	inline bool try_lock() noexcept {
		// First do a relaxed load to check if lock is free in order to prevent
		// unnecessary cache misses if someone does while(!try_lock())
		return !lock_.load(std::memory_order_relaxed) && !lock_.exchange(true, std::memory_order_acquire);
	}

	inline void unlock() noexcept { lock_.store(false, std::memory_order_release); }

	// True when any thread holds the lock, not only the calling one, so it suits assertions and nothing more.
	inline bool is_locked() const noexcept { return lock_.load(std::memory_order_relaxed); }
};
}
