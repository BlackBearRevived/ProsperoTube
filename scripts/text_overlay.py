"""Every script in the classic interface (#4): the browser's fallback faces and the text engine behind EVO's kit screens.

prepare_native.py calls apply() after afterglow_overlay.apply(), which copies
native/afterglow (with app/rml_fonts.cpp and app/kit_text.hpp) into EVO's kit
sources. This
  - ships the face the app carries for Devanagari (native/fonts, SIL OFL 1.1)
    among the browser's fonts, so both interfaces read it from the bundle;
  - installs native/afterglow/app/rml_fonts.cpp in front of RmlUi's font engine
    right after EVO loaded its faces (console fonts as fallbacks when a script
    first appears, FriBidi for right-to-left text);
  - runs the text engine for EVO's kit screens while the classic interface is
    on (the player's controls, lists, dialogs, toasts), whose baked faces drew
    every letter they lack as '?'.
"""
import shutil

CARRIED = (("NotoSansDevanagari-Regular.ttf", "NotoSansDevanagari-OFL.txt"),)

INSTALL = '''    /* ProsperoTube #4: the console's fonts as fallbacks for the scripts these
     * faces lack, loaded when a text first needs them, and FriBidi for
     * right-to-left text (native/afterglow/app/rml_fonts.cpp). */
    if (tube_rml_fonts_install)
        tube_rml_fonts_install();

'''


def apply(root, work, replace, player):
    evo = work / player
    notices = evo / "assets/prosperotube-notices"
    notices.mkdir(exist_ok=True)
    for font, licence in CARRIED:
        shutil.copyfile(root / "native/fonts" / font, evo / "assets/fonts" / font)
        shutil.copyfile(root / "native/fonts" / licence, notices / licence)

    app = player + "ui_rml/src/evo_rmlui_app.cpp"
    replace(app, '    m_dp_ratio = (width > 0) ? (float)width / (float)EVO_UI_DESIGN_W : 1.0f;\n    m_context = Rml::CreateContext(',
            INSTALL + '    m_dp_ratio = (width > 0) ? (float)width / (float)EVO_UI_DESIGN_W : 1.0f;\n    m_context = Rml::CreateContext(')
    replace(app, '#include "evo_rmlui_app.h"\n',
            '#include "evo_rmlui_app.h"\n'
            '/* ProsperoTube #4 (native/afterglow/app/rml_fonts.cpp); absent where it is not linked. */\n'
            'extern "C" void tube_rml_fonts_install(void) __attribute__((weak));\n')

    kit = player + "ui_kit/src/evo_hui_app.cpp"
    replace(kit, '#include "afterglow/app/mount.hpp"\n', '#include "afterglow/app/mount.hpp"\n#include "afterglow/app/kit_text.hpp"\n')
    replace(kit, '''        list.clear();
        draw_screen(dt, list, ctx);
        if (with_rail)
            rail.draw(list, ctx);
        batch.draw(list, hui::gfx::fit_viewport(width, height), width, height);
''', '''        list.clear();
        afterglow::kit_text_begin(batch, fonts, height, frame_serial); /* ProsperoTube #4 */
        draw_screen(dt, list, ctx);
        if (with_rail)
            rail.draw(list, ctx);
        afterglow::kit_text_end();
        batch.draw(list, hui::gfx::fit_viewport(width, height), width, height);
''')
    replace(kit, '''        list.clear();
        draw_overlay(dt, list, ctx);
        batch.draw(list, hui::gfx::fit_viewport(width, height), width, height);
''', '''        list.clear();
        afterglow::kit_text_begin(batch, fonts, height, frame_serial); /* ProsperoTube #4 */
        draw_overlay(dt, list, ctx);
        afterglow::kit_text_end();
        batch.draw(list, hui::gfx::fit_viewport(width, height), width, height);
''')
