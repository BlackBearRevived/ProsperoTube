"""The Afterglow play hand-over in the generated EVO tree (scripts/afterglow_overlay.py).

#12: a video chosen in Afterglow reaches the provider screen's selection with the list it was listed
in (playlist, index, scope), so the next video continues in that list."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
work = Path(subprocess.check_output(["python3", str(root / "scripts/prepare_native.py")], text=True).strip())
player = work / "projects/evoplayer"
host = (player / "core/src/screens/ProviderHostScreen.cpp").read_text()
screen = (player / "ui_rml/src/evo_rmlui_provider.cpp").read_text()
header = (player / "ui_rml/include/evo_rmlui_provider.h").read_text()
mount = (root / "native/afterglow/app/mount.cpp").read_text()


def part(text, start, end):
    a = text.index(start)
    return text[a:text.index(end, a)]


pad = part(host, "    if (!m_streamPick && tube_afterglow_shown()) {", "        if (!tube_afterglow_take_exit()) return true;")
assert "tube_list, sizeof tube_list, &tube_list_index, &tube_list_scope" in pad
assert "evo_rmlui_provider_offer_selection(tube_item, tube_title, tube_live, tube_resume, tube_list, tube_list_index, tube_list_scope);" in pad
offer = part(screen, 'extern "C" void evo_rmlui_provider_offer_selection(', 'extern "C" int evo_rmlui_provider_take_selection(')
for needed in ("const char *playlist, int playlist_index, unsigned playlist_scope",
               "g_selection.playback_playlist", "g_selection.playback_index = playlist && *playlist ? playlist_index : 0;",
               "g_selection.playback_scope = playlist && *playlist ? playlist_scope : 0u;"):
    assert needed in offer, needed
assert offer.index("std::memset(&g_selection") < offer.index("g_selection.playback_playlist") < offer.index("g_selection_pending = true;")
assert "const char *playlist, int playlist_index, unsigned playlist_scope);" in header
# The selection's list is bound to the provider just before the resolve.
start = part(host, "void ProviderHostScreen::startSelected()", "\nvoid ProviderHostScreen::update(")
assert "tube_select_playlist_context(g_pending.item_id,g_pending.playback_playlist," in start
assert "g_pending.playback_index=sel.playback_index; g_pending.playback_scope=sel.playback_scope;" in start
take = part(mount, 'extern "C" int tube_afterglow_take_play(', "\n}\n")
assert "video.playlist" in take and "video.playlist_index" in take and "video.playlist_scope" in take
# Without the kit the interface cannot draw: the page that says so takes the pad (Cross retries, Circle closes),
# ahead of the interface's own pad, and the kit can be asked to start again.
fallback = part(host, "    // ProsperoTube: the Afterglow interface could not start", "    // ProsperoTube Afterglow: while the interface of the kit is on screen")
assert 'm_providerId == "youtube" && evo_hui_afterglow_unavailable()' in fallback and "return true;" in fallback
assert "evo_hui_afterglow_retry();" in fallback and "requestSoftClose();" in fallback
assert host.index(fallback) < host.index("    if (!m_streamPick && tube_afterglow_shown()) {")
kit = (player / "ui_kit/src/evo_hui_app.cpp").read_text()
for needed in ("int evo_hui_afterglow_unavailable(void)", "return kit().state == Kit::failed ? 1 : 0;", "k.state = Kit::untried;",
               "    if (!k.start())\n        return 0;"):
    assert needed in kit, needed
assert "int  evo_hui_afterglow_unavailable(void);" in (player / "ui_kit/include/evo_hui.h").read_text()
page = (player / "assets/rml/youtube.rml").read_text()
assert "The interface could not start" in page and "Try again" in page and "Close ProsperoTube" in page
print("PASS: the Afterglow hand-over carries the list a video was chosen from into the provider screen's selection; the page without the kit retries or closes")
