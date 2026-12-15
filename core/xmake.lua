option("enable_core")
    set_default(true)
    set_category("feather_modules")
    set_description("core: window, settings, shared libraries, engine context")
    add_deps("enable_reflection")
    after_check("feather_module_option")
option_end()

target("core")
    add_rules("feather.module")
    add_deps("reflection")
    add_packages("taywee_args", "flight", {public = true})
    add_packages("tomlplusplus")
    -- SDL3 owns process-global state: linked once into the executable unless it is shared.
    if is_plat("windows", "mingw") or not has_config("static_modules") then
        add_packages("sdl3", {public = true})
    else
        add_packages("sdl3", {public = true, links = {}})
    end
