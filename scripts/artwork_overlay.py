"""Accept WebP artwork through the existing PS5 FFmpeg decoder and disk cache."""

# A Classic card draws its picture in a fixed 16:9 box (native/youtube.rcss
# `.tube-image img`), so any other shape was stretched: the 4:3 sddefault and
# portrait oardefault/frame0 thumbnails of Subscriptions most of all. The decoder
# keeps every picture at 16:9 instead: a letterboxed 4:3 picture loses its bars,
# anything else is centred on a transparent 16:9 ground.
CARD_FRAME = r'''/* The 16:9 frame a Classic card shows a w x h picture in. */
struct TubeCardFrame { int width, height, src_y, src_h, dst_x, dst_y; };
static bool tube_card_frame(int w, int h, TubeCardFrame& f)
{
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return false;
    const long long wide = (long long)w * 9, tall = (long long)h * 16;   /* w/h against 16/9 */
    f = TubeCardFrame{ w, h, 0, h, 0, 0 };
    if (wide * 100 >= tall * 97 && wide * 100 <= tall * 103) return true;
    if (wide < tall && (long long)w * 4 >= (long long)h * 5) {
        f.src_h = f.height = (int)((long long)w * 9 / 16);              /* 4:3 down to 5:4: crop the bars */
        f.src_y = (h - f.src_h) / 2;
    } else if (wide < tall) {
        f.width = (int)(((long long)h * 16 + 8) / 9);                   /* portrait or square: pillarbox */
        f.dst_x = (f.width - w) / 2;
    } else {
        f.height = (int)(((long long)w * 9 + 8) / 16);                  /* wider than 16:9: letterbox */
        f.dst_y = (f.height - h) / 2;
    }
    return f.width > 0 && f.height > 0;
}

/* #5: a cache file cut short (an earlier build wrote it in place, and a closed
 * app or a crash interrupted the write) decodes into a picture whose missing
 * part is old frame memory: a scrambled tile. Only a whole file is decoded. */
static bool tube_art_file_complete(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    std::vector<unsigned char> bytes;
    unsigned char chunk[16384];
    size_t got;
    while ((got = fread(chunk, 1, sizeof chunk, f)) > 0 && bytes.size() <= (16u << 20))
        bytes.insert(bytes.end(), chunk, chunk + got);
    fclose(f);
    return bytes.size() <= (16u << 20) && tube_picture_complete(bytes.data(), bytes.size());
}

bool decode_image(const char* path, std::vector<uint32_t>& out, int& ow, int& oh)
{
    if (!tube_art_file_complete(path)) return false;
    AVFormatContext* fmt = nullptr;'''

SCALED = r'''        int tw = frame->width, th = frame->height;
        TubeCardFrame plan;
        if (!tube_card_frame(tw, th, plan)) goto done;
        const int longest = plan.width > plan.height ? plan.width : plan.height;
        if (longest > kMaxDim) {   /* the framed card, not the source, stays under kMaxDim */
            double sc = (double)kMaxDim / (double)longest;
            tw = (int)(tw * sc + 0.5);
            th = (int)(th * sc + 0.5);
            if (tw < 1) tw = 1;
            if (th < 1) th = 1;
        }
        if (!tube_card_frame(tw, th, plan)) goto done;'''

CONVERTED = r'''        /* swscale's x86 converters write whole blocks of 8 pixels: a tight row
         * whose width is no multiple of 8 (the 202, 203 and 268-pixel portrait
         * thumbnails) runs past its end, and the last one past the buffer.
         * Convert into 64-byte rows, then copy the card frame out of them. */
        const int pitch = (tw * 4 + 63) & ~63;
        std::vector<uint32_t> rows((size_t)(pitch / 4) * (size_t)th, 0);
        uint8_t* dst[4] = { (uint8_t*)rows.data(), nullptr, nullptr, nullptr };
        int dst_ls[4] = { pitch, 0, 0, 0 };
        if (sws_scale(sws, frame->data, frame->linesize, 0, frame->height, dst, dst_ls) != th) goto done;
        out.assign((size_t)plan.width * (size_t)plan.height, 0);
        for (int y = 0; y < plan.src_h; ++y)
            memcpy(out.data() + (size_t)(y + plan.dst_y) * (size_t)plan.width + (size_t)plan.dst_x,
                   rows.data() + (size_t)(y + plan.src_y) * (size_t)(pitch / 4), (size_t)tw * sizeof(uint32_t));'''


def apply_artwork_overlay(replace, player):
    path = player + 'ui_rml/src/evo_rmlui_provider_art.cpp'
    replace(path, '    return nullptr;   /* WebP and GIF land here: no decoder in this build. */', '''    if (len >= 12 && memcmp(bytes, "RIFF", 4) == 0 &&
        memcmp(bytes + 8, "WEBP", 4) == 0) return ".webp";
    return nullptr;''')
    replace(path, 'const char* const kArtExts[] = { ".png", ".jpg" };',
            'const char* const kArtExts[] = { ".png", ".jpg", ".webp" };')
    replace(path, ''' * sniff_ext(). A poster whose format has no decoder in this build (WebP, GIF)
 * is refused on arrival rather than written and failed later.''', ''' * sniff_ext(). PNG, JPEG and WebP use the enabled PS5 FFmpeg image decoders;
 * other formats are refused before writing a cache entry.''')
    replace(path, '    bool wrote = (put == len) && (fclose(f) == 0);',
            '    int close_result = fclose(f);\n    bool wrote = (put == len) && (close_result == 0);')
    replace(path, '''#else

bool decode_image(const char* path, std::vector<uint32_t>& out, int& ow, int& oh)
{
    AVFormatContext* fmt = nullptr;''', '#else\n\n' + CARD_FRAME)
    replace(path, '''        int tw = frame->width, th = frame->height;
        if (tw > kMaxDim || th > kMaxDim) {
            double sc = (double)kMaxDim / (double)(tw > th ? tw : th);
            tw = (int)(tw * sc);
            th = (int)(th * sc);
            if (tw < 1) tw = 1;
            if (th < 1) th = 1;
        }''', SCALED)
    replace(path, '''        out.assign((size_t)tw * (size_t)th, 0);
        uint8_t* dst[4] = { (uint8_t*)out.data(), nullptr, nullptr, nullptr };
        int dst_ls[4] = { tw * 4, 0, 0, 0 };
        sws_scale(sws, frame->data, frame->linesize, 0, frame->height, dst, dst_ls);''', CONVERTED)
    replace(path, '''        ow = tw;
        oh = th;
        ok = true;''', '''        ow = plan.width;
        oh = plan.height;
        ok = true;''')
    apply_whole_pictures(replace, player)
    apply_texture_ownership(replace, player)


# #5: what turned a thumbnail into a scrambled tile, and what keeps it whole.
#
# 1. Ownership (evo_rmlui_render_agc.cpp). LoadTexture gave RmlUi the very
#    texture the evo:mem registry kept, and DropMemoryTexture (the art cache's
#    eviction past its 24 MiB budget, about 48 posters) and SetMemoryTexture freed
#    it while RmlUi's texture database kept the handle under the same source, and
#    the card kept drawing it: a freed texture whose memory the next poster or
#    vertex buffer took. Rows already showing a poster are never asked again, so
#    the tile stayed scrambled. Now RmlUi owns what LoadTexture hands it (a texture
#    of its own made from the registry's pixels), and changing or dropping a key
#    tells RmlUi to let its copy go (Rml::ReleaseTexture): a card shows the new
#    pixels, or nothing. A card asking for a key the cache dropped asks the art
#    cache to decode it again from the disk cache (evo_provider_art_wanted).
# 2. Whole pictures (evo_rmlui_provider_art.cpp). A download cut short is not
#    cached, a cache file is written under a temporary name and renamed when
#    complete, a file cut short by an earlier build is not decoded, and a frame
#    FFmpeg reports as concealed is refused.
AGC_LOAD_OLD = '''    auto it = m_mem_textures.find(source);
    if (it != m_mem_textures.end()) {
        texture_dimensions = Rml::Vector2i(it->second.width, it->second.height);
        if (it->second.handle)
            return it->second.handle;
        it->second.handle = CreateTextureInternal(it->second.pixels.data(),
                                                  it->second.width, it->second.height);
        return it->second.handle;
    }
'''
AGC_LOAD_NEW = '''    /* ProsperoTube #5: RmlUi owns the texture it is handed here; the registry
     * keeps pixels only, so dropping or changing a key never frees a texture
     * RmlUi still draws. A key that is not there (yet) is one clear pixel, which
     * RmlUi keeps until the key is set again, rather than a failed load it would
     * retry and log every frame. */
    if (source.compare(0, 8, "evo:mem/") == 0) {
        auto it = m_mem_textures.find(source);
        if (it == m_mem_textures.end() || it->second.pixels.empty()) {
            static const uint32_t clear_pixel = 0;
            if (evo_provider_art_wanted) evo_provider_art_wanted(source.c_str());
            texture_dimensions = Rml::Vector2i(1, 1);
            return CreateTextureInternal(&clear_pixel, 1, 1);
        }
        texture_dimensions = Rml::Vector2i(it->second.width, it->second.height);
        return CreateTextureInternal(it->second.pixels.data(), it->second.width, it->second.height);
    }
'''
WANTED_DECL = '''/* ProsperoTube #5: a card asks again for a poster the art cache dropped
 * (evo_rmlui_provider_art.cpp); absent where that cache is not linked. */
extern "C" __attribute__((weak)) void evo_provider_art_wanted(const char *key);

'''
WANTED = '''/* ProsperoTube #5: a card that still shows a key the cache dropped asks for it
 * again (the renderer, when RmlUi reloads the texture): decoded anew from the
 * disk cache, never downloaded twice. */
extern "C" void evo_provider_art_wanted(const char* key)
{
    if (!key || strncmp(key, "evo:mem/prov-", 13) != 0) return;
    ArtState& s = S();
    auto it = s.by_key.find(key);
    if (it == s.by_key.end() || it->second.ready || it->second.failed || it->second.file.empty()) return;
    for (const std::string& queued : s.arrived)
        if (queued == it->first) return;
    s.arrived.push_back(it->first);
}

'''


def apply_whole_pictures(replace, player):
    path = player + 'ui_rml/src/evo_rmlui_provider_art.cpp'
    replace(path, '#include "evo_provider_log.h"\n', '#include "evo_provider_log.h"\n#include "tube_picture_check.h"\n')
    replace(path, '    it->second.file = ctx->base + ext;\n', '''    if (!tube_picture_complete(body, len)) {
        /* #5: cut short on the way: drawn, it would be a scrambled tile. */
        ART_LOG("art TRUNCATED len=%zu key=%s", len, ctx->key.c_str());
        it->second.failed = true;
        delete ctx;
        return;
    }
    it->second.file = ctx->base + ext;
''')
    replace(path, '    FILE* f = fopen(it->second.file.c_str(), "wb");\n',
            '    /* #5: written under a temporary name and renamed once whole, so a write\n'
            '     * an exit or a crash interrupts never leaves a cut file under the cache name. */\n'
            '    const std::string part = it->second.file + ".part";\n'
            '    FILE* f = fopen(part.c_str(), "wb");\n')
    replace(path, '''    bool wrote = (put == len) && (close_result == 0);
    if (!wrote) {
        remove(it->second.file.c_str());''', '''    bool wrote = (put == len) && (close_result == 0) && rename(part.c_str(), it->second.file.c_str()) == 0;
    if (!wrote) {
        remove(part.c_str());''')
    replace(path, '    if (frame->width <= 0 || frame->height <= 0) goto done;\n',
            '    if (frame->width <= 0 || frame->height <= 0) goto done;\n'
            '    /* #5: what FFmpeg had to conceal is old buffer memory, not the picture. */\n'
            '    if (frame->decode_error_flags != 0 || (frame->flags & AV_FRAME_FLAG_CORRUPT) != 0) goto done;\n')
    replace(path, 'extern "C" void evo_provider_art_poll(void)\n{', WANTED + 'extern "C" void evo_provider_art_poll(void)\n{')


def apply_texture_ownership(replace, player):
    agc = player + 'ui_rml/src/evo_rmlui_render_agc.cpp'
    replace(agc, '#include "evo_boot_log.h"\n', '#include "evo_boot_log.h"\n#include <RmlUi/Core/Core.h>\n')
    replace(agc, AGC_LOAD_OLD, AGC_LOAD_NEW)
    replace(agc, 'Rml::TextureHandle EvoRenderInterfaceAGC::LoadTexture(Rml::Vector2i &texture_dimensions,',
            WANTED_DECL + 'Rml::TextureHandle EvoRenderInterfaceAGC::LoadTexture(Rml::Vector2i &texture_dimensions,')
    replace(agc, '''    auto &entry = m_mem_textures[key];
    if (entry.handle) {
        ReleaseTexture(entry.handle);
        entry.handle = 0;
    }
''', '    auto &entry = m_mem_textures[key];\n')
    replace(agc, '\n    entry.handle = CreateTextureInternal(entry.pixels.data(), w, h);\n}',
            '\n    /* #5: RmlUi lets its copy of the old pixels go and loads the new ones when drawn. */\n'
            '    Rml::ReleaseTexture(key);\n}')
    replace(agc, '''    auto it = m_mem_textures.find(key);
    if (it != m_mem_textures.end()) {
        if (it->second.handle) {
            ReleaseTexture(it->second.handle);
        }
        m_mem_textures.erase(it);
    }
''', '''    m_mem_textures.erase(key);
    /* #5: RmlUi's copy goes too; a card still showing the key draws nothing until it is back. */
    Rml::ReleaseTexture(key);
''')
    cpu = player + 'ui_rml/src/evo_rmlui_render.cpp'
    replace(cpu, '#include "evo_rmlui_bundle.h"\n', '#include "evo_rmlui_bundle.h"\n#include <RmlUi/Core/Core.h>\n')
    replace(cpu, '''    if (!bgra || w <= 0 || h <= 0) {
        m_mem_textures.erase(key);
        return;
    }
''', '''    if (!bgra || w <= 0 || h <= 0) {
        DropMemoryTexture(key);
        return;
    }
    Rml::ReleaseTexture(key); /* #5: RmlUi loads the new pixels when the key is drawn next */
''')
    replace(cpu, '''void EvoRenderInterface::DropMemoryTexture(const std::string& key)
{
    m_mem_textures.erase(key);
}''', '''void EvoRenderInterface::DropMemoryTexture(const std::string& key)
{
    m_mem_textures.erase(key);
    Rml::ReleaseTexture(key); /* #5: as the console's renderer does */
}''')
    replace(cpu, '''        auto it = m_mem_textures.find(std::string(source));
        if (it == m_mem_textures.end()) {
            texture_dimensions = Rml::Vector2i(0, 0);
            return 0;
        }''', '''        auto it = m_mem_textures.find(std::string(source));
        if (it == m_mem_textures.end()) {
            /* #5: one clear pixel until the key is set again, as on the console */
            if (evo_provider_art_wanted) evo_provider_art_wanted(source.c_str());
            RmlTexture* none = new RmlTexture();
            none->width = 1;
            none->height = 1;
            none->pixels.assign(1, 0u);
            texture_dimensions = Rml::Vector2i(1, 1);
            return reinterpret_cast<Rml::TextureHandle>(none);
        }''')
    replace(cpu, 'Rml::TextureHandle EvoRenderInterface::LoadTexture(Rml::Vector2i& texture_dimensions,',
            WANTED_DECL + 'Rml::TextureHandle EvoRenderInterface::LoadTexture(Rml::Vector2i& texture_dimensions,')
