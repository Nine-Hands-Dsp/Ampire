#!/usr/bin/env python3
"""Ampire (NINE HANDS | DSP) : images de la facade v036, a partir du dossier de maquette Ampire_UI_v036.
Usage : python3 tools/design_v036.py <dossier Ampire_UI_v036> <dossier assets>
Le fond ne porte AUCUNE inscription (sauf les logos) : titres, chiffres, boutons, vu-metres et ecran sont dessines par le
plugin en vectoriel, cales sur les pixels de l'ecran, donc nets a toutes les tailles."""
import base64, io, re, sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
SRC, OUT = sys.argv[1], sys.argv[2]
op = lambda n: Image.open(os.path.join(SRC, n))
fond = op('assets/fond_sans_textes_potards_3600x1440.png').convert('RGB')
paint = op('mockups/textures/peinture_noire_3600x1440.png').convert('RGB')
F = np.asarray(fond).astype(np.float32)

# --- boutons : effaces du fond (ils sont dessines par le plugin). La peinture est reprise juste a cote (memes lignes).
def heal(x0, y0, x1, y1, dy):
    src = F[y0 + dy:y1 + dy, x0:x1].copy(); dst = F[y0:y1, x0:x1]
    fix = F[y0 - 10:y0, x0:x1].mean((0, 1)) - F[y0 + dy - 10:y0 + dy, x0:x1].mean((0, 1))
    w, h = x1 - x0, y1 - y0
    r = np.minimum(np.arange(w), np.arange(w)[::-1]) / 14; q = np.minimum(np.arange(h), np.arange(h)[::-1]) / 14
    m = np.clip(np.minimum.outer(q, r), 0, 1)[..., None]
    F[y0:y1, x0:x1] = dst * (1 - m) + (src + fix) * m
heal(225, 940, 450, 1185, -256); heal(3150, 940, 3375, 1185, -256)

# --- vu-metres : fenetre videe (noms, chiffres, traits et LEDs eteintes) ; le verre est d'un noir uni
for x0, x1 in ((272, 403), (3197, 3328)):
    for y in range(196, 612):
        row = F[y, x0 - 1 if x0 < 1800 else x1 + 1]
        F[y, x0:x1] = np.median(F[y, [x0, x0 + 1, x1 - 2, x1 - 1]], axis=0)

# --- reflet de la vitre de l'ecran : source douce en haut a gauche (45 degres), rugosite 0,20 : la lumiere part du coin,
#     s'etale en biais et s'eteint vers la droite ; bords d'autant plus flous qu'on s'eloigne du coin
X0, Y0, W, H = 552, 192, 2496, 426
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
s = xx + yy * 0.62                                     # position le long de la diagonale (bandes inclinees comme la vitre des vu-metres)
def edge(c, soft): return 1.0 / (1.0 + np.exp((s - c) / soft))
rough = 0.20
band = 0.62 * edge(560, 560 * rough * 0.34) + 0.20 * (edge(900, 900 * rough * 0.30) - edge(700, 700 * rough * 0.30)) + 0.18 * edge(1500, 1500 * rough)
d = np.hypot(xx, yy * 1.5)
fall = 0.40 + 0.60 * np.exp(-d / 420.0)
a = np.clip(band * fall, 0, 1) * 0.23
rng = np.random.default_rng(7); a = a[..., None]
light = np.array([222, 230, 240], np.float32)
scr = F[Y0:Y0 + H, X0:X0 + W]
F[Y0:Y0 + H, X0:X0 + W] = scr + (light - scr) * a + rng.uniform(-0.5, 0.5, scr.shape)      # grain : pas de paliers visibles

# --- vitre des vu-metres (fichier de la maquette)
v = op('masques/reflet_vitre_vu_159x450.png').convert('RGBA').resize((159, 450), Image.LANCZOS)
va = np.asarray(v).astype(np.float32)
for x in (258, 3183):
    p = F[180:630, x:x + 159]; al = va[..., 3:4] / 255
    F[180:630, x:x + 159] = p * (1 - al) + va[..., :3] * al
Image.fromarray(np.clip(F + 0.5, 0, 255).astype(np.uint8)).save(os.path.join(OUT, 'bg.png'))

# --- bouton sans texte (dans la maquette) : ombre + capuchon
svg = open(os.path.join(SRC, 'mockups/Ampire_Mockup_v036.svg')).read()
def embedded(i):
    m = re.search(r'<image[^>]*id="' + i + r'"[^>]*?(?:xlink:)?href="data:image/png;base64,([^"]+)"', svg); return Image.open(io.BytesIO(base64.b64decode(m.group(1)))).convert('RGBA')
b = embedded('bouton_noir'); o = embedded('bouton_ombre')
b.save(os.path.join(OUT, 'button.png')); o.save(os.path.join(OUT, 'button_shadow.png'))

# --- potard : calques fournis (couronne + centre = piece qui tourne ; reflet fixe ; repere)
c = op('assets/knobs/calques/0_couronne.png').convert('RGBA'); c.alpha_composite(op('assets/knobs/calques/1_centre.png').convert('RGBA'))
c.save(os.path.join(OUT, 'knob_body.png'))
op('assets/knobs/calques/2_reflet.png').save(os.path.join(OUT, 'knob_shine.png')); op('assets/knobs/calques/3_indicateur.png').save(os.path.join(OUT, 'knob_mark.png'))
