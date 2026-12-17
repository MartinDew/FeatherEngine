#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Framework_ThreadSafeDelegate, ExecuteCallsEverySubscriberWithTheArguments) {
	ThreadSafeDelegate<int, std::string> delegate;
	std::vector<std::string> calls;
	delegate.subscribe([&calls](int number, const std::string& text) {
		calls.push_back(text + std::to_string(number));
	});
	delegate.subscribe([&calls](int number, const std::string&) { calls.push_back(std::to_string(number * 2)); });
	delegate.execute(4, "a");
	EXPECT_EQ(calls, (std::vector<std::string> { "a4", "8" }));
}

TEST(Framework_ThreadSafeDelegate, RemovedListenerIsNotCalledAndUnknownIdsAreIgnored) {
	ThreadSafeDelegate<> delegate;
	int calls = 0;
	const auto id = delegate.subscribe([&calls] { ++calls; });
	delegate.execute();
	delegate.remove(id);
	delegate.remove(id);
	delegate.remove(-1);
	delegate.execute();
	EXPECT_EQ(calls, 1);
}

TEST(Framework_ThreadSafeDelegate, IdsAreNotReusedAfterARemoval) {
	ThreadSafeDelegate<> delegate;
	const auto first = delegate.subscribe([] {});
	delegate.remove(first);
	const auto second = delegate.subscribe([] {});
	EXPECT_NE(first, second);
}

TEST(Framework_ThreadSafeDelegate, ListenerMayRemoveItselfFromItsCallback) {
	ThreadSafeDelegate<> delegate;
	int calls = 0;
	ThreadSafeDelegate<>::id_t id = -1;
	id = delegate.subscribe([&] {
		++calls;
		delegate.remove(id);
	});
	delegate.execute();
	delegate.execute();
	EXPECT_EQ(calls, 1);
}

TEST(Framework_ThreadSafeDelegate, CallbackMayExecuteAndSubscribeAgain) {
	ThreadSafeDelegate<int> delegate;
	std::vector<int> seen;
	delegate.subscribe([&](int depth) {
		seen.push_back(depth);
		if (depth == 0) {
			delegate.subscribe([&](int) { seen.push_back(-1); });
			delegate.execute(1);
		}
	});
	delegate.execute(0);
	// The listener added during the call is not part of that call's snapshot, but is in the nested execute.
	EXPECT_EQ(seen, (std::vector<int> { 0, 1, -1 }));
}

TEST(Framework_ThreadSafeDelegate, RemoveWaitsForACallbackAlreadyRunning) {
	ThreadSafeDelegate<> delegate;
	std::atomic<bool> in_callback { false };
	std::atomic<bool> release { false };
	std::atomic<bool> finished { false };
	const auto id = delegate.subscribe([&] {
		in_callback = true;
		while (!release)
			std::this_thread::yield();
		finished = true;
	});
	std::jthread runner([&] { delegate.execute(); });
	while (!in_callback)
		std::this_thread::yield();
	std::jthread releaser([&] {
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
		release = true;
	});
	delegate.remove(id);
	EXPECT_TRUE(finished.load());
}

TEST(Framework_ThreadSafeDelegate, ConcurrentSubscribeRemoveAndExecute) {
	ThreadSafeDelegate<> delegate;
	std::atomic<int> calls { 0 };
	{
		std::vector<std::jthread> threads;
		for (int t = 0; t < 4; ++t) {
			threads.emplace_back([&] {
				for (int i = 0; i < 200; ++i) {
					const auto id = delegate.subscribe([&calls] { ++calls; });
					delegate.execute();
					delegate.remove(id);
				}
			});
		}
	}
	EXPECT_GE(calls.load(), 800);
	const int after = calls.load();
	delegate.execute();
	EXPECT_EQ(calls.load(), after);
}

TEST(Framework_ThreadSafeDelegate, ClearRemovesEveryListener) {
	ThreadSafeDelegate<> delegate;
	int calls = 0;
	delegate.subscribe([&calls] { ++calls; });
	delegate.subscribe([&calls] { ++calls; });
	delegate.clear();
	delegate.execute();
	EXPECT_EQ(calls, 0);
}
