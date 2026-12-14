module;

#include <framework/reflection_macros.h>

#include <framework/singleton_helpers.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "job_scheduler.gen.h"
#endif

export module feather.core:job_scheduler;

import std;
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

	// Defined in the .cpp: GCC loses flight::Job's friendship with start_job when Job<T> is completed in an interface.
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

	// The methods below hide flight's schedule/fire_and_forget templates; C++ code reaches those through native().
	flight::Scheduler& native() { return *this; }

	[[method]] Job schedule(const Callable& callable, JobPriority priority);
	[[method]] Job schedule_with(const Callable& callable, const VariantArray& args, JobPriority priority);
	[[method]] void fire_and_forget(const Callable& callable, JobPriority priority);

	[[method]] int64_t get_worker_count() const;
	[[method]] int64_t get_reserved_threads() const;
	[[method]] bool reserve_thread();
	[[method]] bool drop_thread();
};

} // namespace feather
