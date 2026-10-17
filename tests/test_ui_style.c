/* Interface preferences without a screen: value lists, validation, the video
 * actions menu and the Circle rules. (The classic browser's grid, style rules,
 * marquee and sheet palette went with it in 1.000.010.) SPDX-License-Identifier: GPL-3.0-or-later */
#include "tube_ui_style.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>

static void test_defaults_and_validation(void) {
    TubeUiPrefs p, zero; tube_ui_defaults(&p);
    assert(p.ui_scale == 100 && p.grid_scale == 100 && p.title_lines == 1 && !p.title_scroll && p.scroll_speed == 10);
    assert(p.subtitle_lines == 1 && !p.square && !p.scheme && p.app_exit == TUBE_UI_EXIT_NONE && !p.search_exit && !p.menu_hidden);
    for (int i = 0; i < TUBE_MENU_KEYS; ++i) assert(p.menu_order[i] == i);
    assert(tube_ui_plain(&p) && !tube_ui_validate(&p));
    /* An all-zero block, as an older build leaves it, validates to the defaults. */
    memset(&zero, 0, sizeof zero); assert(tube_ui_validate(&zero) > 0 && !memcmp(&zero, &p, sizeof p));
    TubeUiPrefs bad = p;
    bad.ui_scale = 99; bad.grid_scale = 45; bad.title_lines = 5; bad.title_scroll = 2; bad.scroll_speed = 12; bad.subtitle_lines = 0;
    bad.square = -1; bad.scheme = TUBE_UI_SCHEMES; bad.app_exit = 3; bad.search_exit = 7; bad.menu_order[3] = 4;
    bad.menu_hidden = (uint64_t)1 << 40 | 2;
    assert(tube_ui_validate(&bad) == 12);
    p.menu_hidden = 2; assert(!memcmp(&bad, &p, sizeof p));
    /* SmartTube's value lists. */
    assert(TUBE_UI_SCALES == 19 && g_tube_ui_scales[0] == 40 && g_tube_ui_scales[18] == 140 && g_tube_ui_scales[3] == 65);
    assert(TUBE_GRID_SCALES == 13 && g_tube_grid_scales[0] == 50 && g_tube_grid_scales[8] == 125 && g_tube_grid_scales[12] == 150);
    assert(TUBE_UI_SCHEMES == 13 && TUBE_UI_THEMES == 4);
}

static void test_menu(void) {
    TubeUiPrefs p; tube_ui_defaults(&p);
    static const struct { const char *row; const char *key; } rows[] = {
        {"account:confirm:like:dQw4w9WgXcQ", "like"}, {"account:confirm:watch_later_add:dQw4w9WgXcQ", "watch-later-add"},
        {"account:confirm:subscribe:UCabcdefghijklmnopqrstuv", "subscribe"}, {"account:confirm:hide:dQw4w9WgXcQ", "hide"},
        {"account:confirm:dont_recommend_channel:dQw4w9WgXcQ", "dont-recommend"},
        {"playlist:pick:add:dQw4w9WgXcQ", "playlist-add"}, {"playlist:pick:remove:dQw4w9WgXcQ", "playlist-remove"},
        {"playlist:prompt:create:dQw4w9WgXcQ", "playlist-create"}, {"playlist:confirm:add:dQw4w9WgXcQ:PL1", "recent-add"},
        {"playlist:confirm:remove:dQw4w9WgXcQ:PL1", "recent-remove"}, {"reminder:dQw4w9WgXcQ", "reminder"},
        {"notify:UCabcdefghijklmnopqrstuv", "notifications"}, {"local:video:7:next:dQw4w9WgXcQ", "play-next"},
        {"local:video:7:watched:dQw4w9WgXcQ", "watched-local"}, {"local:video:7:forget:dQw4w9WgXcQ", "forget-local"},
        {"library:suggestions:dQw4w9WgXcQ", "related"}, {"local:video:7:block:dQw4w9WgXcQ", "block"},
        {"local:video:7:unblock:dQw4w9WgXcQ", "block"}, {"description:dQw4w9WgXcQ", "description"}, {"details:dQw4w9WgXcQ", "details"},
        {"local:video:7:restart:dQw4w9WgXcQ", "restart"}, {"local:video:12:incognito:dQw4w9WgXcQ", "incognito"},
        {"channel:UCabcdefghijklmnopqrstuv", "open-channel"}, {"library:playlist:PL1", "open-playlist"}, {"playlist:PL1234567890", "open-playlist"},
        {"link:video:dQw4w9WgXcQ", "share"}, {"local:video:7:sbexclude:dQw4w9WgXcQ", "sponsorblock-channel"},
        {"local:video:7:sbinclude:dQw4w9WgXcQ", "sponsorblock-channel"}, {"settings:refresh", "refresh"}};
    for (unsigned i = 0; i < sizeof rows / sizeof rows[0]; ++i)
        assert(tube_ui_menu_key(rows[i].row) == tube_ui_menu_find(rows[i].key) && tube_ui_menu_find(rows[i].key) >= 0);
    assert(tube_ui_menu_key("account:notice") == -1 && tube_ui_menu_key("account:confirm:unknown:x") == -1 && tube_ui_menu_key(NULL) == -1);
    assert(tube_ui_menu_key("local:video:7:nextish:x") == -1 && tube_ui_menu_key("local:video:7") == -1 && tube_ui_menu_key("account:confirm:like") == -1);
    for (int i = 0; i < TUBE_MENU_KEYS; ++i) {
        assert(tube_ui_menu_find(g_tube_menu_keys[i].id) == i && *g_tube_menu_keys[i].label);
        for (int k = 0; k < i; ++k) assert(strcmp(g_tube_menu_keys[i].id, g_tube_menu_keys[k].id));
    }
    assert(tube_ui_menu_find("nope") == -1 && tube_ui_menu_find(NULL) == -1);
    /* Defaults keep the rows as they are. */
    const int keys[] = {-1, 0, 1, 12, 19, 19, 22, 30, 32}; int index[9];
    assert(tube_ui_menu_arrange(&p, keys, 9, index) == 9);
    for (int i = 0; i < 9; ++i) assert(index[i] == i);
    /* Hidden rows leave; moved rows move; rows of one key keep their order; the notice stays first. */
    p.menu_hidden = (uint64_t)1 << 12 | (uint64_t)1 << 32;
    for (int i = 0; i < 30; ++i) assert(tube_ui_menu_move(&p, 30, -1));
    assert(!tube_ui_menu_move(&p, 30, -1) && tube_ui_menu_rank(&p, 30) == 0 && tube_ui_menu_rank(&p, 0) == 1);
    assert(tube_ui_menu_move(&p, 0, 1) && tube_ui_menu_rank(&p, 1) == 1 && tube_ui_menu_rank(&p, 0) == 2);
    assert(tube_ui_menu_arrange(&p, keys, 9, index) == 7);
    const int expected[] = {0, 7, 2, 1, 4, 5, 6};
    for (int i = 0; i < 7; ++i) assert(index[i] == expected[i]);
    assert(!tube_ui_validate(&p));
    assert(!tube_ui_menu_move(&p, 99, 1) && !tube_ui_menu_move(&p, -1, 1));
    p.menu_hidden = ((uint64_t)1 << TUBE_MENU_KEYS) - 1;
    assert(tube_ui_menu_arrange(&p, keys, 9, index) == 1 && index[0] == 0);
}

static void test_press(void) {
    uint64_t armed = 0;
    assert(tube_ui_press(TUBE_UI_EXIT_NONE, 1000, &armed) == TUBE_UI_PRESS_PASS && !armed);
    assert(tube_ui_press(TUBE_UI_EXIT_SINGLE, 1000, &armed) == TUBE_UI_PRESS_NOW && !armed);
    assert(tube_ui_press(TUBE_UI_EXIT_DOUBLE, 1000, &armed) == TUBE_UI_PRESS_ARMED && armed == 1000);
    assert(tube_ui_press(TUBE_UI_EXIT_DOUBLE, 3000, &armed) == TUBE_UI_PRESS_NOW && !armed);
    assert(tube_ui_press(TUBE_UI_EXIT_DOUBLE, 5000, &armed) == TUBE_UI_PRESS_ARMED);
    assert(tube_ui_press(TUBE_UI_EXIT_DOUBLE, 7001, &armed) == TUBE_UI_PRESS_ARMED && armed == 7001); /* too late: arms again */
    assert(tube_ui_press(TUBE_UI_EXIT_DOUBLE, 7000, &armed) == TUBE_UI_PRESS_ARMED);                   /* a clock that went back */
    assert(tube_ui_press(TUBE_UI_EXIT_NONE, 7001, &armed) == TUBE_UI_PRESS_PASS && !armed);            /* a changed mode disarms */
    assert(tube_ui_press(TUBE_UI_EXIT_DOUBLE, 0, &armed) == TUBE_UI_PRESS_ARMED && armed == 1);
    assert(tube_ui_press(7, 10, &armed) == TUBE_UI_PRESS_PASS);
}

static void test_groups(void) {
    TubeUiPrefs p; char label[96]; tube_ui_defaults(&p);
    for (int group = 0; group < TUBE_UI_GROUPS; ++group) {
        assert(tube_ui_group_find(g_tube_ui_groups[group].id) == group && tube_ui_group_count(group) >= 2);
        const int selected = tube_ui_group_selected(&p, group);
        assert(selected >= 0 && selected < tube_ui_group_count(group));
        for (int choice = 0; choice < tube_ui_group_count(group); ++choice) {
            TubeUiPrefs next = p;
            assert(tube_ui_group_label(group, choice, label, sizeof label) && *label);
            assert(tube_ui_group_select(&next, group, choice) && tube_ui_group_selected(&next, group) == choice && !tube_ui_validate(&next));
            assert((choice == selected) == !memcmp(&next, &p, sizeof p));
        }
        assert(!tube_ui_group_select(&p, group, -1) && !tube_ui_group_select(&p, group, tube_ui_group_count(group)));
        assert(!tube_ui_group_label(group, tube_ui_group_count(group), label, sizeof label) && !*label);
    }
    assert(tube_ui_group_find("settings:ui") == -1 && tube_ui_group_find(NULL) == -1 && !tube_ui_group_count(-1) && !tube_ui_group_count(TUBE_UI_GROUPS));
    assert(tube_ui_group_label(TUBE_UI_GROUP_SCALE, 3, label, sizeof label) && !strcmp(label, "0.65x"));
    assert(tube_ui_group_label(TUBE_UI_GROUP_GRID, 8, label, sizeof label) && !strcmp(label, "1.25x"));
    assert(tube_ui_group_label(TUBE_UI_GROUP_SCROLL_SPEED, 14, label, sizeof label) && !strcmp(label, "8x"));
    assert(tube_ui_group_label(TUBE_UI_GROUP_SCROLL_SPEED, 1, label, sizeof label) && !strcmp(label, "1.5x"));
    assert(tube_ui_group_label(TUBE_UI_GROUP_TITLE_LINES, 3, label, sizeof label) && !strcmp(label, "4"));
    assert(tube_ui_group_selected(&p, TUBE_UI_GROUP_ROUNDED) == 1 && tube_ui_group_selected(&p, TUBE_UI_GROUP_APP_EXIT) == 0);
}

int main(void) {
    test_defaults_and_validation(); test_menu(); test_press(); test_groups();
    puts("PASS: interface value lists, validation, menu arrangement, Circle rules");
    return 0;
}
