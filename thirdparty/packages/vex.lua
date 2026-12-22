package("vex")
    set_kind("library")
    set_homepage("https://github.com/Narvin-Chana/Vex")
    set_urls("https://github.com/Narvin-Chana/Vex.git", {branch = "main"})
    -- Selects Vex's build type and its VEX_DEBUG/VEX_DEVELOPMENT/VEX_SHIPPING macros, which importers must share.
    add_configs("vex_mode", {description = "Vex build mode.", default = "shipping",
                             values = {"debug", "development", "shipping"}})
    -- DX12 only exists on Windows, which can also use Vulkan (for example under Wine/Proton).
    add_configs("backend", {description = "Vex graphics backend.", default = is_plat("windows") and "dx12" or "vulkan",
                            values = {"dx12", "vulkan"}})
    -- Must match VexDX12.cmake's DX_AGILITY_VERSION
    local AGILITY_VERSION = "618"
    add_deps("cmake ~4.2.2")

    on_load(function (package)
        if package:config("backend") == "dx12" then
            if not package:is_plat("windows") then
                raise("vex: the dx12 backend is only available on windows")
            end
            package:add("deps", "directx12-agility 1.618.1")
        elseif package:is_plat("windows", "mingw") then
            package:add("deps", "vulkan-headers 1.4.335+0", "vulkan-loader 1.4.335+0")
        end
    end)

    -- Shared by on_fetch and the module build in on_install, so both see the same includes/defines.
    local function vex_platform_info(package)
        local libdir = package:installdir("lib")
        local inc    = package:installdir("include")

        if package:config("backend") == "dx12" then
            if not os.isfile(path.join(libdir, "Vex.lib")) then
                return nil
            end
            return {
                -- magic_enum headers are double-nested (include/magic_enum/magic_enum/*.hpp)
                includedirs = {
                    inc,
                    path.join(inc, "magic_enum"),
                    path.join(inc, "directx"),
                    path.join(inc, "dxc"),
                    path.join(inc, "slang"),
                },
                linkdirs = {libdir},
                links    = {"Vex", "slang", "dxcompiler", "WinPixEventRuntime"},
                syslinks = {"d3d12", "dxgi", "dxguid"},
                defines  = {
                    "VEX_AGILITY_SDK_VERSION=" .. AGILITY_VERSION,
                    "VEX_DX12=1",
                    "VEX_VULKAN=0",
                    "VEX_SLANG=1",
                    "VEX_SHADER_COMPILER=1",
                    "VEX_DXC=1",
                },
            }
        elseif package:is_plat("windows", "mingw") then
            if not os.isfile(path.join(libdir, package:is_plat("windows") and "Vex.lib" or "libVex.a")) then
                return nil
            end
            local vk_headers = package:dep("vulkan-headers"):fetch()
            local vk_loader  = package:dep("vulkan-loader"):fetch()
            return {
                -- Fetched package include dirs may come back as sysincludedirs.
                includedirs = table.join(
                    {inc, path.join(inc, "magic_enum"), path.join(inc, "dxc"), path.join(inc, "slang")},
                    (vk_headers and (vk_headers.includedirs or vk_headers.sysincludedirs)) or {}
                ),
                linkdirs = table.join({libdir}, (vk_loader and vk_loader.linkdirs) or {}),
                links    = table.join(
                    {"Vex", "slang", "dxcompiler"},
                    (vk_loader and vk_loader.links) or {}
                ),
                defines  = {
                    "VEX_DX12=0",
                    "VEX_VULKAN=1",
                    "VEX_SLANG=1",
                    "VEX_SHADER_COMPILER=1",
                    "VEX_DXC=1",
                },
            }
        else
            if not os.isfile(path.join(libdir, "libVex.a")) then
                return nil
            end
            -- Only add an out-of-tree VULKAN_SDK include/lib dir; adding /usr/include
            -- explicitly would reorder it ahead of libstdc++'s own headers.
            local vulkan_includedirs = {}
            local vulkan_linkdirs = {}
            local vulkan_sdk = os.getenv("VULKAN_SDK")
            if vulkan_sdk and os.isdir(path.join(vulkan_sdk, "include")) then
                table.insert(vulkan_includedirs, path.join(vulkan_sdk, "include"))
            end
            if vulkan_sdk and os.isdir(path.join(vulkan_sdk, "lib")) then
                table.insert(vulkan_linkdirs, path.join(vulkan_sdk, "lib"))
            end
            return {
                includedirs = table.join(
                    {inc, path.join(inc, "magic_enum"), path.join(inc, "dxc"), path.join(inc, "slang")},
                    vulkan_includedirs
                ),
                linkdirs = table.join({libdir}, vulkan_linkdirs),
                links    = {"Vex", "slang", "dxcompiler"},
                syslinks = {"vulkan"},
                defines  = {
                    "VEX_DX12=0",
                    "VEX_VULKAN=1",
                    "VEX_SLANG=1",
                    "VEX_SHADER_COMPILER=1",
                    "VEX_DXC=1",
                },
            }
    end
    end

    local VEX_MODE_DEFINES = {
        debug       = {"VEX_DEBUG=1", "VEX_DEVELOPMENT=0", "VEX_SHIPPING=0"},
        development = {"VEX_DEBUG=0", "VEX_DEVELOPMENT=1", "VEX_SHIPPING=0"},
        shipping    = {"VEX_DEBUG=0", "VEX_DEVELOPMENT=0", "VEX_SHIPPING=1"},
    }
    local VEX_BUILD_TYPES = {debug = "Debug", development = "RelWithDebInfo", shipping = "Release"}

    local function vex_fetch_info(package)
        local info = vex_platform_info(package)
        if info then
            info.defines = table.join(info.defines, VEX_MODE_DEFINES[package:config("vex_mode")])
        end
        return info
    end

    on_install(function(package)
        local installdir = package:installdir()
        local builddir = path.join(installdir, ".cmake_build")

        -- Remove an invalid Vulkan validation layer Vex enables unconditionally
        local vkrhi = path.join("src", "Vulkan", "RHI", "VkRHI.cpp")
        if os.isfile(vkrhi) then
            local content = io.readfile(vkrhi)
            local patched, n = content:gsub(
                'layers%.push_back%("VK_LAYER_KHRONOS_synchronization2"%);[^\n]*\n?', "")
            if n > 0 then
                cprint("${cyan}[vex]${reset} Patched VkRHI.cpp: removed VK_LAYER_KHRONOS_synchronization2")
                content = patched
                io.writefile(vkrhi, content)
            end
            -- Validation is skipped when its layer isn't installed (e.g. under Wine/Proton) instead of failing instance creation.
            local layer_old = [[
    if (enableGPUBasedValidation)
    {
        layers.push_back("VK_LAYER_KHRONOS_validation");
    }
]]
            local layer_new = [[
    if (enableGPUBasedValidation)
    {
        u32 layerCount = 0;
        VEX_VK_CHECK << ::vk::enumerateInstanceLayerProperties(&layerCount, nullptr);
        std::vector<::vk::LayerProperties> layerProperties(layerCount);
        VEX_VK_CHECK << ::vk::enumerateInstanceLayerProperties(&layerCount, layerProperties.data());
        enableGPUBasedValidation = false;
        for (const auto& layer : layerProperties)
        {
            if (std::string_view(layer.layerName.data()) == "VK_LAYER_KHRONOS_validation")
            {
                enableGPUBasedValidation = true;
            }
        }
        if (enableGPUBasedValidation)
        {
            layers.push_back("VK_LAYER_KHRONOS_validation");
        }
        else
        {
            VEX_LOG(Warning, "VK_LAYER_KHRONOS_validation is not installed, GPU validation is disabled.");
        }
    }
]]
            local s, e = content:find(layer_old, 1, true)
            if s then
                cprint("${cyan}[vex]${reset} Patched VkRHI.cpp: validation layer only requested when installed")
                io.writefile(vkrhi, content:sub(1, s - 1) .. layer_new .. content:sub(e + 1))
            end
        end

        local vexdx12 = path.join("cmake", "VexDX12.cmake")
        if os.isfile(vexdx12) then
            local content = io.readfile(vexdx12)
            local patched, n = content:gsub(
                '%${PIX_EVENTS_DIR%}/include', "${PIX_EVENTS_DIR}/Include")
            if n > 0 then
                cprint("${cyan}[vex]${reset} Patched VexDX12.cmake: PIX_INCLUDE_DIR case (include -> Include)")
                io.writefile(vexdx12, patched)
            end
        end

        local dxc_compiler_h = path.join("src", "ShaderCompiler", "Compiler", "DXC", "DXCCompiler.h")
        if os.isfile(dxc_compiler_h) then
            local content = io.readfile(dxc_compiler_h)
            local patched, n = content:gsub("<Unknwn%.h>", "<unknwn.h>")
            if n > 0 then
                cprint("${cyan}[vex]${reset} Patched DXCCompiler.h: Unknwn.h case (Unknwn.h -> unknwn.h)")
                io.writefile(dxc_compiler_h, patched)
            end
        end

        -- GCC rejects `inline constexpr Handle X;` (no initializer) for the debug-bitfield handle types
        for _, header in ipairs(os.files(path.join("src", "**.h"))) do
            local content = io.readfile(header)
            local patched, n = content:gsub("(inline constexpr [%w_:]+ GInvalid[%w_]+);", "%1{};")
            if n > 0 then
                cprint("${cyan}[vex]${reset} Patched %s: value-initialized GInvalid* constants", path.filename(header))
                io.writefile(header, patched)
            end
        end

        local function ensure_include(relpath, header)
            if not os.isfile(relpath) then
                return
            end
            local content = io.readfile(relpath)
            if content:find("#include <" .. header .. ">", 1, true) then
                return
            end
            local patched, n = content:gsub('(#include%s+"[^"]+"\n)', "%1\n#include <" .. header .. ">\n", 1)
            if n > 0 then
                cprint("${cyan}[vex]${reset} Patched %s: added missing #include <%s>", path.filename(relpath), header)
                io.writefile(relpath, patched)
            end
        end
        ensure_include(path.join("src", "Vex", "Logger.cpp"), "chrono")
        ensure_include(path.join("src", "RHI", "RHIResourceLayout.cpp"), "cstring")
        ensure_include(path.join("src", "ShaderCompiler", "Compiler", "DXC", "DXCCompiler.cpp"), "cstring")
        ensure_include(path.join("src", "Vex", "PipelineStateCache.cpp"), "algorithm")

        local configs = {
            "-DVEX_ENABLE_SLANG=ON",
            "-DVEX_BUILD_EXAMPLES=OFF",
            "-DVEX_BUILD_TESTS=OFF",
            "-DVEX_BUILD_TOOLS=OFF",
            "-DCMAKE_WINDOWS_EXPORT_ALL_SYMBOLS=ON",
            "-DCMAKE_CXX_STANDARD=23",
            "-DCMAKE_BUILD_TYPE=" .. VEX_BUILD_TYPES[package:config("vex_mode")],
        }
        if package:is_plat("windows") then
            -- table.insert(configs, "-DCMAKE_POLICY_DEFAULT_CMP0091=NEW") -- so MSVC_RUNTIME_LIBRARY below takes effect
        end
        if package:is_plat("linux") then
            -- Match whatever compiler xmake resolved instead of cmake's autodetected /usr/bin/c++
            local cc  = package:tool("cc")
            local cxx = package:tool("cxx")
            if cc  then table.insert(configs, "-DCMAKE_C_COMPILER="   .. cc)  end
            if cxx then table.insert(configs, "-DCMAKE_CXX_COMPILER=" .. cxx) end
        end
        if package:is_plat("windows", "mingw") then
            table.insert(configs, "-DVEX_GRAPHICS_BACKEND=" .. package:config("backend"):upper())
        end
        if package:config("backend") == "vulkan" and package:is_plat("windows", "mingw") then
            local vk_headers = package:dep("vulkan-headers"):fetch()
            local vk_loader  = package:dep("vulkan-loader"):fetch()
            if vk_headers and vk_headers.includedirs and vk_headers.includedirs[1] then
                table.insert(configs, "-DVulkan_INCLUDE_DIR=" .. vk_headers.includedirs[1])
            end
            if vk_loader and vk_loader.linkdirs and vk_loader.linkdirs[1] then
                local implib = package:is_plat("windows") and "vulkan-1.lib" or "libvulkan-1.dll.a"
                table.insert(configs, "-DVulkan_LIBRARY=" .. path.join(vk_loader.linkdirs[1], implib))
            end
        end
        if package:is_plat("mingw") then
            local uuid_shim = path.join(builddir, "mingw_dxc_uuidof_shim.h")
            os.mkdir(builddir)
            io.writefile(uuid_shim, [[
#pragma once
#include <unknwn.h>
struct IDxcBlob;
struct IDxcBlobUtf8;
struct IDxcUtils;
struct IDxcResult;
struct IDxcCompiler3;
__CRT_UUID_DECL(IDxcBlob, 0x8BA5FB08,0x5195,0x40e2,0xAC,0x58,0x0D,0x98,0x9C,0x3A,0x01,0x02)
__CRT_UUID_DECL(IDxcBlobUtf8, 0x3DA636C9,0xBA71,0x4024,0xA3,0x01,0x30,0xCB,0xF1,0x25,0x30,0x5B)
__CRT_UUID_DECL(IDxcUtils, 0x4605C4CB,0x2019,0x492A,0xAD,0xA4,0x65,0xF2,0x0B,0xB7,0xD6,0x7F)
__CRT_UUID_DECL(IDxcResult, 0x58346CDA,0xDDE7,0x4497,0x94,0x61,0x6F,0x87,0xAF,0x5E,0x06,0x59)
__CRT_UUID_DECL(IDxcCompiler3, 0x228B4687,0x5A6A,0x4730,0x90,0x0C,0x97,0x02,0xB2,0x20,0x3F,0x54)
]])
            -- CMake reads backslashes in flag strings as escapes.
            table.insert(configs, "-DCMAKE_CXX_FLAGS=-include " .. (uuid_shim:gsub("\\", "/")))
        end
        import("package.tools.cmake").install(package, configs, {
            builddir        = builddir,
            cmake_generator = "Ninja",
        })

        -- Collect runtime artifacts out of cmake's _deps for on_fetch()/deploy steps
        local deps = path.join(builddir, "_deps")

        -- A stale FetchContent dir from a prior build can sit next to the
        -- current one; use the most recently built match, and warn if ambiguous.
        local function pick_latest_dir(pattern)
            local dirs = os.dirs(path.join(deps, pattern))
            if #dirs == 0 then
                return nil
            end
            if #dirs > 1 then
                table.sort(dirs, function(a, b) return os.mtime(a) > os.mtime(b) end)
                cprint("${yellow}[vex]${reset} multiple dirs matched '%s' (%s), using most recently built: %s",
                    pattern, table.concat(dirs, ", "), dirs[1])
            end
            return dirs[1]
        end

        -- Vex's FetchContent-declared slang dir name has changed upstream
        -- before (plain "slang" -> "slang_${SLANG_VERSION}"); glob instead of
        -- hardcoding, so a future rename doesn't silently skip this block.
        local slang_src = pick_latest_dir("slang*-src")
        if slang_src and os.isdir(slang_src) then
            for _, dll in ipairs(os.files(path.join(slang_src, "**.dll"))) do
                os.cp(dll, package:installdir("runtime"))
            end
            local libdir = package:installdir("lib")
            for _, lib in ipairs(os.files(path.join(slang_src, "**", "slang.lib"))) do
                os.cp(lib, libdir)
                break
            end
            -- Prebuilt archives put headers in include/, source builds in src/
            for _, inc_dir in ipairs({
                path.join(slang_src, "include"),
                path.join(slang_src, "src"),
            }) do
                if os.isdir(inc_dir) then
                    local dst = package:installdir("include", "slang")
                    os.mkdir(dst)
                    for _, hdr in ipairs(os.files(path.join(inc_dir, "*.h"))) do
                        os.cp(hdr, dst)
                    end
                    for _, hdr in ipairs(os.files(path.join(inc_dir, "*.hpp"))) do
                        os.cp(hdr, dst)
                    end
                    break
                end
            end
        end

        -- Same FetchContent-name-includes-the-version pattern as slang above
        -- (cmake/VexDXC.cmake's DXC_NAME is "dxc_${DXC_VERSION}"), so this is
        -- glob-matched for the same reason.
        local dxc_src = pick_latest_dir("dxc*-src")
        if dxc_src and os.isdir(dxc_src) then
            local arch_map = {x86_64 = "x64", i386 = "x86", aarch64 = "arm64"}
            local arch = arch_map[package:arch()] or package:arch()
            local dxc_lib_dir = path.join(dxc_src, "lib", arch)
            local dxc_bin_dir = path.join(dxc_src, "bin", arch)
            if not os.isdir(dxc_lib_dir) then dxc_lib_dir = dxc_src end
            if not os.isdir(dxc_bin_dir) then dxc_bin_dir = dxc_src end

            for _, dll in ipairs(os.files(path.join(dxc_bin_dir, "*.dll"))) do
                os.cp(dll, package:installdir("runtime"))
            end
            local libdir = package:installdir("lib")
            local dxc_lib = path.join(dxc_lib_dir, "dxcompiler.lib")
            if os.isfile(dxc_lib) then
                os.cp(dxc_lib, libdir)
            end
        end

        -- DX12Headers.h includes d3dx12, which Vex takes from the Agility SDK and does not install.
        local agility_inc = path.join(deps, "d3d12_agility_sdk-src", "build", "native", "include")
        if package:config("backend") == "dx12" and os.isdir(agility_inc) then
            os.cp(path.join(agility_inc, "*"), package:installdir("include", "directx"))
        end

        if package:is_plat("windows") then
            local pix_bin = path.join(deps, "winpixevent-src", "bin", "x64")
            if os.isdir(pix_bin) then
                os.cp(path.join(pix_bin, "WinPixEventRuntime.dll"), package:installdir("runtime"))
            end
            -- D3D12 Agility SDK DLLs come from the xrepo directx12-agility
            -- package, not Vex's internal _deps/ (see thirdparty/xmake.lua).
            local libdir = package:installdir("lib")
            local pix_lib = path.join(pix_bin, "WinPixEventRuntime.lib")
            if os.isfile(pix_lib) then os.cp(pix_lib, libdir) end
        elseif package:is_plat("mingw") then
        else
            local libdir = package:installdir("lib")
            local runtimedir = package:installdir("runtime")
            os.mkdir(runtimedir)
            if slang_src then
                for _, so in ipairs(os.files(path.join(slang_src, "lib", "libslang*.so*"))) do
                    os.cp(so, libdir)
                    os.cp(so, runtimedir)
                end
            end
            if dxc_src then
                for _, so in ipairs(os.files(path.join(dxc_src, "lib", "libdxcompiler.so*"))) do
                    os.cp(so, libdir)
                    os.cp(so, runtimedir)
                end
                -- libdxil.so is a runtime dep of dxcompiler, not linked directly
                for _, so in ipairs(os.files(path.join(dxc_src, "lib", "libdxil.so*"))) do
                    os.cp(so, runtimedir)
                end
            end
        end

        -- Vex's install(DIRECTORY src/) only matches *.h, so InlineVector.h's .hpp dependency is left behind
        for _, hpp in ipairs(os.files(path.join("src", "Vex", "Containers", "**.hpp"))) do
            local dst = path.join(package:installdir("include"), path.directory(path.relative(hpp, "src")))
            os.mkdir(dst)
            os.cp(hpp, dst)
        end

        if os.isdir("shaders") then
            os.cp(path.join("shaders", "*"), package:installdir("shaders"))
        end

        -- Vex's module interface is built here so xmake writes its meta-info next to it
        -- (modules/<name>/Vex.cppm.meta-info); any target using this package can then `import Vex;`.
        local module_src = path.join("src", "Vex.cppm")
        if os.isfile(module_src) then
            local info = vex_fetch_info(package)
            local function quoted(list)
                local out = {}
                for _, v in ipairs(list) do table.insert(out, string.format("%q", v)) end
                return table.concat(out, ", ")
            end
            -- Not named Vex: its static lib would overwrite cmake's libVex.a in the same lib dir.
            io.writefile("xmake.lua", string.format([[
                target("vex_module")
                    set_kind("static")
                    set_languages("c++23")
                    set_policy("build.c++.modules", true)
                    add_includedirs(%s)
                    add_defines(%s)
                    if is_plat("windows", "mingw") then
                        add_defines("NOMINMAX", "WIN32_LEAN_AND_MEAN")
                    end
                    add_files(%q, {public = true})
            ]], quoted(info.includedirs), quoted(info.defines), module_src:gsub("\\", "/")))
            import("package.tools.xmake").install(package)
        end

        -- Must be compiled into the host executable, not just linked
        local agility_src = path.join("src", "DX12", "DX12AgilitySDK.cpp")
        if package:config("backend") == "dx12" and os.isfile(agility_src) then
            local dst = package:installdir("src", "DX12")
            os.mkdir(dst)
            os.cp(agility_src, dst)
        end
    end)

    on_fetch(function(package)
        local info = vex_fetch_info(package)
        if info then
            -- With libfiles set, xmake builds the `Vex` module as a BMI only in importers and links this lib.
            local lib = package:is_plat("windows") and "Vex.lib" or "libVex.a"
            info.libfiles = {path.join(package:installdir("lib"), lib)}
            -- Holds the module's initializer symbol that importers reference.
            table.insert(info.links, 1, "vex_module")
        end
        return info
    end)
package_end()
