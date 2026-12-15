#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

JobScheduler& scheduler() {
	return *JobScheduler::get();
}

Callable make_add() {
	return Callable(std::function<int64_t(int64_t, int64_t)>([](int64_t a, int64_t b) { return a + b; }));
}

// Blocks a job until released so tests can observe the running state.
struct Gate {
	std::mutex mutex;
	std::condition_variable cv;
	bool open = false;
	std::atomic<bool> entered { false };

	void release() {
		{
			std::lock_guard lock(mutex);
			open = true;
		}
		cv.notify_all();
	}
	Callable make_callable() {
		return Callable(std::function<int64_t()>([this] {
			entered = true;
			std::unique_lock lock(mutex);
			cv.wait(lock, [this] { return open; });
			return int64_t(11);
		}));
	}
};

} // namespace

TEST(Core_JobScheduler, ScheduleReturnsTheResult) {
	Job job = scheduler().schedule(Callable(std::function<int64_t()>([] { return int64_t(42); })));
	ASSERT_TRUE(job.is_valid());
	EXPECT_EQ(job.wait(), Variant(int64_t(42)));
	EXPECT_TRUE(job.is_done());
	EXPECT_EQ(job.get_result(), Variant(int64_t(42)));
}

TEST(Core_JobScheduler, ScheduleWithPassesArguments) {
	Job job = scheduler().schedule_with(make_add(), VariantArray { Variant(int64_t(3)), Variant(int64_t(4)) });
	EXPECT_EQ(job.wait(), Variant(int64_t(7)));
}

TEST(Core_JobScheduler, AllPrioritiesRun) {
	for (JobPriority priority : { JobPriority::High, JobPriority::Normal, JobPriority::Low }) {
		Job job = scheduler().schedule_with(
				make_add(), VariantArray { Variant(int64_t(1)), Variant(int64_t(1)) }, priority
		);
		EXPECT_EQ(job.wait(), Variant(int64_t(2)));
	}
}

TEST(Core_JobScheduler, EmptyJobIsInvalid) {
	Job job;
	EXPECT_FALSE(job.is_valid());
	EXPECT_FALSE(job.is_done());
	EXPECT_TRUE(job.get_result().is_nil());
}

TEST(Core_JobScheduler, ResultIsNilWhileRunning) {
	Gate gate;
	Job job = scheduler().schedule(gate.make_callable());
	EXPECT_TRUE(job.is_valid());
	EXPECT_FALSE(job.is_done());
	EXPECT_TRUE(job.get_result().is_nil());
	gate.release();
	EXPECT_EQ(job.wait(), Variant(int64_t(11)));
	EXPECT_EQ(job.get_result(), Variant(int64_t(11)));
}

TEST(Core_JobScheduler, CopiesShareTheJobAndResult) {
	Gate gate;
	Job job = scheduler().schedule(gate.make_callable());
	Job copy = job;
	EXPECT_TRUE(job == copy);
	gate.release();
	const Variant first = copy.wait();
	EXPECT_EQ(first, Variant(int64_t(11)));
	EXPECT_EQ(job.wait(), first);
	EXPECT_EQ(job.get_result(), first);
	EXPECT_EQ(copy.get_result(), first);
	EXPECT_FALSE(job == Job());
}

TEST(Core_JobScheduler, JobsRoundTripThroughVariant) {
	Job job = scheduler().schedule(Callable(std::function<int64_t()>([] { return int64_t(5); })));
	Variant held(job);
	const auto back = held.as<Job>();
	ASSERT_TRUE(back.has_value());
	EXPECT_TRUE(*back == job);
	EXPECT_EQ(back->wait(), Variant(int64_t(5)));
}

TEST(Core_JobScheduler, ManyJobsAllComplete) {
	std::atomic<int> ran { 0 };
	std::vector<Job> jobs;
	for (int i = 0; i < 64; ++i)
		jobs.push_back(scheduler().schedule(Callable(std::function<int64_t()>([&ran] { return int64_t(++ran); }))));
	for (Job& job : jobs)
		job.wait();
	EXPECT_EQ(ran.load(), 64);
}

TEST(Core_JobScheduler, FireAndForgetRuns) {
	std::latch done(1);
	scheduler().fire_and_forget(Callable(std::function<void()>([&done] { done.count_down(); })));
	done.wait();
}

TEST(Core_JobScheduler, ThrowingJobYieldsNil) {
	Job job = scheduler().schedule(Callable(std::function<int64_t()>([]() -> int64_t {
		throw std::runtime_error("expected in test");
	})));
	EXPECT_TRUE(job.wait().is_nil());
}

TEST(Core_JobScheduler, HigherPriorityRunsFirstWhenWorkersAreBusy) {
	// Occupy every worker, queue Low then High, and expect High to start first once one frees up.
	const int64_t workers = scheduler().get_worker_count();
	ASSERT_GE(workers, 1);
	std::vector<std::unique_ptr<Gate>> gates;
	std::vector<Job> blockers;
	for (int64_t i = 0; i < workers; ++i) {
		gates.push_back(std::make_unique<Gate>());
		blockers.push_back(scheduler().schedule(gates.back()->make_callable()));
	}
	for (auto& gate : gates) {
		while (!gate->entered)
			std::this_thread::yield();
	}

	std::mutex order_mutex;
	std::vector<std::string> order;
	auto record = [&](std::string label) {
		return Callable(std::function<int64_t()>([&order_mutex, &order, label] {
			std::lock_guard lock(order_mutex);
			order.push_back(label);
			return int64_t(0);
		}));
	};
	Job low = scheduler().schedule(record("low"), JobPriority::Low);
	Job normal = scheduler().schedule(record("normal"), JobPriority::Normal);
	Job high = scheduler().schedule(record("high"), JobPriority::High);

	gates[0]->release();
	// Only one worker is free, so it drains the queue in priority order.
	high.wait();
	normal.wait();
	low.wait();
	EXPECT_EQ(order, (std::vector<std::string> { "high", "normal", "low" }));
	for (auto& gate : gates)
		gate->release();
	for (Job& job : blockers)
		job.wait();
}

TEST(Core_JobScheduler, WorkerAndReservedCounts) {
	EXPECT_GE(scheduler().get_worker_count(), 1);
	EXPECT_GE(scheduler().get_reserved_threads(), 0);
}

TEST(Core_JobScheduler, ReserveAndDropThread) {
	const int64_t reserved = scheduler().get_reserved_threads();
	if (scheduler().reserve_thread()) {
		EXPECT_EQ(scheduler().get_reserved_threads(), reserved + 1);
		EXPECT_TRUE(scheduler().drop_thread());
	}
	EXPECT_EQ(scheduler().get_reserved_threads(), reserved);
}

TEST(Core_JobSchedulerDeathTest, WaitOnEmptyJobAsserts) {
	EXPECT_DEATH((void)Job().wait(), "");
}
