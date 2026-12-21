#include <gtest/gtest.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keycode.h>

import std;
import flight;
import feather.test_types;

using namespace feather;

namespace {

void push_key(WindowID window, SDL_Keycode code, bool down, bool repeat = false) {
	SDL_Event event {};
	event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
	event.key.windowID = window.id;
	event.key.key = code;
	event.key.down = down;
	event.key.repeat = repeat;
	SDL_PushEvent(&event);
}

void push_window(SDL_EventType type, WindowID window) {
	SDL_Event event {};
	event.type = type;
	event.window.windowID = window.id;
	SDL_PushEvent(&event);
}

// Creating a window queues events of its own, which every test starts without.
class Core_DisplayEvents : public testing::Test {
protected:
	DisplayServer display;
	WindowID main_window;

	void SetUp() override {
		(void)display.process_events();
		main_window = display.get_main_window().get_id();
	}
};

} // namespace

TEST_F(Core_DisplayEvents, KeysAreJustPressedForOneFrameAndDownUntilReleased) {
	push_key(main_window, SDLK_B, true);
	EXPECT_TRUE(display.process_events());
	EXPECT_TRUE(display.get_input().is_key_down(Key::B));
	EXPECT_TRUE(display.get_input().is_key_just_pressed(Key::B));

	push_key(main_window, SDLK_B, true, true);
	(void)display.process_events();
	EXPECT_TRUE(display.get_input().is_key_down(Key::B));
	EXPECT_FALSE(display.get_input().is_key_just_pressed(Key::B));

	push_key(main_window, SDLK_B, false);
	(void)display.process_events();
	EXPECT_FALSE(display.get_input().is_key_down(Key::B));
}

TEST_F(Core_DisplayEvents, LosingFocusReleasesEverything) {
	push_key(main_window, SDLK_F11, true);
	(void)display.process_events();
	ASSERT_TRUE(display.get_input().is_key_down(Key::F11));

	push_window(SDL_EVENT_WINDOW_FOCUS_LOST, main_window);
	(void)display.process_events();
	EXPECT_FALSE(display.get_input().is_key_down(Key::F11));
}

TEST_F(Core_DisplayEvents, SubscribersSeeEventsUntilTheyUnsubscribe) {
	int global_count = 0;
	int window_count = 0;
	const auto id = display.subscribe([&](const DisplayEvent&) { ++global_count; });
	display.subscribe_window(main_window, [&](const DisplayEvent&) { ++window_count; });

	push_key(main_window, SDLK_A, true);
	push_key(WindowID { main_window.id + 100 }, SDLK_A, false);
	(void)display.process_events();
	EXPECT_EQ(global_count, 2);
	EXPECT_EQ(window_count, 1);

	display.unsubscribe(id);
	push_key(main_window, SDLK_A, true);
	(void)display.process_events();
	EXPECT_EQ(global_count, 2);
}

TEST_F(Core_DisplayEvents, ClosingTheMainWindowOrQuittingStopsTheEngine) {
	push_window(SDL_EVENT_WINDOW_CLOSE_REQUESTED, WindowID { main_window.id + 100 });
	EXPECT_TRUE(display.process_events());

	push_window(SDL_EVENT_WINDOW_CLOSE_REQUESTED, main_window);
	EXPECT_FALSE(display.process_events());

	SDL_Event quit {};
	quit.type = SDL_EVENT_QUIT;
	SDL_PushEvent(&quit);
	EXPECT_FALSE(display.process_events());
}

TEST_F(Core_DisplayEvents, WindowJobsRunOnAWorkerWithThatWindowsEvents) {
	std::atomic<size_t> received { 0 };
	std::atomic<bool> on_worker { false };
	display.subscribe_window_job(main_window, [&](std::span<const DisplayEvent> events) {
		received = events.size();
		on_worker = flight::Scheduler::current() != nullptr;
	});

	push_key(main_window, SDLK_A, true);
	push_key(main_window, SDLK_A, false);
	push_key(WindowID { main_window.id + 100 }, SDLK_A, false);
	(void)display.process_events();

	// process_events waits, so the job has already finished here.
	EXPECT_EQ(received.load(), 2u);
	EXPECT_TRUE(on_worker.load());
}
