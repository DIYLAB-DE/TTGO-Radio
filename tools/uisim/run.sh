#!/bin/sh
# Builds the display simulator, runs its checks and writes preview images (enlarged threefold) to tools/uisim/out.
cd "$(dirname "$0")" || exit 1
mkdir -p out
gcc -O1 -Wall -Wextra -fsanitize=address,undefined -I../../main -o out/uisim \
    uisim.c ../../main/gfx.c ../../main/ui_draw.c ../../main/fonts.c \
    ../../main/I18n.c ../../main/Strings_*.c || exit 1
rm -f out/*.png
./out/uisim out || exit 1
./out/uisim texte || exit 1
./out/uisim symbole || exit 1
./out/uisim reste 3000 || exit 1
python3 - <<'PY'
import glob, os
from PIL import Image
files = sorted(glob.glob("out/*.ppm"))
imgs = [Image.open(f).convert("RGB") for f in files]
for f, im in zip(files, imgs):
    im.resize((im.width * 3, im.height * 3), Image.NEAREST).save(f[:-4] + ".png")
    os.remove(f)
# Overview: all images in a grid with two columns
cols = 2
rows = (len(imgs) + cols - 1) // cols
sheet = Image.new("RGB", (cols * (240 * 2 + 12) + 12, rows * (135 * 2 + 12) + 12), (60, 60, 60))
for i, im in enumerate(imgs):
    big = im.resize((480, 270), Image.NEAREST)
    sheet.paste(big, (12 + (i % cols) * 492, 12 + (i // cols) * 282))
sheet.save("out/übersicht.png")
print("Vorschau:", len(imgs), "Bilder ->", os.path.abspath("out/übersicht.png"))
PY
