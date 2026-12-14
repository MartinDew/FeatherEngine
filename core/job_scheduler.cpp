module;
#include <framework/singleton_helpers.h>

module feather.core;

import std;

namespace feather {

namespace {

static_assert(static_cast<uint8_t>(JobPriority::High) == static_cast<uint8_t>(flight::Priority::High));
static_assert(static_cast<uint8_t>(JobPriority::Normal) == static_cast<uint8_t>(flight::Priority::Normal));
static_assert(static_cast<uint8_t>(JobPriority::Low) == static_cast<uint8_t>(flight::Priority::Low));

flight::Priority to_flight(JobPriority priority) {
	return static_cast<flight::Priority>(priority);
}

// Catches what the callable throws so a dropped handle never reaches flight's unread-exception terminate.
flight::Task<Variant> call_task(Callable callable, std::vector<Variant> args) {
	try {
		co_return callable.call(std::span<Variant>(args));
	} catch (const std::exception& e) {
		std::println(std::cerr, "Job failed: {}", e.what());
	} catch (...) {
		std::println(std::cerr, "Job failed with an unknown exception");
	}
	co_return Variant {};
}

} // namespace

// flight::Job's result can be read only once, but Variant copies share the job, so the first reader caches it.
struct Job::State {
	flight::Job<Variant> job;
	std::once_flag taken;
	Variant result;
};

Job::Job(flight::Job<Variant> job) : _state { std::make_shared<State>() } {
	_state->job = std::move(job);
}

bool Job::is_valid() const {
	return _state && _state->job.valid();
}

bool Job::is_done() const {
	return _state && _state->job.done();
}

Variant Job::wait() const {
	fassert(is_valid(), "wait() on an empty Job");
	std::call_once(_state->taken, [this] { _state->result = _state->job.wait(); });
	return _state->result;
}

Variant Job::get_result() const {
	if (!is_done())
		return {};
	std::call_once(_state->taken, [this] { _state->result = _state->job.result(); });
	return _state->result;
}

FSINGLETON_INSTANCE(JobScheduler);

JobScheduler::JobScheduler() {
	FSINGLETON_CONSTRUCT_INSTANCE();
}

Job JobScheduler::schedule(const Callable& callable, JobPriority priority) {
	return Job(flight::Scheduler::schedule(to_flight(priority), call_task(callable, {})));
}

Job JobScheduler::schedule_with(const Callable& callable, const VariantArray& args, JobPriority priority) {
	return Job(
			flight::Scheduler::schedule(
					to_flight(priority), call_task(callable, std::vector<Variant>(args.begin(), args.end()))
			)
	);
}

void JobScheduler::fire_and_forget(const Callable& callable, JobPriority priority) {
	flight::Scheduler::fire_and_forget(to_flight(priority), call_task(callable, {}));
}

int64_t JobScheduler::get_worker_count() const {
	return worker_count();
}

int64_t JobScheduler::get_reserved_threads() const {
	return reserved_threads();
}

bool JobScheduler::reserve_thread() {
	return flight::Scheduler::reserve_thread();
}

bool JobScheduler::drop_thread() {
	return flight::Scheduler::drop_thread();
}

} // namespace feather
