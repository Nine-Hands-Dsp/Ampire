#!/usr/bin/env python3
"""Images du panneau MixForm d'Ampire (design du MixForm autonome valide le 27 nov. 2026, repris le 6 dec. 2026) :
- assets/mixform/panel_bg.jpg : facade du panneau (1414 x 522 de la maquette, en 2x), sans textes ni commandes
  (textes, graduations : vectoriel dans MixFormView.h ; commandes : composants)
- assets/mixform/mf_knob_*.png : calques des potards d'Ampire pour nh::Knob (potard = 800 / 1120 de l'image)
Repere : visuel MixForm (2108 x 1054), recadre en y sur [Y0, Y1] et mis a l'echelle K dans le cadre (40,36)-(1454,558)."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import mf_preview_lib as M
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, "assets", "mixform")
Y0, Y1 = 72.0, 913.0
PW, PH = 1414.0, 522.0
K = PH / (Y1 - Y0)                     # 0,6207
OX = (PW - 2108.0 * K) / 2.0           # marge laterale dans le panneau (repere maquette, depuis x = 40)

def background(S=3, out_scale=2):
    M.S = S
    bg = M.background()
    bg = M.blob_panel(bg, (445, 452, 840, 825), rise=30)
    bg = M.blob_panel(bg, (1262, 452, 1657, 825), rise=30, mirror=True)
    cv = bg.convert("RGBA"); d = ImageDraw.Draw(cv); P = M.P
    for x, top, bot in ((278, 140, 785), (1823, 140, 785)):
        d.rounded_rectangle([P(x - 6), P(top), P(x + 6), P(bot)], radius=P(6), fill=(14, 14, 14))
        d.line([(P(x + 6), P(top + 6)), (P(x + 6), P(bot - 6))], fill=(60, 60, 58), width=P(1))
    for yy in (480, 563, 643, 727):
        d.ellipse([P(1977), P(yy - 20), P(2017), P(yy + 20)], fill=(10, 10, 10))
        d.ellipse([P(1977), P(yy - 20), P(2017), P(yy + 20)], outline=(62, 62, 60), width=P(1))
    for x0, y0, x1, y1 in ((487, 729, 621, 775), (1479, 729, 1613, 775)):
        d.rounded_rectangle([P(x0 - 2), P(y0 - 2), P(x1 + 2), P(y1 + 2)], radius=P(4), fill=(48, 48, 46))
        d.rounded_rectangle([P(x0), P(y0), P(x1), P(y1)], radius=P(3), fill=(6, 6, 6))
        d.line([(P(x0 + 3), P(y1)), (P(x1 - 3), P(y1))], fill=(70, 70, 68), width=P(1))
    sh = Image.new("RGBA", cv.size, (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle([P(1022), P(845), P(1090), P(899)], radius=P(5), fill=(0, 0, 0, 170))
    cv.alpha_composite(sh.filter(ImageFilter.GaussianBlur(P(4))))
    ref = cv.convert("RGB").crop((0, int(Y0 * S), 2108 * S, int(Y1 * S)))
    cw = int(round(2108 * K * out_scale)); ch = int(round(PH * out_scale))
    content = ref.resize((cw, ch), Image.LANCZOS)
    W = int(round(PW * out_scale)); m = (W - cw) // 2
    out = Image.new("RGB", (W, ch))
    out.paste(content, (m, 0))
    # marges : prolongement des panneaux lateraux en miroir (le grain continue, aucune bande)
    out.paste(content.crop((0, 0, m, ch)).transpose(Image.FLIP_LEFT_RIGHT), (0, 0))
    r = W - m - cw
    out.paste(content.crop((cw - r, 0, cw, ch)).transpose(Image.FLIP_LEFT_RIGHT), (m + cw, 0))
    out.save(os.path.join(OUT, "mf_panel_bg.jpg"), quality=93, subsampling=0)
    print("mf_panel_bg.jpg", out.size, "K=%.4f OX=%.2f" % (K, OX))

def knob_layers():
    """Potards d'Ampire (6 dec. 2026 : MixForm reprend les potards d'Ampire) : sources 800 px de assets/design/v005,
    potard de 800 px dans une image de 1120 px (place pour l'ombre). Memes ombres que la facade d'Ampire (design_v005.py) :
    ombre portee decalee de 13 et floue de 13 (x 0,80), occlusion decalee de 3 et floue de 4,5 (x 0,85), unites du potard de 280.
    - mf_knob_shadow : ombre portee seule, centree (decalage a 45 deg ajoute par le code) ; tourne
    - mf_knob_base   : occlusion + centre fixe (alu brosse en cone, lumiere en haut a gauche) ; fixe
    - mf_knob_crown  : couronne crantee ; tourne (flou de mouvement)
    - mf_knob_highlight : reflet fixe
    - mf_knob_marker : repere ; tourne, dessine par-dessus le reflet (comme dans Ampire)"""
    import scipy.ndimage as nd
    V5 = os.path.join(ROOT, "assets", "design", "v005")
    ld = lambda n: Image.open(os.path.join(V5, n)).convert("RGBA")
    cen, cou, ref, ind = ld("knob_center_fixed.png"), ld("knob_crown_rotating.png"), ld("knob_reflect_static.png"), ld("knob_indicator.png")
    N, KP = 1120, 800
    u = KP / 280.0                            # px par unite du potard d'Ampire
    def pad(im):
        o = Image.new("RGBA", (N, N), (0, 0, 0, 0)); o.alpha_composite(im, ((N - KP) // 2, (N - KP) // 2)); return o
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    kmask = np.clip(KP / 2 + 0.5 - np.hypot(xx - N / 2 + 0.5, yy - N / 2 + 0.5), 0, 1)
    def black(alpha):
        o = np.zeros((N, N, 4), np.uint8); o[..., 3] = (np.clip(alpha, 0, 1) * 255 + 0.5).astype(np.uint8)
        return Image.fromarray(o, "RGBA")
    black(nd.gaussian_filter(kmask, 13 * u) * 0.80).save(os.path.join(OUT, "mf_knob_shadow.png"), optimize=True)
    ao = nd.gaussian_filter(nd.shift(kmask, (3 * u, 3 * u), order=1), 4.5 * u) * 0.85
    base = black(ao); base.alpha_composite(pad(cen))
    base.save(os.path.join(OUT, "mf_knob_base.png"), optimize=True)
    pad(cou).save(os.path.join(OUT, "mf_knob_crown.png"), optimize=True)
    pad(ref).save(os.path.join(OUT, "mf_knob_highlight.png"), optimize=True)
    pad(ind).save(os.path.join(OUT, "mf_knob_marker.png"), optimize=True)
    old = os.path.join(OUT, "mf_knob_cap.png")
    if os.path.exists(old): os.remove(old)
    print("knob layers (Ampire)", N, "shadow offset", round(13 * u / N, 4))

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    background()
    knob_layers()
