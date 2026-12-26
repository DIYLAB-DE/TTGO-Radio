#!/bin/sh
# Renders the display pictures of the documentation (enlarged threefold without smoothing) to docs/images. Needs gcc and Pillow.
cd "$(dirname "$0")" || exit 1
mkdir -p out/docs ../../docs/images
gcc -O1 -Wall -Wextra -I../../main -o out/uisim_docs \
    uisim.c ../../main/gfx.c ../../main/ui_draw.c ../../main/fonts.c \
    ../../main/I18n.c ../../main/Strings_*.c || exit 1
rm -f out/docs/*.ppm
./out/uisim_docs docs out/docs || exit 1
"${PYTHON:-python3}" - <<'PY'
import glob, os
from PIL import Image
files = sorted(glob.glob("out/docs/*.ppm"))
for f in files:
    im = Image.open(f).convert("RGB")
    im = im.resize((im.width * 3, im.height * 3), Image.NEAREST)
    im.quantize(256, dither=Image.Dither.NONE).save("../../docs/images/" + os.path.basename(f)[:-4] + ".png", optimize=True)
print(len(files), "Bilder ->", os.path.abspath("../../docs/images"))
PY
