#!/usr/bin/env python3
"""Apercu MixForm (NINE HANDS | DSP) - disposition d'apres le visuel fourni.
Rendu a 2x puis reduit (2108 x 1054). Lumiere : haut gauche a 45 deg."""
import math, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

S = 2                      # sur-echantillonnage
W, H = 2108, 1054
FD = "/usr/share/fonts/truetype/google-fonts/"
AMBER = (236, 160, 40)
WHITE = (236, 236, 232)
GREY = (150, 150, 146)
rng = np.random.default_rng(7)

def F(name, size): return ImageFont.truetype(FD + name, int(size * S))
def P(v): return int(round(v * S))

# ---------------------------------------------------------------- fond
def background():
    w, h = W * S, H * S
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    img = np.zeros((h, w, 3), np.float32)
    side = (x < 390 * S) | (x > 1710 * S)
    # panneaux lateraux noirs, centre graphite
    base = np.where(side, 0.085, 0.066)
    # degrade vertical doux des cotes
    base = base + np.where(side, -0.03 * (y / h), 0.0)
    noise = rng.normal(0, 0.006, (h // 2, w // 2)).astype(np.float32)
    noise = np.kron(noise, np.ones((2, 2), np.float32))[:h, :w]
    v = base + noise
    # eclairage 45 deg haut gauche : gain 0.86 -> 1.10 + bande satinee
    d = (x / w + y / h) / 2.0
    gain = 1.10 - 0.24 * d
    band = 0.016 * np.exp(-((d - 0.32) / 0.12) ** 2)
    v = v * gain + band * np.where(side, 0.5, 1.0)
    img[..., 0] = v; img[..., 1] = v; img[..., 2] = v * 1.01
    # separation des panneaux (ombre portee du centre sur les cotes)
    for edge, sgn in ((390 * S, -1), (1710 * S, 1)):
        dist = (x - edge) * sgn
        sh = np.where((dist > 0) & (dist < 40 * S), 0.6 * np.exp(-np.clip(dist,0,None) / (12 * S)), 0)
        img *= (1 - sh[..., None] * 0.5)
    return Image.fromarray(np.clip(img * 255, 0, 255).astype(np.uint8), "RGB")

def blob_panel(canvas, box, rise, mirror=False):
    """Bloc arrondi des filtres (plus sombre, legerement creuse)."""
    x0, y0, x1, y1 = box
    m = Image.new("L", canvas.size, 0)
    d = ImageDraw.Draw(m)
    if not mirror: pts = [(x0, y0 + rise), (x1, y0), (x1, y1), (x0, y1)]
    else:          pts = [(x0, y0), (x1, y0 + rise), (x1, y1), (x0, y1)]
    d.polygon([(P(a), P(b)) for a, b in pts], fill=255)
    m = m.filter(ImageFilter.GaussianBlur(P(34)))
    m = m.point(lambda v: 255 if v > 128 else 0).filter(ImageFilter.GaussianBlur(S))
    a = np.asarray(m, np.float32) / 255
    c = np.asarray(canvas, np.float32)
    c = c * (1 - a[..., None] * 0.24)
    # paroi interieure : ombre en haut a gauche, arete claire en bas a droite
    inner = np.asarray(m.filter(ImageFilter.GaussianBlur(P(6))), np.float32) / 255
    sh = np.roll(np.roll(inner, P(4), 0), P(4), 1)
    edge_dark = np.clip(a - sh, 0, 1)
    edge_lite = np.clip(a - np.roll(np.roll(inner, -P(3), 0), -P(3), 1), 0, 1)
    c = c * (1 - edge_dark[..., None] * 0.55) + edge_lite[..., None] * 18
    return Image.fromarray(np.clip(c, 0, 255).astype(np.uint8))

# ---------------------------------------------------------------- potards
def render_knob(r_px, angle_deg, kind="black"):
    """Potard noir satine, chapeau tourne (spun), index blanc.
    Renvoie (RGBA potard, RGBA ombre) ; reflets fixes, lumiere haut gauche."""
    D = int(r_px * 2 * 1.25) // 2 * 2
    ss = 3
    N = D * ss
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    c = (N - 1) / 2
    R = r_px * ss
    dx, dy = (x - c) / R, (y - c) / R
    r = np.hypot(dx, dy)
    th = np.arctan2(dy, dx)
    L = np.array([-1, -1, 1.25]); L /= np.linalg.norm(L)
    # hauteur : jupe arrondie 0.86..1.0, chanfrein 0.80..0.86, plateau
    hgt = np.zeros_like(r)
    edge = np.clip((1.0 - r) / 0.14, 0, 1)
    hgt = np.where(r < 1.0, np.sin(edge * math.pi / 2) * 0.14, 0)
    hgt = np.where(r < 0.86, 0.14 + np.clip((0.86 - r) / 0.06, 0, 1) * 0.03, hgt)
    gy, gx = np.gradient(hgt * R / ss * 0 + hgt)
    nx, ny = -gx * R * 1.0, -gy * R * 1.0
    nz = np.ones_like(r)
    n = np.sqrt(nx ** 2 + ny ** 2 + nz ** 2)
    nx, ny, nz = nx / n, ny / n, nz / n
    ndl = np.clip(nx * L[0] + ny * L[1] + nz * L[2], 0, 1)
    base = 0.055 + 0.10 * ndl
    # reflet speculaire (vue de dessus)
    hx, hy, hz = L[0], L[1], L[2] + 1
    hn = math.sqrt(hx * hx + hy * hy + hz * hz)
    ndh = np.clip((nx * hx + ny * hy + nz * hz) / hn, 0, 1)
    spec = 0.55 * ndh ** 60
    # plateau usine en spirale (spun) : reflet anisotrope fixe sur la diagonale
    top = r < 0.80
    ang = th - math.radians(-135)
    aniso = np.abs(np.cos(ang)) ** 14 * 0.16 * (0.35 + 0.65 * r)
    rings = rng.normal(0, 1, 4096).astype(np.float32)
    rings = np.convolve(rings, np.ones(3) / 3, "same")
    ring_tex = rings[np.clip((r * 1400).astype(int), 0, 4095)] * 0.012
    v = base + spec + np.where(top, aniso + ring_tex + 0.02, 0)
    # liseré de lumiere sur l'arete du plateau (haut gauche)
    rim = np.exp(-((r - 0.80) / 0.012) ** 2) * (0.5 + 0.5 * np.cos(ang)) * 0.35
    v += rim
    # index blanc
    a = math.radians(angle_deg)
    ux, uy = math.sin(a), -math.cos(a)
    t = dx * ux + dy * uy
    perp = np.abs(dx * uy - dy * ux)
    if kind == "black":
        ind = (t > 0.10) & (t < 0.74) & (perp < 0.028)
        soft = np.clip((0.028 - perp) / 0.012, 0, 1) * ((t > 0.10) & (t < 0.74))
        v = v * (1 - soft) + soft * (0.86 + 0.06 * ndl)
    alpha = np.clip((1.0 - r) * R / 1.2, 0, 1)
    rgb = np.stack([v, v, v * 1.02], -1)
    img = np.dstack([np.clip(rgb, 0, 1) * 255, alpha * 255]).astype(np.uint8)
    knob = Image.fromarray(img, "RGBA").resize((D, D), Image.LANCZOS)
    # ombre : disque flou centre (decalage applique au placement)
    sh = Image.new("L", (D, D), 0)
    ImageDraw.Draw(sh).ellipse([D / 2 - r_px * 0.98, D / 2 - r_px * 0.98, D / 2 + r_px * 0.98, D / 2 + r_px * 0.98], fill=200)
    sh = sh.filter(ImageFilter.GaussianBlur(r_px * 0.12))
    return knob, sh

def place_knob(canvas, cx, cy, r, angle, kind="black"):
    k, sh = render_knob(P(r), angle, kind)
    D = k.size[0]
    off = P(r * 0.10)
    shadow = Image.new("RGBA", (D, D), (0, 0, 0, 0)); shadow.putalpha(sh)
    canvas.alpha_composite(shadow, (P(cx) - D // 2 + off, P(cy) - D // 2 + off))
    # ombre de contact
    canvas.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(2)), (P(cx) - D // 2 + off // 3, P(cy) - D // 2 + off // 3))
    canvas.alpha_composite(k, (P(cx) - D // 2, P(cy) - D // 2))

def pointer_knob(canvas, cx, cy, r, angle):
    """Petit potard a pointeur (PICK / TIGHTNESS) : jupe noire + aileron."""
    place_knob(canvas, cx, cy, r * 0.92, angle, kind="plain")
    # aileron : bloc allonge, eclaire haut gauche
    D = P(r * 2.6)
    ss = 3; N = D * ss
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    c = (N - 1) / 2
    a = math.radians(angle)
    ux, uy = math.sin(a), -math.cos(a)
    px, py = (x - c) / (P(r) * ss), (y - c) / (P(r) * ss)
    t = px * ux + py * uy               # le long de l'aileron
    s = px * uy - py * ux               # en travers
    half = 0.19 * (1 - 0.35 * np.clip(t, 0, 1)) + 0.02
    inside = (t > -0.62) & (t < 1.08) & (np.abs(s) < half)
    # bout arrondi
    tip = np.hypot(t - 1.0, s) < 0.17
    tail = np.hypot(t + 0.55, s) < 0.24
    m = inside | tip | tail
    # relief en dos d'ane
    prof = np.clip(1 - (s / half) ** 2, 0, 1)
    gx = -2 * s / half ** 2
    nx, ny = gx * uy * 0.7, -gx * ux * 0.7
    nz = np.ones_like(nx)
    n = np.sqrt(nx ** 2 + ny ** 2 + 1)
    L = np.array([-1, -1, 1.3]); L /= np.linalg.norm(L)
    ndl = np.clip((nx * L[0] + ny * L[1] + nz * L[2]) / n, 0, 1)
    v = 0.05 + 0.16 * ndl + 0.5 * ndl ** 40
    line = (np.abs(s) < 0.035) & (t > 0.15) & (t < 1.02)
    v = np.where(line, 0.88, v)
    alpha = m.astype(np.float32)
    img = np.dstack([np.clip(np.stack([v, v, v * 1.02], -1), 0, 1) * 255, alpha * 255]).astype(np.uint8)
    fin = Image.fromarray(img, "RGBA").resize((D, D), Image.LANCZOS)
    sh = Image.new("RGBA", fin.size, (0, 0, 0, 0)); sh.putalpha(fin.getchannel("A").point(lambda v: v * 0.7).filter(ImageFilter.GaussianBlur(P(3))))
    off = P(r * 0.10)
    canvas.alpha_composite(sh, (P(cx) - D // 2 + off, P(cy) - D // 2 + off))
    canvas.alpha_composite(fin, (P(cx) - D // 2, P(cy) - D // 2))

# ---------------------------------------------------------------- graduations & textes
def ticks(d, cx, cy, r0, r1, n=41, start=-135, end=135, major=(), col=(205, 205, 200), w=1.6, rmaj=None):
    for i in range(n):
        a = math.radians(start + (end - start) * i / (n - 1))
        rr1 = r1 + (rmaj if i in major and rmaj else 0)
        x0, y0 = cx + r0 * math.sin(a), cy - r0 * math.cos(a)
        x1, y1 = cx + rr1 * math.sin(a), cy - rr1 * math.cos(a)
        d.line([(P(x0), P(y0)), (P(x1), P(y1))], fill=col, width=P(w * (1.4 if i in major else 1)))

def text_c(d, x, y, s, font, fill):
    d.text((P(x), P(y)), s, font=font, fill=fill, anchor="mm")

def arc_text(canvas, cx, cy, R, s, font, fill, center_deg=180, spacing=1.0, bottom=True):
    """Texte courbe : en bas (lisible de gauche a droite) ou en haut."""
    widths = [font.getlength(ch) / S for ch in s]
    total = sum(widths) * spacing
    ang_total = math.degrees(total / R)
    a = center_deg + (ang_total / 2 if bottom else -ang_total / 2)
    for ch, wch in zip(s, widths):
        da = math.degrees(wch * spacing / R)
        mid = a - da / 2 if bottom else a + da / 2
        rad = math.radians(mid)
        x, y = cx + R * math.sin(rad), cy - R * math.cos(rad)
        g = Image.new("RGBA", (P(60), P(60)), (0, 0, 0, 0))
        ImageDraw.Draw(g).text((P(30), P(30)), ch, font=font, fill=fill, anchor="mm")
        rot = -(mid - 180) if bottom else -mid
        g = g.rotate(rot, resample=Image.BICUBIC)
        canvas.alpha_composite(g, (P(x) - P(30), P(y) - P(30)))
        a = a - da if bottom else a + da

# ---------------------------------------------------------------- pieces
def fader(canvas, d, x, top, bot, zero, label_side):
    # gorge
    d.rounded_rectangle([P(x - 6), P(top), P(x + 6), P(bot)], radius=P(6), fill=(14, 14, 14))
    d.line([(P(x + 6), P(top + 6)), (P(x + 6), P(bot - 6))], fill=(60, 60, 58), width=P(1))
    # echelles
    for side in (-1, 1):
        xs = x + side * 18
        for i in range(61):
            yy = top + 15 + (bot - top - 30) * i / 60
            ln = 10 if i % 5 == 0 else 6
            d.line([(P(xs), P(yy)), (P(xs + side * ln), P(yy))], fill=(200, 200, 196), width=P(1.3))
        d.line([(P(xs), P(top + 15)), (P(xs), P(bot - 15))], fill=(200, 200, 196), width=P(1.3))
    for yy, lab in ((top + 15, "+18"), (zero, "0"), (bot - 15, "-18")):
        d.line([(P(x - 80), P(yy)), (P(x + 80), P(yy))], fill=(225, 225, 220), width=P(2.2))
        text_c(d, x + 60 + (0 if lab != "0" else 12), yy - 12, lab, F("Poppins-Medium.ttf", 19), AMBER)
    # capuchon : rendu 3D simple
    cw, chh = 104, 40
    ss = 3
    N0, N1 = P(cw) * ss, P(chh) * ss
    yy, xx = np.mgrid[0:N1, 0:N0].astype(np.float32)
    u = (xx / N0 - 0.5) * 2; v = (yy / N1 - 0.5) * 2
    # profil : creux central (prise du doigt) + aretes
    hgt = 0.25 * (1 - np.abs(v) ** 6) - 0.10 * np.exp(-(v / 0.25) ** 2) + 0.05 * (1 - np.abs(u) ** 10)
    gy, gx = np.gradient(hgt)
    nx, ny = -gx * N0 / 6, -gy * N1 / 6
    nrm = np.sqrt(nx ** 2 + ny ** 2 + 1)
    L = np.array([-1, -1, 1.2]); L /= np.linalg.norm(L)
    ndl = np.clip((nx * L[0] + ny * L[1] + L[2]) / nrm, 0, 1)
    val = 0.06 + 0.22 * ndl + 0.6 * ndl ** 50
    line = np.abs(v) < 0.06
    val = np.where(line, 0.85, val)
    rgb = np.clip(np.stack([val, val, val * 1.02], -1), 0, 1) * 255
    m = Image.new("L", (N0, N1), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, N0 - 1, N1 - 1], radius=P(6) * ss, fill=255)
    capimg = Image.fromarray(np.dstack([rgb, np.asarray(m)]).astype(np.uint8), "RGBA").resize((P(cw), P(chh)), Image.LANCZOS)
    sh = Image.new("RGBA", capimg.size, (0, 0, 0, 0)); sh.putalpha(capimg.getchannel("A").point(lambda q: q * 0.8).filter(ImageFilter.GaussianBlur(P(5))))
    canvas.alpha_composite(sh, (P(x - cw / 2 + 6), P(zero - chh / 2 + 7)))
    canvas.alpha_composite(capimg, (P(x - cw / 2), P(zero - chh / 2)))

def lcd(canvas, d, box, s):
    x0, y0, x1, y1 = box
    d.rounded_rectangle([P(x0 - 2), P(y0 - 2), P(x1 + 2), P(y1 + 2)], radius=P(4), fill=(48, 48, 46))
    d.rounded_rectangle([P(x0), P(y0), P(x1), P(y1)], radius=P(3), fill=(6, 6, 6))
    d.line([(P(x0 + 3), P(y1)), (P(x1 - 3), P(y1))], fill=(70, 70, 68), width=P(1))
    text_c(d, (x0 + x1) / 2, (y0 + y1) / 2 + 1, s, ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", P(23)), AMBER)

def glow(canvas, cx, cy, r, col, strength):
    g = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(g)
    for k in range(10, 0, -1):
        rr = r * (1 + k * 0.22)
        a = int(strength * 255 * (0.07 / k ** 0.7))
        gd.ellipse([P(cx - rr), P(cy - rr), P(cx + rr), P(cy + rr)], fill=col + (a,))
    canvas.alpha_composite(g.filter(ImageFilter.GaussianBlur(P(4))))

def round_button(canvas, d, cx, cy, r, lit):
    # cuvette
    d.ellipse([P(cx - r - 5), P(cy - r - 5), P(cx + r + 5), P(cy + r + 5)], fill=(10, 10, 10))
    d.ellipse([P(cx - r - 5), P(cy - r - 5), P(cx + r + 5), P(cy + r + 5)], outline=(62, 62, 60), width=P(1))
    ss = 3; N = P(r * 2) * ss
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    c = (N - 1) / 2; rr = np.hypot(x - c, y - c) / (N / 2)
    dxn, dyn = (x - c) / (N / 2), (y - c) / (N / 2)
    nz = np.sqrt(np.clip(1 - rr ** 2 * 0.55, 0.05, 1))
    L = np.array([-1, -1, 1.3]); L /= np.linalg.norm(L)
    ndl = np.clip((dxn * 0.74 * L[0] + dyn * 0.74 * L[1] + nz * L[2]), 0, 1)
    if lit:
        core = np.exp(-(rr / 0.55) ** 2)
        rgb = np.stack([0.55 + 0.45 * core, 0.33 + 0.55 * core, 0.05 + 0.5 * core ** 3], -1)
        rgb = rgb * (0.65 + 0.4 * ndl[..., None])
    else:
        base = 0.04 + 0.12 * ndl
        rgb = np.stack([base, base, base], -1)
    spec = np.exp(-(((dxn + 0.35) ** 2 + (dyn + 0.35) ** 2) / 0.03)) * 0.55
    rgb = rgb + spec[..., None]
    alpha = np.clip((1 - rr) * N / 4, 0, 1)
    img = Image.fromarray(np.dstack([np.clip(rgb, 0, 1) * 255, alpha * 255]).astype(np.uint8), "RGBA").resize((P(r * 2), P(r * 2)), Image.LANCZOS)
    if lit: glow(canvas, cx, cy, r * 0.9, AMBER, 0.9)
    canvas.alpha_composite(img, (P(cx - r), P(cy - r)))

def photo_toggle(canvas, cx, cy, wr, pos="haut"):
    """Inverseur photo (kit MixForm) : rondelle de rayon wr centree en (cx, cy)."""
    import os
    src = Image.open(os.path.join(os.path.dirname(__file__), "..", "assets", "kit", f"toggle_{pos}.png"))
    R0 = 482.49; scale = P(wr) / R0
    n = int(round(src.size[0] * scale))
    spr = src.resize((n, n), Image.LANCZOS)
    a = spr.getchannel("A")
    sh = Image.new("RGBA", spr.size, (0, 0, 0, 0))
    sh.putalpha(a.point(lambda v: v * 0.75).filter(ImageFilter.GaussianBlur(P(wr) * 0.16)))
    off = P(wr * 0.18)
    canvas.alpha_composite(sh, (P(cx) - n // 2 + off, P(cy) - n // 2 + off))
    cs = Image.new("RGBA", spr.size, (0, 0, 0, 0)); cs.putalpha(a.point(lambda v: v * 0.6).filter(ImageFilter.GaussianBlur(2)))
    canvas.alpha_composite(cs, (P(cx) - n // 2 + 2, P(cy) - n // 2 + 2))
    canvas.alpha_composite(spr, (P(cx) - n // 2, P(cy) - n // 2))

def slope_toggle(canvas, d, cx, cy, left=True):
    """Mini inverseur a levier horizontal (12 / 48 dB/oct)."""
    # ecrou
    hexp = [(cx + 13 * math.cos(math.radians(30 + 60 * k)), cy + 13 * math.sin(math.radians(30 + 60 * k))) for k in range(6)]
    d.polygon([(P(a), P(b)) for a, b in hexp], fill=(120, 118, 112))
    d.polygon([(P(a - 1), P(b - 1)) for a, b in hexp], outline=(200, 198, 190))
    d.ellipse([P(cx - 8), P(cy - 8), P(cx + 8), P(cy + 8)], fill=(70, 68, 64), outline=(30, 30, 30))
    # levier vers la gauche
    sgn = -1 if left else 1
    tipx = cx + sgn * 26
    for k, colr in enumerate([(40, 40, 40), (170, 168, 160), (225, 223, 215)]):
        wdt = 6 - k * 2
        d.line([(P(cx), P(cy + 2 - k)), (P(tipx), P(cy + 1 - k))], fill=colr, width=P(wdt + 1))
    d.ellipse([P(tipx - 5), P(cy - 6), P(tipx + 5), P(cy + 4)], fill=(205, 203, 196), outline=(60, 60, 58))
    d.ellipse([P(tipx - 3), P(cy - 5), P(tipx + 0), P(cy - 2)], fill=(250, 250, 245))

# ---------------------------------------------------------------- composition
def main(out):
    bg = background()
    bg = blob_panel(bg, (445, 432, 840, 805), rise=30)
    bg = blob_panel(bg, (1262, 432, 1657, 805), rise=30, mirror=True)
    cv = bg.convert("RGBA")
    d = ImageDraw.Draw(cv)

    # ----- RIG IN
    for t, y in (("RIG", 247), ("IN", 296)):
        text_c(d, 102, y, t, F("Poppins-Bold.ttf", 56), WHITE)
    fader(cv, d, 278, 140, 785, 462, -1)
    for name, ky in (("PICK", 500), ("TIGHTNESS", 705)):
        text_c(d, 102, ky - 102, name, F("Poppins-SemiBold.ttf", 21) if False else F("Poppins-Medium.ttf", 21), WHITE)
        ticks(d, 102, ky, 44, 56, n=7, start=-120, end=120, col=(215, 215, 210), w=1.5)
        text_c(d, 102, ky - 73, "0", F("Poppins-Medium.ttf", 16), AMBER)
        text_c(d, 41, ky + 47, "-6", F("Poppins-Medium.ttf", 16), AMBER)
        text_c(d, 164, ky + 47, "6", F("Poppins-Medium.ttf", 16), AMBER)
        pointer_knob(cv, 102, ky, 36, 0)

    # ----- RIG OUT
    for t, y in (("RIG", 248), ("OUT", 297)):
        text_c(d, 1997, y, t, F("Poppins-Bold.ttf", 56), WHITE)
    fader(cv, d, 1823, 140, 785, 462, 1)
    text_c(d, 1997, 406, "SOFT CLIP", F("Poppins-Medium.ttf", 21), WHITE)
    for i, (lab, yy) in enumerate((("OFF", 480), ("CLEAN", 563), ("TAPE A", 643), ("TAPE B", 727))):
        arc_text(cv, 1997, yy, 36, lab, F("Poppins-Medium.ttf", 14), WHITE, center_deg=0, bottom=False)
        round_button(cv, d, 1997, yy, 15, lit=(i == 1))

    # ----- CHARACTER : rangee du haut
    tops = [("SUB", 553, 312, 92, "EXCITER - LOW", 0.0),
            ("DEPTH", 762, 236, 55, "LOW MIDS", 0.0),
            ("FOCUS", 953, 232, 55, "MIDS", 0.0),
            ("EDGE", 1146, 232, 55, "HIGH MIDS", 0.0),
            ("SPARKLE", 1338, 240, 55, "TREBLE", 0.0),
            ("AIR", 1553, 306, 92, "EXCITER - HIGH", 0.0)]
    for name, x, y, r, sub, ang in tops:
        r0, r1 = r + 9, r + 19
        ticks(d, x, y, r0, r1, n=41 if r > 70 else 31, major=(0, 20 if r > 70 else 15, 40 if r > 70 else 30), rmaj=5)
        text_c(d, x, y - r - 43, "0", F("Poppins-Medium.ttf", 17), AMBER)
        text_c(d, x, y - r - 76, name, F("Poppins-SemiBold.ttf", 24) if False else F("Poppins-Medium.ttf", 24), WHITE)
        arc_text(cv, x, y, r1 + 12, sub, F("Poppins-Medium.ttf", 16 if r < 70 else 17), AMBER)
        place_knob(cv, x, y, r, ang)

    # titre CHARACTER + filets
    text_c(d, 1050, 350, "C H A R A C T E R", F("Poppins-Medium.ttf", 25), WHITE)
    d.line([(P(700), P(374)), (P(905), P(352))], fill=(110, 110, 106), width=P(1.6))
    d.line([(P(1190), P(352)), (P(1400), P(374))], fill=(110, 110, 106), width=P(1.6))

    # grand potard CHARACTER
    cx, cy, cr = 1053, 600, 165
    ticks(d, cx, cy, cr + 10, cr + 24, n=81, major=(0, 40, 80), rmaj=8)
    arc_text(cv, cx, cy, cr + 47, "NEUTRAL", F("Poppins-Medium.ttf", 17), AMBER, center_deg=0, bottom=False)
    arc_text(cv, cx, cy, cr + 44, "VINTAGE", F("Poppins-Medium.ttf", 17), AMBER, center_deg=-152, bottom=True)
    arc_text(cv, cx, cy, cr + 44, "MODERN", F("Poppins-Medium.ttf", 17), AMBER, center_deg=150, bottom=True)
    place_knob(cv, cx, cy, cr, 10)

    # ----- LOW CUT
    text_c(d, 705, 482, "LOW CUT", F("Poppins-Medium.ttf", 24), WHITE)
    text_c(d, 534, 526, "SLOPE", F("Poppins-Medium.ttf", 18), WHITE)
    text_c(d, 534, 556, "12", F("Poppins-Medium.ttf", 19), AMBER)
    text_c(d, 534, 662, "48", F("Poppins-Medium.ttf", 19), GREY)
    text_c(d, 534, 687, "dB/oct", F("Poppins-Medium.ttf", 18), WHITE)
    photo_toggle(cv, 534, 614, 22, "haut")
    ticks(d, 700, 610, 60, 72, n=31, major=(0, 15, 30), rmaj=4)
    text_c(d, 700, 523, "80", F("Poppins-Medium.ttf", 17), AMBER)
    text_c(d, 633, 682, "10", F("Poppins-Medium.ttf", 17), AMBER)
    text_c(d, 772, 682, "500", F("Poppins-Medium.ttf", 17), AMBER)
    text_c(d, 700, 694, "Hz", F("Poppins-Medium.ttf", 17), GREY)
    place_knob(cv, 700, 610, 50, -135)
    lcd(cv, d, (487, 709, 621, 755), "10Hz")
    d.line([(P(636), P(733)), (P(692), P(733))], fill=(205, 205, 200), width=P(2))
    d.arc([P(684), P(706), P(706), P(734)], 0, 90, fill=(205, 205, 200), width=P(2))

    # ----- HIGH CUT
    text_c(d, 1397, 482, "HIGH CUT", F("Poppins-Medium.ttf", 24), WHITE)
    text_c(d, 1566, 526, "SLOPE", F("Poppins-Medium.ttf", 18), WHITE)
    text_c(d, 1566, 556, "12", F("Poppins-Medium.ttf", 19), AMBER)
    text_c(d, 1566, 662, "48", F("Poppins-Medium.ttf", 19), GREY)
    text_c(d, 1566, 687, "dB/oct", F("Poppins-Medium.ttf", 18), WHITE)
    photo_toggle(cv, 1566, 614, 22, "haut")
    ticks(d, 1397, 610, 60, 72, n=31, major=(0, 15, 30), rmaj=4)
    text_c(d, 1397, 523, "10", F("Poppins-Medium.ttf", 17), AMBER)
    text_c(d, 1331, 682, "2", F("Poppins-Medium.ttf", 17), AMBER)
    text_c(d, 1465, 682, "20", F("Poppins-Medium.ttf", 17), AMBER)
    text_c(d, 1397, 694, "kHz", F("Poppins-Medium.ttf", 17), GREY)
    place_knob(cv, 1397, 610, 50, 135)
    lcd(cv, d, (1479, 709, 1613, 755), "20.0kHz")
    d.line([(P(1404), P(733)), (P(1464), P(733))], fill=(205, 205, 200), width=P(2))
    d.arc([P(1394), P(706), P(1416), P(734)], 90, 180, fill=(205, 205, 200), width=P(2))

    # ----- filet + bouton ON
    d.line([(P(455), P(858)), (P(985), P(858))], fill=(92, 92, 88), width=P(1.6))
    d.line([(P(1117), P(858)), (P(1645), P(858))], fill=(92, 92, 88), width=P(1.6))
    sh = Image.new("RGBA", cv.size, (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle([P(1022), P(845), P(1090), P(899)], radius=P(5), fill=(0, 0, 0, 170))
    cv.alpha_composite(sh.filter(ImageFilter.GaussianBlur(P(4))))
    d.rounded_rectangle([P(1016), P(839), P(1084), P(893)], radius=P(5), fill=(30, 30, 29))
    for k in range(10):  # degrade de la touche (lumiere haut gauche)
        d.rounded_rectangle([P(1018 + k * 0.3), P(841 + k * 0.3), P(1082), P(891)], radius=P(4), outline=(58 - k * 2, 58 - k * 2, 56 - k * 2), width=P(0.5))
    d.line([(P(1019), P(841)), (P(1081), P(841))], fill=(95, 95, 92), width=P(1))
    glow(cv, 1050, 850, 10, AMBER, 0.55)
    d.rounded_rectangle([P(1034), P(846), P(1068), P(853)], radius=P(3), fill=(250, 178, 50))
    d.line([(P(1037), P(847)), (P(1065), P(847))], fill=(255, 226, 150), width=P(1))
    text_c(d, 1050, 874, "ON", F("Poppins-Medium.ttf", 17), (200, 200, 196))

    # ----- barre du bas (presets / ligne d'etat)
    d.rounded_rectangle([P(430), P(965), P(1672), P(1030)], radius=P(6), fill=(42, 42, 41))
    d.line([(P(432), P(966)), (P(1670), P(966))], fill=(70, 70, 68), width=P(1))
    d.rectangle([P(430), P(965), P(493), P(1030)], fill=(52, 52, 50))
    # icone marche
    d.arc([P(450), P(985), P(474), P(1009)], -60, 240, fill=AMBER, width=P(2.6))
    d.line([(P(462), P(981)), (P(462), P(997))], fill=AMBER, width=P(2.6))
    d.text((P(515), P(997)), "MIXFORM", font=F("Poppins-Medium.ttf", 21), fill=(210, 210, 206), anchor="lm")
    d.rounded_rectangle([P(1152), P(972), P(1535), P(1022)], radius=P(4), fill=(14, 14, 14))
    d.polygon([(P(1165), P(1004)), (P(1185), P(1004)), (P(1175), P(990))], fill=AMBER)
    d.polygon([(P(1189), P(990)), (P(1209), P(990)), (P(1199), P(1004))], fill=AMBER)
    d.text((P(1220), P(998)), "(Custom)", font=F("Poppins-Regular.ttf", 21), fill=(210, 210, 206), anchor="lm")
    d.line([(P(1498), P(991)), (P(1510), P(1003)), (P(1522), P(991))], fill=AMBER, width=P(2.4))
    d.rectangle([P(1542), P(965), P(1606), P(1030)], fill=(52, 52, 50))
    d.rectangle([P(1607), P(965), P(1672), P(1030)], fill=(52, 52, 50))
    # icone sauvegarde
    d.rounded_rectangle([P(1562), P(986), P(1584), P(1008)], radius=P(2), outline=(205, 205, 200), width=P(2.2))
    d.rectangle([P(1567), P(986), P(1578), P(993)], fill=(205, 205, 200))
    d.line([(P(1581), P(1004)), (P(1589), P(1004))], fill=(205, 205, 200), width=P(2))
    d.line([(P(1585), P(1000)), (P(1585), P(1008))], fill=(205, 205, 200), width=P(2))
    # icone reglages (engrenage)
    gx, gy = 1640, 997
    for k in range(8):
        a = math.radians(k * 45)
        d.line([(P(gx + 7 * math.cos(a)), P(gy + 7 * math.sin(a))), (P(gx + 12 * math.cos(a)), P(gy + 12 * math.sin(a)))], fill=(205, 205, 200), width=P(4))
    d.ellipse([P(gx - 9), P(gy - 9), P(gx + 9), P(gy + 9)], fill=(205, 205, 200))
    d.ellipse([P(gx - 4), P(gy - 4), P(gx + 4), P(gy + 4)], fill=(52, 52, 50))

    # ----- logo NINE HANDS | DSP (aperçu : rendu a part, voir logo.png)
    try:
        logo = Image.open(sys.argv[2]).convert("RGBA")
        lw = P(260); lh = int(logo.size[1] * lw / logo.size[0])
        logo = logo.resize((lw, lh), Image.LANCZOS)
        a = np.asarray(logo).astype(np.float32); a[..., 3] *= 0.85
        cv.alpha_composite(Image.fromarray(a.astype(np.uint8)), (P(195) - lw // 2, P(1000) - lh // 2))
    except Exception as e:
        print("logo:", e)

    out_img = cv.convert("RGB").resize((W, H), Image.LANCZOS)
    out_img.save(out)

if __name__ == "__main__":
    main(sys.argv[1])
