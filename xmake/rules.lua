-- os.scriptdir(): the project root is this file's parent.
local FEATHER_ROOT = path.directory(os.scriptdir())

-- Settings and compile flags of every feather target. They live in a rule because a project that
-- includes the engine doesn't inherit its root scope, and BMIs need identical values everywhere.
rule("feather.base")
    add_deps("xwin.std_modules")
    on_load(function (target)
        target:set("languages", "cxx23", "clatest")
        target:set("policy", "build.c++.modules.std", true)
        if has_config("production") or has_config("use_lto") then
            target:set("policy", "build.optimization.lto", true)
        end
        if has_config("production") or has_config("static_cpp") then
            target:set("runtimes", is_mode("debug") and "MTd" or "MT")
        end

        target:add("defines", "EDITOR_BUILD=" .. (has_config("editor_build") and "1" or "0"))
        target:add("defines", is_mode("release") and "PRODUCTION" or "BETA")
        if has_config("double_precision") then
            target:add("defines", "FEATHER_DOUBLE_PRECISION")
        end
        if target:is_plat("windows") then
            target:add("defines", "NOMINMAX", "WIN32_LEAN_AND_MEAN")
        end
        if target:is_plat("macosx") then
            target:add("cxflags", "-fexperimental-library", {force = true})
        end
        -- Sources include module headers as <module/header.h>.
        target:add("includedirs", FEATHER_ROOT)
    end)
    -- Same flags on every target, so xmake reuses module BMIs instead of
    -- rebuilding them per target (GCC rejects mixing the two: CRC mismatch).
    on_config(function (target)
        import("feather_flags")
        feather_flags.apply(target)
    end)
rule_end()

-- A module is the target of the same name as its directory, enabled by the
-- enable_<name> option; see xmake/modules/feather_module.lua for the details.
rule("feather.module")
    add_deps("feather.base")
    on_load(function (target)
        import("feather_module")
        feather_module.load(target)
    end)

    on_config(function (target)
        import("feather_codegen")
        feather_codegen.run(target, target:scriptdir())
    end)

    before_link(function (target)
        import("feather_module")
        feather_module.strip_std_objects(target)
    end)
rule_end()

-- A project library the engine loads through a .fextension file: sources in src/, output in bin/,
-- both beside the xmake.lua that declares the target.
rule("feather.extension")
    add_deps("feather.base", "mode.debug", "mode.releasedbg", "mode.release")
    on_load(function (target)
        import("feather_module")
        feather_module.load_extension(target)
    end)

    on_config(function (target)
        import("feather_codegen")
        feather_codegen.run(target, path.join(target:scriptdir(), "src"))
    end)
rule_end()

-- On the executable: FEATHER_<NAME>_ENABLED for every enabled module, kept off the modules
-- so toggling one does not change every module's flags; links static modules whole-archive.
rule("feather.link_modules")
    on_load(function (target)
        import("feather_module")
        for _, name in ipairs(feather_module.enabled_modules()) do
            target:add("defines", feather_module.macro_prefix(name) .. "_ENABLED")
        end
    end)

    on_config(function (target)
        import("feather_module")
        feather_module.link_whole(target)
    end)
rule_end()

-- Setup every engine binary shares (the executable, the test runner). Packages with process-global
-- state link here, not in the modules; shared modules need the global allocator in each binary.
rule("feather.binary")
    add_deps("feather.base", "feather.link_modules")
    on_load(function (target)
        target:add("packages", "flecs", "assimp", "sdl3")
        if not has_config("static_modules") then
            target:add("files", path.join(FEATHER_ROOT, "framework", "alloc_overrides.cpp"))
        end
        if target:is_plat("linux") then
            target:add("rpathdirs", "$ORIGIN", "$ORIGIN/lib", "$ORIGIN/runtime")
            -- Lets a dlopen'd project DLL resolve engine symbols at runtime.
            target:add("ldflags", "-rdynamic", {force = true})
        end
        if target:is_plat("mingw") then
            target:add("syslinks", "stdc++exp")
            target:add("ldflags", "-static-libgcc", "-static-libstdc++",
                "-Wl,-Bstatic,--whole-archive", "-lwinpthread", "-Wl,--no-whole-archive,-Bdynamic",
                -- GNU ld needs --out-implib explicitly (link.exe does this automatically).
                "-Wl,--out-implib," .. path.join(target:targetdir(), "lib" .. target:name() .. ".a"),
                {force = true})
        end
    end)
rule_end()

-- Copies raw_resources/shaders next to the executable. Modules deploy their own files with
-- their own rule (vex_renderer.deploy_runtime): rules stack across a target, closures don't.
rule("feather.deploy_shaders")
    after_build(function(target)
        -- "dir/*" copies the contents; copying the dir itself nests it inside an existing "shaders" dir
        local dst = path.join(target:targetdir(), "shaders")
        os.mkdir(dst)
        os.cp(path.join(FEATHER_ROOT, "raw_resources", "shaders", "*"), dst)
    end)
rule_end()

-- Copies the runtime files of every shared package next to the executable, including packages a
-- dep adds publicly: add_packages() only links them. libfiles holds bin/*.dll on Windows.
rule("feather.deploy_shared_deps")
    after_build(function(target)
        local seen = {}
        for _, owner in ipairs(table.join({target}, target:orderdeps())) do
            for _, pkg in ipairs(owner:orderpkgs()) do
                if not seen[pkg:name()] and pkg:has_shared() then
                    seen[pkg:name()] = true
                    for _, f in ipairs(table.wrap(pkg:get("libfiles"))) do
                        if f:endswith(".dll") or f:match("%.so[%.%d]*$") then
                            local dst = path.join(target:targetdir(), path.filename(f))
                            os.tryrm(dst)
                            os.cp(f, dst, {symlink = true})
                        end
                    end
                end
            end
        end
    end)
rule_end()
