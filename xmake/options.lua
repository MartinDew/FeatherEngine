option("use_lto")
    set_default(false)
    set_description("Enable link-time optimization (ThinLTO with LLVM/Clang, full LTO with MSVC)")
option_end()

option("static_cpp")
    if is_plat("macosx") then
        set_default(false)
    else
        add_deps("link_mode")
        after_check("feather_link_option")
    end
    set_description("Link the C++ standard library statically (follows link_mode unless given, off on macOS)")
option_end()

option("link_mode")
    set_default("static")
    set_values("static", "shared")
    set_description("Default linking for modules and dependencies (sets the static_modules and static_deps defaults)")
option_end()

option("static_modules")
    add_deps("link_mode")
    after_check("feather_link_option")
    set_description("Link the feather modules into the executable; off builds them as shared libraries")
option_end()

-- Consumers read this as has_config("static_deps") and has_config("static_modules"): shared
-- modules force shared dependencies, and a command-line value cannot be overridden after the fact.
option("static_deps")
    add_deps("link_mode")
    after_check("feather_link_option")
    set_description("Build all third-party dependencies as static libraries (always off without static_modules)")
option_end()

option("production")
    set_default(false)
    set_description("Enable production flags (implies use_lto, static_cpp, static_deps)")
option_end()

option("enable_exceptions")
    set_default(false)
    set_description("Compile with C++ exceptions enabled (off by default: -fno-exceptions, /EHs-c-)")
option_end()

option("enable_sanitizers")
    set_default(false)
    set_description("Enable AddressSanitizer + UBSan (debug mode + LLVM/Clang only)")
option_end()

option("enable_clang_tidy")
    set_default(false)
    set_description("Run clang-tidy during compilation (requires compile_commands.json)")
option_end()

option("editor_build")
    set_default(true)
    set_description("Compile with editor support (EDITOR_BUILD=1); off builds a shipping-only binary (EDITOR_BUILD=0)")
option_end()

option("double_precision")
    set_default(false)
    set_description("Use double precision for real_t and the default vector/quaternion types (FEATHER_DOUBLE_PRECISION)")
option_end()

option("tests")
    set_default(false)
    set_description("Build the test runner (tests/) and its dependencies")
option_end()
