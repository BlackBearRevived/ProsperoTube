// ProsperoTube Afterglow - what the app opens from outside a screen.
// Copyright (C) 2026 BlackBearReloaded
// SPDX-License-Identifier: GPL-3.0-or-later

#include "afterglow/hand_off.hpp"

#include "afterglow/frame.hpp"

#include <string>

namespace afterglow
{

bool route_of_browse(int kind, std::string_view target, std::string_view title, Route *route)
{
    if (kind == kBrowseSearch)
    {
        *route = Route{ScreenId::search, {}, {}};
        return true;
    }
    if (kind != kBrowsePlace || target.empty())
        return false;
    if (starts_with(target, "link:video:") && target.size() > 11)
    {
        // Show QR codes on a video's links: the video page's share layer draws them.
        *route = Route{ScreenId::video, std::string(target.substr(11)) + std::string(kShareLayer), {}};
        return true;
    }
    if (starts_with(target, "link:"))
    {
        // A channel's or a playlist's links: their addresses as text, as Settings opens an address.
        *route = Route{ScreenId::reader, std::string(target), std::string(title)};
        return true;
    }
    // Channels ("channel:<id>"), playlists and the rest a row of a list names, as the actions sheet opens them.
    model::Row row;
    row.id = std::string(target);
    row.title = std::string(title);
    row.subtitle = std::string(title);
    return route_of_row(row, route);
}

bool route_of_startup(std::string_view section, std::string_view title, Route *route)
{
    const std::string name(title);
    // The Library's tabs: on this PS5 and on the account.
    static constexpr struct
    {
        std::string_view section;
        std::string_view tab;
    } kTabs[] = {{"history", "history"},
                 {"favorites", "favorites"},
                 {"queue", "queue"},
                 {"library:watch_later", "watch_later"},
                 {"library:playlists", "playlists"}};
    for (const auto &tab : kTabs)
    {
        if (section == tab.section)
        {
            *route = Route{ScreenId::library, std::string(tab.tab), name};
            return true;
        }
    }
    if (starts_with(section, "library:profile:"))
        *route = Route{ScreenId::accounts, std::string(section), {}}; // a protected profile asks for its password first
    else if (section == "library:subscriptions")
        *route = Route{ScreenId::subscriptions, {}, name};
    else if (section == "library:notifications")
        *route = Route{ScreenId::notifications, {}, name};
    else if (section == "subscriptions" || section == "library:channels")
        *route = Route{ScreenId::channels, "subscriptions", name}; // the channels page, as the Library opens it
    else if (section == "library:history" || starts_with(section, "section:"))
        *route = Route{ScreenId::grid, std::string(section), name};
    else
        return false; // the main menu, Home recommendations, Discover: Home
    return true;
}

bool open_browse(Frame &frame, int kind, std::string_view target, std::string_view title)
{
    Route route;
    if (!route_of_browse(kind, target, title, &route))
        return false;
    frame.go(route);
    return true;
}

bool open_startup(Frame &frame, std::string_view section, std::string_view title, bool choose_account)
{
    Route route;
    if (choose_account && !starts_with(section, "library:profile:"))
        route = Route{ScreenId::accounts, {}, {}};
    else if (!route_of_startup(section, title, &route))
        return false;
    frame.go(route, Move::cut);
    return true;
}

} // namespace afterglow
