"""SuperMedo God of War Collection PC: the exe icons (res/gow1.ico, res/gow2.ico, res/gamesel.ico).

usage: make_icons.py <GOW1 title logo png> <GOW2 title logo png> [preview.png]
The emblems come from the games' own title-screen logos: the 1024x256 (GOW1) and 512x256 (GOW2) A8R8G8B8 textures
of the main menu, dumped with GOWC_DRAWLOG=<a main-menu frame> GOWC_TEXDUMP=1 (build dir texdump/, swizzled: the
x / y bits interleaved, x first). The Omega of each logo is cut out (the bright parts whose centre is in its box,
grown a little to take their outline) and set on a dark plate with a glow and a rim in the game's colour. gamesel's
emblem is GOW1's Omega in gold (the collection's logo colour). Each icon size is drawn on its own.
"""
import os
import sys
from collections import deque

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]

# src: which logo; box: where the emblem's parts have their centres (x0, y0, x1, y1 in the texture); grow: the
# outline taken around the bright parts (px); rim / glow colours; gold: recoloured gold
GAMES = {
    'gamesel': dict(src=0, box=(370, 0, 590, 256), grow=6, rim=((120, 84, 24), (240, 200, 100)), glow=(255, 180, 50),
                    gold=True),
    'gow1': dict(src=0, box=(370, 0, 590, 256), grow=6, rim=((96, 22, 12), (214, 84, 44)), glow=(255, 80, 24)),
    'gow2': dict(src=1, box=(180, 0, 292, 256), grow=3, rim=((110, 66, 26), (228, 164, 88)), glow=(255, 124, 32)),
}


def emblem(path, box, grow):
    """The logo's bright parts whose centre is inside box (with grow px of what is around them), cropped."""
    im = Image.open(path).convert('RGBA')
    arr = np.array(im)
    lum = arr[:, :, 0] * 0.3 + arr[:, :, 1] * 0.59 + arr[:, :, 2] * 0.11
    mask = (arr[:, :, 3] > 128) & (lum > 45)
    h, w = mask.shape
    seen = np.zeros((h, w), bool)
    keep = np.zeros((h, w), bool)
    for y in range(h):
        for x in range(w):
            if not mask[y, x] or seen[y, x]:
                continue
            seen[y, x] = True
            q = deque([(y, x)])
            pts = []
            while q:
                cy, cx = q.popleft()
                pts.append((cy, cx))
                for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
                    if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not seen[ny, nx]:
                        seen[ny, nx] = True
                        q.append((ny, nx))
            if len(pts) < 60:
                continue
            ys, xs = zip(*pts)
            cy, cx = sum(ys) / len(ys), sum(xs) / len(xs)
            if box[0] <= cx <= box[2] and box[1] <= cy <= box[3]:
                keep[tuple(np.array(pts).T)] = True
    km = Image.fromarray((keep * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(2 * grow + 1))
    km = km.filter(ImageFilter.GaussianBlur(grow * 0.4))
    arr[:, :, 3] = (arr[:, :, 3].astype(np.uint32) * np.array(km).astype(np.uint32) // 255).astype(np.uint8)
    out = Image.fromarray(arr)
    return out.crop(out.getbbox())


def gold(im):
    """The picture's brightness through a dark bronze - gold - pale gold ramp (alpha kept)."""
    arr = np.array(im).astype(np.float32)
    lum = (arr[:, :, 0] * 0.3 + arr[:, :, 1] * 0.59 + arr[:, :, 2] * 0.11) / 255.0
    lum = np.clip(lum * 1.35, 0, 1)
    stops = np.array([0.0, 0.35, 0.7, 1.0])
    cols = np.array([[30, 16, 4], [150, 92, 18], [236, 178, 52], [255, 240, 160]], np.float32)
    rgb = np.stack([np.interp(lum, stops, cols[:, i]) for i in range(3)], -1)
    arr[:, :, :3] = rgb
    return Image.fromarray(arr.astype(np.uint8), 'RGBA')


def lerp(c0, c1, t):
    return tuple(int(round(c0[i] + (c1[i] - c0[i]) * t)) for i in range(3))


def plate(s, rim):
    """The dark rounded plate of size s with a vertical rim gradient."""
    ss = s * 4   # (drawn 4x and scaled down: smooth edges)
    r = ss * 0.2
    inset = 0 if s <= 24 else ss * 0.02
    rim_w = max(4, int(ss * (0.035 if s >= 48 else 0.05)))
    base = Image.new('RGBA', (ss, ss), (0, 0, 0, 0))
    grad = Image.new('RGBA', (ss, ss))
    gd = ImageDraw.Draw(grad)
    for y in range(ss):
        gd.line([(0, y), (ss, y)], fill=lerp(rim[1], rim[0], y / (ss - 1)) + (255,))
    m = Image.new('L', (ss, ss), 0)
    ImageDraw.Draw(m).rounded_rectangle([inset, inset, ss - 1 - inset, ss - 1 - inset], r, fill=255)
    base.paste(grad, (0, 0), m)
    yy, xx = np.mgrid[0:ss, 0:ss].astype(np.float32)
    d = np.clip(np.sqrt((xx - ss * 0.5) ** 2 + (yy - ss * 0.42) ** 2) / (ss * 0.62), 0, 1)
    c0, c1 = np.array([70, 20, 10], np.float32), np.array([8, 5, 4], np.float32)
    rgb = c0[None, None, :] * (1 - d[..., None]) + c1[None, None, :] * d[..., None]
    inner = Image.fromarray(np.dstack([rgb, np.full((ss, ss), 255, np.float32)]).astype(np.uint8), 'RGBA')
    m2 = Image.new('L', (ss, ss), 0)
    i2 = inset + rim_w
    ImageDraw.Draw(m2).rounded_rectangle([i2, i2, ss - 1 - i2, ss - 1 - i2], max(1, r - rim_w), fill=255)
    base.paste(inner, (0, 0), m2)
    return base.resize((s, s), Image.LANCZOS)


def icon(s, em, cfg):
    pl = plate(s, cfg['rim'])
    out = pl.copy()
    share = 0.86 if s <= 24 else (0.80 if s <= 48 else 0.76)
    k = share * s / max(em.width, em.height)
    ew, eh = max(1, round(em.width * k)), max(1, round(em.height * k))
    e = em.resize((ew, eh), Image.LANCZOS)
    if s <= 48:
        e = e.filter(ImageFilter.UnsharpMask(radius=0.6, percent=70, threshold=0))
    x, y = (s - ew) // 2, (s - eh) // 2
    if s >= 32:   # a glow behind it: its alpha blurred, in the game's colour
        ga = Image.new('L', (s, s), 0)
        ga.paste(e.getchannel('A'), (x, y))
        ga = ga.filter(ImageFilter.GaussianBlur(s * 0.045)).point(lambda v: int(v * 0.75))
        g = Image.new('RGBA', (s, s), (0, 0, 0, 0))
        g.paste(Image.new('RGBA', (s, s), cfg['glow'] + (255,)), (0, 0), ga)
        out.alpha_composite(g)
    out.alpha_composite(e, (x, y))
    out.putalpha(ImageChops.multiply(out.getchannel('A'), pl.getchannel('A')))
    return out


def main():
    srcs = sys.argv[1:3]
    preview = sys.argv[3] if len(sys.argv) > 3 else None
    os.makedirs(os.path.join(ROOT, 'res'), exist_ok=True)
    rows = []
    cache = {}
    for name, cfg in GAMES.items():
        key = (cfg['src'], cfg['box'], cfg['grow'])
        if key not in cache:
            cache[key] = emblem(srcs[cfg['src']], cfg['box'], cfg['grow'])
        em = cache[key]
        if cfg.get('gold'):
            em = gold(em)
        ims = [icon(s, em, cfg) for s in SIZES]
        path = os.path.join(ROOT, 'res', name + '.ico')
        ims[-1].save(path, format='ICO', sizes=[(s, s) for s in SIZES], append_images=ims[:-1])
        ims[-1].save(os.path.join(ROOT, 'res', name + '_256.png'))
        print(name, 'emblem', em.size, '->', path)
        rows.append(ims)
    if preview:
        W = sum(SIZES) + 12 * len(SIZES) + 12
        H = 268 * len(rows) + 12
        pv = Image.new('RGBA', (W, H), (32, 32, 32, 255))
        for r, ims in enumerate(rows):
            x = 12
            for im in ims:
                pv.alpha_composite(im, (x, 12 + r * 268 + (256 - im.height) // 2))
                x += im.width + 12
        pv.save(preview)


if __name__ == '__main__':
    main()
