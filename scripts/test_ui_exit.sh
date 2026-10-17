#!/usr/bin/env bash
# Circle on the main menu: the generated block of the provider screen, compiled
# as it ships, and where it sits in it.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(python3 "${root}/scripts/prepare_native.py")"
destination="${root}/build/tests/ui-exit"
mkdir -p "$destination"
python3 - "$work" "$destination" <<'PY'
from pathlib import Path
import sys
evo = Path(sys.argv[1]) / 'projects/evoplayer'
output = Path(sys.argv[2])
host = (evo / 'core/src/screens/ProviderHostScreen.cpp').read_text()
browser = (evo / 'ui_rml/src/evo_rmlui_provider.cpp').read_text()
start = host.index('// ProsperoTube app exit')
end = host.index('// End ProsperoTube app exit', start)
(output / 'app_exit.inc').write_text(host[start:end])
# The app exit belongs to the main menu alone: after Back was declined, ahead of the setup screen.
back = host.index('        if (evo_rmlui_provider_key(EvoRmlProviderHost::KeyBack) != 0)\n            return true;')
assert host.index('evo_feedback(EVO_FB_CANCEL);\n        /*\n         * The exit contract.') < back
assert back < host.index('if (m_providerId == "youtube") {\n            // ProsperoTube app exit') < host.index('// End ProsperoTube app exit.')
assert host.index('// End ProsperoTube app exit.') < host.index('            evo_rmlui_provider_show_setup(); return true;\n        }\n        if (sm) sm->navigateTo(ScreenId::MainMenu);')
# Circle on the main menu, the app:exit row and the page shown without the kit close ProsperoTube.
assert host.count('tube_app_exit_press(') == 1 and host.count('requestSoftClose()') == 3
# The classic browser's Circle on search results and its settings levels went with it (1.000.010).
assert 'tube_search_exit_press(' not in host and 'SearchResultsShown' not in browser and 'TubeApplyStyle' not in browser
# The theme or scheme lends its accent to every part of the player controls: the
# palette is replaced once, ahead of all drawing.
hud = (evo / 'ui_kit/src/evo_hui_osd.cpp').read_text()
draw = hud.index('void OsdScreen::draw(DrawList &list, const Context &evo_ctx) const')
assert draw < hud.index('// ProsperoTube colour scheme HUI.') < hud.index('const Context ctx{evo_ctx.fonts, evo_ctx.textures, tube_palette, evo_ctx.time};') < \
    hud.index('        draw_bottom(list, ctx);')
assert hud.count('evo_ctx') == 5 and hud.count('tube_palette.accent = Color::rgb(g_tube_schemes[tube_scheme].accent);') == 1
PY
g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I"$destination" -I"${root}/native" "${root}/tests/test_ui_exit.cpp" -o "$destination/test"
ASAN_OPTIONS=detect_leaks=1 "$destination/test"
