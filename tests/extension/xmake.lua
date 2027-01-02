-- A project library built like any project's, which the smoke test loads through a .fextension file.
-- Windows needs a shared engine, and CI doesn't run the engine against one there.
if is_plat("linux") then
    target("test_extension")
        add_rules("feather.extension")

        on_load(function (target)
            import("core.project.config")
            target:set("targetdir", path.join(config.builddir(), "test_projects", "extension", "bin"))
        end)

        after_build(function (target)
            local project = path.directory(target:targetdir())
            os.cp(path.join(target:scriptdir(), "extension.fproj"), project)
            os.cp(path.join(target:scriptdir(), "test_extension.fextension"), project)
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
