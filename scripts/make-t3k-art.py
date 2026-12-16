#!/usr/bin/env python3
# Turns the official TONE3000 logo files into plugins/bass-prism/T3KArt.hpp (stored inside the plugin).
# The files come from TONE3000's "TONE3000 Logos.zip" (https://www.tone3000.com/TONE3000%20Logos.zip), saved in art/tone3000/ as:
#   logo.png  the full TONE3000 logo
#   mark.png  the short T3K mark
# then run:  python3 scripts/make-t3k-art.py   (needs Pillow)
# A missing file makes the pedal show a plain stand-in (only for building without the files).
import io, os
from PIL import Image

here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
out = {}
for name in ('logo', 'mark'):
    p = os.path.join(here, 'art', 'tone3000', name + '.png')
    if os.path.exists(p):
        im = Image.open(p).convert('RGBA')
        # big enough for a 2x screen at the largest window size, no bigger
        limit = 160 if name == 'mark' else 600
        if max(im.size) > limit:
            im.thumbnail((limit, limit), Image.LANCZOS)
        b = io.BytesIO(); im.save(b, 'PNG', optimize=True); out[name] = b.getvalue()
    else:
        out[name] = b''

with open(os.path.join(here, 'plugins', 'bass-prism', 'T3KArt.hpp'), 'w') as h:
    h.write('// Made by scripts/make-t3k-art.py from art/tone3000/. Do not edit by hand.\n')
    h.write('// Official TONE3000 logo files, used as TONE3000 asks (see README). Size 0 = file not added yet.\n#pragma once\n\n')
    h.write('namespace T3KArt {\n')
    for name, data in out.items():
        h.write('static const unsigned int %sSize = %d;\n' % (name, len(data)))
        h.write('static const unsigned char %sData[] = {\n' % name)
        for i in range(0, max(len(data), 1), 24):
            h.write('    ' + ','.join(str(x) for x in (data[i:i + 24] or b'\0')) + ',\n')
        h.write('};\n')
    h.write('}\n')
print({k: len(v) for k, v in out.items()})
