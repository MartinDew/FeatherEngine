-- WinPixEventRuntime's NuGet binaries, packaged with the CMake config Vex looks for. xmake-repo's needs msbuild.
package("winpixevent")
    set_kind("library")
    set_homepage("https://devblogs.microsoft.com/pix")
    set_description("WinPixEventRuntime (prebuilt)")
    set_license("MIT")

    add_urls("https://www.nuget.org/api/v2/package/WinPixEventRuntime/$(version)#WinPixEventRuntime-$(version).zip")
    add_versions("1.0.240308001", "726acc93d6968e2146261a1e415521747d50ad69894c2b42b5d0d4c29fd66ec4")

    add_links("WinPixEventRuntime")

    on_install("windows|x64", "mingw|x86_64", function (package)
        os.cp("Include/*", package:installdir("include"))
        os.cp("bin/x64/*.dll", package:installdir("bin"))
        os.cp("bin/x64/*.lib", package:installdir("lib"))

        local cmakedir = package:installdir("lib", "cmake", "winpixevent")
        io.writefile(path.join(cmakedir, "winpixevent-config.cmake"), [[
get_filename_component(_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
if(NOT TARGET Microsoft::WinPixEventRuntime)
    add_library(Microsoft::WinPixEventRuntime SHARED IMPORTED)
    set_target_properties(Microsoft::WinPixEventRuntime PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${_prefix}/include"
        IMPORTED_LOCATION "${_prefix}/bin/WinPixEventRuntime.dll"
        IMPORTED_IMPLIB "${_prefix}/lib/WinPixEventRuntime.lib")
endif()
]])
        io.writefile(path.join(cmakedir, "winpixevent-config-version.cmake"), format([[
set(PACKAGE_VERSION "%s")
if(NOT PACKAGE_VERSION VERSION_LESS PACKAGE_FIND_VERSION)
    set(PACKAGE_VERSION_COMPATIBLE TRUE)
endif()
]], package:version_str()))
    end)

    on_test(function (package)
        assert(os.isfile(path.join(package:installdir("lib"), "WinPixEventRuntime.lib")))
    end)
package_end()
