"""Interface preferences of a profile outside the Afterglow frame: the theme's
accent on EVO's player controls, and Circle on the main menu (the Afterglow
frame hands a Circle on its last screen to the provider screen, which applies
the profile's rule)."""

APP_EXIT = '''            // ProsperoTube app exit (extracted by host tests).
            const int exitAction = tube_app_exit_press(tube_ui_now_ms());
            if (exitAction == TUBE_UI_PRESS_ARMED) {
                toast("PROSPEROTUBE", "Press Circle again to close ProsperoTube");
                return true;
            }
            if (exitAction == TUBE_UI_PRESS_NOW) {
                Application::getInstance().requestSoftClose();
                return true;
            }
            // End ProsperoTube app exit.
'''


def apply_ui_prefs_overlay(replace, player, host):
    # The theme lends its accent to the player controls; with the classic ProsperoTube look EVO's own
    # theme (Player settings, device-wide) colours them.
    hud = player + "ui_kit/src/evo_hui_osd.cpp"
    replace(hud, '#include "tube_player_extra.h"', '#include "tube_player_extra.h"\n#include "tube_ui_style.h"')
    replace(hud, "void OsdScreen::draw(DrawList &list, const Context &ctx) const\n{\n    const ui::Fonts &fonts = ctx.fonts;",
            "void OsdScreen::draw(DrawList &list, const Context &evo_ctx) const\n{\n"
            "    // ProsperoTube colour scheme HUI.\n"
            "    Palette tube_palette = evo_ctx.palette;\n"
            "    const int tube_scheme = tube_ui_prefs()->scheme;\n"
            "    if (tube_scheme != TUBE_UI_CLASSIC)\n"
            "        tube_palette.accent = Color::rgb(g_tube_schemes[tube_scheme].accent);\n"
            "    const Context ctx{evo_ctx.fonts, evo_ctx.textures, tube_palette, evo_ctx.time};\n"
            "    // End ProsperoTube colour scheme HUI.\n"
            "    const ui::Fonts &fonts = ctx.fonts;")
    # Circle on the main menu.
    replace(host, '#include "evo_provider.h"\n#include "tube_provider.h"',
            '#include "evo_provider.h"\n#include "tube_provider.h"\n#include "tube_ui_style.h"')
    replace(host, "static long long queue_retry_now_ms() {",
            "static uint64_t tube_ui_now_ms() {\n    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(\n"
            "        std::chrono::steady_clock::now().time_since_epoch()).count();\n}\nstatic long long queue_retry_now_ms() {")
    replace(host, '        if (m_providerId == "youtube") {\n            evo_rmlui_provider_show_setup(); return true;\n        }',
            '        if (m_providerId == "youtube") {\n' + APP_EXIT + '            evo_rmlui_provider_show_setup(); return true;\n        }')
