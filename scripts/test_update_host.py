"""Compile the generated provider screen's update hookup: notice and close."""
import os
from pathlib import Path
import subprocess
import tempfile

work = Path(os.environ.get("PROSPEROTUBE_NATIVE_WORK", Path.home()/".cache/prosperotube/native"))
player = work/"projects/evoplayer"
source = (player/"core/src/screens/ProviderHostScreen.cpp").read_text()
a = source.index("    // ProsperoTube update messages.")
b = source.index("    // End ProsperoTube update messages.", a)
body = source[a:b]
assert '#include "tube_update.h"' in source
# Ending the process, not parking it: the exit the phone overlay added to the application.
assert "requestAutoClose()" in body and "void Application::requestAutoClose()" in (player/"core/src/Application.cpp").read_text()
# Runs before the selection of the frame is taken, in the browser's per-frame function.
assert source.index("void ProviderHostScreen::startSelected()") < a < source.index("    evo_provider_selection_t sel;", a)
makefile = (player/"Makefile").read_text()
assert (player / "assets/prosperotube-notices/miniz-MIT.txt").is_file()
for name in ("tube_update.c", "tube_update_app.c", "self_update.c", "self_update_sha256.c", "update_check.c"):
    assert "    addons/src/" + name in makefile and (player/"addons/src"/name).is_file(), name
for name in ("tube_update.h", "self_update.h", "self_update_protocol.h", "update_check.h"):
    assert (player/"addons/include"/name).is_file(), name
# The transport and the console's updater belong to the package that carries the built-in service.
embedded = "addons/src/tube_js_net.o" in makefile
assert ("    addons/src/self_update_ps5.c" in makefile) == embedded
if embedded:
    assert "--keep-global-symbol='curl_*'" in makefile
    assert "prosperotube-update/self-updater.elf" in (work / "scripts/package-app.sh").read_text()
assert ("addons/src/tube_update_app.o: CFLAGS += -DTUBE_EMBEDDED_SERVICE=1" in makefile) == embedded
scaffold = r'''#include <cassert>
#include <string>
static const char* next_notice;
static int restart, shown, closed;
static const char* tube_update_app_take_notice() { auto value = next_notice; next_notice = nullptr; return value; }
static int tube_update_app_take_restart() { auto value = restart; restart = 0; return value; }
static void toast(const char* heading, const char* message) { assert(std::string(heading) == "UPDATE" && std::string(message) == "Version 01.000.010 is available."); ++shown; }
struct Application { static Application& getInstance() { static Application app; return app; } void requestAutoClose() { ++closed; } };
struct Host { std::string m_providerId; int reached = 0; void frame() {
'''
ending = r'''
    ++reached;
} };
int main() {
    Host host{"local"}; next_notice = "Version 01.000.010 is available."; restart = 1;
    host.frame(); assert(!shown && !closed && host.reached == 1);
    host.m_providerId = "youtube";
    host.frame(); assert(shown == 1 && closed == 1 && host.reached == 1);   /* closing ends the frame */
    host.frame(); assert(shown == 1 && closed == 1 && host.reached == 2);
}
'''
with tempfile.TemporaryDirectory(prefix="tube-update-host-") as directory:
    path = Path(directory); (path/"test.cpp").write_text(scaffold+body+ending)
    subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-g", "-O1",
        "-fsanitize=address,undefined", "-fno-omit-frame-pointer", str(path/"test.cpp"), "-o", str(path/"test")], check=True)
    subprocess.run([str(path/"test")], check=True, env={**os.environ, "ASAN_OPTIONS": "detect_leaks=1"})
print("PASS: shipping update hookup: notice toast, close after the replacement; sources in the package")
