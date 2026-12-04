"""The page pictures gog.py registers (scratch only - they are the books' pictures):

    python3 gog_pages.py whole <cluebook.pdf> <out dir> [first page number]   each page's largest picture as
                                                                             page_NN.png (a scanned page's whole picture)
    python3 gog_pages.py ranked <cluebook.pdf> <out dir> <pages,...>         page_NN.png the largest, page_NN_1.png the
                                                                             next (the engine's Map::pic ranks - Steam
                                                                             Gateway's map pictures)
GOG Secret's book came to the Project in two parts: `whole` each with its first page number (1, then 17).
Needs poppler's pdfimages / pdfinfo and Pillow.
"""
import glob
import os
import subprocess
import sys
import tempfile

from PIL import Image


def pictures(pdf, p, t):
    subprocess.run(['pdfimages', '-png', '-f', str(p), '-l', str(p), pdf, t + '/i'], check=True)
    return sorted((Image.open(f) for f in glob.glob(t + '/i-*')), key=lambda im: -im.size[0] * im.size[1])


def main():
    mode, pdf, out = sys.argv[1], sys.argv[2], sys.argv[3]
    os.makedirs(out, exist_ok=True)
    if mode == 'whole':
        first = int(sys.argv[4]) if len(sys.argv) > 4 else 1
        info = subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout
        n = int([l for l in info.splitlines() if l.startswith('Pages:')][0].split()[1])
        for p in range(1, n + 1):
            with tempfile.TemporaryDirectory() as t:
                ims = pictures(pdf, p, t)
                if ims:
                    ims[0].convert('L').save(f'{out}/page_{p + first - 1:02d}.png')
    else:
        for p in [int(x) for x in sys.argv[4].split(',')]:
            with tempfile.TemporaryDirectory() as t:
                for k, im in enumerate(pictures(pdf, p, t)[:2]):
                    im.convert('L').save(f'{out}/page_{p:02d}{"" if k == 0 else "_" + str(k)}.png')


if __name__ == '__main__':
    main()
