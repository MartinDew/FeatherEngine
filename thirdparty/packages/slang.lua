-- Slang's official release binaries, which ship their own CMake package. xmake-repo only builds older versions from source.
package("slang")
    set_kind("library")
    set_homepage("https://github.com/shader-slang/slang")
    set_description("Making it easier to work with shaders (prebuilt)")
    set_license("MIT")

    -- By the package's platform, not the project's: cross-compiling also needs slangc for the build machine.
    on_source(function (package)
        local release = "https://github.com/shader-slang/slang/releases/download/v$(version)/slang-$(version)"
        if package:is_plat("windows", "mingw") then
            package:add("urls", release .. "-windows-x86_64.zip")
            package:add("versions", "2026.18", "6ffa4827b519fd0a85b38407049d87ab0c1f045fe2289cb1e6831f965169f8a1")
        else
            package:add("urls", release .. "-linux-x86_64.tar.gz")
            package:add("versions", "2026.18", "03acde8d19ad17f7b94312078ed945bed554a220feff084898a1bc94a9c998f5")
        end
    end)

    -- The other libraries of the release are loaded at runtime, not linked.
    add_links("slang-compiler")

    on_install("windows|x64", "mingw|x86_64", "linux|x86_64", function (package)
        os.cp("*", package:installdir())
    end)

    on_test(function (package)
        assert(os.isfile(path.join(package:installdir("include"), "slang.h")))
    end)
package_end()
