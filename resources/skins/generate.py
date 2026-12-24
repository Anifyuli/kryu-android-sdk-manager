#!/usr/bin/env python3
"""Generate Kryu's bundled device frames (emulator skin format).

Each frame gets back.png (body, transparent display), mask.png (display
sized: opaque outside the rounded screen and over cutouts) and layout.
Run from anywhere:  python3 resources/skins/generate.py
Then list new files in resources.qrc (prefix /skins).
"""
from pathlib import Path
from PIL import Image, ImageDraw

SS = 3  # supersampling: draw 3x, downscale for smooth edges
HERE = Path(__file__).resolve().parent

FRAMES = {
    # Slim flat bezels, camera in the top-left corner (OPPO Reno5 style).
    "kryu_corner_punch_hole": dict(
        display=(1080, 2400), bezel=(36, 40, 48), body_r=128, screen_r=96,
        rim=[(110, 114, 122), (70, 74, 82)], front=(14, 15, 17),
        cutouts=[("hole", 84, 76, 27)]),
    # Centered punch-hole, blue-violet gradient rim.
    "kryu_aurora": dict(
        display=(1080, 2400), bezel=(34, 38, 42), body_r=132, screen_r=104,
        rim=[(86, 140, 255), (168, 92, 255), (255, 120, 200)], front=(10, 10, 16),
        cutouts=[("hole", 540, 70, 26)]),
    # Wide pill for two front cameras, champagne-gold rim.
    "kryu_twin_pill": dict(
        display=(1080, 2400), bezel=(38, 42, 50), body_r=124, screen_r=92,
        rim=[(236, 206, 150), (176, 138, 82), (232, 200, 140)], front=(18, 16, 14),
        cutouts=[("pill", 44, 80, 196, 76)]),  # 42 px from top and left edges
    # Teardrop notch, white/silver body, a slightly thicker chin.
    "kryu_waterdrop": dict(
        display=(1080, 2340), bezel=(40, 44, 92), body_r=120, screen_r=84,
        rim=[(236, 238, 242), (188, 192, 200)], front=(244, 245, 247),
        cutouts=[("drop", 540, 0, 110, 84)]),
    # 16:9 with thick forehead and chin: earpiece + camera above the screen.
    "kryu_classic": dict(
        display=(1080, 1920), bezel=(56, 230, 230), body_r=150, screen_r=0,
        rim=[(70, 72, 78), (44, 46, 50)], front=(22, 23, 26),
        cutouts=[], forehead=True),
    # Tablet, landscape (Pixel Tablet-like): even bezel, camera in the bezel.
    "kryu_tablet": dict(
        display=(2560, 1600), bezel=(72, 72, 72), body_r=110, screen_r=36,
        rim=[(150, 156, 166), (104, 110, 120)], front=(16, 17, 20),
        cutouts=[], bezel_cam=True),
    # Tablet, portrait (Nexus 7-like natural orientation).
    "kryu_tablet_portrait": dict(
        display=(1600, 2560), bezel=(64, 96, 96), body_r=110, screen_r=30,
        rim=[(60, 62, 70), (36, 38, 44)], front=(14, 14, 17),
        cutouts=[], bezel_cam=True),
    # Book-style foldable, unfolded: near-square screen, crease down the
    # middle, corner punch-hole on the right half.
    "kryu_foldable": dict(
        display=(2076, 2152), bezel=(34, 40, 40), body_r=84, screen_r=40,
        rim=[(84, 96, 112), (52, 60, 72), (84, 96, 112)], front=(12, 13, 16),
        cutouts=[("hole", 1950, 74, 24)], hinge=True),
}

BTN = 10  # side buttons stick out this far
INSET = 3  # mask overlap over the body window's edge, display px


def s(v):
    return int(round(v * SS))


def gradient(size, stops):
    """Vertical multi-stop gradient."""
    w, h = size
    img = Image.new("RGBA", (1, h))
    for y in range(h):
        t = y / max(1, h - 1) * (len(stops) - 1)
        i = min(int(t), len(stops) - 2)
        f = t - i
        a, b = stops[i], stops[i + 1]
        img.putpixel((0, y), tuple(int(a[k] + (b[k] - a[k]) * f) for k in range(3)) + (255,))
    return img.resize((w, h))


def make(name, display, bezel, body_r, screen_r, rim, front, cutouts, forehead=False, bezel_cam=False, hinge=False):
    dw, dh = display
    side, top, bottom = bezel
    w, h = dw + 2 * side + 2 * BTN, dh + top + bottom
    dx, dy = side + BTN, top
    out = HERE / name
    out.mkdir(exist_ok=True)

    back = Image.new("RGBA", (s(w), s(h)), (0, 0, 0, 0))
    d = ImageDraw.Draw(back)
    btn = tuple(int(c * 0.8) for c in rim[-1]) + (255,)
    d.rounded_rectangle([s(2), s(h * 0.22), s(BTN + 8), s(h * 0.30)], s(6), fill=btn)   # volume
    d.rounded_rectangle([s(w - BTN - 8), s(h * 0.26), s(w - 2), s(h * 0.33)], s(6), fill=btn)  # power

    # Rim: gradient ring; front: flat fill inside it.
    x0, x1 = BTN, w - BTN
    ring = Image.new("L", back.size, 0)
    ImageDraw.Draw(ring).rounded_rectangle([s(x0), 0, s(x1), s(h) - 1], s(body_r), fill=255)
    back.paste(gradient(back.size, rim), (0, 0), ring)
    d.rounded_rectangle([s(x0 + 6), s(6), s(x1 - 6), s(h - 6)], s(body_r - 6), fill=front + (255,))

    if forehead:  # earpiece slot, front camera, proximity sensor
        cx, cy = w / 2, top / 2
        d.rounded_rectangle([s(cx - 90), s(cy - 9), s(cx + 90), s(cy + 9)], s(9), fill=(46, 48, 54, 255))
        d.ellipse([s(cx - 170 - 18), s(cy - 18), s(cx - 170 + 18), s(cy + 18)], fill=(8, 10, 14, 255))
        d.ellipse([s(cx - 170 - 7), s(cy - 7), s(cx - 170 + 7), s(cy + 7)], fill=(36, 48, 70, 255))
        d.ellipse([s(cx + 150 - 6), s(cy - 6), s(cx + 150 + 6), s(cy + 6)], fill=(30, 32, 36, 255))
        d.rounded_rectangle([s(cx - 120), s(h - bottom / 2 - 6), s(cx + 120), s(h - bottom / 2 + 6)],
                            s(6), fill=(40, 42, 48, 255))  # chin speaker grille

    if bezel_cam:  # front camera in the top bezel
        cx, cy = w / 2, top / 2
        d.ellipse([s(cx - 13), s(cy - 13), s(cx + 13), s(cy + 13)], fill=(8, 10, 14, 255))
        d.ellipse([s(cx - 5), s(cy - 5), s(cx + 5), s(cy + 5)], fill=(36, 48, 70, 255))
    if hinge:  # hinge caps where the two halves meet
        cx = w / 2
        for y0, y1 in ((0, 6), (h - 6, h)):
            d.rectangle([s(cx - 3), s(y0), s(cx + 3), s(y1)], fill=tuple(int(c * 0.55) for c in rim[1]) + (255,))

    window = Image.new("L", back.size, 0)
    # Cut INSET smaller than the display: the band stays opaque under the
    # mask's edge, so nothing behind a frameless window shows as a hairline.
    ImageDraw.Draw(window).rounded_rectangle([s(dx + INSET), s(dy + INSET), s(dx + dw - INSET) - 1, s(dy + dh - INSET) - 1],
                                             s(max(0, screen_r - INSET)), fill=255)
    back.putalpha(Image.composite(Image.new("L", back.size, 0), back.getchannel("A"), window))
    back.resize((w, h), Image.LANCZOS).save(out / "back.png", optimize=True)

    # Outside the screen: the body's own front color, so the inset edge
    # blends into light frames too (black showed as a line on white ones).
    mask = Image.new("RGBA", (s(dw), s(dh)), front + (255,))
    m = ImageDraw.Draw(mask)
    # Inset a little: the mask's black must overlap the body window's
    # anti-aliased edge, or the screen leaks through the seam at the corners.
    m.rounded_rectangle([s(INSET), s(INSET), s(dw - INSET) - 1, s(dh - INSET) - 1],
                        s(max(0, screen_r - INSET)), fill=(0, 0, 0, 0))
    black, lens, glint = (0, 0, 0, 255), (22, 26, 34, 255), (44, 58, 82, 255)
    for c in cutouts:
        kind = c[0]
        if kind == "hole":
            _, cx, cy, r = c
            m.ellipse([s(cx - r), s(cy - r), s(cx + r), s(cy + r)], fill=black)
            lenses = [(cx, cy)]
        elif kind == "pill":
            _, x, y, pw, ph = c
            m.rounded_rectangle([s(x), s(y - ph / 2), s(x + pw), s(y + ph / 2)], s(ph / 2), fill=black)
            lenses = [(x + ph / 2, y), (x + pw - ph / 2, y)]
        elif kind == "drop":
            _, cx, y, dwid, dht = c
            r = dwid / 2 * 0.62
            m.polygon([(s(cx - dwid / 2), s(y)), (s(cx + dwid / 2), s(y)),
                       (s(cx + r), s(dht - r)), (s(cx - r), s(dht - r))], fill=black)
            m.ellipse([s(cx - r), s(dht - 2 * r), s(cx + r), s(dht)], fill=black)
            lenses = [(cx, dht - r)]
        for lx, ly in lenses:
            m.ellipse([s(lx - 11), s(ly - 11), s(lx + 11), s(ly + 11)], fill=lens)
            m.ellipse([s(lx - 4), s(ly - 6), s(lx + 3), s(ly + 1)], fill=glint)
    if hinge:  # faint crease: soft dark band down the middle of the screen
        crease = Image.new("RGBA", mask.size, (0, 0, 0, 0))
        cd = ImageDraw.Draw(crease)
        for i in range(s(14)):
            a = int(34 * (1 - i / s(14)))
            cd.line([(s(dw / 2) - i, 0), (s(dw / 2) - i, s(dh))], fill=(0, 0, 0, a))
            cd.line([(s(dw / 2) + i, 0), (s(dw / 2) + i, s(dh))], fill=(0, 0, 0, a))
        mask = Image.alpha_composite(crease, mask)
    mask.resize((dw, dh), Image.LANCZOS).save(out / "mask.png", optimize=True)

    (out / "layout").write_text(f"""parts {{
  device {{
    display {{
      width {dw}
      height {dh}
      x 0
      y 0
    }}
  }}
  portrait {{
    background {{
      image back.png
    }}
    foreground {{
      mask mask.png
    }}
  }}
}}
layouts {{
  portrait {{
    width {w}
    height {h}
    event EV_SW:0:1
    part1 {{
      name portrait
      x 0
      y 0
    }}
    part2 {{
      name device
      x {dx}
      y {dy}
    }}
  }}
}}
""")


if __name__ == "__main__":
    for name, spec in FRAMES.items():
        make(name, **spec)
        print("generated", name)
