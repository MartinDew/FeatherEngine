-- slangc and spirv-cross for the build machine. A binary package's dependencies are host packages that don't inherit
-- the project's toolchain, which a direct add_requires() of these library packages would when cross-compiling.
package("slang-to-glsl")
    set_kind("binary")
    set_description("The tools compatibility_renderer converts its Slang shaders to GLSL with")

    add_deps("slang 2026.18", "spirv-cross 1.3.268+0", {system = false})

    on_install(function (package)
        local suffix = is_host("windows") and ".exe" or ""
        for name, program in pairs({SLANGC = "slangc", SPIRV_CROSS = "spirv-cross"}) do
            local dep = program == "slangc" and "slang" or "spirv-cross"
            package:setenv(name, path.join(package:dep(dep):installdir("bin"), program .. suffix))
        end
    end)

    on_fetch(function (package)
        return package:getenv("SLANGC") and {program = package:getenv("SLANGC")[1]} or nil
    end)

    on_test(function (package)
        os.vrunv(package:getenv("SLANGC")[1], {"-v"})
        os.vrunv(package:getenv("SPIRV_CROSS")[1], {"--help"})
    end)
package_end()
