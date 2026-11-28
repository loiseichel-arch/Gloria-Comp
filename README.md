# Gloria Comp v0.1.0

Compresseur de **Planet Gloria** (VST3, AU, AAX et une app autonome pour tester), écrit avec JUCE. Même famille visuelle que Slapdash, Malade et Gloriaverb : interface dessinée à la main.

L'idée : des types de compression **simples mais colorés**, au caractère **poussé exprès**, pour qu'ils sonnent vraiment différemment. Les réglages restent en place quand on change de type, pour comparer à réglages égaux. Tous les réglages marchent sur tous les types : les types courbent les temps, le genou, le détecteur et la couleur, ils ne bloquent rien.

## Les types

- **DIODE** (esprit 33609) : épais et mou, genou large, release en deux temps (rapide puis une traîne lente), grave arrondi (petit plateau vers 90 Hz), beaucoup d'harmoniques paires.
- **VCA** (esprit API 2500 / dbx 160) : sec et punchy, genou dur, détecteur rapide, presque pas de couleur.
- **FET** (esprit 1176) : agressif et rapide (attaque ×0,3), il écoute sa propre sortie (feedback), la distorsion grandit avec la compression.
- **OPTO** (esprit LA-2A) : lisse et lent (attaque ×2, au moins 4 ms), genou très doux, release qui « se souvient » (plus il a compressé longtemps, plus il revient lentement), haut adouci.
- **VARI-MU** (esprit Fairchild) : genou énorme, le ratio monte avec le niveau, lampes chaudes (harmoniques paires), petite bosse dans le bas-médium.

## GLORIA!

Le dernier cran du **Ratio** (1.5:1, 2:1, 3:1, 4:1, 6:1, 10:1, 20:1, **GLORIA!**). L'esprit du « all buttons » du 1176, sur tous les types : au-dessus du seuil, plus fort en entrée = **moins fort** en sortie, la saturation monte fort avec la compression, et chaque type part dans son sens (FET qui claque et pompe, VCA qui pompe en rythme, OPTO qui respire très lentement, VARI-MU qui écrase et colle, DIODE en bouillie épaisse). Le **Mix** permet de le doser en parallèle.

## Réglages (par canal)

- **Input**, **Threshold**, **Ratio**, **Attack**, **Release**.
- **side-chain** : **HPF** (passe-haut 24 dB/oct, Off à 20 Hz), **Tilt** (+ réagit plus aux aigus, − plus aux graves), **listen** (on entend ce qu'écoute le détecteur).
- **colour** : **Sat** (à gauche propre, au milieu la couleur du type, à droite sale) et **Hi Boost** (plateau d'air à 18 kHz, pente douce, 0 à +8 dB, **avant** la compression : le compresseur tasse l'air ajouté).
- **output** : **Mix** (le sec est le vrai signal d'origine, sans Input ni Hi Boost), **Output**, **auto make-up** (remonte de la moitié de ce que la courbe enlève à 0 dBFS).
- Vumètre de réduction de gain (0 à −20 dB).

Ordre : Input → Hi Boost → compression → make-up → couleur (Sat) → Mix → Output. Tout est suréchantillonné ×4.

## Stéréo

- **Dual mono** : L et R ont chacun leur détecteur. **Stereo** : un seul détecteur pour les deux côtés (l'image reste en place). **M/S** : Mid et Side.
- En Dual mono et M/S, **show R / show Side** déplie un deuxième panneau **identique** (la fenêtre s'élargit) : le deuxième canal a ses propres réglages, type compris. Au dépliage, il part d'une copie du premier (le son ne saute pas). Replié, il suit le premier canal.
- **link** : les deux canaux bougent ensemble en gardant leur **écart**. Un réglage qui arrive en butée s'y arrête, l'autre continue, et l'écart revient quand on repart dans l'autre sens. Le type, listen et auto make-up restent indépendants. Seuls les gestes faits dans la fenêtre sont recopiés (l'automation de l'hôte est laissée telle quelle).

## En-tête

- **on** : allume ou contourne tout le plugin (sans clic).
- **Presets** : comme sur les autres plugins Planet Gloria (‹ ›, liste au clic sur le nom, **Save**, **Delete**, **Init**, astérisque quand un réglage a bougé). Un preset rappelle tout sauf le bouton on ; link ne recopie pas les valeurs d'un preset. Fichiers dans `Documents/Planet Gloria/Gloria Comp/Presets`.
- **Alt/Option + clic** sur un réglage : retour à sa valeur par défaut.

## Compiler

GitHub Actions fabrique à chaque push `GloriaComp-<version>-mac.dmg` (universel Apple Silicon + Intel, macOS 11+) et `GloriaComp-<version>-windows-setup.exe` (onglet Actions, « Artifacts »).

Tests sous Linux (hors CI) : `cmake -B build -DGLORIACOMP_TESTS=ON && cmake --build build --target ui_snapshot`, puis `build/ui_snapshot_artefacts/Release/ui_snapshot /tmp` (vérifie les types, GLORIA!, le Hi Boost, le Mix, le M/S, link et les presets, et enregistre des images de la fenêtre).

Polices Patrick Hand et Caveat intégrées (licence SIL Open Font License, voir `Assets/Fonts`).
