#!/usr/bin/env python3
# Turns the face pictures in art/ into plugins/bass-prism/BassPrismArt.hpp (pictures stored inside the plugin).
# Run again only when a picture changes:  python3 scripts/make-art.py   (needs Pillow)
import io, os
from PIL import Image

here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
art = lambda n: os.path.join(here, 'art', n)

def png_bytes(im):
    b = io.BytesIO(); im.save(b, 'PNG', optimize=True); return b.getvalue()

out = {}
# background: the MOD face with the INPUT label centred over the Feed switch (JPEG keeps the plugin small)
bg = Image.open(art('bass-prism-bg-desktop.png')).convert('RGB')
b = io.BytesIO(); bg.save(b, 'JPEG', quality=94, subsampling=0); out['bg'] = b.getvalue()
# knob: the 65-frame strip, re-arranged into a grid of 8 x 9 frames (very wide pictures fail on some graphics chips)
strip = Image.open(art('bass-prism-knob.png'))   # palette picture: keep its compact colour table
f = strip.height; n = strip.width // f; cols = 8; rows = (n + cols - 1) // cols
tr = strip.info.get('transparency', b'')
clear = tr.index(0) if isinstance(tr, bytes) and 0 in tr else (tr if isinstance(tr, int) else 0)   # a fully see-through colour
grid = Image.new(strip.mode, (cols * f, rows * f), clear)
if strip.mode == 'P': grid.putpalette(strip.getpalette())
for i in range(n):
    grid.paste(strip.crop((i * f, 0, (i + 1) * f, f)), ((i % cols) * f, (i // cols) * f))
b = io.BytesIO(); grid.save(b, 'PNG', optimize=True, **({'transparency': strip.info['transparency']} if 'transparency' in strip.info else {}))
out['knob'] = b.getvalue()
out['foot'] = png_bytes(Image.open(art('bass-prism-foot.png')).convert('RGBA'))
out['rocker'] = png_bytes(Image.open(art('bass-prism-rocker.png')).convert('RGBA'))
out['cabon'] = png_bytes(Image.open(art('bass-prism-cabon.png')).convert('RGB'))
out['cablow'] = png_bytes(Image.open(art('bass-prism-cablow.png')).convert('RGB'))
out['irdown'] = png_bytes(Image.open(art('bass-prism-irsel-down.png')).convert('RGBA'))

with open(os.path.join(here, 'plugins', 'bass-prism', 'BassPrismArt.hpp'), 'w') as h:
    h.write('// Made by scripts/make-art.py from the pictures in art/. Do not edit by hand.\n#pragma once\n\n')
    h.write('namespace BassPrismArt {\n')
    h.write('static const int kKnobFrames = %d, kKnobFrameSize = %d, kKnobColumns = %d;\n' % (n, f, cols))
    for name, data in out.items():
        h.write('static const unsigned int %sSize = %d;\n' % (name, len(data)))
        h.write('static const unsigned char %sData[] = {\n' % name)
        for i in range(0, len(data), 24):
            h.write('    ' + ','.join(str(x) for x in data[i:i + 24]) + ',\n')
        h.write('};\n')
    h.write('}\n')
print({k: len(v) for k, v in out.items()}, 'frames', n)
