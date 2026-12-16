#!/bin/sh
# Tests the picture reader with good, unwanted and damaged pictures (needs Python with Pillow):  sh tests/tone3000/picture-test.sh
set -e
cd "$(dirname "$0")"
OUT=../../build/picture-test; rm -rf "$OUT"; mkdir -p "$OUT"
python3 - "$OUT" <<'P'
import random, struct, sys, zlib
from PIL import Image, ImageDraw
o = sys.argv[1] + '/'; random.seed(1)
im = Image.new('RGB', (97, 61)); d = ImageDraw.Draw(im)
for i in range(60):
    x, y = random.randrange(97), random.randrange(61); d.ellipse((x, y, x + 20, y + 14), fill=tuple(random.randrange(256) for _ in 'rgb'))
im.save(o + 'plain.jpg', quality=80); im.save(o + 'progressive.jpg', progressive=True, quality=60); im.convert('L').save(o + 'grey.jpg')
im.save(o + 'plain.png'); im.convert('P').save(o + 'palette.png'); im.convert('RGBA').save(o + 'alpha.png')
im.save(o + 'refuse-kind.gif'); im.save(o + 'refuse-kind.bmp')
def chunk(t, b): return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
def png(w, h): return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(b'\0' * 999)) + chunk(b'IEND', b'')
open(o + 'refuse-enormous.png', 'wb').write(png(60000, 60000)); open(o + 'refuse-long.png', 'wb').write(png(4096, 4096))
open(o + 'refuse-empty.png', 'wb').write(b''); open(o + 'refuse-text.jpg', 'wb').write(b'<html>not a picture at all</html>')
P
${CXX:-c++} -std=c++17 -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=address picture-test.cpp ../../plugins/bass-prism/T3KPicture.cpp -o "$OUT/picture-test"
"$OUT/picture-test" "$OUT"/*.jpg "$OUT"/*.png "$OUT"/*.gif "$OUT"/*.bmp
