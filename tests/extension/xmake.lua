-- Only where a shared library can resolve the executable's exported engine symbols at load time.
if is_plat("linux") and get_config("link_mode") == "static" then
    option("enable_test_extension")
        set_default(true)
        set_category("feather_modules")
        set_description("test_extension: a project extension library the integration test loads")
        add_deps("enable_world")
        after_check("feather_module_option")
    option_end()

    -- A shared library even when the engine modules are static: the executable exports the engine
    -- (-rdynamic) and loads this at runtime like a project extension.
    target("test_extension")
        add_rules("feather.module")
        add_deps("world", {inherit = false})
        on_load(function (target)
            import("core.project.config")
            target:set("kind", "shared")
            target:set("targetdir", path.join(config.builddir(), "bin"))
        end)

        -- A project directory holding only the extension, which the feather smoke test runs in.
        after_build(function (target)
            local project = path.join(target:targetdir(), "..", "test_projects", "extension")
            os.mkdir(project)
            io.writefile(path.join(project, "extension.fproj"), "# settings to come\n")
            os.cp(target:targetfile(), path.join(project, path.filename(target:targetfile())))
        end)

    -- Built before the smoke test runs but not linked into the executable.
    if not is_mode("release") then
        local builddir = path.absolute(get_config("builddir") or "build", os.projectdir())
        target("feather")
            add_deps("test_extension", {inherit = false})
            add_tests("smoke_extension_registers_its_classes", {
                runargs = {"-w", "headless", "--dump-db"}, run_timeout = 60000,
                rundir = path.join(builddir, "test_projects", "extension"),
                pass_outputs = {".*Loaded extension 'test_extension'.*Class: ExtensionProvidedClass.*"}})
    end
end
