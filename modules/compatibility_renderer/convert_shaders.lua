-- Converts shaders/compatibility.slang to GLSL 330 and GLSL ES 300, embedded as shaders/compatibility.gen.h.
-- Slang's own GLSL output is always #version 450, so it goes through SPIR-V and SPIRV-Cross.
import("core.project.depend")
import("core.project.project")

local STAGES = {
    {name = "vertex", entry = "VSMain", varyings = "out"},
    {name = "fragment", entry = "PSMain", varyings = "in"},
}
local LANGUAGES = {
    {name = "glsl330", args = {"--version", "330", "--no-es", "--no-420pack-extension"}},
    {name = "glsles300", args = {"--version", "300", "--es"}},
}
-- By location. These GLSL versions match varyings between stages by name.
local VARYINGS = {"v_world_position", "v_world_normal", "v_uv"}

-- The slang-to-glsl package exports the path of each tool as an environment variable.
local function _tool(name)
    local package = project.required_package("slang-to-glsl")
    local program = table.wrap(package and package:envs()[name])[1]
    assert(program and os.isfile(program), "%s not found in the slang-to-glsl package", name)
    return program
end

function main(target)
    local shader = path.join(target:scriptdir(), "shaders", "compatibility.slang")
    local header = path.join(target:scriptdir(), "shaders", "compatibility.gen.h")
    local slangc = _tool("SLANGC")
    local spirv_cross = _tool("SPIRV_CROSS")

    depend.on_changed(function ()
        cprint("${cyan}[codegen]${reset} compatibility_renderer shaders")
        local workdir = path.join(target:autogendir(), "shaders")
        os.mkdir(workdir)
        local out = {"#pragma once", "// Generated from compatibility.slang by convert_shaders.lua -- do not edit.", ""}
        for _, stage in ipairs(STAGES) do
            local spirv = path.join(workdir, stage.name .. ".spv")
            os.vrunv(slangc, {shader, "-target", "spirv", "-profile", "spirv_1_3", "-matrix-layout-column-major",
                              "-entry", stage.entry, "-stage", stage.name, "-o", spirv})
            for _, language in ipairs(LANGUAGES) do
                local glsl = path.join(workdir, stage.name .. "." .. language.name)
                local argv = table.join({spirv, "--output", glsl}, language.args)
                for index, varying in ipairs(VARYINGS) do
                    table.join2(argv, "--rename-interface-variable", stage.varyings, tostring(index - 1), varying)
                end
                if stage.name == "vertex" then
                    table.insert(argv, "--fixup-clipspace")
                end
                os.vrunv(spirv_cross, argv)
                table.insert(out, format("inline constexpr char compatibility_%s_%s[] = R\"glsl(%s)glsl\";\n",
                                         stage.name, language.name, io.readfile(glsl)))
            end
        end
        io.writefile(header, table.concat(out, "\n"))
    end, {
        dependfile = target:dependfile("compatibility_shaders"),
        files = {shader, path.join(target:scriptdir(), "convert_shaders.lua")},
        values = {slangc, spirv_cross},
        changed = not os.isfile(header),
    })
end
