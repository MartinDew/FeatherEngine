-- Custom package definitions live in packages/; add_requires() each one below.
for _, pkg_file in ipairs(os.files(path.join(os.scriptdir(), "packages", "*.lua"))) do
    includes(pkg_file)
end

-- CMake's Development config mapped to RelWithDebInfo, so thirdparties built in
-- release mode; mirror that by only requesting debug packages in debug mode.
if is_mode("debug") then
    add_requireconfs("*", {debug = true})
end

-- Shared modules force shared deps: a static flecs would duplicate ecs_os_api per binary.
local FEATHER_STATIC_DEPS = has_config("static_deps") and has_config("static_modules")
-- Forced shared regardless of static_deps on windows/mingw (no -rdynamic there).
-- local FEATHER_FORCE_SHARED_DEPS = is_plat("windows", "mingw")
add_requires("flecs 4.2.0", {
    system = false,
    alias  = "flecs",
    configs = {shared = not FEATHER_STATIC_DEPS},
})

-- Local package (packages/assimp.lua) builds assimp's bundled minizip instead of
-- the system one, whose pkgconfig omits the include dir on Linux.
add_requires("assimp 6.0.5", {
    system = false,
    alias  = "assimp",
    configs = {
        shared    = not FEATHER_STATIC_DEPS,
        no_export = true,
        debug     = false, -- assimp's CMakeLists has a PDB bug in debug
    },
})

-- Realtime Math, consumed as `import rtm;` (packages/rtm.lua). Feather's own math types compute
-- through it while staying plain structs the engine reflects.
add_requires("rtm v2.3.1", {system = false, alias = "rtm"})
-- SDL3 owns process-global state too; same reasoning as flecs above.
add_requires("libsdl3 3.4.x", {system = false, alias = "sdl3", configs = {shared = FEATHER_FORCE_SHARED_DEPS or not FEATHER_STATIC_DEPS}})

-- Header-only TOML parser and writer behind core's settings files; only a .cpp includes it.
add_requires("toml++ v3.4.0", {system = false, alias = "tomlplusplus"})

-- Only requested with the vex_renderer module (enable_vex_renderer, off on Apple).
if has_config("enable_vex_renderer") and not is_plat("macosx") then
    local vex_mode = is_mode("debug") and "debug" or (is_mode("releasedbg") and "development" or "shipping")
    local vex_backend = get_config("vex_backend")
    if vex_backend == nil or vex_backend == "auto" then
        vex_backend = is_plat("windows") and "dx12" or "vulkan"
    end
    add_requires("vex", {system = false, alias = "vex", configs = {vex_mode = vex_mode, backend = vex_backend}})

    -- vex_renderer deploys the Agility SDK itself, so it needs the package Vex was built against.
    if vex_backend == "dx12" then
        add_requires("directx12-agility 1.619.2", {system = false, alias = "directx12-agility"})
    end
end

-- webgpu_renderer compiles its Slang shaders to WGSL at runtime. Shared, because the static library is Rust's
-- whole runtime and, on Windows, tied to the MD C runtime.
if has_config("enable_webgpu_renderer") and not is_plat("macosx") then
    add_requires("slang 2026.18", {system = false, alias = "slang"})
    add_requires("wgpu-native v27.0.4+0", {system = false, alias = "wgpu-native", configs = {shared = true}})
end

if has_config("tests") then
    add_requires("gtest", {system = false, alias = "gtest", configs = {main = false, gmock = false}})
end
