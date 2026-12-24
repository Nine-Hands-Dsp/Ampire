#!/usr/bin/env python3
"""Ampire (NINE HANDS | DSP) : images de la facade v036, a partir du dossier de maquette Ampire_UI_v036.
Usage : python3 tools/design_v036.py <dossier Ampire_UI_v036> <dossier assets>
Le fond ne porte AUCUNE inscription (sauf les logos) : titres, chiffres, boutons, vu-metres et ecran sont dessines par le
plugin en vectoriel, cales sur les pixels de l'ecran, donc nets a toutes les tailles."""
import base64, io, re, sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
SRC, OUT = sys.argv[1], sys.argv[2]
SCREEN = '--ecran' in sys.argv            # reflet aussi sur l'ecran principal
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

# --- plastique transparent pose sur les fenetres, biseau compris (la facade n'en a pas) : le reflet part du coin en haut a
#     gauche, sans zone sombre avant lui, et s'eteint en biais (meme angle partout) ; une fine bande le suit.
def plastic(x0, y0, x1, y1, rad, wide, gap, thin, soft, gain, second=0.42):
    k = 4; m = Image.new('L', ((x1 - x0) * k, (y1 - y0) * k), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, m.width - 1, m.height - 1), rad * k, fill=255)
    m = np.asarray(m.resize((x1 - x0, y1 - y0), Image.LANCZOS)).astype(np.float32) / 255
    yy, xx = np.mgrid[0:y1 - y0, 0:x1 - x0].astype(np.float32) + 0.5
    s = yy + 1.42 * xx                                                        # distance en biais depuis le coin
    edge = lambda c, q: 1.0 / (1.0 + np.exp(np.clip((s - c) / q, -40, 40)))
    a = edge(wide, soft) * np.clip(1.0 - 0.30 * s / wide, 0, 1) + second * (edge(wide + gap + thin, soft) - edge(wide + gap, soft)) + 0.05
    a = (np.clip(a, 0, 1) * gain * m)[..., None]
    p = F[y0:y1, x0:x1]
    noise = np.random.default_rng(7).uniform(-0.5, 0.5, p.shape[:2] + (1,)) * (m[..., None] > 0)     # grain gris : pas de paliers
    F[y0:y1, x0:x1] = p + (np.array([222, 230, 240], np.float32) - p) * a + noise
for x in (258, 3183): plastic(x, 180, x + 159, 630, 14, 232, 22, 40, 5.0, 0.0775)
if SCREEN: plastic(540, 180, 3060, 630, 14, 1050, 0, 0, 1050 * 0.20, 0.0775, 0.0)      # une seule nappe, sans palier ; rugosite 0,20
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
