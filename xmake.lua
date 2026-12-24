add_rules("mode.debug", "mode.release")

add_repositories("levimc-repo https://github.com/LiteLDev/xmake-repo.git")

option("target_type")
    set_default("client")
    set_showmenu(true)
    set_values("server", "client")
option_end()

option("enable_game_hooks")
    set_default(false)
    set_showmenu(true)
    set_description("Enable internal Minecraft client hooks (verify signatures against downloaded 26.60.* SDK headers)")
option_end()

-- Pin to LeviLamina Stable 26.60.x (Minecraft Bedrock Windows 1.26.60.5)
add_requires("levilamina 26.60.*", {configs = {target_type = get_config("target_type")}})
add_requires("levibuildscript")

if not has_config("vs_runtime") then
    set_runtimes("MD")
end

target("BetterResourcePackManager")
    add_rules("@levibuildscript/linkrule")
    add_rules("@levibuildscript/modpacker")

    if is_plat("windows") then
        add_defines("NOMINMAX", "UNICODE", "_HAS_CXX23=1")
        set_exceptions("none") -- Avoid conflicts with /EHa
        add_cxflags(
            "/EHa",
            "/utf-8",
            "/W4",
            "/w44265",
            "/w44289",
            "/w44296",
            "/w45263",
            "/w44738",
            "/w45204"
        )
        add_cxflags(
            "/EHs",
            "-Wno-microsoft-cast",
            "-Wno-invalid-offsetof",
            "-Wno-c++2b-extensions",
            "-Wno-microsoft-include",
            "-Wno-overloaded-virtual",
            "-Wno-ignored-qualifiers",
            "-Wno-missing-field-initializers",
            "-Wno-potentially-evaluated-expression",
            "-Wno-pragma-system-header-outside-header",
            {tools = {"clang_cl"}}
        )
        set_toolchains("clang-cl")
    end

    if has_config("enable_game_hooks") then
        add_defines("BRPM_ENABLE_GAME_HOOKS=1")
    else
        add_defines("BRPM_ENABLE_GAME_HOOKS=0")
    end

    add_packages("levilamina")
    set_kind("shared")
    set_languages("c++20")
    set_symbols("debug")

    add_headerfiles("src/**.h")
    add_files("src/**.cpp")
    add_includedirs("src")

    if is_config("target_type", "client") then
        add_defines("BRPM_CLIENT_BUILD=1")
        add_headerfiles("src-client/**.h")
        add_files("src-client/**.cpp")
        add_includedirs("src-client")
    end
