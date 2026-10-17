/* ProsperoTube interface preferences of one profile and what follows from them:
 * the theme, the order of the video actions menu and the Circle rule of the main
 * menu. Pure: no I/O, no state.
 * Copyright (C) 2026 BlackBearReloaded. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TUBE_UI_STYLE_H
#define TUBE_UI_STYLE_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Rows of the video actions menu, in the order the menu had before it could be
 * arranged. The ids are saved in settings files: never renumber or rename. */
#define TUBE_MENU_KEYS 33
static const struct { const char *id, *label; } g_tube_menu_keys[TUBE_MENU_KEYS] = {
    {"like", "Like video"}, {"dislike", "Dislike video"}, {"unrate", "Remove video rating"},
    {"watch-later-add", "Add to YouTube Watch later"}, {"watch-later-remove", "Remove from YouTube Watch later"},
    {"subscribe", "Subscribe on YouTube"}, {"unsubscribe", "Unsubscribe on YouTube"},
    {"history-remove", "Remove from YouTube history"}, {"mark-watched", "Mark as watched on YouTube"},
    {"not-interested", "Not interested"}, {"dont-recommend", "Don't recommend channel"}, {"hide", "Hide from this list"},
    {"playlist-add", "Add to a YouTube playlist"}, {"playlist-remove", "Remove from a YouTube playlist"},
    {"playlist-create", "Create playlist with this video"}, {"recent-add", "Add to the last used playlist"},
    {"recent-remove", "Remove from the last used playlist"}, {"reminder", "Stream reminder"},
    {"notifications", "Subscription notifications"}, {"play-next", "Play next"},
    {"watched-local", "Mark as watched locally"}, {"forget-local", "Remove from local history"},
    {"related", "Related videos"}, {"block", "Block or unblock channel"}, {"description", "Open description"},
    {"details", "Video details"}, {"restart", "Play from start"}, {"incognito", "Play incognito"},
    {"open-channel", "Open channel"}, {"open-playlist", "Open playlist"}, {"share", "Share link"},
    {"sponsorblock-channel", "SponsorBlock on this channel"}, {"refresh", "Refresh section"}
};

/* One profile's preferences. The interface scale, video grid scale, card text,
 * title marquee, card corners, classic colour schemes and Circle on search
 * results were the classic browser's: gone with it in 1.000.010, and their keys
 * in older settings files are not read. */
typedef struct TubeUiPrefs {
    int scheme;          /* index into g_tube_schemes: a theme */
    int app_exit;        /* TUBE_UI_EXIT_*: Circle on the main menu */
    unsigned char menu_order[TUBE_MENU_KEYS]; /* a permutation of the menu keys */
    uint64_t menu_hidden;                     /* bit per menu key */
} TubeUiPrefs;

enum { TUBE_UI_EXIT_NONE = 0, TUBE_UI_EXIT_DOUBLE = 1, TUBE_UI_EXIT_SINGLE = 2 };
enum { TUBE_UI_PRESS_PASS = 0, TUBE_UI_PRESS_NOW = 1, TUBE_UI_PRESS_ARMED = 2 };
#define TUBE_UI_DOUBLE_MS 2000

/* The four themes: Afterglow's looks (native/afterglow/theme.cpp), a background
 * and an accent each for what is drawn outside the Afterglow frame (EVO's player
 * controls). The ids are saved in settings files: never rename one. An id this
 * table does not have ("default" of the first versions, a classic colour scheme
 * of 1.000.000) reads as the first theme. */
#define TUBE_UI_THEMES 4
#define TUBE_UI_SCHEMES TUBE_UI_THEMES
static const struct { const char *id, *label; unsigned background, accent; } g_tube_schemes[TUBE_UI_SCHEMES] = {
    {"afterglow", "Afterglow", 0x06070c, 0xff5a47}, {"onyx", "Onyx", 0x000000, 0xf2c14e},
    {"daybreak", "Daybreak", 0xf3ede4, 0xe2533d}, {"high-contrast", "High contrast", 0x000000, 0xffd60a}
};

static inline void tube_ui_menu_defaults(unsigned char *order) {
    for (int i = 0; i < TUBE_MENU_KEYS; ++i) order[i] = (unsigned char)i;
}
static inline void tube_ui_defaults(TubeUiPrefs *prefs) {
    memset(prefs, 0, sizeof *prefs);
    tube_ui_menu_defaults(prefs->menu_order);
}
/* Replace every out-of-range field with its default; returns how many changed. */
static inline int tube_ui_validate(TubeUiPrefs *prefs) {
    int changed = 0; unsigned seen[2] = {0, 0};
    if (prefs->scheme < 0 || prefs->scheme >= TUBE_UI_SCHEMES) { prefs->scheme = 0; ++changed; }
    if (prefs->app_exit < TUBE_UI_EXIT_NONE || prefs->app_exit > TUBE_UI_EXIT_SINGLE) { prefs->app_exit = TUBE_UI_EXIT_NONE; ++changed; }
    for (int i = 0; i < TUBE_MENU_KEYS; ++i) {
        const unsigned key = prefs->menu_order[i];
        if (key >= TUBE_MENU_KEYS || (seen[key / 32] >> key % 32 & 1)) { tube_ui_menu_defaults(prefs->menu_order); ++changed; break; }
        seen[key / 32] |= 1u << key % 32;
    }
    if (prefs->menu_hidden >> TUBE_MENU_KEYS) { prefs->menu_hidden &= ((uint64_t)1 << TUBE_MENU_KEYS) - 1; ++changed; }
    return changed;
}

/* ---- Video actions menu. ---- */
static inline int tube_ui_menu_find(const char *id) {
    for (int i = 0; id && i < TUBE_MENU_KEYS; ++i) if (!strcmp(id, g_tube_menu_keys[i].id)) return i;
    return -1;
}
/* The menu key of a catalog row by its id; -1 = a row that is always listed first. */
static inline int tube_ui_menu_key(const char *row) {
    static const char *const actions[] = {"like", "dislike", "unrate", "watch_later_add", "watch_later_remove", "subscribe",
        "unsubscribe", "history_remove", "mark_watched", "not_interested", "dont_recommend_channel", "hide"};
    static const struct { const char *prefix; int key; } prefixes[] = {
        {"playlist:pick:add:", 12}, {"playlist:pick:remove:", 13}, {"playlist:prompt:create:", 14},
        {"playlist:confirm:add:", 15}, {"playlist:confirm:remove:", 16}, {"reminder:", 17}, {"notify:", 18},
        {"library:suggestions:", 22}, {"description:", 24}, {"details:", 25}, {"channel:", 28},
        {"library:playlist:", 29}, {"playlist:", 29}, {"link:video:", 30}, {"settings:refresh", 32}};
    static const struct { const char *verb; int key; } verbs[] = {{"next", 19}, {"watched", 20}, {"forget", 21},
        {"block", 23}, {"unblock", 23}, {"restart", 26}, {"incognito", 27}, {"sbexclude", 31}, {"sbinclude", 31}};
    if (!row) return -1;
    if (!strncmp(row, "account:confirm:", 16)) {
        const char *action = row + 16, *end = strchr(action, ':');
        for (unsigned i = 0; end && i < sizeof actions / sizeof actions[0]; ++i)
            if (strlen(actions[i]) == (size_t)(end - action) && !strncmp(action, actions[i], (size_t)(end - action))) return (int)i;
        return -1;
    }
    if (!strncmp(row, "local:video:", 12)) {
        const char *verb = strchr(row + 12, ':'), *end = verb ? strchr(verb + 1, ':') : NULL;
        for (unsigned i = 0; end && i < sizeof verbs / sizeof verbs[0]; ++i)
            if (strlen(verbs[i].verb) == (size_t)(end - verb - 1) && !strncmp(verb + 1, verbs[i].verb, (size_t)(end - verb - 1))) return verbs[i].key;
        return -1;
    }
    for (unsigned i = 0; i < sizeof prefixes / sizeof prefixes[0]; ++i)
        if (!strncmp(row, prefixes[i].prefix, strlen(prefixes[i].prefix))) return prefixes[i].key;
    return -1;
}
static inline int tube_ui_menu_rank(const TubeUiPrefs *prefs, int key) {
    for (int i = 0; i < TUBE_MENU_KEYS; ++i) if (prefs->menu_order[i] == key) return i;
    return -1;
}
static inline int tube_ui_menu_shown(const TubeUiPrefs *prefs, int key) {
    return key < 0 || key >= TUBE_MENU_KEYS || !(prefs->menu_hidden >> key & 1);
}
/* Move a key one place earlier (-1) or later (+1). 1 = moved. */
static inline int tube_ui_menu_move(TubeUiPrefs *prefs, int key, int direction) {
    const int rank = tube_ui_menu_rank(prefs, key), other = rank + (direction < 0 ? -1 : 1);
    if (rank < 0 || other < 0 || other >= TUBE_MENU_KEYS) return 0;
    prefs->menu_order[rank] = prefs->menu_order[other]; prefs->menu_order[other] = (unsigned char)key;
    return 1;
}
/* Arrange menu rows given by their keys: hidden rows leave, the rest follow the
 * profile's order, rows of one key keep their order and rows without a key stay
 * first. Fills index[] with the rows to list; returns how many. */
static inline int tube_ui_menu_arrange(const TubeUiPrefs *prefs, const int *keys, int count, int *index) {
    int kept = 0;
    for (int i = 0; i < count; ++i) if (tube_ui_menu_shown(prefs, keys[i])) index[kept++] = i;
    for (int i = 1; i < kept; ++i) {
        const int row = index[i], rank = tube_ui_menu_rank(prefs, keys[row]);
        int k = i;
        while (k > 0 && tube_ui_menu_rank(prefs, keys[index[k - 1]]) > rank) { index[k] = index[k - 1]; --k; }
        index[k] = row;
    }
    return kept;
}

/* ---- Circle on the main menu. ---- */
/* mode: TUBE_UI_EXIT_*. NONE passes the press on, SINGLE acts at once, DOUBLE
 * arms on the first press and acts on a second one within TUBE_UI_DOUBLE_MS. */
static inline int tube_ui_press(int mode, uint64_t now_ms, uint64_t *armed_ms) {
    if (mode == TUBE_UI_EXIT_SINGLE) { *armed_ms = 0; return TUBE_UI_PRESS_NOW; }
    if (mode != TUBE_UI_EXIT_DOUBLE) { *armed_ms = 0; return TUBE_UI_PRESS_PASS; }
    if (*armed_ms && now_ms >= *armed_ms && now_ms - *armed_ms <= TUBE_UI_DOUBLE_MS) { *armed_ms = 0; return TUBE_UI_PRESS_NOW; }
    *armed_ms = now_ms ? now_ms : 1;
    return TUBE_UI_PRESS_ARMED;
}

/* ---- Preference groups: one table for the settings screens. ---- */
enum { TUBE_UI_GROUP_SCHEME, TUBE_UI_GROUP_APP_EXIT, TUBE_UI_GROUPS };
static const struct { const char *id, *title, *detail; int count; } g_tube_ui_groups[TUBE_UI_GROUPS] = {
    {"settings:ui:scheme", "Theme", "The colours of the whole interface; Onyx and High contrast suit OLED screens", TUBE_UI_SCHEMES},
    {"settings:ui:exit", "Circle on the main menu", "Whether Circle closes ProsperoTube from the main menu", 3}
};
static inline int tube_ui_group_find(const char *id) {
    for (int i = 0; id && i < TUBE_UI_GROUPS; ++i) if (!strcmp(id, g_tube_ui_groups[i].id)) return i;
    return -1;
}
static inline int tube_ui_group_count(int group) { return group >= 0 && group < TUBE_UI_GROUPS ? g_tube_ui_groups[group].count : 0; }
static inline int tube_ui_group_label(int group, int choice, char *out, size_t size) {
    static const char *const exits[] = {"Does nothing", "Press twice to close ProsperoTube", "Closes ProsperoTube"};
    if (!out || !size) return 0;
    out[0] = 0;
    if (choice < 0 || choice >= tube_ui_group_count(group)) return 0;
    if (group == TUBE_UI_GROUP_SCHEME) snprintf(out, size, "%s", g_tube_schemes[choice].label);
    else snprintf(out, size, "%s", exits[choice]);
    return 1;
}
static inline int tube_ui_group_selected(const TubeUiPrefs *p, int group) {
    switch (group) {
    case TUBE_UI_GROUP_SCHEME: return p->scheme;
    case TUBE_UI_GROUP_APP_EXIT: return p->app_exit;
    default: return -1;
    }
}
/* 1 = the choice exists and is now the preference. */
static inline int tube_ui_group_select(TubeUiPrefs *p, int group, int choice) {
    if (choice < 0 || choice >= tube_ui_group_count(group)) return 0;
    switch (group) {
    case TUBE_UI_GROUP_SCHEME: p->scheme = choice; break;
    case TUBE_UI_GROUP_APP_EXIT: p->app_exit = choice; break;
    default: return 0;
    }
    return 1;
}
#endif
