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
    add_deps("cmake ~4.2.2")

    -- Vex's CMake takes these packages in place of its own downloads; versions follow cmake/Vex*.cmake.
    on_load(function (package)
        package:add("deps", "directx-dxc 1.9.2602", {system = false})
        package:add("deps", "slang 2026.18", {system = false})
        if package:config("backend") == "dx12" then
            if not package:is_plat("windows") then
                raise("vex: the dx12 backend is only available on windows")
            end
            package:add("deps", "directx12-agility 1.619.2", {system = false})
            package:add("deps", "winpixevent 1.0.240308001", {system = false})
        else
            package:add("deps", "vulkan-headers 1.4.335+0", "vulkan-loader 1.4.335+0")
            package:add("deps", "spirv-headers 1.4.335+0", "spirv-reflect 1.4.335+0", {system = false})
        end
    end)

    -- Shared by on_fetch and the module build; the dependencies' own flags come from their packages.
    local function vex_platform_info(package)
        local libdir = package:installdir("lib")
        local inc    = package:installdir("include")
        if not os.isfile(path.join(libdir, package:is_plat("windows") and "Vex.lib" or "libVex.a")) then
            return nil
        end

        local dx12 = package:config("backend") == "dx12"
        return {
            -- magic_enum headers are double-nested (include/magic_enum/magic_enum/*.hpp)
            includedirs = {inc, path.join(inc, "magic_enum")},
            linkdirs = {libdir},
            links    = {"Vex"},
            syslinks = dx12 and {"d3d12", "dxgi", "dxguid"} or nil,
            defines  = {
                "VEX_DX12=" .. (dx12 and "1" or "0"),
                "VEX_VULKAN=" .. (dx12 and "0" or "1"),
                "VEX_MODULES=0",
                "VEX_SLANG=1",
                "VEX_SHADER_COMPILER=1",
                "VEX_DXC=1",
            },
        }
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

        local dxc_compiler_h = path.join("src", "ShaderCompiler", "Compiler", "DXC", "DXCCompiler.h")
        if os.isfile(dxc_compiler_h) then
            local content = io.readfile(dxc_compiler_h)
            local patched, n = content:gsub("<Unknwn%.h>", "<unknwn.h>")
            if n > 0 then
                cprint("${cyan}[vex]${reset} Patched DXCCompiler.h: Unknwn.h case (Unknwn.h -> unknwn.h)")
                io.writefile(dxc_compiler_h, patched)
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
        -- find_package() is required to succeed, so a dependency that isn't picked up fails instead of downloading.
        local function cmake_path(p)
            return (p:gsub("\\", "/"))
        end
        local function use_package(name, cmakedir)
            table.insert(configs, "-DCMAKE_REQUIRE_FIND_PACKAGE_" .. name .. "=ON")
            table.insert(configs, "-D" .. name .. "_DIR=" .. cmake_path(cmakedir))
        end
        use_package("dxc", path.join(package:dep("directx-dxc"):installdir(), "lib", "cmake", "directx-dxc"))
        local slangdir = package:dep("slang"):installdir()
        use_package("slang", package:is_plat("windows", "mingw") and path.join(slangdir, "cmake")
                                                                 or path.join(slangdir, "lib", "cmake", "slang"))

        if package:config("backend") == "dx12" then
            use_package("winpixevent", path.join(package:dep("winpixevent"):installdir(), "lib", "cmake", "winpixevent"))

            -- Vex reads the Agility SDK from a NuGet package layout, staged here from the xrepo package.
            local agility = package:dep("directx12-agility")
            local nuget = path.absolute(path.join(builddir, "agility"))
            os.mkdir(path.join(nuget, "build", "native", "bin"))
            os.cp(path.join(agility:installdir(), "include"), path.join(nuget, "build", "native"))
            os.cp(path.join(agility:installdir(), "bin"), path.join(nuget, "build", "native", "bin", "x64"))
            io.writefile(path.join(nuget, "Microsoft.Direct3D.D3D12.nuspec"),
                         "<version>" .. agility:version_str() .. "</version>\n")
            table.insert(configs, "-DFETCHCONTENT_SOURCE_DIR_D3D12_AGILITY_SDK=" .. cmake_path(nuget))
        else
            -- Fetched include dirs may come back as sysincludedirs; system packages may report none.
            local vk_headers = package:dep("vulkan-headers"):fetch()
            local vk_includes = vk_headers and (vk_headers.includedirs or vk_headers.sysincludedirs)
            if vk_includes then
                table.insert(configs, "-DVulkan_INCLUDE_DIR=" .. table.wrap(vk_includes)[1])
            end
            local vk_loader = package:dep("vulkan-loader"):fetch()
            local vk_linkdir = vk_loader and table.wrap(vk_loader.linkdirs)[1]
            if package:is_plat("windows", "mingw") and vk_linkdir then
                local implib = package:is_plat("windows") and "vulkan-1.lib" or "libvulkan-1.dll.a"
                table.insert(configs, "-DVulkan_LIBRARY=" .. path.join(vk_linkdir, implib))
            end

            -- xrepo's spirv-reflect has no CMake package, Vex looks for vcpkg's `unofficial-spirv-reflect`.
            local reflect = package:dep("spirv-reflect")
            local reflect_cmake = path.absolute(path.join(builddir, "spirv-reflect-config"))
            local libname = package:is_plat("windows") and "spirv-reflect-static.lib" or "libspirv-reflect-static.a"
            io.writefile(path.join(reflect_cmake, "unofficial-spirv-reflect-config.cmake"), format([[
if(NOT TARGET unofficial::spirv-reflect)
    add_library(unofficial::spirv-reflect STATIC IMPORTED)
    set_target_properties(unofficial::spirv-reflect PROPERTIES
        IMPORTED_LOCATION "%s"
        INTERFACE_INCLUDE_DIRECTORIES "%s;%s")
endif()
]], cmake_path(path.join(reflect:installdir("lib"), libname)), cmake_path(reflect:installdir("include")),
    cmake_path(package:dep("spirv-headers"):installdir("include"))))
            io.writefile(path.join(reflect_cmake, "unofficial-spirv-reflect-config-version.cmake"), [[
set(PACKAGE_VERSION "1.4.335.0")
set(PACKAGE_VERSION_COMPATIBLE TRUE)
]])
            use_package("spirv_reflect", reflect_cmake)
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

        -- The deploy step copies these next to the executable.
        local runtimedir = package:installdir("runtime")
        os.mkdir(runtimedir)
        for _, name in ipairs({"slang", "directx-dxc", "winpixevent"}) do
            local dep = package:dep(name)
            if dep then
                if package:is_plat("windows", "mingw") then
                    os.cp(path.join(dep:installdir("bin"), "*.dll"), runtimedir)
                else
                    os.cp(path.join(dep:installdir("lib"), "*.so*"), runtimedir, {symlink = true})
                end
            end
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
            local includedirs = table.join({}, info.includedirs)
            for _, dep in ipairs(package:orderdeps()) do
                local depinc = dep:installdir("include")
                if os.isdir(depinc) then
                    table.insert(includedirs, depinc)
                end
            end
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
            ]], quoted(includedirs), quoted(info.defines), module_src:gsub("\\", "/")))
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
