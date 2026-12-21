export module feather.framework:thread_safe_delegate;

import std.compat;

export namespace feather {

// A Delegate any thread can subscribe to, remove from and execute. Callbacks run outside the list lock, so one may
// subscribe, remove listeners or execute the delegate again.
template <class... Args>
class ThreadSafeDelegate {
public:
	using DelegateFuncType = std::function<void(Args...)>;
	using id_t = int32_t;

private:
	struct Listener {
		DelegateFuncType callback;
		// Held while the callback runs: remove() waits on it, and a call that re-enters on the same thread passes.
		std::recursive_mutex running;
		std::atomic<std::thread::id> runner;
		bool removed = false;
	};

	std::mutex _mutex;
	std::vector<std::pair<id_t, std::shared_ptr<Listener>>> _listeners;
	id_t _next_id = 0;
	std::atomic<size_t> _count { 0 };

public:
	id_t subscribe(const DelegateFuncType& callback) {
		auto listener = std::make_shared<Listener>();
		listener->callback = callback;
		std::scoped_lock lock(_mutex);
		const id_t id = _next_id++;
		_listeners.emplace_back(id, std::move(listener));
		_count.store(_listeners.size(), std::memory_order_release);
		return id;
	}

	// Calls every listener subscribed when this starts, one call at a time per listener.
	void execute(const Args&... args) {
		if (_count.load(std::memory_order_acquire) == 0)
			return;

		std::vector<std::shared_ptr<Listener>> snapshot;
		{
			std::scoped_lock lock(_mutex);
			for (auto& entry : _listeners)
				snapshot.push_back(entry.second);
		}
		const std::thread::id self = std::this_thread::get_id();
		for (auto& listener : snapshot) {
			std::scoped_lock running(listener->running);
			if (listener->removed)
				continue;
			const std::thread::id outer = listener->runner.exchange(self);
			listener->callback(args...);
			listener->runner.store(outer);
		}
	}

	// Once this returns the listener is not running and never runs again. Called from inside its own callback it
	// returns at once, since that call is the one still running.
	void remove(id_t id) {
		std::shared_ptr<Listener> listener;
		{
			std::scoped_lock lock(_mutex);
			auto it = std::ranges::find(_listeners, id, &std::pair<id_t, std::shared_ptr<Listener>>::first);
			if (it == _listeners.end())
				return;
			listener = std::move(it->second);
			_listeners.erase(it);
			_count.store(_listeners.size(), std::memory_order_release);
		}
		if (listener->runner.load() == std::this_thread::get_id()) {
			listener->removed = true;
			return;
		}
		std::scoped_lock running(listener->running);
		listener->removed = true;
	}

	void clear() {
		std::vector<id_t> ids;
		{
			std::scoped_lock lock(_mutex);
			for (auto& entry : _listeners)
				ids.push_back(entry.first);
		}
		for (const id_t id : ids)
			remove(id);
	}
};

} // namespace feather
