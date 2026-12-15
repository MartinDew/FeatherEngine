#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

TEST(Framework_Delegate, ExecuteWithNoListenersDoesNothing) {
	Delegate<int> delegate;
	delegate.execute(1);
	Delegate<> empty;
	empty.execute();
}

TEST(Framework_Delegate, SubscribeAndExecuteCallsEveryListener) {
	Delegate<int> delegate;
	int sum = 0;
	delegate.subscribe([&](int v) { sum += v; });
	delegate.subscribe([&](int v) { sum += v * 10; });
	delegate.execute(2);
	EXPECT_EQ(sum, 22);
}

TEST(Framework_Delegate, ExecuteSupportsNonConstArgumentTypes) {
	Delegate<std::string, int> delegate;
	std::string seen;
	int number = 0;
	delegate.subscribe([&](std::string s, int n) {
		seen = s;
		number = n;
	});
	delegate.execute(std::string("payload"), 7);
	EXPECT_EQ(seen, "payload");
	EXPECT_EQ(number, 7);
}

TEST(Framework_Delegate, ExecuteSupportsReferenceArgumentTypes) {
	Delegate<const std::string&> delegate;
	size_t length = 0;
	delegate.subscribe([&](const std::string& s) { length = s.size(); });
	const std::string value = "four";
	delegate.execute(value);
	EXPECT_EQ(length, 4u);
}

TEST(Framework_Delegate, ExecuteWithNoArguments) {
	Delegate<> delegate;
	int calls = 0;
	delegate.subscribe([&] { ++calls; });
	delegate.execute();
	delegate.execute();
	EXPECT_EQ(calls, 2);
}

TEST(Framework_Delegate, RemoveStopsTheListener) {
	Delegate<int> delegate;
	int a = 0, b = 0;
	const auto id_a = delegate.subscribe([&](int v) { a += v; });
	delegate.subscribe([&](int v) { b += v; });
	delegate.remove(id_a);
	delegate.execute(5);
	EXPECT_EQ(a, 0);
	EXPECT_EQ(b, 5);
}

TEST(Framework_Delegate, RemovedIdIsReusedByNextSubscribe) {
	Delegate<> delegate;
	const auto first = delegate.subscribe([] {});
	const auto second = delegate.subscribe([] {});
	EXPECT_NE(first, second);
	delegate.remove(first);
	EXPECT_EQ(delegate.subscribe([] {}), first);
}

TEST(Framework_Delegate, RemoveOfUnknownOrNegativeIdIsIgnored) {
	Delegate<> delegate;
	int calls = 0;
	delegate.subscribe([&] { ++calls; });
	delegate.remove(-1);
	delegate.remove(42);
	const auto id = delegate.subscribe([] {});
	delegate.remove(id);
	delegate.remove(id);
	delegate.execute();
	EXPECT_EQ(calls, 1);
}

TEST(Framework_Delegate, ClearRemovesEverything) {
	Delegate<> delegate;
	int calls = 0;
	delegate.subscribe([&] { ++calls; });
	delegate.subscribe([&] { ++calls; });
	delegate.clear();
	delegate.execute();
	EXPECT_EQ(calls, 0);
	EXPECT_EQ(delegate.subscribe([] {}), 0);
}

TEST(Framework_Delegate, ListenersRunInSubscriptionOrder) {
	Delegate<> delegate;
	std::vector<int> order;
	for (int i = 0; i < 4; ++i) {
		delegate.subscribe([&order, i] { order.push_back(i); });
	}
	delegate.execute();
	EXPECT_EQ(order, (std::vector<int> { 0, 1, 2, 3 }));
}
