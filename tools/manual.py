# AMPIRE (NINE HANDS | DSP) - notice PDF en francais, illustree avec le rendu reel du plugin.
# Usage : python3 tools/manual.py <dossier des captures> <fichier PDF de sortie>
#   captures attendues (AmpireTool render ... 2) : main.png (capture A2 chargee, BYPASS eteint), lib.png (bibliotheque
#   ouverte), stackon.png (STACK allume), poweroff.png (BYPASS allume), lite.png, mixon.png, ladder.png (conteneur a plusieurs sous-modeles),
#   menu.png (AmpireTool menu), t3k.png (onglet TONE3000, donnees fictives : render ... t), t3kconnect.png (ecran de connexion : render ... s).
import os, sys, subprocess, shutil
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, NextPageTemplate, Frame, Paragraph, Spacer, Image as RLImage,
                                Table, TableStyle, PageBreak, KeepTogether)
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHOTS, OUT = sys.argv[1], sys.argv[2]
VERSION = "1.5.0"
TMP = os.path.dirname(os.path.abspath(OUT))
MA = os.path.join(ROOT, "tools", "manual_assets")
for n, f in (("Pop", os.path.join(ROOT, "assets", "Poppins-Regular.ttf")), ("PopM", os.path.join(ROOT, "assets", "Poppins-Medium.ttf")),
             ("PopB", os.path.join(ROOT, "assets", "Poppins-Bold.ttf")), ("Title", os.path.join(MA, "fonts", "BarlowCondensed-ExtraBold.ttf"))):
    pdfmetrics.registerFont(TTFont(n, f))

ACC = colors.HexColor("#E8701A"); ACC_L = colors.HexColor("#FFB066")      # orange des LEDs des vu-metres
DARK = colors.HexColor("#1B1A19"); GREY = colors.HexColor("#6A6662"); LIGHT = colors.HexColor("#F6EEE6")
LOGO_PNG = os.path.join(TMP, "nine_hands_logo_blanc.png")
subprocess.run(["rsvg-convert", "-w", "1200", os.path.join(MA, "nine_hands_logo_blanc.svg"), "-o", LOGO_PNG], check=True)

# ---------------------------------------------------------------- images (repere de la facade : 3600 x 1440)
def shot(n):
    im = Image.open(os.path.join(SHOTS, n)).convert("RGB")
    # poignee de redimensionnement de la fenetre (coin bas-droit) : remplacee par le bord voisin du boitier
    g = int(im.width * 34 / 1494)
    im.paste(im.crop((im.width - 2 * g - 8, im.height - g, im.width - g - 8, im.height)), (im.width - g, im.height - g))
    im.paste(im.crop((im.width - g, im.height - 2 * g - 8, im.width, im.height - g - 8)), (im.width - g, im.height - 2 * g))
    return im
# Captures completes (main.png present) : tout est recalcule. Sinon (mise a jour d'un seul ecran) : les images deja
# fabriquees de tools/manual_assets sont reprises, et seuls les ecrans fournis (t3k, t3kconnect, mixform) sont lus.
FULL = os.path.exists(os.path.join(SHOTS, "main.png"))
if FULL:
    main = shot("main.png")
    k = main.width / 3600.0
    def crop_d(im, box): return im.crop(tuple(int(round(v * k)) for v in box))
    def save(im, n): p = os.path.join(TMP, n); im.save(p); return p

    # capture annotee
    marks = [(1, 1400, 290), (2, 2510, 540), (3, 3072, 276), (4, 3072, 490), (5, 337, 700), (6, 3263, 700)] + \
            [(7 + i, x, 1330) for i, x in enumerate([720, 1152, 1584, 2016, 2448, 2880])] + \
            [(13, 176, 996), (14, 176, 1118), (15, 3424, 996), (16, 3424, 1118)]
    ann = main.copy(); dr = ImageDraw.Draw(ann)
    fnt = ImageFont.truetype(os.path.join(ROOT, "assets", "Poppins-Bold.ttf"), 24)
    for n, x, y in marks:
        cx, cy, r = x * k, y * k, 19
        dr.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(255, 255, 255), outline=(232, 112, 26), width=4)
        dr.text((cx, cy + 1), str(n), font=fnt, fill=(27, 26, 25), anchor="mm")
    annotated = save(ann, "ampire_annotated.png")

    # bibliotheque (dossier d'exemple aux noms neutres) et onglet TONE3000
    lib = shot("lib.png")
    lib_img = save(lib, "ampire_library.png")
    t3k_img = save(shot("t3k.png"), "ampire_t3k.png")
    mf_img = save(shot("mixform.png"), "ampire_mixform.png")
    t3kc_img = save(shot("t3kconnect.png"), "ampire_t3k_connect.png")

    gap = 14
    def strip(parts, name):
        s = Image.new("RGB", (sum(p.width for p in parts) + gap * (len(parts) - 1), max(p.height for p in parts)), (255, 255, 255))
        x = 0
        for p in parts: s.paste(p, (x, 0)); x += p.width + gap
        return save(s, name)
    box_l, box_r = (200, 910, 505, 1210), (3095, 910, 3400, 1210)
    sw_img = strip([crop_d(shot("poweroff.png"), box_l), crop_d(shot("lite.png"), box_l), crop_d(shot("mixon.png"), box_r), crop_d(shot("stackon.png"), box_r)], "ampire_switches.png")
    box_a2, box_ld = (2215, 820, 2680, 1270), (536, 176, 2130, 634)
    lad = shot("ladder.png"); g1, g2 = crop_d(lad, box_ld), crop_d(lad, box_a2)
    a2_img = strip([g1, g2.resize((g2.width * g1.height // g2.height, g1.height), Image.LANCZOS)], "ampire_a2size.png")
    lcd_img = save(crop_d(main, (536, 176, 3064, 634)), "ampire_screen.png")
    box_m = (245, 170, 430, 640)
    meter_img = strip([crop_d(main, box_m), crop_d(main, (3170, 170, 3355, 640))], "ampire_meters.png")
    menu_img = save(Image.open(os.path.join(SHOTS, "menu.png")).convert("RGB"), "ampire_menu.png")

    # couverture : facade (rectangle plein), reflet au sol, halo orange tres doux
    cut = main.convert("RGBA")
    W_, H_ = cut.size; rr = 0.0
    yy, xx = np.mgrid[0:H_, 0:W_].astype(np.float64)
    qx = np.abs(xx + 0.5 - W_ / 2) - (W_ / 2 - rr); qy = np.abs(yy + 0.5 - H_ / 2) - (H_ / 2 - rr)
    sd = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - rr
    a = np.asarray(cut).copy(); a[..., 3] = (np.clip(0.5 - sd, 0, 1) * 255).astype(np.uint8)
    # coin bas-droit : la poignee de redimensionnement de la fenetre n'est pas sur la facade
    cut = Image.fromarray(a, "RGBA")
    cw, ch = cut.size
    pad = int(cw * 0.10)
    canvas = Image.new("RGBA", (cw + 2 * pad, pad + int(ch * 1.30)), (0, 0, 0, 255))
    yy, xx = np.mgrid[0:canvas.height, 0:canvas.width].astype(np.float64)
    gcx, gcy = canvas.width / 2, pad + ch * 0.45
    glow = np.exp(-(((xx - gcx) / (cw * 0.58)) ** 2 + ((yy - gcy) / (ch * 0.70)) ** 2)) * 30
    edge = np.clip(np.minimum.reduce([xx, canvas.width - 1 - xx, yy, canvas.height - 1 - yy]) / (pad * 0.9), 0, 1)
    glow *= edge ** 2
    canvas = Image.alpha_composite(canvas, Image.fromarray(np.dstack([glow * 0.95, glow * 0.45, glow * 0.12, np.full_like(glow, 255)]).astype(np.uint8), "RGBA"))
    refl = cut.transpose(Image.FLIP_TOP_BOTTOM); ra = np.array(refl).astype(np.float64)
    ra[..., 3] *= (np.clip(1 - np.arange(refl.height) / (refl.height * 0.22), 0, 1) ** 1.6 * 0.22)[:, None]
    canvas.alpha_composite(Image.fromarray(ra.astype(np.uint8), "RGBA"), (pad, pad + ch + 6))
    canvas.alpha_composite(cut, (pad, pad))
    COVER_PAD, COVER_W, COVER_H = pad, cw, ch
    cover = save(canvas.convert("RGB"), "ampire_cover_cutout.png")
    os.makedirs(MA, exist_ok=True)
    for p in (annotated, lib_img, sw_img, a2_img, lcd_img, meter_img, menu_img, cover): shutil.copy(p, os.path.join(MA, os.path.basename(p)))
else:
    def reuse(n): return os.path.join(MA, n)
    annotated, lib_img, sw_img, a2_img = reuse("ampire_annotated.png"), reuse("ampire_library.png"), reuse("ampire_switches.png"), reuse("ampire_a2size.png")
    lcd_img, meter_img, menu_img, cover = reuse("ampire_screen.png"), reuse("ampire_meters.png"), reuse("ampire_menu.png"), reuse("ampire_cover_cutout.png")
    def save(im, n): p = os.path.join(TMP, n); im.save(p); return p
    t3k_img = save(shot("t3k.png"), "ampire_t3k.png")
    mf_img = save(shot("mixform.png"), "ampire_mixform.png")
    t3kc_img = save(shot("t3kconnect.png"), "ampire_t3k_connect.png")
    _cw = Image.open(cover).size[0]
    COVER_W = int(round(_cw / 1.2)); COVER_PAD = int(COVER_W * 0.10); COVER_H = int(round(COVER_W * 598 / 1494))
# recherche par le son et ecoute (1.3.3) : ecrans bysound.png / listen.png s'ils sont fournis, sinon ceux deja ranges
def opt(n, out):
    if os.path.exists(os.path.join(SHOTS, n)): return save(shot(n), out)
    return os.path.join(MA, out)
snd_img, lis_img = opt("bysound.png", "ampire_bysound.png"), opt("listen.png", "ampire_listen.png")
rec_img, take_img, loop_img = opt("record.png", "ampire_record.png"), opt("take.png", "ampire_take.png"), opt("takeloop.png", "ampire_takeloop.png")
pn_img = opt("pnam.png", "ampire_pnam.png")      # capture parametrique (1.4.0)
for p in (pn_img, t3k_img, t3kc_img, mf_img, snd_img, lis_img, rec_img, take_img, loop_img):
    if os.path.abspath(p) != os.path.abspath(os.path.join(MA, os.path.basename(p))): shutil.copy(p, os.path.join(MA, os.path.basename(p)))

def img(path, width):
    im = Image.open(path); return RLImage(path, width=width, height=width * im.height / im.width)

# ---------------------------------------------------------------- styles
st = {
    "h1": ParagraphStyle("h1", fontName="PopB", fontSize=20, leading=24, textColor=ACC, spaceAfter=8, spaceBefore=4, keepWithNext=1),
    "h2": ParagraphStyle("h2", fontName="PopM", fontSize=13, leading=17, textColor=DARK, spaceAfter=4, spaceBefore=10, keepWithNext=1),
    "p": ParagraphStyle("p", fontName="Pop", fontSize=9.6, leading=14, textColor=DARK, spaceAfter=5),
    "tip": ParagraphStyle("tip", fontName="Pop", fontSize=9.0, leading=12.4, textColor=DARK, spaceAfter=3),
    "small": ParagraphStyle("small", fontName="Pop", fontSize=8.2, leading=11.5, textColor=GREY, spaceAfter=6),
    "cell": ParagraphStyle("cell", fontName="Pop", fontSize=8.4, leading=11, textColor=DARK),
    "cellb": ParagraphStyle("cellb", fontName="PopM", fontSize=8.4, leading=11, textColor=DARK),
}
def P(t, s="p"): return Paragraph(t, st[s])
def bullets(items, s="p"): return [P("&bull;&nbsp;&nbsp;" + i, s) for i in items]
def table(rows, widths, header=True):
    data = [[P(c, "cellb" if (header and r == 0) else "cell") for c in row] for r, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    style = [("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), 0.3, colors.HexColor("#E3D7CB")),
             ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 3)]
    if header: style += [("BACKGROUND", (0, 0), (-1, 0), LIGHT), ("LINEBELOW", (0, 0), (-1, 0), 0.8, ACC)]
    t.setStyle(TableStyle(style)); return t

W = A4[0] - 36 * mm
DL = "https://github.com/Nine-Hands-Dsp/Ampire/releases/latest/download/"

# ---------------------------------------------------------------- contenu (conforme au code livre)
story = [NextPageTemplate("p"), Spacer(1, 1), PageBreak()]
story += [P("1. Présentation", "h1"),
    P("<b>AMPIRE</b> est un plugin NINE HANDS | DSP qui charge des captures <b>Neural Amp Modeler</b> (fichiers <b>.nam</b> et <b>.pnam</b>) : amplis, préamplis, pédales ou chaînes complètes, pour guitare comme pour basse. Il lit les captures <b>A1</b> (WaveNet et LSTM) et les nouvelles captures <b>A2</b>, calculées par le moteur NAM A2 Engine de TONE3000 (environ 6 fois plus rapide sur les A2) avec NeuralAmpModelerCore 0.7."),
    P("Le son est celui du moteur NAM d'origine, sans rien ajouter : mesuré sur de vraies captures A1 et A2, l'écart entre Ampire et NeuralAmpModelerCore est inférieur à −110 dB (hors gain de normalisation). Autour du modèle, Ampire ajoute le confort d'un vrai ampli : potards INPUT / OUTPUT, pile de tonalité BASS / MIDDLE / TREBLE (celle du plugin NAM d'origine), choix de la taille des captures A2, anti-repliement sans latence, bibliothèque de captures avec recherche et favoris, téléchargement direct des tones TONE3000, presets, vu-mètres à LEDs et MIDI Learn."),
    P("Dans REAPER, le bouton <b>STACK</b> affiche l'<b>Impulse</b> de la même piste (le chargeur d'IR NINE HANDS | DSP) collé sous la façade d'Ampire : ampli et baffle se règlent dans une seule fenêtre."),
    P("2. Installation", "h1")]
for h, x in [("Téléchargement", "Dernière version : <b>Windows</b> <font color='#E8701A'>" + DL + "Ampire-VST3-Windows.zip</font> ; <b>macOS</b> <font color='#E8701A'>" + DL + "Ampire-VST3-macOS.zip</font> (page Releases du dépôt GitHub Nine-Hands-Dsp/Ampire)."),
             ("Windows", "Décompressez l'archive et copiez le dossier <b>Ampire.vst3</b> dans <b>C:\\Program Files\\Common Files\\VST3</b>."),
             ("macOS", "Copiez <b>Ampire.vst3</b> dans <b>~/Bibliothèque/Audio/Plug-Ins/VST3</b> et, pour Logic ou GarageBand, <b>Ampire.component</b> (Audio Unit) dans <b>~/Bibliothèque/Audio/Plug-Ins/Components</b>. Le plugin est signé ad hoc : si macOS le bloque, autorisez-le dans Réglages Système &gt; Confidentialité et sécurité, ou tapez <b>xattr -cr ~/Library/Audio/Plug-Ins/VST3/Ampire.vst3</b> dans le Terminal."),
             ("REAPER", "Options &gt; Préférences &gt; Plug-ins &gt; VST &gt; <b>Re-scan</b>. Le plugin apparaît sous le nom <b>Ampire (NINE HANDS | DSP)</b>."),
             ("Réglages", "Les réglages communs à toutes les instances (dossier de captures, favoris, captures récentes, couleurs, presets) sont rangés dans le dossier <b>Nine Hands DSP/Ampire</b> des données d'application de l'utilisateur.")]:
    story += [P(h, "h2"), P(x)]
story.append(PageBreak())

story += [P("3. Vue d'ensemble de l'interface", "h1"), img(annotated, W), Spacer(1, 3 * mm),
    table([["#", "Élément", "Rôle"],
        ["1", "Écran", "Capture chargée : nom, matériel / type / son, puis format (A1 / A2, taille), fréquence, anti-repliement, calibration, ESR. Sur une capture paramétrique, la dernière ligne porte ses autres réglages (BOOST...). Clic = bibliothèque ; déposez un .nam ou un .pnam dessus pour le charger."],
        ["2", "Zone d'état", "CPU, fréquence du projet, anti-repliement et latence. Pendant un réglage, la valeur s'affiche ici, puis disparaît (de même pour le MIDI Learn et les presets)."],
        ["3", "Bibliothèque", "Ouvre la bibliothèque de captures et l'onglet TONE3000."],
        ["4", "Flèches haut / bas", "Capture précédente / suivante du dossier (ou de la liste filtrée de la bibliothèque)."],
        ["5 / 6", "Vu-mètres in / out", "Niveau d'entrée (après INPUT) et de sortie, mémoire de crête, écrêtage."],
        ["7", "INPUT", "Gain d'entrée, −20 à +20 dB (5 sur le cadran = 0 dB)."],
        ["8-10", "BASS / MIDDLE / TREBLE", "Pile de tonalité, 0 à 10 (5 = neutre), ou réglages de l'ampli sur une capture paramétrique."],
        ["11", "GAIN", "Gain de l'ampli capturé, quand la capture en contient un (chapitre 5)."],
        ["12", "OUTPUT", "Volume de sortie, −40 à +40 dB (5 sur le cadran = 0 dB)."],
        ["13", "BYPASS", "Allumé : Ampire est contourné."],
        ["14", "A2 LITE", "Allumé : version légère de la capture A2, moins de CPU. Éteint : version complète."],
        ["15", "MIXFORM", "Ouvre le panneau MixForm ; allumé quand MixForm agit sur le son."],
        ["16", "STACK", "Affiche Impulse sous Ampire (REAPER) ; allumé quand il est actif."]], [12 * mm, 38 * mm, W - 50 * mm]),
    P("Clic droit n'importe où sur l'interface : menu des réglages (chapitre 9).", "small"),
    PageBreak()]

story += [P("4. Captures, bibliothèque et TONE3000", "h1"),
    P("L'écran", "h2"), img(lcd_img, W * 0.9), Spacer(1, 2 * mm),
    P("La première ligne donne le titre de la capture (ou le nom du fichier), la deuxième le matériel, le type (ampli, pédale, chaîne complète…) et le son (clean, crunch, high gain…) lus dans le fichier, la troisième le format : <b>A2 FULL / LITE</b> ou <b>STEP n/N</b>, <b>A1</b> et sa variante, la fréquence de la capture, l'anti-repliement (<b>AA 2x</b>), le niveau de calibration (<b>cal … dBu</b>) et l'erreur d'entraînement (<b>ESR</b>) quand le fichier les fournit. <b>project copy</b> signale une capture relue depuis le projet (fichier d'origine introuvable). À droite : charge CPU, fréquence du projet, anti-repliement, et <b>LATENCY 0 (none added)</b> quand le projet est à la fréquence de la capture."),
    P("Charger une capture", "h2"),
    *bullets(["<b>Bibliothèque</b> : clic sur l'écran ou sur son bouton à trois traits.",
              "<b>Flèches</b> : capture précédente / suivante, dans l'ordre de la bibliothèque (filtres et recherche compris).",
              "<b>Glisser-déposer</b> d'un fichier .nam ou .pnam sur l'interface.",
              "Le chargement se fait en arrière-plan, sans couper le son ; le passage d'une capture à l'autre (comme un changement de taille ou d'anti-repliement) se fait par un fondu de 30 ms, sans clic. Pendant le chargement, l'écran affiche <b>LOADING...</b>",
              "La capture est enregistrée <b>dans le projet</b> (et dans les presets) : le projet se rouvre avec le bon son même si le fichier a été déplacé."]),
    P("La bibliothèque", "h2"), img(lib_img, W * 0.82), P("La bibliothèque : dossiers, sous-dossiers et captures.", "small"),
    P("Elle s'ouvre dans une fenêtre en verre fumé au-dessus d'Ampire (clic sur l'écran ou sur son bouton à trois traits). L'onglet <b>Library</b> montre vos captures, l'onglet <b>TONE3000</b> le catalogue en ligne (plus bas)."),
    *bullets(["<b>Largeur des colonnes</b> : tirez un des deux traits verticaux entre les colonnes (le curseur devient une double flèche) ; la colonne des captures prend la place qui reste. Double-clic sur un trait : largeurs d'origine. Les largeurs sont retenues pour toutes les fenêtres d'Ampire.",
              "<b>Trois colonnes</b> : à gauche <b>Favourites</b>, <b>Recent</b> puis les dossiers de votre dossier de captures ; au milieu les sous-dossiers du dossier choisi ; à droite ses captures. Chaque colonne défile à la molette ; le chemin s'affiche au-dessus.",
              "<b>Défilement</b> : la molette fait défiler la colonne sous la souris, et la barre de défilement de chaque colonne s'attrape aussi à la souris. Chaque colonne défile seule ; la bibliothèque reste dans la fenêtre du plugin, en-tête toujours visible.",
              "<b>Recherche</b> (en haut) sur le nom, le matériel, le fabricant, le son, le dossier… dans toute la bibliothèque, plusieurs mots possibles.",
              "<b>Dossier</b> (icône à côté de la recherche) : choisir le dossier de vos captures (sous-dossiers compris, analysé en arrière-plan), charger un fichier isolé, ouvrir le dossier. <b>Rescan</b> relit le dossier.",
              "<b>Un clic</b> sur une capture la charge tout de suite (écoute rapide) et laisse la bibliothèque ouverte ; <b>double-clic</b> ou <b>Entrée</b> la charge et ferme la bibliothèque ; les flèches haut / bas du clavier passent d'une capture à l'autre en l'écoutant ; <b>Échap</b> ferme.",
              "<b>Nom trop long</b> : laissez la souris 800 ms sur un dossier ou une capture dont le nom est coupé (…) : la ligne s'allonge et montre le nom en entier.",
              "<b>Clic droit sur un dossier</b> : afficher dans l'Explorateur / le Finder, <b>Rename folder...</b>, <b>Delete folder...</b> ; <b>sur une capture</b> : charger, favori, afficher, <b>Delete capture...</b>. Chaque suppression demande une confirmation et envoie le dossier ou le fichier dans la Corbeille, d'où il se restaure : rien n'est effacé définitivement.",
              "<b>Étoile</b> (à gauche de la ligne) : ajoute ou retire des favoris. Pastille <b>A2 / A1</b> et type (Amp, Pedal, Full rig) quand le fichier l'indique. ",
              "<b>Dossier par défaut</b> : mémorisé pour toutes les instances et tous les projets. La première capture chargée le définit ; on le change par l'icône dossier de la bibliothèque."]),
    P("TONE3000", "h2"),
    P("Ampire est partenaire de <b>TONE3000</b> (tone3000.com), le catalogue communautaire de captures NAM et d'IR. L'onglet <b>TONE3000</b> de la bibliothèque télécharge les tones directement dans votre dossier de captures."),
    img(t3kc_img, W * 0.82), P("Avant la première connexion.", "small"),
    *bullets(["<b>CONNECT WITH TONE3000</b> ouvre votre navigateur sur la page de connexion de TONE3000 (e-mail et code à 6 chiffres) ; revenez ensuite dans Ampire. Ampire ne voit jamais votre mot de passe : il garde une autorisation qu'il renouvelle seul, la connexion se fait donc une seule fois. <b>Sign out</b> (sous votre nom) la supprime.",
              "Il faut avoir choisi un dossier de captures dans l'onglet Library : c'est là que les tones sont rangés."]),
    img(t3k_img, W * 0.82), P("Les tones favoris sur TONE3000 (exemple).", "small"),
    *bullets(["<b>Favorites</b> (vos favoris sur TONE3000), <b>Synced</b> (les tones déjà téléchargés par Ampire), <b>Created</b> (vos propres tones), <b>Trending</b> et <b>Latest</b> (les 10 tones du moment et les 10 plus récents), <b>By sound</b> (recherche par le son, plus bas). Les cartes défilent vers le bas à la molette et la suite se charge toute seule.",
              "Chaque carte montre l'image du tone, son titre, son type, son format (A2, A1 ou IR) et son auteur. Le bouton suit l'état du tone : <b>SYNC</b> le télécharge, <b>DOWNLOADING n / N</b> pendant le téléchargement, <b>SYNCED · LOAD</b> une fois téléchargé (un clic passe dans l'onglet Library sur le dossier du tone et charge sa capture A2), <b>UPDATE AVAILABLE</b> quand l'auteur a publié une nouvelle version. Clic droit : télécharger à nouveau, afficher dans le dossier, ouvrir la page TONE3000. Le bouton rond de <b>lecture</b> (triangle blanc) en haut à droite de l'image fait écouter le tone avant de le télécharger (plus bas).",
              "<b>Nom du dossier</b> : au clic sur SYNC, une petite fenêtre propose le titre du tone comme nom de dossier ; modifiez-le si vous voulez, puis Entrée ou SYNC. La case « Ask for the folder name each time I sync » permet de ne plus être interrogé (réglage repris par clic droit sur une carte). Un dossier déjà synchronisé se renomme par clic droit &gt; <b>Rename folder...</b> : le tone reste « Synced » et ses mises à jour vont dans le dossier renommé. On peut aussi renommer ou déplacer le dossier dans l'Explorateur / le Finder : Ampire le retrouve grâce à son metadata.json.",
              "<b>Re-sync</b> (à gauche de Versions) : <b>Scan my capture folder</b> relit votre dossier et retrouve tous les tones déjà synchronisés, par Ampire ou par un autre gestionnaire de tones, même renommés ou déplacés ; <b>Add a folder...</b> range dans votre dossier de captures les tones synchronisés ailleurs, sans rien retélécharger ni écraser ; <b>Update all synced tones</b> télécharge d'un coup toutes les mises à jour disponibles.",
              "<b>Browse TONE3000</b> ouvre le catalogue complet de TONE3000 dans le navigateur : le tone choisi est téléchargé et apparaît dans <b>Synced</b>.",
              "<b>Versions</b> (à droite) : <b>Best</b> (par défaut) ne garde qu'une version de chaque capture, A2 sinon A1 ; ou <b>A2 only</b>, <b>A1 only</b>, <b>Custom only</b>, <b>All versions</b>. Les IR sont toujours gardées.",
              "<b>Rangement</b> : <b>&lt;dossier&gt;/&lt;catégorie&gt;/&lt;nom du tone&gt;/</b> avec un fichier <b>metadata.json</b> ; catégories <b>Amp_and_Cab</b>, <b>Amps</b>, <b>Pedals</b>, <b>Cabinets_IRs</b> (les IR, pour Impulse), <b>Spaces</b>, <b>Outboard</b>, <b>Experimental</b>. À une mise à jour, les anciennes versions sont déplacées dans <b>_Archive</b> : rien n'est jamais effacé.",
              "Respectez la licence de chaque tone (affichée sur sa page TONE3000). L'accès gratuit de TONE3000 est réservé à un usage non commercial."]),
    P("Recherche par le son (By sound)", "h2"),
    P("L'onglet <b>By sound</b> trouve les captures TONE3000 qui sonnent comme un enregistrement : un riff, un extrait de morceau, un son que vous aimez. TONE3000 calcule l'empreinte sonore de l'enregistrement et renvoie les captures les plus proches (amplis, amplis + baffle, pédales : pas les IR)."),
    img(snd_img, W * 0.82), P("La fenêtre de recherche par le son.", "small"),
    *bullets(["<b>Déposez un fichier</b> WAV ou AIFF (MP3 si votre système sait le lire) dans la zone en pointillés, ou cliquez dessus ou sur <b>Choose a file...</b>. Durée : 2 à 30 secondes ; un seul instrument donne les meilleurs résultats.",
              "<b>Use my last riff</b> : Ampire garde en mémoire les 30 dernières secondes jouées à son entrée (le signal direct de la guitare, avant INPUT). Jouez quelques secondes, puis cliquez : votre riff sert de recherche, sans rien enregistrer. Les silences du début et de la fin sont retirés ; il faut au moins 2 secondes de jeu.",
              "<b>Record now</b> : enregistre votre guitare sur l'instant (le signal direct, avant INPUT), 30 secondes au plus. La case se cercle de rouge, un compteur et la forme d'onde avancent pendant que vous jouez ; <b>STOP</b> (ou un nouveau clic sur Record now) arrête l'enregistrement, qui s'arrête aussi tout seul à 30 s. Moins de 2 secondes : la prise est refusée.",
              "Pendant la recherche, la fenêtre affiche l'étape en cours (envoi de l'enregistrement, analyse, recherche). L'enregistrement est envoyé à TONE3000 pour l'analyse, avec votre compte.",
              "Les <b>24 captures les plus proches</b> s'affichent ensuite en cartes, de la plus ressemblante à la moins ressemblante, avec leur pourcentage de ressemblance (<b>match</b>, en vert) à la place de l'auteur. Un nouveau clic sur <b>By sound</b> rouvre la fenêtre pour une autre recherche ; <b>Back to results</b> revient aux résultats."]),
    img(rec_img, W * 0.82), P("Enregistrement sur l'instant (Record now).", "small"),
    P("Votre prise : garder ou refaire", "h2"),
    img(take_img, W * 0.82), P("La prise, qui tourne en boucle dans votre son actuel.", "small"),
    *bullets(["Dès la fin de l'enregistrement, la prise (<b>My take</b>, avec sa durée) tourne en boucle dans votre son actuel, un curseur défile sur sa forme d'onde. Pendant la lecture, la prise remplace la guitare à l'entrée d'Ampire.",
              "<b>Play / Stop</b> lance ou arrête la boucle ; <b>Redo</b> efface la prise et réenregistre ; <b>KEEP AND SEARCH</b> lance la recherche avec cette prise.",
              "La prise reste en mémoire seulement, jamais dans un fichier : elle est effacée par Redo, par une recherche avec un fichier ou le dernier riff, par un changement de fréquence d'échantillonnage ou à la fermeture du plugin."]),
    P("Écouter avant de télécharger", "h2"),
    img(lis_img, W * 0.82), P("Écoute d'une capture trouvée par le son : la carte en écoute est entourée, le bandeau du bas propose KEEP et STOP.", "small"),
    *bullets(["Le bouton rond de <b>lecture</b> (triangle blanc) en haut à droite de chaque carte de capture (dans tous les onglets) télécharge la capture à part, hors de votre dossier de captures, et la fait jouer <b>à la place de la vôtre</b> : jouez, comparez. Pendant le téléchargement, le bouton tourne ; ensuite il affiche un carré bleu : un clic arrête l'écoute (comme STOP).",
              "Le bandeau <b>Listening</b> rappelle le tone écouté. <b>KEEP</b> (ou <b>KEEP THIS TONE</b> sur la carte) le synchronise dans votre dossier de captures comme SYNC, puis charge la capture écoutée depuis ce dossier. <b>STOP</b> remet la capture d'avant.",
              "<b>MY TAKE: ON / OFF</b> (dans le bandeau, quand une prise existe) : votre prise rejoue en boucle à travers chaque tone que vous essayez, l'entrée guitare coupée : vous comparez les tones sans rejouer. OFF revient à la guitare en direct. STOP, KEEP et la fermeture de la bibliothèque arrêtent la boucle.",
              "Fermer la bibliothèque arrête l'écoute et remet la capture d'avant. Choisir une autre capture dans la bibliothèque arrête l'écoute et garde ce nouveau choix. Les captures écoutées n'apparaissent pas dans les récentes."]),
    P("MixForm", "h2"), img(mf_img, W * 0.82), P("Le panneau MixForm (MixForm en marche).", "small"),
    P("Le bouton <b>MIXFORM</b> ouvre, dans la même fenêtre que la bibliothèque, un outil de mise en forme du son placé à la sortie d'Ampire (après OUTPUT). La touche <b>ON</b> du panneau (en bas, sous CHARACTER) le met en marche ou le contourne (fondu sans clic) : allumée, sa barre ambre brille ; éteinte, le panneau est estompé. Le clic droit &gt; <b>MixForm on</b> fait la même chose sans ouvrir le panneau. Sur la façade, le bouton MIXFORM reste allumé tant que MixForm agit sur le son. Réglages à zéro, il ne change rien au son. Les réglages sont enregistrés avec le projet et les presets ; <b>Échap</b>, la croix ou un clic hors du cadre ferme le panneau."),
    *bullets(["<b>RIG IN</b> : fader de gain d'entrée (−18 à +18 dB) ; <b>PICK</b> renforce (+) ou adoucit (−) l'attaque des notes ; <b>TIGHTNESS</b> resserre (+) ou épaissit (−) le grave.",
              "<b>SUB</b> (exciter grave), <b>DEPTH</b> (bas-médiums), <b>FOCUS</b> (médiums), <b>EDGE</b> (haut-médiums), <b>SPARKLE</b> (aigus), <b>AIR</b> (exciter aigu) : ±6 dB, 0 en haut. SUB et AIR ajoutent aussi des harmoniques quand on les monte.",
              "<b>CHARACTER</b> : de <b>VINTAGE</b> (plus chaud, aigus adoucis, légère saturation) à <b>MODERN</b> (plus de grave et d'aigu, médiums creusés), <b>NEUTRAL</b> en haut.",
              "<b>LOW CUT</b> (10 à 500 Hz, 10 = coupé, 70 Hz au milieu) et <b>HIGH CUT</b> (2 à 20 kHz, 20 = coupé, 6,5 kHz au milieu). La pente se choisit avec l'inverseur <b>SLOPE</b> : levier en haut = <b>12 dB/oct</b>, en bas = <b>48 dB/oct</b> (la valeur choisie est en ambre). L'afficheur donne la fréquence ; <b>double-clic</b> dessus pour la taper (ex. 95 ou 7.5k), puis Entrée.",
              "<b>RIG OUT</b> : fader de gain de sortie ; <b>SOFT CLIP</b> (quatre lentilles, celle choisie s'allume) : <b>OFF</b>, <b>CLEAN</b> (écrêtage doux), <b>TAPE A</b> et <b>TAPE B</b> (saturation de bande, B plus marquée avec une bosse dans le grave).",
              "Potards : glisser vers le haut / le bas, <b>Maj</b> pour un réglage fin, molette, <b>double-clic</b> = valeur par défaut. Faders : glisser (Maj = fin), molette, double-clic = 0 dB. La valeur du réglage s'affiche sur la ligne d'état, à gauche de ON, puis s'efface."]),
    ]

story += [P("5. Les potards", "h1"),
    P("Glisser vers le haut / le bas (ou la droite / la gauche) pour tourner, <b>Maj</b> + glisser pour un réglage fin, molette, <b>double-clic</b> = valeur par défaut. Pendant le réglage, la valeur s'affiche à droite de l'écran, puis disparaît. Le trait noir du potard montre la position sur le cadran 0 à 10. Ampire n'assigne aucun CC MIDI d'office : chaque potard se pilote par MIDI Learn (chapitre 10).")]
for h, x in [("INPUT", "Gain d'entrée avant la capture, de <b>−20 à +20 dB</b> (0 par défaut). C'est lui qui fait plus ou moins « saturer » l'ampli modélisé, comme le volume de la guitare. Le vu-mètre IN montre le niveau après INPUT."),
             ("BASS / MIDDLE / TREBLE", "Pile de tonalité du plugin NAM d'origine, après la capture, de <b>0 à 10</b> ; <b>5 = neutre</b> (aucune correction). Clic droit &gt; <b>Settings</b> &gt; <b>Tone stack</b> la met hors circuit."),
             ("OUTPUT", "Volume de sortie, de <b>−40 à +40 dB</b> (0 par défaut), après la tonalité. Le niveau de départ dépend du mode choisi dans clic droit &gt; Settings &gt; Output level (chapitre 9)."),
             ("GAIN", "Le gain de l'ampli capturé. Il agit dans deux cas : une capture <b>paramétrique</b> (ci-dessous), où il tourne en continu, et un fichier qui contient <b>plusieurs paliers</b> de gain, où il choisit le palier (<b>A2 STEP n / N</b> dans l'écran), en partant du milieu à chaque chargement. Une capture ordinaire n'a qu'un seul gain, figé : le potard reste alors sur 5 et ne tourne pas ; dosez la saturation avec INPUT."),
             ("Bouton A2 LITE", "Les captures A2 « slimmables » contiennent deux versions du même modèle. Bouton éteint : <b>FULL</b>, la meilleure qualité (au départ). Bouton allumé : <b>LITE</b>, moins de CPU. Le passage se fait par fondu. Il sert aussi pour les captures paramétriques. Sans effet sur une capture qui n'a qu'une version (A1, LSTM, A2 simple).")]:
    story += [P(h, "h2"), P(x)]
story += [KeepTogether([img(a2_img, W * 0.72), P("Un fichier à paliers : GAIN choisit le palier, ici le 2 sur 3.", "small")])]
story += [KeepTogether([P("Captures paramétriques (.pnam) : les vrais réglages de l'ampli", "h2"), img(pn_img, W * 0.82),
                        P("Une capture paramétrique : BASS, MIDDLE, TREBLE et GAIN sont ceux de l'ampli, BOOST est dans l'écran.", "small")]),
    P("Une capture ordinaire fige l'ampli dans une position. Une capture <b>paramétrique</b> contient ses réglages, sans paliers : tourner le potard change le son comme sur l'ampli. Ampire lit les fichiers <b>.pnam</b> au format <b>HyperA2</b> (basés sur NAM A2, FULL et LITE). Un fichier d'un autre format paramétrique affiche un message d'erreur dans l'écran."),
    *bullets(["<b>BASS / MIDDLE / TREBLE</b> commandent les réglages de l'ampli capturé, avec leur propre échelle (souvent 1 à 10). La pile de tonalité NAM est neutre pour ces bandes. Si la capture n'a pas l'un de ces réglages, le potard garde son rôle habituel.",
              "<b>GAIN</b> commande le gain de l'ampli. À l'ouverture, il se place à la valeur de départ écrite dans la capture. La version FULL / LITE se choisit avec le bouton <b>A2 LITE</b>.",
              "<b>Dans l'écran</b> : les autres réglages (BOOST, PRESENCE, MASTER, canal...), sur la dernière ligne. Un interrupteur s'allume ou s'éteint d'un clic (point bleu = en marche) ; un réglage continu se règle en glissant vers le haut ou le bas, ou à la molette.",
              "Charger la capture met tous ses réglages à leurs valeurs de départ ; <b>double-clic</b> sur un potard pour y revenir. Un projet ou un preset retrouve les réglages enregistrés.",
              "<b>Automation</b> : paramètres « Capture gain », « Capture bass », « Capture boost »... ; l'hôte affiche la vraie valeur (7.5, ON). <b>MIDI Learn</b> : clic droit sur le réglage. Le contrôleur assigné à BASS, MIDDLE ou TREBLE suit le potard, quelle que soit la capture.",
              "Tourner un réglage ne coupe pas le son : les valeurs glissent en quelques centièmes de seconde. La charge processeur est celle d'une capture A2 ordinaire."])]

story += [P("6. Les boutons", "h1"), img(sw_img, W * 0.72),
    P("De gauche à droite : BYPASS allumé, A2 LITE allumé, MIXFORM allumé, STACK allumé.", "small"),
    P("BYPASS", "h2"),
    P("Allumé = <b>bypass</b> : le signal passe sans traitement, en fondu. Éteint = Ampire est en marche."),
    P("A2 LITE et MIXFORM", "h2"),
    P("<b>A2 LITE</b> : voir le chapitre 5. <b>MIXFORM</b> : voir le chapitre 4."),
    P("STACK (REAPER)", "h2"),
    P("Chargez <b>Impulse</b> sur la même piste qu'Ampire (après lui dans la chaîne), puis cliquez sur STACK : la fenêtre d'Ampire s'agrandit et affiche l'interface d'Impulse collée sous sa façade, à la même largeur. Ce que vous touchez dans cette partie agit sur l'Impulse de la piste, qui reste un effet indépendant avec sa propre fenêtre. Le bouton reste allumé quand le mode est actif. Hors de REAPER, ou sans Impulse sur la piste, l'écran l'indique (<b>IMPULSE STACK   REAPER only</b> / <b>load Impulse on this track</b>). L'état STACK est enregistré avec le projet."),
    P("7. Vu-mètres", "h1")]
mt = Table([[[P("<b>IN</b> (à gauche) mesure l'entrée après INPUT, <b>OUT</b> (à droite) la sortie du plugin, en crête, sur une échelle de −50 à 0 dBFS."),
              *bullets(["Barre de LEDs, avec le reflet de chaque LED allumée sur le bord de la fenêtre.",
                        "<b>Mémoire de crête</b> : la LED la plus haute reste allumée un moment, puis s'efface en fondu.",
                        "Les LEDs du haut passent progressivement à la seconde couleur.",
                        "<b>Écrêtage</b> : quand le signal atteint 0 dBFS, les LEDs du haut passent en rouge vif.",
                        "Les deux couleurs se choisissent par clic droit &gt; Glow intensity &amp; Colour."])],
             img(meter_img, 40 * mm)]], colWidths=[W - 46 * mm, 46 * mm])
mt.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (0, 0), 0)]))
story += [mt]

story += [P("8. Niveaux : normalisation, calibration", "h1"),
    P("<b>Output level</b> (clic droit &gt; Settings) règle le niveau de sortie de la capture avant OUTPUT :"),
    *bullets(["<b>Raw</b> : la capture telle qu'elle a été enregistrée.",
              "<b>Normalized</b> (par défaut) : toutes les captures au même volume moyen (−18 dB, la règle de NAM et TONE3000), pour passer d'une capture à l'autre sans saut de volume. Une capture clean enregistrée bas est remontée d'autant : avec un jeu très dynamique, les crêtes peuvent dépasser 0 dBFS ; baissez alors OUTPUT ou passez en Raw.",
              "<b>Calibrated</b> : niveaux en dBu indiqués dans la capture, rapportés au niveau de votre interface."]),
    P("<b>Input calibration</b> (clic droit &gt; Settings) : quand la capture indique le niveau d'entrée utilisé lors de son enregistrement (en dBu), <b>Calibrate input to each capture</b> ajuste le gain d'entrée pour que l'ampli modélisé reçoive le même niveau que l'ampli réel. Indiquez pour cela le niveau de votre interface : <b>Interface: 0 dBFS = +… dBu</b> (0, 6, 9, 12, 15, 18, 20 ou 24 dBu, voir la fiche technique de votre interface ; 12 dBu par défaut). Désactivé par défaut."),
    P("9. Menu du clic droit", "h1")]
mn = Table([[img(menu_img, 66 * mm),
    [table([["Menu", "Contenu"],
        ["Load user preset", "Init (empty), la liste de vos presets, Import preset from file... (chapitre 11)."],
        ["Save user preset", "Save preset as..., Save, Delete, Export preset to file..., Open presets folder (chapitre 11)."],
        ["Settings &gt; Anti-aliasing", "Off (le moins de CPU), <b>2x</b> (recommandé, par défaut), 4x (le meilleur, pour le high gain). Suréchantillonnage à phase minimale, sans latence."],
        ["Settings &gt; Output level", "Raw, Normalized, Calibrated (chapitre 8)."],
        ["Settings &gt; Input calibration", "Calibration d'entrée et niveau de l'interface (chapitre 8)."],
        ["Settings &gt; Input channel", "Left (par défaut), Right ou L + R (somme) pour une piste stéréo."],
        ["Settings &gt; High cut / Low cut", "Coupe-haut (Off, 12 à 5 kHz) et coupe-bas (Off, 40 à 150 Hz) après la capture."],
        ["Settings &gt; Tone stack", "Met en circuit / hors circuit BASS / MIDDLE / TREBLE."],
        ["MixForm on", "Met MixForm en marche ou le coupe (chapitre 4)."],
        ["MIDI", "MIDI Learn de chaque commande (chapitre 10)."],
        ["Plugin size", "Taille de la fenêtre (chapitre 12)."],
        ["Glow intensity &amp; Colour", "Couleur et intensité du halo des boutons allumés (Off, 25 %, 50 %, 100 %) ; les deux couleurs des vu-mètres."]], [26 * mm, W - 70 * mm - 26 * mm])]]],
    colWidths=[70 * mm, W - 70 * mm])
mn.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (0, 0), 0)]))
story += [mn, P("Les menus s'ouvrent là où vous cliquez.", "small"), PageBreak()]

story += [P("10. MIDI", "h1"),
    P("Ampire écoute tous les canaux MIDI. <b>Aucun CC n'est assigné d'office</b> : vous choisissez chaque assignation avec le MIDI Learn, le plugin ne réagit donc jamais à un contrôleur que vous n'avez pas assigné vous-même. Dans REAPER, la piste doit recevoir le MIDI du contrôleur (armement ou monitoring d'entrée, entrée MIDI réglée sur votre appareil)."),
    table([["Commande", "Type"],
           ["Input, Bass, Middle, Treble, Gain, Output", "Continu (0-127 = toute la course)"],
           ["Réglages d'une capture paramétrique", "Continu ; BOOST et les autres interrupteurs : à accrochage"],
           ["Power (bypass), A2 Full / Lite", "À accrochage (64 ou plus = Ampire en marche, version FULL), ou momentané si « Footswitch momentary » est coché (chaque appui bascule)"],
           ["Previous capture / Next capture", "Déclencheur : capture précédente / suivante"],
           ["Preset previous / Preset next", "Déclencheur : preset précédent / suivant"]], [62 * mm, W - 62 * mm]),
    Spacer(1, 2 * mm),
    *bullets(["<b>MIDI Learn</b> : clic droit &gt; MIDI &gt; <b>Learn: &lt;commande&gt;</b>, puis bougez la pédale ou le potard, ou appuyez sur le bouton MIDI. L'écran confirme l'assignation. <b>Cancel MIDI learn</b> annule l'attente.",
              "<b>Clear all MIDI assignments</b> retire toutes les assignations. Les assignations sont enregistrées avec le projet."]),
    P("11. Presets", "h1"),
    P("Un preset Ampire (fichier <b>.ampire</b>) contient tous les réglages <b>et la capture elle-même</b> : il se recharge à l'identique sur une autre machine. Ampire n'a pas de presets d'usine : la liste du menu est celle de vos presets."),
    P("<b>Projet ouvert sur un autre ordinateur</b> : le projet REAPER garde lui aussi une copie de chaque capture (jusqu'à 6 Mo). Quand le fichier n'est plus à son chemin d'origine, Ampire le cherche d'abord dans la table de l'application <b>Session</b> (NINE HANDS | DSP, aussi dans l'onglet Session de Backline), puis un fichier de même nom et de même taille dans le dossier de captures par défaut, et ne prend la copie enregistrée qu'en dernier. Pour partager un projet complet avec un ami (projet, audio, captures, IR d'Impulse, presets), exportez-le avec Session : à l'import, ses captures sont installées dans son dossier et Ampire les retrouve toutes seules."),
    *bullets(["<b>Init (empty)</b> : remet tous les réglages par défaut et décharge la capture.",
              "<b>Save preset as...</b> : enregistre sous un nouveau nom ; <b>Save « nom »</b> met à jour le preset courant (une * après le nom signale des changements non enregistrés) ; <b>Delete « nom »</b> le supprime.",
              "<b>Open presets folder</b> : ouvre le dossier <b>Presets</b> (dans Nine Hands DSP/Ampire) pour sauvegarder ou partager vos fichiers.",
              "Les presets précédent / suivant peuvent être pilotés en MIDI (chapitre 10)."]),
    P("12. Fenêtre", "h1"),
    P("Clic droit &gt; <b>Plugin size</b> : <b>60 %</b> (taille par défaut), 75 % ou 100 %. <b>Default size (new windows)</b> choisit la taille d'ouverture des nouvelles fenêtres. Le coin en bas à droite redimensionne la fenêtre librement, sans jamais descendre sous la taille 60 %. L'interface est dessinée pour rester fluide sous Windows comme sous macOS (anti-gel v2)."),
    PageBreak()]

story += [P("13. Conseils d'utilisation", "h1"),
    *bullets(["Réglez d'abord le niveau d'entrée : sur une capture clean, faites monter le vu-mètre IN vers −12 / −6 dBFS en jouant fort, puis réglez le grain avec INPUT, comme le volume de la guitare.",
              "Une capture d'ampli seul (sans baffle) demande une IR de baffle après Ampire : chargez Impulse juste après lui et allumez STACK pour régler les deux dans la même fenêtre. Les captures « Full rigs » contiennent déjà le baffle.",
              "Laissez l'anti-repliement sur 2x ; passez en 4x pour du high gain très saturé, en Off pour économiser le CPU sur un projet chargé.",
              "Gardez le projet à la fréquence de la capture (48 kHz en général) : la latence reste à 0. Sinon Ampire rééchantillonne et annonce sa latence à REAPER.",
              "En Normalized, passer d'une capture à l'autre se fait au même volume : idéal pour comparer. Si les crêtes approchent 0 dBFS (LEDs rouges du vu-mètre out), baissez OUTPUT.",
              "Guitare 7 cordes ou accordage grave : un Low cut à 40 ou 60 Hz resserre le grave sur les captures high gain.",
              "Une capture A2 slimmable en LITE réduit nettement la charge CPU, pratique pour plusieurs instances."], "tip"),
    KeepTogether([P("14. Caractéristiques techniques", "h1"),
        table([["Format", "VST3 (Windows, macOS), Audio Unit (macOS), 64 bits ; macOS universel (Apple Silicon et Intel)"],
               ["Captures", ".nam : A1 (WaveNet, LSTM), A2 (moteur NAM A2 Engine de TONE3000, NeuralAmpModelerCore 0.7), A2 slimmables et conteneurs à plusieurs sous-modèles ; .pnam : captures paramétriques HyperA2"],
               ["TONE3000", "Favoris, tones synchronisés, créés, tendances, nouveautés ; recherche par le son (fichier de 2 à 30 s, dernier riff de 30 s, prise enregistrée sur l'instant jusqu'à 30 s et rejouée en boucle) ; écoute avant téléchargement"],
               ["Commandes", "INPUT −20…+20 dB ; BASS / MIDDLE / TREBLE 0…10 ; OUTPUT −40…+40 dB ; GAIN ; BYPASS ; A2 LITE ; MIXFORM ; STACK"],
               ["Entrée / sortie", "Mono traité (canal gauche, droit ou somme), sortie sur les deux canaux"],
               ["Anti-repliement", "Off / 2x / 4x, phase minimale, sans latence"],
               ["Latence", "0 échantillon à la fréquence de la capture ; sinon rééchantillonnage, latence annoncée au DAW"],
               ["Niveaux", "Raw, Normalized (−18 dB), Calibrated ; calibration d'entrée 0 à +24 dBu"],
               ["Filtres", "Low cut Off / 40-150 Hz, High cut Off / 12-5 kHz"],
               ["Vu-mètres", "in / out, −50 à 0 dBFS, mémoire de crête, écrêtage"],
               ["MIDI", "Tous les canaux, MIDI Learn sur chaque commande, aucun CC assigné par défaut"],
               ["Fenêtre", "60 % (défaut) / 75 % / 100 %, jamais sous 60 %"],
               ["Crédits", "NeuralAmpModelerCore (Steven Atkinson, MIT), NAM A2 Engine et suréchantillonneur TONE3000 (MIT), JUCE, polices Inter, Orbitron et Poppins (SIL OFL)"]],
              [30 * mm, W - 30 * mm], header=False)])]

def deco(c, doc):
    c.saveState()
    c.setFillColor(DARK); c.rect(0, A4[1] - 6 * mm, A4[0], 6 * mm, stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, A4[1] - 6.8 * mm, A4[0], 0.8 * mm, stroke=0, fill=1)
    c.setFont("Pop", 7.5); c.setFillColor(GREY)
    c.drawString(18 * mm, 10 * mm, "Ampire (NINE HANDS | DSP) · v" + VERSION)
    c.drawRightString(A4[0] - 18 * mm, 10 * mm, str(doc.page))
    c.restoreState()

# ---- Couverture « minimale » (gabarit fixe commun a toutes les notices), mesures depuis le HAUT de la page sauf logo / bandeau
PEDAL_H, PEDAL_MAXW, PEDAL_TOP = 82 * mm, 115 * mm, 84 * mm
LANG_TOP = 18 * mm
NAME_TOP, NAME_PT = 194 * mm, 30
SUB_TOP, SUB_PT = 208 * mm, 10
LOGO_W, LOGO_BOTTOM = 38 * mm, 22 * mm
BAND_H = 3 * mm
def cover_bg(c, doc):
    c.saveState(); c.setFillColor(colors.black); c.rect(0, 0, A4[0], A4[1], stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, 0, A4[0], BAND_H, stroke=0, fill=1)
    def line(text, top, font, size, cs, col):
        w = pdfmetrics.stringWidth(text, font, size) + cs * (len(text) - 1)
        t = c.beginText((A4[0] - w) / 2, A4[1] - top - size * 0.8); t.setFont(font, size); t.setCharSpace(cs)
        t.setFillColor(col); t.textOut(text); c.drawText(t)
    line("FRANÇAIS", LANG_TOP, "PopM", 8.5, 0, ACC_L)
    iw, ih = Image.open(cover).size
    kk = min(PEDAL_H / COVER_H, PEDAL_MAXW / COVER_W)
    dw, dh = iw * kk, ih * kk
    y0 = A4[1] - (PEDAL_TOP + (PEDAL_H - COVER_H * kk) / 2) + COVER_PAD * kk
    c.drawImage(cover, (A4[0] - dw) / 2, y0 - dh, dw, dh)
    line("AMPIRE", NAME_TOP - NAME_PT * 0.02, "Title", NAME_PT, NAME_PT * 0.5, colors.white)
    line("Chargeur de captures NAM", SUB_TOP, "Pop", SUB_PT, 1.5, colors.HexColor("#BDC4B8"))
    lw, lh = Image.open(LOGO_PNG).size
    c.drawImage(LOGO_PNG, (A4[0] - LOGO_W) / 2, LOGO_BOTTOM, LOGO_W, LOGO_W * lh / lw, mask="auto")
    c.restoreState()

doc = BaseDocTemplate(OUT, pagesize=A4, leftMargin=18 * mm, rightMargin=18 * mm, topMargin=16 * mm, bottomMargin=18 * mm,
                      title="AMPIRE - Notice v" + VERSION, author="NINE HANDS | DSP")
doc.addPageTemplates([PageTemplate(id="cover", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="fc")], onPage=cover_bg),
                      PageTemplate(id="p", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")], onPage=deco)])
doc.build(story)
print(OUT)
