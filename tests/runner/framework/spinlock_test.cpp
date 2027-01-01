#include <gtest/gtest.h>

import std;
import feather.test_types;

TEST(Framework_Spinlock, LockAndUnlock) {
	spinlock lock;
	lock.lock();
	EXPECT_TRUE(lock.lock_.load());
	lock.unlock();
	EXPECT_FALSE(lock.lock_.load());
}

TEST(Framework_Spinlock, TryLockFailsWhileHeld) {
	spinlock lock;
	EXPECT_TRUE(lock.try_lock());
	EXPECT_FALSE(lock.try_lock());
	lock.unlock();
	EXPECT_TRUE(lock.try_lock());
	lock.unlock();
}

TEST(Framework_Spinlock, ReportsWhetherItIsLocked) {
	spinlock lock;
	EXPECT_FALSE(lock.is_locked());
	lock.lock();
	EXPECT_TRUE(lock.is_locked());
	lock.unlock();
	EXPECT_FALSE(lock.is_locked());
}

TEST(Framework_Spinlock, WorksWithStdLockGuard) {
	spinlock lock;
	{
		std::lock_guard guard { lock };
		EXPECT_FALSE(lock.try_lock());
	}
	EXPECT_TRUE(lock.try_lock());
	lock.unlock();
}

TEST(Framework_Spinlock, ProtectsACounterAcrossThreads) {
	spinlock lock;
	int64_t counter = 0;
	constexpr int thread_count = 4;
	constexpr int iterations = 20000;
	std::vector<std::thread> threads;
	for (int t = 0; t < thread_count; ++t) {
		threads.emplace_back([&] {
			for (int i = 0; i < iterations; ++i) {
				std::lock_guard guard { lock };
				++counter;
			}
		});
	}
	for (auto& thread : threads) {
		thread.join();
	}
	EXPECT_EQ(counter, int64_t { thread_count } * iterations);
}
