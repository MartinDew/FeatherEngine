-- after_check script of static_modules, static_deps and static_cpp: unless given on the command line ("auto"),
-- their value follows link_mode. They have no set_default so that "unset" is visible here.
import("core.base.option")
import("core.project.project")

function main(opt)
    local given = option.get(opt:name())
    if given == nil or given == "auto" then
        opt:set_value(project.option("link_mode"):value() ~= "shared")
    end
end
