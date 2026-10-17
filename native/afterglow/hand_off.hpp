// ProsperoTube Afterglow - what the app opens from outside a screen.
// Copyright (C) 2026 BlackBearReloaded
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The player's video actions stop the video and leave for a place of the
// browser (Open channel, a channel row, Search, Show QR codes); a cold start
// may begin on a startup section or on the choice of an account. The classic
// browser opened these as folders; here each one is the matching screen,
// opened above what is on screen so that Circle comes back to it. The mount
// (app/mount.cpp) calls these; the host harness drives them from boards
// ("browse" steps, "startup").

#pragma once

#include "afterglow/screen.hpp"

#include <string_view>

namespace afterglow
{

class Frame;

// What tube_player_take_browse() answers.
enum : int
{
    kBrowseNone = 0,
    kBrowsePlace = 1,  // target names the place: "channel:<id>", "link:<...>", a playlist
    kBrowseSearch = 2, // the search screen
};

// The video page opens on its share layer (the links with their QR codes)
// when its argument is the video's id followed by this.
constexpr std::string_view kShareLayer = "/share";

// The screen for a place the player's menu left for. False: no screen shows it.
bool route_of_browse(int kind, std::string_view target, std::string_view title, Route *route);
// The screen for a startup section (tube_boot_section(): "library:subscriptions",
// "history", "section:gaming", "library:profile:<id>" ...). False: Home, as
// without one.
bool route_of_startup(std::string_view section, std::string_view title, Route *route);

// Opens that screen above the one on screen (above Home during the opening
// moment). False: nothing was opened.
bool open_browse(Frame &frame, int kind, std::string_view target, std::string_view title);
// At a cold start: the accounts screen when the profile asks to choose one,
// else the startup section's screen, above Home.
bool open_startup(Frame &frame, std::string_view section, std::string_view title, bool choose_account);

} // namespace afterglow
