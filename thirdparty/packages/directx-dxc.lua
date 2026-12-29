-- DXC's official release binaries, packaged with the `directx-dxc` CMake config Vex looks for.
package("directx-dxc")
    set_kind("library")
    set_homepage("https://github.com/microsoft/DirectXShaderCompiler")
    set_description("DirectX Shader Compiler (prebuilt)")
    set_license("LLVM")

    local RELEASE = "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v$(version)/"
    if is_plat("windows", "mingw") then
        add_urls(RELEASE .. "dxc_2026_02_20.zip")
        add_versions("1.9.2602", "a1e89031421cf3c1fca6627766ab3020ca4f962ac7e2caa7fab2b33a8436151e")
    else
        add_urls(RELEASE .. "linux_dxc_2026_02_20.x86_64.tar.gz")
        add_versions("1.9.2602", "a1d3e3b5e1c5685b3eb27d5e8890e41d87df45def05112a2d6f1a63a931f7d60")
    end

    add_links("dxcompiler")

    on_install("windows|x64", "mingw|x86_64", "linux|x86_64", function (package)
        local location
        if package:is_plat("windows", "mingw") then
            os.cp("inc/*", package:installdir("include"))
            os.cp("bin/x64/*.dll", package:installdir("bin"))
            os.cp("lib/x64/dxcompiler.lib", package:installdir("lib"))
            location = [[IMPORTED_LOCATION "${_prefix}/bin/dxcompiler.dll" IMPORTED_IMPLIB "${_prefix}/lib/dxcompiler.lib"]]
        else
            os.cp("include/*", package:installdir("include"))
            os.cp("lib/*.so*", package:installdir("lib"))
            location = [[IMPORTED_LOCATION "${_prefix}/lib/libdxcompiler.so"]]
        end

        local cmakedir = package:installdir("lib", "cmake", "directx-dxc")
        io.writefile(path.join(cmakedir, "directx-dxc-config.cmake"), [[
get_filename_component(_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
if(NOT TARGET Microsoft::DirectXShaderCompiler)
    add_library(Microsoft::DirectXShaderCompiler SHARED IMPORTED)
    set_target_properties(Microsoft::DirectXShaderCompiler PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${_prefix}/include" ]] .. location .. [[)
endif()
]])
        io.writefile(path.join(cmakedir, "directx-dxc-config-version.cmake"), format([[
set(PACKAGE_VERSION "%s")
if(NOT PACKAGE_VERSION VERSION_LESS PACKAGE_FIND_VERSION)
    set(PACKAGE_VERSION_COMPATIBLE TRUE)
endif()
]], package:version_str()))
    end)

    on_test(function (package)
        local header = package:is_plat("windows", "mingw") and "dxcapi.h" or path.join("dxc", "dxcapi.h")
        assert(os.isfile(path.join(package:installdir("include"), header)))
    end)
package_end()
