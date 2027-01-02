set_xmakever("2.9.0")
set_project("feather")
set_version("1.0.0")

-- import()-able script modules (xmake/modules/*.lua): feather_module, feather_codegen, feather_flags.
add_moduledirs("xmake/modules")

includes("xmake/options.lua")
includes("xmake/rules.lua")
includes("xmake/toolchains/xwin.lua")

-- ---- Build modes --------------------------------------------------------
-- debug      -> CMake Debug       (-O0, symbols, BETA, no NDEBUG)
-- releasedbg -> CMake Development (-O2, symbols, BETA, no NDEBUG)
-- release    -> CMake Release     (-O3, NDEBUG)
add_rules("mode.debug", "mode.releasedbg", "mode.release")

-- mode.release hides symbols by default, which defeats -rdynamic and breaks
-- dlopen'd project DLLs. Set globally so linked-in static libs match too.
if is_mode("release") then
    set_symbols("none")
end

-- Keep compile_commands.json up to date for clangd / clang-tidy
add_rules("plugin.compile_commands.autoupdate", {outputdir = "$(builddir)"})

-- ---- Static C++ runtime on MSVC, for packages (targets: feather.base) ----
if has_config("production") or has_config("static_cpp") then
    set_runtimes(is_mode("debug") and "MTd" or "MT")
end

-- ---- Third-party packages -----------------------------------------------
includes("thirdparty/xmake.lua")

-- ---- Modules ------------------------------------------------------------
-- Engine modules, lowest layer first; each declares its own deps in its xmake.lua.
includes("framework", "math", "reflection", "core", "resources", "rendering", "world")

-- ---- Executable (default target) ----------------------------------------
includes("main")

-- Optional modules, linked into the executable when enabled. After the executable,
-- so their xmake.lua can add packages and rules to it.
includes("modules/*/xmake.lua")

-- Test runner and test-only modules, after everything they link against.
if has_config("tests") then
    includes("tests")
end
