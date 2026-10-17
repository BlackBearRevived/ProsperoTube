/* The app's one updater: what the provider lists in About and what the host
 * shows; see tube_update.h.
 * Copyright (C) 2026 BlackBearReloaded. SPDX-License-Identifier: GPL-3.0-or-later */
#include "tube_update.h"
#include "update_check.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#if defined(TUBE_EMBEDDED_SERVICE) && defined(EVO_APP_MODULE)
#include <sys/stat.h>
#include "evo_data_path.h"
#include "tube_update_paths.h"
#endif

#define CHECK_AFTER_S 20        /* the startup check does not wait for the service longer than this */

static tube_update *g_update;
static int g_owned;
static int g_tried, g_checked, g_manual, g_restart, g_have_notice;
static long long g_started;
static int g_phase, g_offer, g_accepted;
static char g_notice[320], g_notes_title[120];

static long long (*g_clock)(void);
static long long clock_now(void) { return g_clock ? g_clock() : (long long)time(NULL); }

static void notice(const char *message) { snprintf(g_notice, sizeof g_notice, "%s", message); g_have_notice = 1; }

static void adopt(tube_update *update) {
    tube_update_status status;
    g_update = update;
    g_checked = g_manual = g_restart = g_have_notice = 0;
    g_offer = g_accepted = 0;
    g_started = clock_now();
    if (!update) return;
    tube_update_get(update, &status);
    g_phase = status.phase;
    g_offer = status.phase == TUBE_UPDATE_STAGED;
}

void tube_update_app_use(tube_update *update) { adopt(update); g_tried = 1; g_owned = 0; }
void tube_update_app_set_clock(long long (*clock)(void)) { g_clock = clock; }

void tube_update_app_init(void) {
    if (g_tried) return;
    g_tried = 1;
#if defined(TUBE_EMBEDDED_SERVICE) && defined(EVO_APP_MODULE)
    static char data[512];
    char title[10], installed[12];
    const char *param = tube_update_param_path();
    snprintf(data, sizeof data, "%s", evo_data_dir());
    if (!update_check_read_param(param, title, installed) || strcmp(title, TUBE_UPDATE_TITLE)) return;
    tube_update_config config = {.data_dir = data, .installed = installed, .platform = self_update_console()};
#ifdef EVO_USB_REMOTE
    config.development = 1;
#endif
    adopt(tube_update_new(&config));
    g_owned = g_update != NULL;
#endif
}

void tube_update_app_shutdown(void) {
    if (g_owned) tube_update_free(g_update);
    g_update = NULL; g_owned = 0; g_tried = 0;
}

void tube_update_app_tick(int service_ready) {
    tube_update_status status;
    if (!g_update) return;
    const long long elapsed = clock_now() - g_started;
    if (!g_checked && (service_ready || elapsed >= CHECK_AFTER_S)) g_checked = tube_update_check(g_update, 0);
    tube_update_get(g_update, &status);
    if (g_manual && !status.busy) {   /* only a check the user asked for reports its outcome */
        g_manual = 0;
        if (*status.error) notice(status.error);
        else if (status.check == TUBE_UPDATE_UP_TO_DATE) notice("ProsperoTube is up to date.");
        else if (status.check == TUBE_UPDATE_UNKNOWN) notice("No release was found.");
    }
    if (status.phase != g_phase) {
        if (status.phase == TUBE_UPDATE_STAGED) g_offer = !g_accepted;
        else if (status.phase == TUBE_UPDATE_FAILED && *status.error) notice(status.error);
        g_phase = status.phase;
    }
    if (tube_update_take_offer(g_update)) g_offer = 1;
    if (g_accepted && status.phase == TUBE_UPDATE_STAGED) {
        g_accepted = 0;
        tube_update_app_action("apply");
    }
    if (status.phase == TUBE_UPDATE_FAILED) g_accepted = 0;
}

int tube_update_app_action(const char *action) {
    tube_update_status s;
    if (!g_update || !action) return 0;
    tube_update_get(g_update, &s);
    if (!strcmp(action, "check")) { if (tube_update_check(g_update, 1)) g_manual = 1; }
    else if (!strcmp(action, "notify")) tube_update_set_notify(g_update, !s.notify);
    else if (!strcmp(action, "install")) {
        g_offer = 0;
        if (s.phase == TUBE_UPDATE_STAGED) { g_accepted = 1; }
        else if (tube_update_download(g_update)) g_accepted = 1;
        else notice("The updater is busy or this copy cannot update itself.");
    }
    else if (!strcmp(action, "cancel")) { g_accepted = 0; tube_update_cancel(g_update); }
    else if (!strcmp(action, "discard")) tube_update_discard(g_update);
    else if (!strcmp(action, "skip")) tube_update_skip(g_update, strcmp(s.skipped, s.latest) ? s.latest : "");
    else if (!strcmp(action, "apply")) {
        if (s.phase == TUBE_UPDATE_APPLIED || tube_update_apply(g_update)) {
            notice("ProsperoTube closes now. Wait for the update notification before opening it again.");
            g_restart = 1;
        } else {
            tube_update_get(g_update, &s);
            notice(*s.error ? s.error : "The update could not be applied.");
        }
    } else return !strcmp(action, "blocked");
    return 1;
}

int tube_update_app_offer(tube_update_status *status) {
    if (!g_update) return 0;
    tube_update_get(g_update, status);
    return g_offer;
}
void tube_update_app_dismiss_offer(void) { g_offer = 0; }
int tube_update_app_progress(tube_update_status *status) {
    if (!g_update) return 0;
    tube_update_get(g_update, status);
    return g_accepted;
}

const char *tube_update_app_notes(void) { return g_update ? tube_update_notes(g_update) : ""; }

const char *tube_update_app_notes_title(void) {
    tube_update_status s;
    g_notes_title[0] = 0;
    if (!g_update) return g_notes_title;
    tube_update_get(g_update, &s);
    snprintf(g_notes_title, sizeof g_notes_title, "What is new in %.80s", *s.latest_name ? s.latest_name : s.latest);
    return g_notes_title;
}

const char *tube_update_app_take_notice(void) {
    if (!g_have_notice) return NULL;
    g_have_notice = 0;
    return g_notice;
}

int tube_update_app_take_restart(void) {
    const int restart = g_restart;
    g_restart = 0;
    return restart;
}

#if defined(TUBE_EMBEDDED_SERVICE) && defined(EVO_APP_MODULE)
const char *tube_update_param_path(void) {
    static char path[512];
    const char *folders[] = {"/app0", "/system_ex/app/" TUBE_UPDATE_TITLE, TUBE_UPDATE_INSTALL_DIR};
    struct stat info;
    for (unsigned i = 0; i < sizeof folders / sizeof *folders; ++i) {
        snprintf(path, sizeof path, "%s/sce_sys/param.json", folders[i]);
        if (!stat(path, &info)) return path;
    }
    return path;
}
const char *tube_update_helper_path(void) {
    static char path[512];
    snprintf(path, sizeof path, "%s", tube_update_param_path());
    char *suffix = strstr(path, "/sce_sys/param.json");
    if (suffix) snprintf(suffix, sizeof path - (size_t)(suffix - path), "/self-updater.elf");
    return path;
}
#endif
