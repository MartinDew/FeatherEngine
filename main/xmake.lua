-- The feather executable: the engine entry point and main loop, plus every enabled optional
-- module under modules/, registered through feather.modules (modules.cpp).

-- Always on and hidden: its deps are the modules the executable needs, which stay enabled
-- through feather_module.enabled() whatever their own enable_<name> says.
option("feather_executable")
    set_default(true)
    set_showmenu(false)
    set_category("feather_modules")
    add_deps("enable_world")
option_end()

target("feather")
    set_kind("binary")
    set_default(true)
    set_basename("feather")
    set_targetdir("$(builddir)/bin")
    add_rules("feather.binary")

    add_files("*.cppm", "*.cpp")
    add_deps("world")
    -- Every enabled module under modules/; a disabled dep would still be linked, so it is never added.
    on_load(function (target)
        import("feather_module")
        for _, dir in ipairs(os.dirs(path.join(os.projectdir(), "modules", "*"))) do
            local name = path.filename(dir)
            if os.isfile(path.join(dir, "xmake.lua")) and feather_module.enabled(name) then
                target:add("deps", name)
            end
        end
    end)
    add_rules("feather.deploy_shaders", "feather.deploy_shared_deps")

    -- Command line smoke tests run the real executable against a minimal project; xmake only checks stdout.
    -- Boolean flags such as --dump-db take an optional value, so a positional argument must not follow one.
    if has_config("tests") then
        local smoke_project = path.join(os.projectdir(), "tests", "projects", "minimal")
        local function smoke(name, runargs, opt)
            add_tests("smoke_" .. name, table.join({runargs = runargs, rundir = smoke_project}, opt or {}))
        end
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
        if is_plat("linux") and get_config("link_mode") == "static" and not is_mode("release") then
            -- The extension is built but not linked; the project it lives in is assembled by its own target.
            add_deps("test_extension", {inherit = false})
            local builddir = path.absolute(get_config("builddir") or "build", os.projectdir())
            smoke("extension_registers_its_classes", {"-w", "headless", "--dump-db"},
                {rundir = path.join(builddir, "test_projects", "extension"),
                 pass_outputs = {".*Loaded extension 'test_extension'.*Class: ExtensionProvidedClass.*"}})
        end
        smoke("set_without_equals_fails", {"--set", "noequals"}, {should_fail = true})
        smoke("set_with_invalid_value_fails", {"--set", "rendering/single_thread=maybe"}, {should_fail = true})
        smoke("invalid_window_mode_fails", {"-w", "bogus"}, {should_fail = true})
        smoke("invalid_renderer_fails", {"-w", "headless", "--renderer", "NoSuchRenderer"}, {should_fail = true})
    end
target_end()
