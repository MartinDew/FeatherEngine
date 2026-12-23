-- SPIRV-Reflect with the CMake config Vex looks for. xmake-repo's recipe runs a nested project that loses local toolchains.
package("spirv-reflect")
    set_kind("library")
    set_homepage("https://github.com/KhronosGroup/SPIRV-Reflect")
    set_description("Lightweight reflection library for SPIR-V bytecode")
    set_license("Apache-2.0")

    add_urls("https://github.com/KhronosGroup/SPIRV-Reflect/archive/refs/tags/vulkan-sdk-$(version).tar.gz",
             {version = function (version) return (version:rawstr():gsub("%+", ".")) end})
    add_versions("1.4.321+0", "254ed36128e7abe8fb12ef804319d0790e059093c116e9fe55d4003880515f85")

    on_install(function (package)
        -- spirv_reflect.h includes "./include/spirv/unified1/spirv.h", so include/ is installed beside it.
        io.writefile("xmake.lua", [[
            add_rules("mode.debug", "mode.release")
            target("spirv-reflect")
                set_kind("static")
                add_files("spirv_reflect.c")
                add_headerfiles("spirv_reflect.h")
                add_headerfiles("(include/spirv/**.h)")
        ]])
        import("package.tools.xmake").install(package)

        local lib = package:is_plat("windows") and "spirv-reflect.lib" or "libspirv-reflect.a"
        local cmakedir = package:installdir("lib", "cmake", "unofficial-spirv-reflect")
        io.writefile(path.join(cmakedir, "unofficial-spirv-reflect-config.cmake"), [[
get_filename_component(_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
if(NOT TARGET unofficial::spirv-reflect)
    add_library(unofficial::spirv-reflect STATIC IMPORTED)
    set_target_properties(unofficial::spirv-reflect PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${_prefix}/include"
        IMPORTED_LOCATION "${_prefix}/lib/]] .. lib .. [[")
endif()
]])
        io.writefile(path.join(cmakedir, "unofficial-spirv-reflect-config-version.cmake"), format([[
set(PACKAGE_VERSION "%s")
if(NOT PACKAGE_VERSION VERSION_LESS PACKAGE_FIND_VERSION)
    set(PACKAGE_VERSION_COMPATIBLE TRUE)
endif()
]], (package:version_str():gsub("%+", "."))))
    end)

    on_test(function (package)
        assert(package:has_cfuncs("spvReflectGetCodeSize", {includes = "spirv_reflect.h"}))
    end)
package_end()
