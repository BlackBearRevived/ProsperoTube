// The Circle block of the generated provider screen, compiled as it ships: the
// main menu (nothing, two presses to close, or close at once). The Afterglow frame
// hands a Circle on its last screen to this block. SPDX-License-Identifier: GPL-3.0-or-later
#include "tube_ui_style.h"
#include <cassert>
#include <cstdio>
#include <string>

static int g_closed, g_setup, g_back, g_back_consumes, g_app_mode;
static uint64_t g_now, g_app_armed;
static std::string g_toast;
static int tube_app_exit_press(uint64_t now) { return tube_ui_press(g_app_mode, now, &g_app_armed); }
static uint64_t tube_ui_now_ms() { return g_now; }
static void evo_rmlui_provider_show_setup() { ++g_setup; }
static void toast(const char* title, const char* text) { g_toast = std::string(title) + ": " + text; }
struct Application {
    static Application& getInstance() { static Application app; return app; }
    void requestSoftClose() { ++g_closed; }
};

/* The Circle branch of the provider screen around the generated block. */
static bool circle(const std::string& m_providerId) {
    if (g_back_consumes) { ++g_back; return true; }      /* the browser popped a level or left the results */
    if (m_providerId == "youtube") {
#include "app_exit.inc"
        evo_rmlui_provider_show_setup(); return true;
    }
    return true;
}

int main() {
    /* Defaults: the main menu keeps what Circle did before. */
    g_now = 1000;
    assert(circle("youtube") && g_setup == 1 && !g_closed && g_toast.empty());
    /* The main menu: press twice to close. */
    g_back_consumes = 0; g_app_mode = TUBE_UI_EXIT_DOUBLE; g_now = 9000; g_setup = 0;
    assert(circle("youtube") && !g_closed && !g_setup && g_toast == "PROSPEROTUBE: Press Circle again to close ProsperoTube");
    g_now = 10999; assert(circle("youtube") && g_closed == 1 && !g_setup);
    g_now = 12000; assert(circle("youtube") && g_closed == 1);
    g_now = 14001; assert(circle("youtube") && g_closed == 1);       /* too late */
    g_now = 14002; assert(circle("youtube") && g_closed == 2);
    /* Close at once. */
    g_app_mode = TUBE_UI_EXIT_SINGLE; g_now = 20000;
    assert(circle("youtube") && g_closed == 3 && !g_setup);
    /* A press that the browser consumed (a level popped) never reaches the exit rule. */
    g_back_consumes = 1; g_back = 0;
    assert(circle("youtube") && g_back == 1 && g_closed == 3);
    g_back_consumes = 0; g_app_mode = TUBE_UI_EXIT_NONE;
    assert(circle("youtube") && g_setup == 1 && g_closed == 3);
    assert(circle("iptv") && g_setup == 1 && g_closed == 3);
    puts("PASS: Circle on the main menu as generated");
    return 0;
}
