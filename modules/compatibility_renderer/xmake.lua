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

target("compatibility_renderer")
    add_rules("feather.module")
    add_deps("rendering")

    on_config(function (target)
        import("convert_shaders", {rootdir = target:scriptdir()})(target)
    end)
target_end()
