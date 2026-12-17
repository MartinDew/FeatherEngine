module;

#include <framework/reflection_macros.h>

#include <framework/singleton_helpers.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "job_scheduler.gen.h"
#endif

export module feather.core:job_scheduler;

import std.compat;
import feather.framework;
import feather.reflection;
import flight;

export namespace feather {

// Same order as flight::Priority: workers drain High before Normal before Low.
FENUM()
enum class JobPriority : uint8_t {
	High,
	Normal,
	Low
};

// A Variant-held handle to running work. Copies share the job, and every copy reads the same result.
class FEATHER_CORE_API Job {
	FCLASS(novtable, no_component);

	// Shared by every copy a Variant makes; defined in the .cpp so importers never see the flight job or its sync.
	struct State;
	std::shared_ptr<State> _state;

public:
	Job() = default;
	explicit Job(flight::Job<Variant> job);

	[[method]] bool is_valid() const;
	[[method]] bool is_done() const;
	// Blocks until done. Asserts on a worker thread, as flight::Job::wait does.
	[[method]] Variant wait() const;
	// NIL while the job is still running.
	[[method]] Variant get_result() const;

	bool operator==(const Job& other) const { return _state == other._state; }
};

class FEATHER_CORE_API JobScheduler : public Reflected, public flight::Scheduler {
	FCLASS(singleton);

public:
	JobScheduler();

	[[method]]
	Job schedule(const Callable& callable, JobPriority priority = JobPriority::Normal);
	[[method]]
	Job schedule_with(const Callable& callable, const VariantArray& args, JobPriority priority = JobPriority::Normal);
	[[method]]
	void fire_and_forget(const Callable& callable, JobPriority priority = JobPriority::Normal);

	[[method]] int64_t get_worker_count() const { return worker_count(); }
	[[method]] int64_t get_reserved_threads() const { return reserved_threads(); }
	[[method]] bool reserve_thread() { return flight::Scheduler::reserve_thread(); }
	[[method]] bool drop_thread() { return flight::Scheduler::drop_thread(); }
};

} // namespace feather
