option("enable_compatibility_renderer")
    set_default(not is_plat("macosx"))
    set_category("feather_modules")
    set_description("compatibility_renderer: OpenGL 3.3 / ES 3.0 renderer for older GPUs (off on macOS, whose GL is main-thread only)")
    add_deps("enable_rendering")
    after_check("feather_module_option")
option_end()

if is_plat("macosx") then
    return
end

-- Copies the two Slang libraries the renderer uses; slang-glslang is loaded by the other one, not linked.
rule("compatibility_renderer.deploy_runtime")
    after_build(function (target)
        local slang = target:dep("compatibility_renderer"):pkg("slang")
        local windows = target:is_plat("windows", "mingw")
        local dst = windows and target:targetdir() or path.join(target:targetdir(), "runtime")
        local pattern = windows and "bin/slang-%s*.dll" or "lib/libslang-%s*.so*"
        os.mkdir(dst)
        for _, name in ipairs({"compiler", "glslang"}) do
            os.cp(path.join(slang:installdir(), format(pattern, name)), dst)
        end
    end)
rule_end()

target("compatibility_renderer")
    add_rules("feather.module")
    add_deps("rendering")
    -- Public: linking the executable against a shared build of the module needs Slang too.
    add_packages("slang", {public = true})
    add_packages("spirv-cross")
    if is_plat("linux") then
        -- A shared build of the module looks for Slang itself, not through the executable's rpath.
        add_rpathdirs("$ORIGIN/runtime")
    end

    on_config(function (target)
        import("feather_codegen")
        -- The renderer embeds raw_resources/shaders/compatibility.slang.
        feather_codegen.run_embedded_resources(target)
        -- Keeps feather.deploy_shared_deps from also copying the 200 MB of Slang libraries the renderer never loads.
        target:pkg("slang"):set("libfiles", nil)
    end)
target_end()

if has_config("enable_compatibility_renderer") then
    target("feather")
        add_rules("compatibility_renderer.deploy_runtime")
    target_end()
end
