# Ampire - historique des modifications

## 1.6.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 1.6.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 1.5.3 (25 déc. 2026)
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Réglages communs à toutes les fenêtres (taille par défaut, couleurs, dossiers) : ils ne peuvent plus se perdre.
- Potards toujours nets en rotation (plus de flou).
- Menus communs avec une majuscule à chaque mot.

## 1.5.2 (25 déc. 2026)
- Écran : textes plus petits (environ 20 %), lignes plus aérées.
- Écran : les messages longs ne sont plus coupés en bas ; messages GAIN et A2 LITE plus courts.
- Écran : la marque n'est plus répétée quand elle est déjà dans le nom du modèle.

## 1.5.1 (25 déc. 2026)
- Écran et vu-mètres recouverts du même plastique, biseau compris : le reflet part du coin en haut à gauche, sans zone sombre avant lui. La façade n'a pas de reflet.
- Reflets deux fois plus discrets.
- Dégradé de l'écran continu, sans paliers, à toutes les tailles de fenêtre.
- Textes de l'écran et graduations des vu-mètres en Orbitron, comme la façade, calés sur les pixels. Un nom de capture trop long passe sur deux lignes ; les messages longs aussi.
- Textes de l'écran centrés en hauteur.
- Vu-mètres : le reflet des LEDs suit la perspective du biseau, orange, adouci, sans zone sombre en bas ; chaque LED y a son propre éclat.
- Vu-mètres : signes « - » alignés sur les traits de graduation, LEDs calées sur l'échelle.
- Menu Glow intensity & Colour : titres du nuancier à jour ; une ancienne couleur d'origine encore enregistrée laisse la place à l'ambre, une couleur choisie est gardée.

## 1.5.0 (24 déc. 2026)
- Nouvelle façade noire : deux vu-mètres dans leur fenêtre, écran large avec reflet, six potards en aluminium à cadran 0 à 10, boutons BYPASS, A2 LITE, MIXFORM et STACK.
- Textes, cadrans et LEDs nets à toutes les tailles de fenêtre.
- Potards INPUT, BASS, MIDDLE, TREBLE, GAIN, OUTPUT ; la valeur s'affiche à droite de l'écran pendant le réglage, puis disparaît.
- GAIN : gain de l'ampli sur une capture paramétrique (valeur de départ de la capture à l'ouverture), choix du palier sur une capture à paliers (départ au milieu). Il reste sur 5 avec une capture ordinaire.
- BYPASS remplace POWER : allumé, l'effet est coupé. A2 LITE remplace le potard A2 SIZE : allumé = LITE, éteint = FULL, aussi pour les captures paramétriques.
- MIXFORM : un seul bouton, qui ouvre le panneau et reste allumé quand MixForm agit sur le son. « MixForm on » dans le clic droit le met en marche ou le coupe.
- Écran : bouton bibliothèque et flèches capture précédente / suivante ; BOOST et les autres réglages d'une capture paramétrique sur la dernière ligne.
- Vu-mètres : reflet des LEDs allumées sur le bord de la fenêtre.
- Clic droit : couleur et halo des boutons allumés, couleurs des vu-mètres.
- Captures HyperA2 acceptées aussi dans un fichier .nam.
- MixForm : plus de flou de mouvement sur les potards.

## 1.4.0 (24 déc. 2026)
- Captures paramétriques à réglage continu : Ampire lit les fichiers .pnam au format HyperA2 (Gain, Bass, Middle, Treble, Boost...). Les autres formats paramétriques affichent un message dans l'écran.
- Façade : BASS, MIDDLE et TREBLE deviennent les réglages de l'ampli capturé, avec son échelle et ses valeurs de départ (pile de tonalité NAM neutre pour ces bandes) ; GAIN prend la place de A2 SIZE, la taille Full / Lite passe dans le clic droit (« A2 size »). Les réglages sans potard (BOOST, PRESENCE, MASTER, canal...) sont dans l'écran, cliquables. Captures ordinaires : façade inchangée.
- Son : les poids sont recalculés dans le traitement audio et glissent en 2 x 10 ms sans vider la mémoire du réseau (ni coupure, ni craquement ; automation exacte, même au rendu hors ligne). Charge processeur d'une capture A2 ordinaire.
- 10 nouveaux paramètres d'automation (« Capture gain », « Capture bass », « Capture boost »...) ; l'hôte affiche la valeur réelle. MIDI Learn sur chaque réglage ; un contrôleur assigné à BASS, MIDDLE ou TREBLE suit le potard, quelle que soit la capture. Projets et presets retrouvent les réglages.
- Bibliothèque, flèches, glisser-déposer et « Load a single file » acceptent les .pnam.
- Correction : à 88,2 kHz et plus avec un petit tampon audio (64 ou moins), le chargement d'une capture à 48 kHz pouvait envoyer une forte salve de bruit (le rééchantillonneur lisait au-delà de son tampon). Présent dans les versions précédentes.
- Correction : menu MIDI, « Learn: Power » est de nouveau en dernier avec la bonne icône (décalé depuis la 1.3.9).

## 1.3.10 (24 déc. 2026)
- Potard A2 SIZE / GAIN STEP : quand on change de capture avec la bibliothèque ou MixForm ouvert, il ne passe plus par-dessus la fenêtre.
- GAIN STEP : la ligne d'état affiche le palier réellement choisi (elle pouvait afficher le palier précédent).

## 1.3.9 (24 déc. 2026)
- Nouveau paramètre « Gain step », séparé de « A2 size ». Sur les captures paramétriques en paliers (conteneur de 3 modèles et plus), le potard GAIN STEP règle ce paramètre, qui démarre au palier du milieu (neutre) au lieu du palier le plus haut. A2 SIZE garde son propre réglage (FULL par défaut) pour les captures A2 à 2 tailles.
- Le potard se rattache au bon paramètre à chaque changement de capture : automation et MIDI Learn séparés (« Gain step » / « A2 size »). Les projets enregistrés avec une capture en paliers repartent au palier du milieu.

## 1.3.8 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 1.3.7 (18 déc. 2026)
- Correction des trois défauts du moteur MixForm.
- Repliement de spectre : tout MixForm tourne maintenant en suréchantillonnage x4 (filtres IIR demi-bande polyphase, latence de quelques échantillons). Sur un test de saturation forte à 15 kHz, la fréquence parasite repliée à 21 kHz baisse de 34 dB et celle à 3 kHz de 19 dB.
- Soft clip Tape A et Tape B : le terme pair créait un décalage continu (0,006 sur un sinus) ; il est retiré par un anti-DC à 5 Hz.
- Filtres : réglages lissés sur environ 20 ms (fréquences de coupure en échelle logarithmique) et coefficients recalculés tous les 32 échantillons ; le passage 12 / 48 dB/oct et la mise en ou hors service des coupe-bas / coupe-haut se font en fondu de 10 ms, sans clic.

## 1.3.6 (18 dec. 2026)
- Correction d'un plantage de REAPER au clic sur l'onglet « By sound » (versions 1.3.3 a 1.3.5) : le sous-titre de la bibliotheque lisait le nom de l'onglet dans une liste de 5 noms alors que By sound est le 6e onglet. La liste a maintenant un nom par onglet (« matches by sound »), verifie a la compilation, et l'index est borne.
- Record now : l'arret ne depend plus du traitement audio (piste non ecoutee : l'enregistrement ne reste plus bloque sur « Recording ») ; rien d'enregistre -> message « Nothing recorded: turn on monitoring on Ampire's track ».

## 1.3.5 (18 dec. 2026)
- Bibliotheque (onglet Library) : largeur des colonnes reglable en tirant les deux separateurs verticaux (curseur systeme gauche-droite, trait d'accent fin au survol et pendant le glissement, rien d'autre de dessine). La colonne des captures prend la place qui reste (420 au moins), chaque colonne garde 170 au moins. Double-clic sur un separateur : largeurs d'origine. Largeurs retenues pour toutes les fenetres.

## 1.3.4 (18 dec. 2026)
- Recherche par le son : nouveau bouton « Record now » (rond rouge et texte centres dans la case). Enregistrement sur l'instant de la guitare (avant INPUT), 30 s au plus (arret seul a 30 s), compteur et forme d'onde en direct, STOP.
- La prise tourne aussitot en boucle dans le son actuel : Play / Stop, « Redo » (on recommence), « KEEP AND SEARCH » (recherche avec la prise). Moins de 2 s : prise refusee (« Too short »).
- Pendant l'ecoute des resultats, la prise rejoue en boucle a travers chaque tone essaye, l'entree guitare coupee ; bouton « MY TAKE: ON / OFF » dans le bandeau pour revenir a la guitare en direct. STOP, KEEP et la fermeture de la bibliotheque arretent la boucle.
- La prise reste en memoire seulement (jamais dans un fichier) : effacee par Redo, une recherche avec un fichier ou le dernier riff, un changement de frequence d'echantillonnage ou la fermeture du plugin.
- « Captures only (no IR) » passe sous le titre de la fenetre de recherche.

## 1.3.3 (18 dec. 2026)
- TONE3000 : nouvel onglet « By sound » (recherche par le son, API officielle) : deposer un WAV, AIFF ou MP3 de 2 a 30 s, « Choose a file... » ou « Use my last riff » (Ampire garde en memoire les 30 dernieres secondes jouees a l'entree, avant INPUT). Les 24 captures les plus proches s'affichent avec leur pourcentage de ressemblance (« match »).
- TONE3000 : ecoute avant chargement sur toutes les tuiles de captures (bouton lecture en haut a droite) : la capture joue a la place de la votre ; bandeau « Listening » avec KEEP (synchronise le tone et charge la capture ecoutee depuis le dossier de captures) et STOP (la capture d'avant revient). Fermer la bibliotheque arrete l'ecoute. Les captures ecoutees ne vont pas dans les recentes.
- Tuiles TONE3000 : le texte ne deborde plus jamais de la tuile (titre, auteur, contenu limites a la tuile, quelle que soit la taille de la fenetre).
- Compilation macOS : fichiers model.cpp homonymes de NeuralAmpModelerCore 0.7 compiles sous des noms uniques (deja dans la release 1.3.2).

## 1.3.2 (17 dec. 2026)
- Fusion de la version GitHub (1.3.1, 19 nov.) et de la version locale du NAS (1.2.12, 17 dec.) : toutes les nouveautes des deux branches dans une seule version, publiee sur GitHub (Windows et macOS).
- De la version GitHub : menus MENU_FINAL (import / export de preset, Settings > Engine, Learn: Power en dernier, MIDI sans latching / momentary), capture introuvable retrouvee via la table de Session ou la bibliotheque (1.3.0 et 1.3.1).
- De la version locale : MixForm, moteur NAM A2 Engine, NeuralAmpModelerCore 0.7, anti-scintillement, taille par defaut, fermeture propre de REAPER (1.2.3 a 1.2.12, detail ci-dessous).
- Compilation macOS : les deux fichiers model.cpp de NeuralAmpModelerCore 0.7 (wavenet et standard/a2) sont compiles sous des noms uniques ; Xcode echouait sur « model.o » introuvable (aucun changement de son ni d'interface).

## 1.3.1 (19 nov. 2026, GitHub)
- Capture introuvable a l'ouverture d'un projet : retrouvee via la table de Session ou la bibliotheque.

## 1.3.0 (16 nov. 2026, GitHub)
- Menus du fichier MENU_FINAL : import / export de preset, Settings > Engine, Learn: Power en dernier, MIDI sans latching / momentary, Default size, Glow intensity & Colour ; footswitch MIDI en latching fixe.

## 1.2.12 (17 dec. 2026)
- Moteur A2 du plugin TONE3000 0.0.14 (15 dec. 2026) : les captures A2 (A2-Full et A2-Lite) tournent maintenant sur NAM A2 Engine (TONE3000, licence MIT), moteur C optimise (AVX2 + FMA, AVX ou SSE2 choisi selon le processeur, NEON sur Mac Apple Silicon). Mesures publiees par TONE3000 sur un Intel Core i5 sous Windows (MSVC) : A2-Full 6,6 fois plus rapide, A2-Lite 10 fois plus rapide que le chemin A2 de NeuralAmpModelerCore. Moins de charge processeur, donc moins de craquements avec plusieurs Ampire dans Octopus, et de la marge pour le surechantillonnage.
- NeuralAmpModelerCore 0.6 -> 0.7.0 (meme version que le plugin TONE3000 0.0.14, avec le point d'entree qui permet de brancher ce moteur). Captures A1, LSTM et autres : inchangees.
- Niveau de sortie : les metadonnees aberrantes d'une capture sont ignorees, comme dans le plugin TONE3000 (sonie hors de -100..0 dB, niveaux d'entree / sortie calibres hors de -60..+60 dB), au lieu de pousser le volume de facon extreme.

## 1.2.11 (6 dec. 2026)
- Panneau MixForm : les potards MixForm_4 sont remplaces par les potards d'Ampire (couronne crantee et repere qui tournent, centre d'alu brosse et reflet fixes, memes ombres que la facade d'Ampire), toujours avec flou de mouvement. Clic actif seulement sur le potard (pas sur son ombre).
- Bouton marche / arret de MixForm : quand MixForm est en service, son icone s'allume a la couleur des LED, avec un halo dose par le reglage LED glow (Off / Low / Medium / High) ; changer LED colour ou LED glow la met a jour.
- Croix de fermeture du panneau MixForm en nuances de gris neutres (plus de bleu).
- Zones LOW CUT et HIGH CUT (de chaque cote de CHARACTER) descendues un peu, avec tout leur contenu.
- Notice : numero 3 et chapitre MixForm mis a jour.

## 1.2.10 (6 dec. 2026)
- Maquette Reloaded v006 : le bouton MixForm est coupe en deux, meme style de bouton et meme decoupe dans le boitier : a gauche (120 x 120) un bouton marche / arret qui met MixForm en service ou le coupe, a droite (274 x 120) le bouton MixForm qui ouvre le panneau.
- Notice : numero 3 de l'interface et chapitre MixForm mis a jour.

## 1.2.9 (6 dec. 2026)
- Panneau MixForm refait sur le design du MixForm autonome (facade noire, RIG IN / CHARACTER / RIG OUT, accents ambre, inverseurs photo SLOPE, SOFT CLIP a lentilles, touche ON sous CHARACTER), dans le cadre de Capture Library / TONE3000 (meme taille, croix, Echap, clic hors du cadre).
- Potards MixForm_4 fluides : calques qui tournent en direct (nh::Knob) avec flou de mouvement, au lieu de la filmstrip de 128 images ; chaque commande ne redessine plus qu'elle-meme (avant : tout le panneau, ombres et flou compris, a chaque mouvement).
- Textes et graduations en vectoriel dans une image en cache (construite a l'ouverture et apres un changement de taille), nette a toutes les tailles.
- Afficheurs LOW CUT / HIGH CUT : double-clic pour taper la frequence. Ligne d'etat (valeur du reglage) a gauche de ON ; un changement de preset ne l'affiche pas.

## 1.2.8 (6 dec. 2026)
- Vu-metres IN / OUT : plus de scintillement. REAPER envoie l'audio par paquets : quand aucun paquet n'arrivait entre deux images, les LEDs retombaient puis remontaient a l'image suivante. Les vu-metres gardent maintenant la derniere valeur recue en attendant le paquet suivant (jusqu'a ~165 ms).

## 1.2.7 (6 dec. 2026)
- Potards MixForm remplaces par MixForm_4 (Knobsmith) : centre gris plus clair, index plus epais ; face du centre unie (reflet retire sur le centre, garde sur la couronne).

## 1.2.6 (5 dec. 2026)
- MixForm integre a Ampire : le bouton MixForm ouvre un panneau (meme fenetre et meme hauteur que Capture Library / TONE3000), place a la sortie d'Ampire : RIG IN (gain, PICK, TIGHTNESS), SUB / DEPTH / FOCUS / EDGE / SPARKLE / AIR, CHARACTER (Vintage.. Modern), LOW CUT / HIGH CUT (12 ou 48 dB/oct), RIG OUT (gain, SOFT CLIP Off / Clean / Tape A / Tape B), ON / OFF.
- Potards MixForm (Knobsmith, MixForm_3) avec la face du centre unie (sans degrade).
- Reglages MixForm enregistres avec le projet et les presets ; MixForm coupe par defaut (ne change pas le son des anciens projets).
- Notice : section MixForm.

## 1.2.5 (5 dec. 2026)
- Design v006 : nouveau bouton MixForm au-dessus des boutons de navigation (meme plastique, meme biseau, meme decoupe dans le boitier ; libelle Orbitron 48 px). Il ouvre un menu provisoire qui sera relie a MixForm plus tard.
- Boutons bibliotheque / capture precedente / suivante descendus, design inchange.
- Notice mise a jour (numeros de l'interface).

## 1.2.4 (30 nov. 2026)
- Fermeture de REAPER : Ampire ne bloque plus la fin du processus. Ses polices et menus ne sont plus liberes pendant le dechargement du plugin (c'est ce qui bloquait REAPER, en plus des connexions TONE3000 corrigees en 1.2.2).

## 1.2.3 (30 nov. 2026)
- Clic droit dans les champs de texte (recherche de la bibliothèque, noms de dossiers, code couleur, nom de preset) : même menu que les autres clics droits d'Ampire, même taille de fenêtre et de police (avant : menu agrandi par le zoom de l'interface).
- Taille de la fenetre : a chaque ouverture d'un projet, d'une chaine ou d'un preset, la fenetre s'ouvre a la taille par defaut choisie (clic droit > Plugin size > Default size). Une taille choisie pour une seule fenetre reste valable jusqu'a la fermeture de REAPER.

## 1.2.2 (16 nov. 2026)
- Fermeture propre : les requêtes TONE3000 en cours sont interrompues à la fermeture du plugin (REAPER ne restait plus bloqué en mémoire).

## 1.2.1 (16 nov. 2026)
- Molette : défilement de la colonne sous la souris, sans fenêtre flottante (plus de débordement ni d'en-tête qui disparaît ; sur macOS la bibliothèque ne passe plus derrière le DAW).

## 1.1.x (nov. 2026)
- Bibliothèque de captures (3 colonnes), onglet TONE3000 (API officielle, synchronisation, Re-sync), survol des noms longs, suppression avec confirmation, barres de défilement à la souris.
