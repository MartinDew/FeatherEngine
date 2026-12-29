option("enable_webgpu_renderer")
    set_default(not is_plat("macosx"))
    set_category("feather_modules")
    set_description("webgpu_renderer: WebGPU renderer for older GPUs, on Vulkan, DX12 or OpenGL (macOS is not supported yet)")
    add_deps("enable_rendering")
    after_check("feather_module_option")
option_end()

if is_plat("macosx") then
    return
end

-- Copies the one Slang library the renderer uses.
rule("webgpu_renderer.deploy_runtime")
    after_build(function (target)
        local slang = target:dep("webgpu_renderer"):pkg("slang")
        local windows = target:is_plat("windows", "mingw")
        local dst = windows and target:targetdir() or path.join(target:targetdir(), "runtime")
        os.mkdir(dst)
        os.cp(path.join(slang:installdir(), windows and "bin/slang-compiler.dll" or "lib/libslang-compiler.so*"), dst)
    end)
rule_end()

target("webgpu_renderer")
    add_rules("feather.module")
    add_deps("rendering")
    -- Public: linking the executable against a shared build of the module needs these too.
    add_packages("slang", "wgpu-native", {public = true})
    if is_plat("linux") then
        -- A shared build of the module looks for Slang itself, not through the executable's rpath.
        add_rpathdirs("$ORIGIN/runtime")
    end

    on_config(function (target)
        import("feather_codegen")
        -- The renderer embeds raw_resources/shaders/webgpu_forward.slang.
        feather_codegen.run_embedded_resources(target)
        -- Keeps feather.deploy_shared_deps from also copying the 200 MB of Slang libraries the renderer never loads.
        target:pkg("slang"):set("libfiles", nil)
    end)
target_end()

if has_config("enable_webgpu_renderer") then
    target("feather")
        add_rules("webgpu_renderer.deploy_runtime")
    target_end()
end
