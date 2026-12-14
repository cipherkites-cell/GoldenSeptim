-- The Golden Septim - SKSE plugin. xmake 3 + CommonLibSSE-NG.
-- CommonLibSSE-NG goes in lib/commonlibsse-ng inside this folder. Build: open a terminal here and run  xmake
set_xmakever("3.0.0")

if os.isdir(path.join(os.scriptdir(), "lib", "commonlibsse-ng")) then
    includes("lib/commonlibsse-ng")
else
    includes("../../ShellGame/Plugin/lib/commonlibsse-ng")
end

local PLUGIN_NAME = "GoldenSeptim"
local PLUGIN_VERSION = "1.0.7"

set_project(PLUGIN_NAME)
set_version(PLUGIN_VERSION)

set_languages("c++23")
set_warnings("allextra")
add_defines("UNICODE", "_UNICODE")

-- 0.1.23: what xmake's "mode.release" did, without its "-DNDEBUG" cxflag (MSVC check: "is ignored" warning)
if is_mode("release") then
    set_optimize("fastest")
    set_strip("all")
    add_defines("NDEBUG")
end

target(PLUGIN_NAME)
    add_deps("commonlibsse-ng")

    add_rules("commonlibsse-ng.plugin", {
        name = PLUGIN_NAME,
        author = "Skygwent",
        description = "The Golden Septim: the casino tower's games"
    })

    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    set_pcxxheader("src/pch.h")

    -- After building: dist/GoldenSeptim/ = SKSE\Plugins\GoldenSeptim.dll + .ini, Magelight\GoldenSeptim (the bet page + icons)
    after_build(function (target)
        local assets = path.join(os.projectdir(), "assets")
        local dist = path.join(os.projectdir(), "dist", PLUGIN_NAME)
        local plugins = path.join(dist, "SKSE", "Plugins")
        os.tryrm(dist)
        os.mkdir(plugins)
        os.cp(target:targetfile(), plugins)
        os.cp(path.join(assets, "SKSE", "Plugins", "GoldenSeptim.ini"), plugins)
        os.cp(path.join(assets, "SKSE", "Plugins", "GoldenSeptim"), path.join(plugins, "GoldenSeptim"))   -- 0.1.43: Lang\ (translations)
        os.mkdir(path.join(dist, "Magelight"))
        os.cp(path.join(assets, "Magelight", "GoldenSeptim"), path.join(dist, "Magelight", "GoldenSeptim"))
        cprint("${bright green}Plugin ready: ${clear}dist/%s", PLUGIN_NAME)
    end)
