target("feather_tests")
    set_kind("binary")
    set_targetdir("$(builddir)/bin")
    add_rules("feather.binary", "feather.deploy_shared_deps")
    add_deps("world", "test_types")
    add_packages("gtest")
    add_files("**.cpp")
    -- One xmake test entry per area; a test's suite name starts with its area.
    for _, area in ipairs({"Framework", "Math", "Reflection", "Core", "Resources", "Rendering", "World"}) do
        add_tests(area:lower(), {runargs = {"--gtest_filter=" .. area .. "_*"}, run_timeout = 300000})
    end
