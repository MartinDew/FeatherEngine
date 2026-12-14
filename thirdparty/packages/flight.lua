add_repositories("flight https://github.com/MartinDew/flight main")
add_requires("flight 0.1.2", {alias = "flight", configs = {shared = not get_config("static_deps")}})
