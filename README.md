# GloriaComp v0.3.0


**0.3.0** : le deuxième canal (R / Side) s'affiche tout seul en Dual mono et en M/S (plus de bouton « show Side ») ; « link » s'appelle maintenant **link parameters**.
Compresseur de **Planet Gloria** (VST3, AU, AAX et une app autonome pour tester), écrit avec JUCE. Même famille visuelle que GloriaSat, GloriaVerb et GloriaVib : interface dessinée à la main sur fond écru, avec une patine d'usure très discrète (propre à chaque plugin).

L'idée : des types de compression **simples mais colorés**, au caractère **poussé exprès**, pour qu'ils sonnent vraiment différemment. Les réglages restent en place quand on change de type, pour comparer à réglages égaux. Tous les réglages marchent sur tous les types : les types courbent les temps, le genou et le détecteur, et chacun a une couleur à lui, légère et fixe. **Les cinq types sortent au même niveau** à réglages égaux (calibrés sur un mix batterie / voix / basse), même sans auto make-up : on compare des caractères, pas des volumes.

## Les types

- **DIODE** (esprit 33609) : épais et mou, genou large, release en deux temps (rapide puis une traîne lente), grave arrondi (petit plateau vers 90 Hz), harmoniques paires.
- **VCA** (esprit API 2500 / dbx 160) : sec et punchy, genou dur, détecteur rapide, presque pas de couleur.
- **FET** (esprit 1176) : agressif et rapide (attaque ×0,3), il écoute sa propre sortie (feedback), un grain un peu rugueux.
- **OPTO** (esprit LA-2A) : lisse et lent (attaque ×2, au moins 4 ms), genou très doux, release qui « se souvient » (plus il a compressé longtemps, plus il revient lentement), haut adouci.
- **VARI-MU** (esprit Fairchild) : genou énorme, le ratio monte avec le niveau, lampes chaudes (harmoniques paires), légère bosse dans le bas-médium.

## GLORIA!

Le dernier cran du **Ratio** (1.5:1, 2:1, 3:1, 4:1, 6:1, 10:1, 20:1, **GLORIA!**). L'esprit du « all buttons » du 1176, sur tous les types : au-dessus du seuil, plus fort en entrée = **moins fort** en sortie, et chaque type part dans son sens (FET qui claque et pompe, VCA qui pompe en rythme, OPTO qui respire très lentement, VARI-MU qui écrase et colle, DIODE en bouillie épaisse). Le **Mix** permet de le doser en parallèle.

## Réglages (par canal)

- **Input**, **Threshold**, **Ratio**, **Attack**, **Release**.
- **side-chain** : **HPF** (passe-haut 24 dB/oct, Off à 20 Hz), **Tilt** (+ réagit plus aux aigus, − plus aux graves), **listen** (on entend ce qu'écoute le détecteur).
- **colour** : **Sat** (saturation à lampe **des aigus seulement**, au-dessus de 2,5 kHz, en sortie ; à gauche propre, au milieu la dose de base, à droite sale ; elle ne dépend que de son potard, jamais du Ratio, de GLORIA! ni de la compression) et **Hi Boost** (plateau d'air à 18 kHz, pente douce, 0 à +8 dB, **avant** la compression : le compresseur tasse l'air ajouté).
- **output** : **Mix** (le sec est le vrai signal d'origine, sans Input ni Hi Boost), **Output**, **auto make-up** : la sortie revient au niveau de l'entrée. Deux étages : un rapide qui rend la réduction de gain moyenne (0,3 s) et retire l'Input, un fin qui compare l'entrée d'origine à la sortie (2 s, ±6 dB) pour le Hi Boost, la Sat et la couleur. Vérifié à ±0,5 dB (Input −12 à +12 dB, 1.5:1 à GLORIA!, avec Hi Boost et Sat). Les silences ne font rien remonter.
- Vumètre de réduction de gain (0 à −20 dB).

Ordre : Input → Hi Boost → compression → make-up → couleur du type → Sat → Mix → Output. Tout est suréchantillonné ×4.

## Stéréo

- **Dual mono** : L et R ont chacun leur détecteur. **Stereo** : un seul détecteur pour les deux côtés (l'image reste en place). **M/S** : Mid et Side.
- En **Dual mono** et en **M/S**, le deuxième panneau (R ou Side), **identique**, s'affiche tout seul (la fenêtre s'élargit) : le deuxième canal a ses propres réglages, type compris. Quand il apparaît, il part d'une copie du premier (le son ne saute pas). En **Stereo**, il disparaît ; en revenant en Dual mono ou M/S, il repart d'une copie fraîche du premier.
- **link parameters** : les deux canaux bougent ensemble en gardant leur **écart**. Un réglage qui arrive en butée s'y arrête, l'autre continue, et l'écart revient quand on repart dans l'autre sens. Le type, listen et auto make-up restent indépendants. Seuls les gestes faits dans la fenêtre sont recopiés (l'automation de l'hôte est laissée telle quelle).

## En-tête

- **on** : allume ou contourne tout le plugin (sans clic).
- **Presets** : comme sur les autres plugins Planet Gloria (‹ ›, liste au clic sur le nom, **Save**, **Delete**, **Init**, astérisque quand un réglage a bougé). Un preset rappelle tout sauf le bouton on ; link parameters ne recopie pas les valeurs d'un preset. Fichiers dans `Documents/Planet Gloria/GloriaComp/Presets` (ceux de la 0.1.0, rangés sous « Gloria Comp », y sont déplacés automatiquement).
- **Alt/Option + clic** sur un réglage : retour à sa valeur par défaut.

## Compiler

GitHub Actions fabrique à chaque push `GloriaComp-<version>-mac.dmg` (universel Apple Silicon + Intel, macOS 11+) et `GloriaComp-<version>-windows-setup.exe` (onglet Actions, « Artifacts »).

Tests sous Linux (hors CI) : `cmake -B build -DGLORIACOMP_TESTS=ON && cmake --build build --target ui_snapshot`, puis `build/ui_snapshot_artefacts/Release/ui_snapshot /tmp` (vérifie le niveau des types, l'auto make-up, la Sat, GLORIA!, le Hi Boost, le Mix, le M/S, link parameters, le 2e canal automatique et les presets, et enregistre des images de la fenêtre ; avec `calibrate` en 2e argument, recalcule les niveaux des types).

Polices Patrick Hand et Caveat intégrées (licence SIL Open Font License, voir `Assets/Fonts`).
