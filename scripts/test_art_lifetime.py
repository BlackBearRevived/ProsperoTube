"""Classic thumbnails under stress (#5): tests/art_lifetime_test.cpp on the shipping art cache and renderer code.

Extracts the art cache (evo_rmlui_provider_art.cpp) and the console renderer's
evo:mem texture functions (evo_rmlui_render_agc.cpp) from the tree
prepare_native.py writes, draws posters of YouTube's shapes and formats through
the pinned host RmlUi, and runs the result under AddressSanitizer and UBSan.

`--renderer <file>` takes the renderer functions from another copy of
evo_rmlui_render_agc.cpp (third_party/evo's own shows the defect: the run ends
in a use-after-free report).
"""
from pathlib import Path
import argparse
import os
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
WORK = Path(os.environ.get('PROSPEROTUBE_NATIVE_WORK', str(Path.home() / '.cache/prosperotube/native')))
RENDERER = ('Rml::TextureHandle EvoRenderInterfaceAGC::LoadTexture(', 'void EvoRenderInterfaceAGC::ReleaseTexture(',
            'void EvoRenderInterfaceAGC::SetMemoryTexture(', 'const uint32_t *EvoRenderInterfaceAGC::MemoryTexturePixels(',
            'void EvoRenderInterfaceAGC::DropMemoryTexture(')
WEAK = 'extern "C" __attribute__((weak)) void evo_provider_art_wanted(const char *key);'
# tag, colour, width, height, ffmpeg encoder, extension, extra arguments
POSTERS = [('p', 'e01010', 480, 360, 'mjpeg', 'jpg', []), ('p', '10e010', 640, 480, 'mjpeg', 'jpg', []),
           ('p', '1010e0', 203, 360, 'mjpeg', 'jpg', []), ('p', 'e0e010', 202, 360, 'libwebp', 'webp', []),
           ('p', '10e0e0', 151, 270, 'mjpeg', 'jpg', []), ('p', 'e010e0', 1280, 720, 'libwebp', 'webp', ['-quality', '70']),
           ('p', '808080', 321, 181, 'png', 'png', []), ('p', 'f08020', 268, 480, 'libwebp', 'webp', ['-lossless', '1']),
           ('p', '2080f0', 336, 188, 'libwebp', 'webp', ['-pix_fmt', 'yuva420p']), ('p', '80f020', 120, 90, 'png', 'png', []),
           ('cut', 'f0f0f0', 480, 360, 'mjpeg', 'jpg', []), ('cut', '202020', 320, 180, 'libwebp', 'webp', []),
           ('cut', 'a0a0f0', 320, 180, 'png', 'png', [])]


def function(source, signature):
    start = source.index(signature)
    return source[start:source.index('\n}\n', start) + 3]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--renderer', type=Path)
    args = parser.parse_args()
    subprocess.run(['python3', str(ROOT / 'scripts/prepare_native.py')], check=True, stdout=subprocess.DEVNULL)
    evo = WORK / 'projects/evoplayer'
    art = (evo / 'ui_rml/src/evo_rmlui_provider_art.cpp').read_text()
    renderer = (args.renderer or evo / 'ui_rml/src/evo_rmlui_render_agc.cpp').read_text()
    extract = art[art.index('namespace {\n'):] + '\n'
    if WEAK in renderer:
        extract += WEAK + '\n'
    extract += '\n'.join(function(renderer, signature) for signature in RENDERER)
    rmlui = subprocess.check_output(['bash', '-c', f'source {shlex.quote(str(ROOT / "scripts/rmlui_host.sh"))} >&2; '
                                     'echo "$rmlui_include"; echo "$rmlui_library"'], text=True).split('\n')
    with tempfile.TemporaryDirectory(prefix='prosperotube-art-lifetime-') as directory:
        temp = Path(directory)
        (temp / 'posters').mkdir()
        for index in range(4):  # many posters of each shape, each a colour of its own
            for tag, colour, width, height, codec, extension, extra in POSTERS:
                shade = '%02x%02x%02x' % tuple(max(0, int(colour[i:i + 2], 16) - 40 * index) for i in (0, 2, 4))
                name = f'{tag}-{shade}-{width}x{height}-{index}.{extension}'
                subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', f'color=c=0x{shade}:s={width}x{height},format=rgb24',
                                '-frames:v', '1', '-c:v', codec, *extra, str(temp / 'posters' / name)], check=True)
        (temp / 'art_lifetime_extract.inc').write_text(extract)
        media = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'libavformat', 'libavcodec', 'libswscale',
                                                     'libavutil', 'freetype2'], text=True))
        binary = temp / 'test'
        subprocess.run([*shlex.split(os.environ.get('CXX', 'c++')), '-std=c++20', '-g', '-O1', '-fsanitize=address,undefined',
                        '-fno-omit-frame-pointer', '-I' + str(temp), '-I' + str(ROOT / 'native'), '-I' + str(evo / 'ui_rml/include'),
                        '-I' + rmlui[0], str(ROOT / 'tests/art_lifetime_test.cpp'), rmlui[1], *media, '-o', str(binary)], check=True)
        subprocess.run([str(binary), str(temp)], check=True, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=1'))


if __name__ == '__main__':
    main()
