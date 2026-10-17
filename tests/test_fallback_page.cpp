// The page the provider screen shows when the Afterglow interface cannot draw (the UI kit did not
// start): the generated provider host, as every overlay left it, loads native/youtube.rml from the
// generated assets with the pinned RmlUi and the CPU rasteriser, and draws its text on Afterglow's
// ground. Cross and Circle on it are scripts/afterglow_overlay.py's (test_afterglow_handover.py).
// SPDX-License-Identifier: GPL-3.0-or-later
#include <RmlUi/Core.h>
#include <string>
#include <vector>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <time.h>
#include <unistd.h>
#define private public
#include "evo_rmlui_provider.h"
#undef private
#include "evo_rmlui_provider.cpp"
#include "evo_rmlui_render.h"
#include "evo_rmlui_system.h"
extern "C" {
#include "evo_data_path.h"
}

const EvoRmlBundleFile* evo_rmlui_bundle_find(const std::string&) { return nullptr; }
extern "C" int tube_test_clock_gettime(clockid_t, struct timespec* t) { t->tv_sec=100; t->tv_nsec=0; return 0; }
extern "C" int evo_net_request_async(const char*,const char*,const char*,const char**,int,evo_net_cb,void*) { return -1; }
extern "C" void evo_error_set(const char*, ...) {}
extern "C" int evo_failure_reason(char*, size_t) { return 0; }
extern "C" int evo_provider_art_ready(const char*) { return 0; }
extern "C" int evo_provider_art_request(const char*,const char*,char*,size_t) { return -1; }
extern "C" void evo_bundle_poll(void) {}
extern "C" void evo_provider_art_poll(void) {}
extern "C" int evo_net_callback_error(void) { return 0; }

static int empty_catalog(const char*, int, evo_provider_items_cb cb, void* ud) { cb(1, nullptr, 0, 0, ud); return 0; }

int main(int argc,char**argv) {
    assert(argc==3); std::filesystem::path source(argv[1]),fonts(argv[2]);
    char directory[]="/tmp/prosperotube-fallback-XXXXXX"; assert(mkdtemp(directory)); assert(!setenv("EVO_DATA_DIR_OVERRIDE",directory,1));
    assert(!evo_provider_youtube.init());
    evo_provider_t provider = evo_provider_youtube; provider.list_catalog = empty_catalog;
    const int width=1920, height=1080;
    EvoSystemInterface system; EvoRenderInterface renderer(width,height);
    Rml::SetSystemInterface(&system); Rml::SetRenderInterface(&renderer); assert(Rml::Initialise());
    assert(Rml::LoadFontFace((fonts/"Lato-Regular.ttf").string())); assert(Rml::LoadFontFace((fonts/"Lato-Bold.ttf").string()));
    EvoRmlProviderHost host; host.m_context=Rml::CreateContext("fallback",{width,height}); assert(host.m_context);
    host.m_provider_id="youtube"; host.m_provider=&provider;
    host.m_model_name="youtube"; assert(host.RegisterDataModel());
    host.m_doc=host.m_context->LoadDocument((source/"youtube.rml").string()); assert(host.m_doc); host.m_doc->Show();
    assert(host.EnforceDomCap());
    host.RequestPage("",0);
    std::vector<uint32_t> frame((size_t)width*height);
    host.Tick(); host.m_context->Update();
    std::fill(frame.begin(),frame.end(),0xFF000000u);
    renderer.SetFramebuffer(frame.data()); renderer.SetDimensions(width,height);
    host.m_context->Render();
    /* The ground is Afterglow's (in either byte order of the rasteriser), and there is text on it. */
    const uint32_t corner=frame[(size_t)2*width+2]&0x00ffffffu;
    if(corner!=0x0006070cu && corner!=0x000c0706u) { fprintf(stderr,"corner %06x\n",corner); return 1; }
    long lit=0;
    for(uint32_t pixel : frame) lit+=(pixel>>16&255)>0x90 && (pixel>>8&255)>0x90 && (pixel&255)>0x90;
    assert(lit>2000);
    Rml::Element* title=host.m_doc->GetElementById("tube-fallback-title"); assert(title);
    assert(title->GetInnerRML()=="The interface could not start" && title->IsVisible(true));
    assert(host.m_doc->GetElementById("tube-fallback-keys"));
    host.m_doc->Close(); Rml::RemoveContext("fallback"); host.m_context=nullptr; host.m_doc=nullptr; host.m_model_handle={};
    Rml::Shutdown(); evo_provider_youtube.shutdown(); unlink(evo_data_path("youtube.json")); rmdir(directory);
    puts("PASS: the generated provider screen loads and draws the page shown when Afterglow cannot draw");
}
