#!/usr/bin/env python3
"""Genere les images du plugin MixForm a partir du visuel valide (make_preview.py).
- assets/background.jpg : facade sans commandes ni textes (textes et graduations = vectoriel dans l'editeur)
- assets/knob_*.png     : calques nh::Knob (shadow / cap / marker / highlight), 1024 px
- assets/fin_*.png      : aileron des petits potards PICK / TIGHTNESS (marker + shadow)
- assets/fader_cap.png, on_off.png, on_on.png, clip_off.png, clip_on.png
Repere du plugin : 1054 x 527 unites = visuel de reference (2108 x 1054) / 2."""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
sys.path.insert(0, os.path.dirname(__file__))
import mf_preview_lib as M

ROOT = os.path.join(os.path.dirname(__file__), "..")
A = os.path.join(ROOT, "assets")
L = np.array([-1.0, -1.0, 1.25]); L /= np.linalg.norm(L)

def save(img, name):
    img.save(os.path.join(A, name)); print("  ", name, img.size)

# ---------------------------------------------------------------- fond
def make_background(out_scale=1.5, S=3):
    M.S = S
    bg = M.background()
    bg = M.blob_panel(bg, (445, 432, 840, 805), rise=30)
    bg = M.blob_panel(bg, (1262, 432, 1657, 805), rise=30, mirror=True)
    cv = bg.convert("RGBA"); d = ImageDraw.Draw(cv); P = M.P
    # gorges des faders
    for x, top, bot in ((278, 140, 785), (1823, 140, 785)):
        d.rounded_rectangle([P(x - 6), P(top), P(x + 6), P(bot)], radius=P(6), fill=(14, 14, 14))
        d.line([(P(x + 6), P(top + 6)), (P(x + 6), P(bot - 6))], fill=(60, 60, 58), width=P(1))
    # jupes des petits potards (fixes, rondes : l'eclairage ne tourne pas)
    for ky in (500, 705):
        M.place_knob(cv, 102, ky, 36 * 0.92, 0, kind="plain")
    # puits des boutons SOFT CLIP
    for yy in (480, 563, 643, 727):
        d.ellipse([P(1997 - 20), P(yy - 20), P(1997 + 20), P(yy + 20)], fill=(10, 10, 10))
        d.ellipse([P(1997 - 20), P(yy - 20), P(1997 + 20), P(yy + 20)], outline=(62, 62, 60), width=P(1))
    # cadres des afficheurs
    for x0, y0, x1, y1 in ((487, 709, 621, 755), (1479, 709, 1613, 755)):
        d.rounded_rectangle([P(x0 - 2), P(y0 - 2), P(x1 + 2), P(y1 + 2)], radius=P(4), fill=(48, 48, 46))
        d.rounded_rectangle([P(x0), P(y0), P(x1), P(y1)], radius=P(3), fill=(6, 6, 6))
        d.line([(P(x0 + 3), P(y1)), (P(x1 - 3), P(y1))], fill=(70, 70, 68), width=P(1))
    # logement du bouton ON (ombre)
    sh = Image.new("RGBA", cv.size, (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle([P(1022), P(845), P(1090), P(899)], radius=P(5), fill=(0, 0, 0, 170))
    cv.alpha_composite(sh.filter(ImageFilter.GaussianBlur(P(4))))
    # barre du bas
    d.rounded_rectangle([P(430), P(965), P(1672), P(1030)], radius=P(6), fill=(42, 42, 41))
    d.line([(P(432), P(966)), (P(1670), P(966))], fill=(70, 70, 68), width=P(1))
    d.rectangle([P(430), P(965), P(493), P(1030)], fill=(52, 52, 50))
    d.rounded_rectangle([P(1152), P(972), P(1535), P(1022)], radius=P(4), fill=(14, 14, 14))
    d.rectangle([P(1542), P(965), P(1606), P(1030)], fill=(52, 52, 50))
    d.rectangle([P(1607), P(965), P(1672), P(1030)], fill=(52, 52, 50))
    out = cv.convert("RGB").resize((int(M.W * out_scale), int(M.H * out_scale)), Image.LANCZOS)
    out.save(os.path.join(A, "background.jpg"), quality=93, subsampling=0)
    print("   background.jpg", out.size)

# ---------------------------------------------------------------- potard noir en calques
def knob_layers(N=1024, ss=2):
    """Potard noir satine : cap (symetrique) + marker + highlight (eclairage fixe) + shadow.
    Rayon du potard = N / 2.5 (le composant fait 2,5 x le rayon : place pour l'ombre)."""
    n = N * ss
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    c = (n - 1) / 2; R = n / 2.5
    dx, dy = (x - c) / R, (y - c) / R
    r = np.hypot(dx, dy); th = np.arctan2(dy, dx)
    edge = np.clip((1.0 - r) / 0.14, 0, 1)
    hgt = np.where(r < 1.0, np.sin(edge * math.pi / 2) * 0.14, 0)
    hgt = np.where(r < 0.86, 0.14 + np.clip((0.86 - r) / 0.06, 0, 1) * 0.03, hgt)
    gy, gx = np.gradient(hgt)
    nx, ny = -gx * R, -gy * R
    nn = np.sqrt(nx ** 2 + ny ** 2 + 1); nx, ny, nz = nx / nn, ny / nn, 1 / nn
    ndl = np.clip(nx * L[0] + ny * L[1] + nz * L[2], 0, 1)
    rng = np.random.default_rng(3)
    rings = np.convolve(rng.normal(0, 1, 8192).astype(np.float32), np.ones(3) / 3, "same")
    ring_tex = rings[np.clip((r * 2800).astype(int), 0, 8191)] * 0.012
    top = r < 0.80
    # cap symetrique (eclairage vertical seulement) -> peut tourner sans tricher
    U = 0.055 + 0.10 * nz * L[2] + np.where(top, ring_tex + 0.02, 0)
    # rendu complet (lumiere haut gauche a 45 deg)
    hx, hy, hz = L[0], L[1], L[2] + 1; hn = math.sqrt(hx * hx + hy * hy + hz * hz)
    ndh = np.clip((nx * hx + ny * hy + nz * hz) / hn, 0, 1)
    ang = th - math.radians(-135)
    aniso = np.abs(np.cos(ang)) ** 14 * 0.16 * (0.35 + 0.65 * r)
    rim = np.exp(-((r - 0.80) / 0.012) ** 2) * (0.5 + 0.5 * np.cos(ang)) * 0.35
    T = 0.055 + 0.10 * ndl + 0.55 * ndh ** 60 + np.where(top, aniso + ring_tex + 0.02, 0) + rim
    T = np.clip(T, 0, 1); U = np.clip(U, 0, 1)
    alpha = np.clip((1.0 - r) * R / 1.2, 0, 1)
    def rgba(v, a):
        return Image.fromarray(np.dstack([np.clip(np.stack([v, v, v * 1.02], -1), 0, 1) * 255, np.clip(a, 0, 1) * 255]).astype(np.uint8), "RGBA").resize((N, N), Image.LANCZOS)
    cap = rgba(U, alpha)
    # highlight : blanc ou noir avec alpha tel que (1-a)U + a*c = T
    up = T >= U
    a_hi = np.where(up, (T - U) / np.maximum(1 - U, 1e-3), (U - T) / np.maximum(U, 1e-3))
    cval = np.where(up, 1.0, 0.0)
    hi = rgba(cval, a_hi * alpha)
    # index blanc vers le haut (t le long de l'axe -y)
    t = -dy; perp = np.abs(dx)
    soft = np.clip((0.028 - perp) / 0.012, 0, 1) * ((t > 0.10) & (t < 0.74))
    mk = rgba(np.full_like(U, 0.88), soft)
    # ombre centree
    sh = Image.new("L", (N, N), 0)
    rr = N / 2.5 * 0.98
    ImageDraw.Draw(sh).ellipse([N / 2 - rr, N / 2 - rr, N / 2 + rr, N / 2 + rr], fill=205)
    sh = sh.filter(ImageFilter.GaussianBlur(N / 2.5 * 0.12))
    shadow = Image.new("RGBA", (N, N), (0, 0, 0, 0)); shadow.putalpha(sh)
    return cap, mk, hi, shadow

def fin_layers(N=512, ss=3):
    """Aileron de PICK / TIGHTNESS pointe vers le haut ; composant = 2,6 x rayon."""
    n = N * ss
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    c = (n - 1) / 2; R = n / 2.6
    px, py = (x - c) / R, (y - c) / R
    t = -py; s = px
    half = 0.19 * (1 - 0.35 * np.clip(t, 0, 1)) + 0.02
    m = ((t > -0.62) & (t < 1.08) & (np.abs(s) < half)) | (np.hypot(t - 1.0, s) < 0.17) | (np.hypot(t + 0.55, s) < 0.24)
    gx = -2 * s / half ** 2
    nx, ny = gx * 0.7, 0 * gx
    nn = np.sqrt(nx ** 2 + ny ** 2 + 1)
    ndl = np.clip((nx * L[0] + ny * L[1] + L[2]) / nn, 0, 1)
    v = 0.05 + 0.16 * ndl + 0.5 * ndl ** 40
    v = np.where((np.abs(s) < 0.035) & (t > 0.15) & (t < 1.02), 0.88, v)
    a = m.astype(np.float32)
    img = Image.fromarray(np.dstack([np.clip(np.stack([v, v, v * 1.02], -1), 0, 1) * 255, a * 255]).astype(np.uint8), "RGBA").resize((N, N), Image.LANCZOS)
    sh = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    sh.putalpha(img.getchannel("A").point(lambda q: q * 0.7).filter(ImageFilter.GaussianBlur(N * 0.012)))
    return img, sh

def fader_cap(scale):
    M.S = scale
    cw, chh = 104, 40
    ss = 3; P = M.P
    N0, N1 = P(cw) * ss, P(chh) * ss
    yy, xx = np.mgrid[0:N1, 0:N0].astype(np.float32)
    u = (xx / N0 - 0.5) * 2; v = (yy / N1 - 0.5) * 2
    hgt = 0.25 * (1 - np.abs(v) ** 6) - 0.10 * np.exp(-(v / 0.25) ** 2) + 0.05 * (1 - np.abs(u) ** 10)
    gy, gx = np.gradient(hgt)
    nx, ny = -gx * N0 / 6, -gy * N1 / 6
    nrm = np.sqrt(nx ** 2 + ny ** 2 + 1)
    Lf = np.array([-1, -1, 1.2]); Lf /= np.linalg.norm(Lf)
    ndl = np.clip((nx * Lf[0] + ny * Lf[1] + Lf[2]) / nrm, 0, 1)
    val = 0.06 + 0.22 * ndl + 0.6 * ndl ** 50
    val = np.where(np.abs(v) < 0.06, 0.85, val)
    rgb = np.clip(np.stack([val, val, val * 1.02], -1), 0, 1) * 255
    m = Image.new("L", (N0, N1), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, N0 - 1, N1 - 1], radius=P(6) * ss, fill=255)
    cap = Image.fromarray(np.dstack([rgb, np.asarray(m)]).astype(np.uint8), "RGBA").resize((P(cw), P(chh)), Image.LANCZOS)
    # sprite avec ombre : marge de 14 (ref) autour
    pad = P(14)
    out = Image.new("RGBA", (cap.size[0] + 2 * pad, cap.size[1] + 2 * pad), (0, 0, 0, 0))
    sh = Image.new("RGBA", cap.size, (0, 0, 0, 0)); sh.putalpha(cap.getchannel("A").point(lambda q: q * 0.8))
    tmp = Image.new("RGBA", out.size, (0, 0, 0, 0)); tmp.alpha_composite(sh, (pad + P(6), pad + P(7)))
    out.alpha_composite(tmp.filter(ImageFilter.GaussianBlur(P(5))))
    out.alpha_composite(cap, (pad, pad))
    return out

def on_button(lit, scale):
    """Touche ON (68 x 54 ref) avec sa barre LED ambre."""
    M.S = scale; P = M.P
    pad = P(16)
    W0, H0 = P(68) + 2 * pad, P(54) + 2 * pad
    img = Image.new("RGBA", (W0, H0), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    ox, oy = pad - P(1016), pad - P(839)
    def Q(x, y): return (P(x) + ox, P(y) + oy)
    d.rounded_rectangle([*Q(1016, 839), *Q(1084, 893)], radius=P(5), fill=(30, 30, 29))
    for k in range(10):
        c = 58 - k * 2
        d.rounded_rectangle([*Q(1018 + k * 0.3, 841 + k * 0.3), *Q(1082, 891)], radius=P(4), outline=(c, c, c - 2), width=max(1, P(0.5)))
    d.line([Q(1019, 841), Q(1081, 841)], fill=(95, 95, 92), width=max(1, P(1)))
    if lit:
        # source seule (le halo est dessine par l'editeur, dose par Glow)
        d.rounded_rectangle([*Q(1034, 846), *Q(1068, 853)], radius=P(3), fill=(250, 178, 50))
        d.line([Q(1037, 847), Q(1065, 847)], fill=(255, 226, 150), width=max(1, P(1)))
    else:
        d.rounded_rectangle([*Q(1034, 846), *Q(1068, 853)], radius=P(3), fill=(70, 52, 22))
        d.line([Q(1037, 847), Q(1065, 847)], fill=(96, 78, 48), width=max(1, P(1)))
    return img

def clip_lens(lit, scale):
    """Lentille SOFT CLIP (rayon 15 ref), sans halo (halo vectoriel, dose par Glow)."""
    M.S = scale; P = M.P
    r = 15; ss = 3; N = P(r * 2) * ss
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    c = (N - 1) / 2; rr = np.hypot(x - c, y - c) / (N / 2)
    dxn, dyn = (x - c) / (N / 2), (y - c) / (N / 2)
    nz = np.sqrt(np.clip(1 - rr ** 2 * 0.55, 0.05, 1))
    ndl = np.clip(dxn * 0.74 * L[0] + dyn * 0.74 * L[1] + nz * L[2], 0, 1)
    if lit:
        core = np.exp(-(rr / 0.55) ** 2)
        rgb = np.stack([0.55 + 0.45 * core, 0.33 + 0.55 * core, 0.05 + 0.5 * core ** 3], -1) * (0.65 + 0.4 * ndl[..., None])
    else:
        b = 0.04 + 0.12 * ndl; rgb = np.stack([b, b, b], -1)
    spec = np.exp(-(((dxn + 0.35) ** 2 + (dyn + 0.35) ** 2) / 0.03)) * 0.55
    rgb = rgb + spec[..., None]
    alpha = np.clip((1 - rr) * N / 4, 0, 1)
    return Image.fromarray(np.dstack([np.clip(rgb, 0, 1) * 255, alpha * 255]).astype(np.uint8), "RGBA").resize((P(r * 2), P(r * 2)), Image.LANCZOS)

def toggle_strip(N=300):
    """3 positions (haut, milieu, bas) empilees, carrees, centrees sur la rondelle, ombre a 45 deg incluse."""
    R0 = 482.49; scale = N / 1600.0; wr = R0 * scale
    frames = []
    for k in ("haut", "milieu", "bas"):
        src = Image.open(os.path.join(A, "kit", f"toggle_{k}.png")).resize((N, N), Image.LANCZOS)
        a = src.getchannel("A")
        out = Image.new("RGBA", (N, N), (0, 0, 0, 0))
        sh = Image.new("RGBA", (N, N), (0, 0, 0, 0))
        off = int(round(wr * 0.18))
        sh.paste(Image.new("RGBA", (N, N), (0, 0, 0, 255)), (off, off), a)
        sh.putalpha(sh.getchannel("A").point(lambda v: v * 0.75).filter(ImageFilter.GaussianBlur(wr * 0.16)))
        out.alpha_composite(sh)
        cs = Image.new("RGBA", (N, N), (0, 0, 0, 0)); cs.paste(Image.new("RGBA", (N, N), (0, 0, 0, 255)), (2, 2), a)
        cs.putalpha(cs.getchannel("A").point(lambda v: v * 0.55).filter(ImageFilter.GaussianBlur(1.5)))
        out.alpha_composite(cs)
        out.alpha_composite(src)
        frames.append(out)
    strip = Image.new("RGBA", (N, N * 3), (0, 0, 0, 0))
    for i, f in enumerate(frames): strip.paste(f, (0, i * N))
    return strip

def main():
    os.makedirs(A, exist_ok=True)
    make_background()
    cap, mk, hi, sh = knob_layers()
    save(cap, "knob_cap.png"); save(mk, "knob_marker.png"); save(hi, "knob_highlight.png"); save(sh, "knob_shadow.png")
    fin, fsh = fin_layers()
    save(fin, "fin_marker.png"); save(fsh, "fin_shadow.png")
    save(fader_cap(1.5), "fader_cap.png")
    save(on_button(False, 1.5), "on_off.png"); save(on_button(True, 1.5), "on_on.png")
    save(toggle_strip(), "toggle_strip.png")
    save(clip_lens(False, 1.5), "clip_off.png"); save(clip_lens(True, 1.5), "clip_on.png")

if __name__ == "__main__":
    main()
