// Classic thumbnails under stress (#5): the shipping art cache
// (evo_rmlui_provider_art.cpp) and the console renderer's evo:mem textures
// (evo_rmlui_render_agc.cpp), both as prepare_native.py leaves them, extracted
// by scripts/test_art_lifetime.py, with the pinned RmlUi drawing the cards.
//
// The renderer below stands in for the GPU: CreateTextureInternal allocates
// what a texture's memory would be, and RenderGeometry reads a texture the way
// the GPU does (its descriptor and its pixels). Freeing what RmlUi still draws
// is an AddressSanitizer report; drawing a texture whose pixels are not those
// of the poster the card shows is a failed check (each poster has a colour of
// its own). The posters are YouTube's shapes and formats (JPEG, PNG, lossy and
// alpha WebP, 4:3, portrait, odd widths), some answered cut short or not at
// all, in random order, with a budget that keeps a few of them decoded at a
// time, cards that change, a page that is released and loaded again, and a
// cache file an earlier run left cut short.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <RmlUi/Core.h>

#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <list>
#include <map>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
}

#include "evo_rmlui_render_bridge.h"
#include "tube_picture_check.h"

// ---- what the extracted code calls ---------------------------------------------------------------
#define EVO_AGC_COMBINED_DESCRIPTOR_DWORDS 16
#define EVO_BUNDLE_MAX_TEXTURE_BYTES (24u << 20)
#define PROV_LOG(...) ((void)0)

struct EvoRmlBundleFile
{
    const unsigned char *data;
    size_t size;
};
static const EvoRmlBundleFile *evo_rmlui_bundle_find(const std::string &) { return nullptr; }
static unsigned char *stbi_load_from_memory(const unsigned char *, int, int *, int *, int *, int) { return nullptr; }
static unsigned char *stbi_load(const char *, int *, int *, int *, int) { return nullptr; }
static void stbi_image_free(void *) {}

// The memory a texture's pixels live in; a free of memory that is not live is a double free.
static std::set<void *> g_live;
static void harness_free(void *memory)
{
    assert(memory == nullptr || g_live.erase(memory) == 1);
    std::free(memory);
}
[[maybe_unused]] static void evo_direct_mem_free(void *memory) { harness_free(memory); }
[[maybe_unused]] static void agc_release_buffer(void *memory) { harness_free(memory); }

struct EvoAgcTexture
{
    int width = 0;
    int height = 0;
    int pitch = 0;
    void *pixels = nullptr;
    void *alloc_base = nullptr;
    size_t alloc_bytes = 0;
    uint32_t descriptor[EVO_AGC_COMBINED_DESCRIPTOR_DWORDS] = {0};
};

class EvoRenderInterfaceAGC : public Rml::RenderInterface, public EvoRenderBridge
{
  public:
    Rml::RenderInterface *AsRml() override { return this; }
    void SetFramebuffer(uint32_t *) override {}
    void SetDimensions(int, int) override {}
    void SetMemoryTexture(const std::string &key, const uint32_t *bgra, int w, int h) override;
    const uint32_t *MemoryTexturePixels(const std::string &key, int *w, int *h) const override;
    void DropMemoryTexture(const std::string &key) override;

    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex>, Rml::Span<const int>) override
    {
        return reinterpret_cast<Rml::CompiledGeometryHandle>(new int(1));
    }
    void RenderGeometry(Rml::CompiledGeometryHandle, Rml::Vector2f, Rml::TextureHandle texture) override
    {
        if (!texture)
            return;
        const auto *tex = reinterpret_cast<const EvoAgcTexture *>(texture);
        // What the GPU reads: the texture's descriptor, then its pixels.
        assert(g_live.count(tex->alloc_base) == 1 && "a card drew a texture whose memory was freed");
        const uint32_t middle = static_cast<const uint32_t *>(tex->pixels)[(tex->height / 2) * (tex->pitch / 4) + tex->width / 2];
        if (tex->width == 1 && tex->height == 1 && middle == 0)
            return; // the clear pixel of a key that is not there: nothing drawn
        drawn.push_back(middle);
    }
    void ReleaseGeometry(Rml::CompiledGeometryHandle geometry) override { delete reinterpret_cast<int *>(geometry); }
    Rml::TextureHandle LoadTexture(Rml::Vector2i &texture_dimensions, const Rml::String &source) override;
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i dimensions) override
    {
        return CreateTextureInternal(reinterpret_cast<const uint32_t *>(source.data()), dimensions.x, dimensions.y);
    }
    void ReleaseTexture(Rml::TextureHandle texture) override;
    void EnableScissorRegion(bool) override {}
    void SetScissorRegion(Rml::Rectanglei) override {}

    struct MemImage
    {
        std::vector<uint32_t> pixels;
        int width = 0;
        int height = 0;
        Rml::TextureHandle handle = 0;
    };
    std::map<std::string, MemImage> m_mem_textures;

    Rml::TextureHandle CreateTextureInternal(const uint32_t *rgba, int width, int height)
    {
        if (!rgba || width <= 0 || height <= 0)
            return 0;
        auto *tex = new EvoAgcTexture();
        tex->width = width;
        tex->height = height;
        tex->pitch = (width * 4 + 255) & ~255;
        tex->alloc_bytes = static_cast<size_t>(height) * static_cast<size_t>(tex->pitch);
        tex->alloc_base = std::malloc(tex->alloc_bytes);
        g_live.insert(tex->alloc_base);
        tex->pixels = tex->alloc_base;
        for (int y = 0; y < height; ++y)
            std::memcpy(static_cast<uint8_t *>(tex->pixels) + static_cast<size_t>(y) * tex->pitch, rgba + static_cast<size_t>(y) * width,
                        static_cast<size_t>(width) * 4u);
        return reinterpret_cast<Rml::TextureHandle>(tex);
    }

    std::vector<uint32_t> drawn; // the middle pixel of every texture drawn since the last clear
};

static EvoRenderInterfaceAGC g_renderer;

class EvoRmlApp
{
  public:
    static EvoRmlApp &Instance()
    {
        static EvoRmlApp app;
        return app;
    }
    EvoRenderBridge *RenderBridge() const { return &g_renderer; }
    void MarkFrameDirty() {}
};

static std::string cache_root;
static int tube_art_url_allowed(const char *) { return 1; }
static int evo_bundle_path(const char *, const char *relative, char *output, size_t size)
{
    return std::snprintf(output, size, "%s/%s", cache_root.c_str(), relative) >= static_cast<int>(size) ? -1 : 0;
}
static int evo_bundle_ensure_parent_dirs(const char *path)
{
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    return 0;
}
typedef void (*evo_net_cb)(int, int, const char *, size_t, void *);
struct Pending
{
    std::string url;
    evo_net_cb done;
    void *context;
};
static std::vector<Pending> g_pending;
static int evo_net_request_async(const char *, const char *url, const char *, const char *, int, evo_net_cb done, void *context)
{
    g_pending.push_back({url, done, context});
    return 0;
}

// ---- the shipping code ---------------------------------------------------------------------------
#include "art_lifetime_extract.inc"

// ---- the test ------------------------------------------------------------------------------------
namespace
{

struct Poster
{
    std::string url;
    std::string bytes;
    uint32_t colour = 0; // what the middle of the decoded picture is (0xAABBGGRR), 0: never drawn
    bool truncated = false;
};

std::string read_file(const std::filesystem::path &path)
{
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

bool near(uint32_t a, uint32_t b)
{
    for (int shift = 0; shift < 32; shift += 8)
        if (std::abs(static_cast<int>((a >> shift) & 255) - static_cast<int>((b >> shift) & 255)) > 12)
            return false;
    return true;
}

} // namespace

int main(int argc, char **argv)
{
    assert(argc == 2);
    av_log_set_level(AV_LOG_QUIET);
    const std::filesystem::path root(argv[1]);
    cache_root = (root / "cache").string();

    // The posters: <rrggbb>-<anything>.<ext>, solid colour; "cut-" ones arrive cut short.
    std::vector<Poster> posters;
    for (const auto &entry : std::filesystem::directory_iterator(root / "posters"))
    {
        Poster poster;
        const std::string name = entry.path().filename().string();
        poster.url = "https://i.ytimg.com/vi/" + name;
        poster.bytes = read_file(entry.path());
        const unsigned rgb = static_cast<unsigned>(std::stoul(name.substr(name.find('-') + 1, 6), nullptr, 16));
        poster.colour = 0xff000000u | ((rgb & 255) << 16) | (rgb & 0xff00) | (rgb >> 16);
        if (name.rfind("cut-", 0) == 0)
        {
            poster.truncated = true;
            poster.bytes.resize(poster.bytes.size() * 2 / 3);
        }
        posters.push_back(std::move(poster));
    }
    std::sort(posters.begin(), posters.end(), [](const Poster &a, const Poster &b) { return a.url < b.url; });
    assert(posters.size() >= 40);
    std::map<std::string, const Poster *> by_key;
    for (const Poster &poster : posters)
        by_key["evo:mem/prov-" + url_hash(poster.url.c_str())] = &poster;

    // A cache file an earlier run left cut short: never decoded into a card.
    const Poster *stale = nullptr;
    for (const Poster &poster : posters)
        if (!poster.truncated && poster.url.find(".jpg") != std::string::npos)
            stale = &poster;
    assert(stale != nullptr);
    {
        const std::filesystem::path file = root / "cache" / "art" / (url_hash(stale->url.c_str()) + ".jpg");
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file, std::ios::binary).write(stale->bytes.data(), static_cast<std::streamsize>(stale->bytes.size() / 2));
    }

    Rml::SetRenderInterface(&g_renderer);
    assert(Rml::Initialise());
    Rml::Context *context = Rml::CreateContext("art", {1920, 1080});
    assert(context != nullptr);
    constexpr int kCards = 12;
    std::string rml = "<rml><head><style>body{width:1920px;height:1080px;} img{display:inline-block;width:160px;height:90px;}</style></head><body>";
    for (int i = 0; i < kCards; ++i)
        rml += "<img id=\"c" + std::to_string(i) + "\"/>";
    rml += "</body></rml>";
    Rml::ElementDocument *document = context->LoadDocumentFromMemory(rml);
    assert(document != nullptr);
    document->Show();

    // A budget of about six posters: the cache drops cards that are on screen, as 24 MiB does on a long page.
    evo_provider_art_set_budget(6u * 480u * 270u * 4u);

    std::mt19937 random(5);
    std::vector<std::string> shown(kCards); // the key each card's src names ("" none), set once ready as rows do
    std::vector<std::string> asked(kCards);
    int drawn_checks = 0;
    int frames_with_missing = 0;
    std::set<std::string> ever_ready;
    for (int frame = 0; frame < 1500; ++frame)
    {
        // A page of cards changes now and then: a scroll, another page.
        if (frame % 60 == 0)
        {
            for (int i = 0; i < kCards; ++i)
            {
                asked[i] = posters[random() % posters.size()].url;
                shown[i].clear();
                document->GetElementById("c" + std::to_string(i))->RemoveAttribute("src");
            }
        }
        if (frame == 700)
            Rml::ReleaseTextures(); // a page released and drawn again (a document reload)
        // The rows' logic (evo_rmlui_provider.cpp): ask until a key is ready, then show it and never ask again.
        for (int i = 0; i < kCards; ++i)
        {
            if (!shown[i].empty() || asked[i].empty())
                continue;
            char key[128];
            const int rc = evo_provider_art_request("youtube", asked[i].c_str(), key, sizeof key);
            if (rc == 1 || (rc == 0 && evo_provider_art_ready(key)))
            {
                shown[i] = key;
                ever_ready.insert(key);
                document->GetElementById("c" + std::to_string(i))->SetAttribute("src", shown[i]);
            }
            else if (rc < 0 && rc != -2)
                asked[i].clear();
        }
        // The network answers some of what was asked, in any order; some answers fail.
        std::shuffle(g_pending.begin(), g_pending.end(), random);
        const size_t answer = std::min<size_t>(g_pending.size(), 1 + random() % 4);
        for (size_t n = 0; n < answer; ++n)
        {
            Pending pending = g_pending.back();
            g_pending.pop_back();
            const auto poster = std::find_if(posters.begin(), posters.end(), [&](const Poster &p) { return p.url == pending.url; });
            assert(poster != posters.end());
            if (random() % 13 == 0)
                pending.done(0, 0, nullptr, 0, pending.context);
            else
                pending.done(1, 200, poster->bytes.data(), poster->bytes.size(), pending.context);
        }
        evo_provider_art_poll();
        context->Update();
        g_renderer.drawn.clear();
        context->Render();
        // Every texture a card drew is the picture of a poster a card shows, never a cut or freed one.
        for (const uint32_t pixel : g_renderer.drawn)
        {
            bool known = false;
            for (const std::string &key : shown)
                if (!key.empty() && near(pixel, by_key.at(key)->colour))
                    known = true;
            assert(known && "a card drew pixels of no poster it shows");
            ++drawn_checks;
        }
        int missing = 0;
        for (const std::string &key : shown)
            missing += !key.empty() && !evo_provider_art_ready(key.c_str());
        frames_with_missing += missing > 0;
    }
    // Nothing cut short was ever shown; the stale cache file was refused and removed.
    for (const std::string &key : ever_ready)
        assert(!by_key.at(key)->truncated);
    assert(!std::filesystem::exists(root / "cache" / "art" / (url_hash(stale->url.c_str()) + ".jpg")) ||
           tube_picture_complete(read_file(root / "cache" / "art" / (url_hash(stale->url.c_str()) + ".jpg")).data(),
                                 read_file(root / "cache" / "art" / (url_hash(stale->url.c_str()) + ".jpg")).size()));
    // Cards whose poster the budget dropped get it back from the disk cache within a few frames.
    for (int frame = 0; frame < 40; ++frame)
    {
        evo_provider_art_poll();
        context->Update();
        context->Render();
    }
    int back = 0;
    int showing = 0;
    for (const std::string &key : shown)
    {
        showing += !key.empty();
        back += !key.empty() && evo_provider_art_ready(key.c_str());
    }
    std::printf("art lifetime: %zu posters, %d drawn textures checked, %d keys shown at the end, %d decoded, %d frames had a dropped card\n",
                posters.size(), drawn_checks, showing, back, frames_with_missing);
    assert(drawn_checks > 5000);
    assert(showing > 0 && back == showing && "a card whose poster the budget dropped never got it back");
    document->Close();
    context->Update();
    evo_provider_art_clear();
    Rml::Shutdown();
    assert(g_live.empty() && "texture memory left behind");
    std::puts("PASS: Classic thumbnails: no card draws freed or foreign pixels under eviction, reloads and cut-short answers");
    return 0;
}
