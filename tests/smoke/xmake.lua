-- Command line smoke tests run the real executable against a minimal project; xmake only checks stdout.
-- Boolean flags such as --dump-db take an optional value, so a positional argument must not follow one.
local smoke_project = path.join(path.directory(os.scriptdir()), "projects", "minimal")

local function smoke(name, runargs, opt)
    add_tests("smoke_" .. name, table.join({runargs = runargs, rundir = smoke_project, run_timeout = 60000}, opt or {}))
end

target("feather")
    -- --dump-db only exists in BETA builds; without it the engine would run its main loop forever.
    if not is_mode("release") then
        smoke("dump_db", {"-w", "headless", "--dump-db"}, {pass_outputs = {".*Class database: %d+ classes.*Class: WorldSim.*"}})
        smoke("dump_db_unknown_set", {"-w", "headless", "--set", "nope/key=1", "--dump-db"}, {pass_outputs = {".*Class: Light.*"}})
        smoke("dump_db_with_set", {"-w", "headless", "--dump-db", "--set", "application/name=smoke"}, {pass_outputs = {".*Class: WorldSim.*"}})
    end
    smoke("help", {"--help"}, {pass_outputs = {".*%-%-set.*%-%-list%-settings.*"}})
    smoke("short_help", {"-h"}, {pass_outputs = {".*OPTIONS.*"}})
    smoke("unknown_flag_is_skipped", {"--no-such-flag", "--help"}, {pass_outputs = {".*OPTIONS.*"}})
    smoke("list_settings", {"--list-settings"}, {pass_outputs = {".*display/window_mode.*rendering/renderer.*rendering/single_thread.*"}})
    smoke("list_settings_shows_overrides", {"-w", "headless", "--list-settings"}, {pass_outputs = {".*display/window_mode : String = headless %[command_line%].*"}})
    smoke("set_without_equals_fails", {"--set", "noequals"}, {should_fail = true})
    smoke("set_with_invalid_value_fails", {"--set", "rendering/single_thread=maybe"}, {should_fail = true})
    smoke("invalid_window_mode_fails", {"-w", "bogus"}, {should_fail = true})
    smoke("invalid_renderer_fails", {"-w", "headless", "--renderer", "NoSuchRenderer"}, {should_fail = true})
