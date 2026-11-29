# Kontrol Lights

*[English](README.md) · Français*

Allume les touches (light guide) d'un clavier **Komplete Kontrol S88 MK2** depuis
**Gig Performer 5** sous Windows, pour voir d'un coup d'œil les splits et les layers
de chaque rackspace. Fonctionne aussi en principe avec les S49 MK2 et S61 MK2.

Le projet contient deux pièces :

| Pièce | Fichier | Rôle |
|---|---|---|
| Extension Gig Performer | `KontrolLights.dll` | Parle au clavier en USB et affiche automatiquement les zones des blocs MIDI In |
| Plugin VST3 « Kontrol Lights Map » | `KontrolLightsMap-vst3.zip` | Fenêtre d'édition pour choisir la couleur de chaque note, une par une ou par plages |

L'extension suffit pour afficher les splits. Le plugin est optionnel.

La langue suit celle de Windows : français si Windows est en français, anglais sinon.

---

## 1. Installation

### Prérequis
- Windows 10 ou 11, 64 bits
- Gig Performer 5 (l'extension est construite avec le SDK v62)
- Un Komplete Kontrol S88 MK2 branché en USB, avec les pilotes Native Instruments installés

### Télécharger
Prends les deux fichiers dans la dernière version de la page
[Releases](https://github.com/ljadov/s88mk2-gp-lights/releases/latest) du dépôt : `KontrolLights.dll` et `KontrolLightsMap-vst3.zip`.

### Installer l'extension
1. Ferme Gig Performer.
2. Copie `KontrolLights.dll` dans `C:\ProgramData\Gig Performer\Extensions`.
   Crée le dossier s'il n'existe pas. (`C:\ProgramData` est un dossier caché :
   tape le chemin directement dans la barre d'adresse de l'Explorateur.)
3. Relance Gig Performer. Il propose de charger l'extension « Kontrol Lights » : accepte.
4. Vérifie : menu **Extensions > Kontrol Lights : test arc-en-ciel**. Les touches
   doivent s'allumer en arc-en-ciel.

### Installer le plugin Kontrol Lights Map (optionnel)
1. Décompresse `KontrolLightsMap-vst3.zip` dans `C:\Program Files\Common Files\VST3\`.
   Tu dois obtenir le dossier `C:\Program Files\Common Files\VST3\Kontrol Lights Map.vst3`.
2. Relance Gig Performer et laisse-le analyser les nouveaux plugins
   (ou lance une nouvelle analyse depuis le gestionnaire de plugins).

### Mettre à jour
Ferme Gig Performer, remplace les fichiers aux mêmes endroits, puis relance.

---

## 2. Afficher les splits automatiquement

C'est le comportement par défaut. À chaque changement de rackspace, de variation ou
de partie de chanson, l'extension lit les blocs **MIDI In** du rackspace et allume
la plage de notes acceptée par chacun (réglages Min Note / Max Note du bloc).

1. **Donne un handle à chaque bloc MIDI In** : dans la vue câblage, clic droit sur
   le bloc, puis définis son handle. Gig Performer ne montre aux extensions que les
   blocs qui ont un handle. Sans handle, le bloc est ignoré.
2. Sans indication, chaque bloc reçoit une teinte différente, dans cet ordre :
   bleu, vert, orange, violet, jaune, rouge, cyan, fuchsia, puis les 8 autres teintes.
3. Pour choisir la couleur, mets son nom dans le nom du bloc, avec la nuance si tu veux :
   « Basse bleu », « Pad violet clair », « Lead rouge sombre », « Strings mint light ».
   Tous les noms sont dans la [charte de couleurs](#4-charte-de-couleurs).
4. Les touches couvertes par plusieurs blocs (layers) s'allument en **blanc**.
5. S'il y a des blocs MIDI In du Komplete Kontrol ou en OMNI, les blocs des autres
   contrôleurs sont ignorés.

Les zones se mettent aussi à jour en direct quand un widget d'un panel bouge : par
exemple un curseur relié à la note de séparation (Min Note / Max Note) d'un bloc MIDI In.
Le widget doit avoir un handle, comme les blocs. Les widgets reliés aux paramètres de
Kontrol Lights Map (couleurs des notes, couleurs des boutons du haut, « Remplacer »,
« Laisser les lumières ») mettent le clavier à jour de la même façon.

Si tu changes la plage d'un bloc sans widget, utilise
**Extensions > Kontrol Lights : reafficher les zones**.

---

## 3. Choisir la couleur de chaque note (Kontrol Lights Map)

1. Insère « Kontrol Lights Map » dans le rackspace. Pas besoin de le câbler : il
   ne touche pas au son.
2. **Donne-lui un handle** (clic droit sur le bloc). C'est ce qui permet à
   l'extension de relire ses couleurs à chaque changement de rackspace.
3. Ouvre son éditeur :
   - clic sur une touche pour la sélectionner ;
   - glisser, ou Maj+clic, pour sélectionner une plage ;
   - Ctrl+clic pour ajouter ou retirer des notes une à une ;
   - clic sur une couleur de la palette pour l'appliquer à la sélection.
4. Le clavier se met à jour en direct pendant l'édition.

Boutons :
- **Transparent** : la touche garde la couleur de sa zone MIDI In. L'éditeur montre
  cette couleur avec des hachures.
- **Éteint** : la touche reste éteinte, même si une zone la couvre.
- **Remplacer les zones MIDI In** : seules les couleurs du plugin sont affichées.
- **Laisser les lumières à Komplete Kontrol** : dans ce rackspace, l'extension ne touche
  plus au light guide (même effet que `KK_SetYield(true)`, sans script). Enregistré avec le rackspace.
- **Tout sélectionner** et **Tout effacer**.

Les couleurs sont enregistrées avec le rackspace, comme les réglages de n'importe
quel plugin.

### Couleur des boutons du haut

La rangée « Boutons du haut (au repos) », au-dessus du clavier dans l'éditeur, règle la
couleur au repos de chacun des 8 boutons au-dessus des écrans : clique un bouton
(Ctrl+clic ou Maj+clic pour en prendre plusieurs), puis une couleur de la palette.
« Éteint » éteint son voyant ; « Transparent » le remet au réglage du menu de
l'extension. À l'appui, le voyant fait un éclair dans la même teinte, en nuance claire.
Un bouton laissé au réglage du menu est dessiné hachuré, dans la couleur du menu.
Ces couleurs suivent la carte choisie, donc la variation, comme les couleurs des touches.

### Des couleurs différentes selon la variation (parties de chanson)

Un rackspace peut contenir plusieurs Kontrol Lights Map : un par variation qui doit
avoir ses propres couleurs. L'extension choisit la carte selon la variation active.

1. Insère un Kontrol Lights Map par variation concernée.
2. Mets le **nom de la variation** dans son handle (ou son nom affiché) :
   par exemple `Map Couplet` et `Map Refrain` pour les variations « Couplet » et
   « Refrain ». On peut aussi utiliser le numéro : `Map V2` vise la 2e variation.
3. Une carte dont le nom ne vise aucune variation (par exemple `Map`) sert de carte
   par défaut pour toutes les autres variations.

Les couleurs changent dès que la variation change, donc aussi à chaque partie de
chanson. La case « Laisser les lumières à Komplete Kontrol » suit la même règle :
elle ne vaut que pour la variation de sa carte. Le diagnostic indique quelle carte
a été choisie.

Pendant l'édition, le clavier montre la carte ouverte, même si elle vise une autre
variation. Change de variation (ou utilise « reafficher les zones ») pour revenir à
l'affichage normal. Les couleurs de l'éditeur sont une approximation de celles du clavier.

---

## 4. Charte de couleurs

Le clavier offre **17 teintes** (16 couleurs et le blanc) en **4 nuances**, soit 68 couleurs.
Chaque couleur a un nom, utilisable partout : dans le nom d'un bloc MIDI In, en GPScript
et dans Kontrol Lights Map (le nom s'affiche quand la souris passe sur une couleur).

![Charte de couleurs](docs/palette.svg)

**Comment écrire un nom :** la teinte, puis éventuellement la nuance.
`bleu` (nuance vive par défaut), `bleu clair`, `bleu moyen`, `bleu sombre`.
En anglais : `blue`, `blue light`, `blue medium`, `blue dark`.
On peut aussi écrire la nuance en chiffre : `bleu 0` (sombre) à `bleu 3` (clair).
Majuscules et accents sont ignorés : `Doré`, `dore` et `DORE` sont équivalents.

| Teinte | Français | English | Clair | Vif | Moyen | Sombre |
|---|---|---|---|---|---|---|
| 1 | rouge | red | 7 | 6 | 5 | 4 |
| 2 | orange | orange | 11 | 10 | 9 | 8 |
| 3 | ambre | amber | 15 | 14 | 13 | 12 |
| 4 | doré | gold | 19 | 18 | 17 | 16 |
| 5 | jaune | yellow | 23 | 22 | 21 | 20 |
| 6 | lime | lime | 27 | 26 | 25 | 24 |
| 7 | vert | green | 31 | 30 | 29 | 28 |
| 8 | menthe | mint | 35 | 34 | 33 | 32 |
| 9 | cyan | cyan | 39 | 38 | 37 | 36 |
| 10 | turquoise | turquoise | 43 | 42 | 41 | 40 |
| 11 | bleu | blue | 47 | 46 | 45 | 44 |
| 12 | prune | plum | 51 | 50 | 49 | 48 |
| 13 | violet | violet | 55 | 54 | 53 | 52 |
| 14 | pourpre | purple | 59 | 58 | 57 | 56 |
| 15 | magenta | magenta | 63 | 62 | 61 | 60 |
| 16 | fuchsia | fuchsia | 67 | 66 | 65 | 64 |
| 17 | blanc | white | 71 | 70 | 69 | 68 |

Les nombres sont les numéros de couleur envoyés au clavier (teinte × 4 + nuance),
utilisables directement avec `KK_SetKey` et `KK_SetRange`. 0 éteint la touche.
Mots acceptés en plus : `rose` / `pink` (fuchsia), `mauve` (violet), `indigo` (prune),
`aqua` (cyan), `marine` (bleu), `foncé` / `deep` (sombre), `pâle` / `pastel` (clair).

Les couleurs de l'image sont une approximation : le rendu réel dépend des LED du clavier.

---

## 5. Cohabiter avec le plugin Komplete Kontrol

Le plugin Komplete Kontrol (via NI Hardware Integration Agent) écrit lui aussi sur
le light guide. L'extension renvoie ses couleurs toutes les 250 ms et se reconnecte
en une demi-seconde, pour reprendre la main. Un bref clignotement est possible quand
Komplete Kontrol écrit à son tour.

Dans un rackspace où tu préfères l'affichage de Komplete Kontrol, ajoute dans le
script du rackspace :

```
On Activate
   KK_SetYield(true)
End
```

L'extension ne touche alors plus aux lumières dans ce rackspace et reprend au
rackspace suivant.

Sans écrire de script : insère Kontrol Lights Map dans ce rackspace (avec un handle)
et coche **Laisser les lumières à Komplete Kontrol**.

---

## 6. Diagnostic et dépannage

Menu **Extensions > Kontrol Lights : diagnostic des blocs MIDI In**, puis ouvre le
**Script Logger** (menu Window de Gig Performer) pour lire le résultat. Il indique :
- si le clavier est connecté, et les interfaces USB Native Instruments vues par Windows ;
- le nombre d'erreurs d'écriture et la dernière erreur ;
- les blocs avec handle du rackspace et la plage lue pour chaque bloc MIDI In ;
- le plugin Kontrol Lights Map trouvé et le nombre de notes réglées.

| Symptôme | À vérifier |
|---|---|
| « L'extension est trop vieille » | Utilise la dernière `KontrolLights.dll` (SDK v62, Gig Performer 5) |
| « clavier MK2 non trouvé » | Clavier branché et allumé ; lis la liste des interfaces dans le diagnostic |
| « 0 zone(s) affichee(s) » | Les blocs MIDI In ont-ils un handle ? |
| Les lumières s'effacent dans certains rackspaces | Plugin Komplete Kontrol présent : voir la section 5 |
| Un bouton rotatif (CC) n'est plus reçu | Voir « Boutons rotatifs » ci-dessous |
| Les couleurs du plugin ne reviennent pas au changement de rackspace | Le bloc Kontrol Lights Map a-t-il un handle ? |

### Clavier en « mode MIDI » (touches toutes bleues) sans plugin Komplete Kontrol

Quand aucun plugin Komplete Kontrol n'est chargé, le service Native Instruments remet
le clavier en mode MIDI : toutes les touches redeviennent bleues. L'extension renvoie
chaque seconde le message qui repasse le clavier en mode light guide, ce qui suffit
(vérifié sur un S88 MK2 sous Windows). Si les touches restent bleues malgré tout, le dernier recours est d'arrêter les
services Native Instruments (Windows : `services.msc`, chercher « NI Hardware Service »,
« NI Host Integration Agent » et « NTK Daemon » ; noms à vérifier sur ta machine).
Contrepartie : le plugin Komplete Kontrol ne pilote plus le clavier (boutons, écrans,
navigation) tant que ces services sont arrêtés. Les notes MIDI fonctionnent toujours.

### Boutons rotatifs (CC) qui ne répondent plus

Pour piloter le light guide, l'extension passe le clavier dans le même mode que le
logiciel Komplete Kontrol. Dans ce mode, le clavier n'envoie plus les CC MIDI de ses
8 boutons rotatifs : il les envoie par USB. L'extension les lit et les renvoie à
Gig Performer comme des CC MIDI venant de l'entrée « Komplete Kontrol - 1 »
(bouton 1 = CC 14 ... bouton 8 = CC 21, canal 1, comme le modèle MIDI par défaut).
Le MIDI Learn de Gig Performer fonctionne donc comme avant.

- Autres numéros de CC : `KK_SetKnobCC(1, 74, 1)` (bouton, CC, canal).
- Trop lent ou trop rapide : `KK_SetKnobSensitivity(2)` (plus petit = plus rapide, 4 par défaut).
- Valeur de départ d'un bouton : `KK_SetKnobValue(1, 64)`.
- Entrée MIDI qui reçoit les CC : détectée seule ; sinon `KK_SetKnobMidiDevice("Komplete Kontrol - 1")`.
- Le diagnostic affiche les derniers messages USB des boutons et l'entrée MIDI utilisée.

**Voyants selon les song parts (par défaut) :** en mode setlist, les voyants des 8 boutons
au-dessus des écrans montrent les 8 premières song parts de la chanson en cours : sombre si
la song part existe, lumineux quand elle est active, éteint sinon. Les boutons envoient
toujours leurs CC : le choix de la song part reste dans le Rig Manager (et marche aussi
avec un autre clavier). Pour désactiver : **Extensions > Kontrol Lights : voyants des
boutons selon les song parts, oui / non** (enregistré).

Les 8 boutons au-dessus des écrans sont renvoyés en CC : bouton 1 = CC 112 ...
bouton 8 = CC 119, canal 1, une seule valeur (127) à chaque appui et rien au relâchement. Leurs voyants
restent faiblement allumés en tout temps (blanc par défaut) et font un bref éclair à chaque appui.
Ils utilisent la même charte de couleurs que les touches.

- Autres numéros : `KK_SetButtonCC(1, 80, 1)` (bouton, CC, canal).
- Mode bascule (un appui = 127, l'appui suivant = 0, voyant allumé à 127) : `KK_SetButtonToggle(1, true)`.
- Allumer ou éteindre un voyant depuis un script : `KK_SetButtonLight(1, true)`.
- Couleurs d'un bouton (0 = tous) au repos et à l'appui : `KK_SetButtonColor(1, KK_ColorByName("bleu sombre"), KK_ColorByName("bleu clair"))`.

Réglages sans script, dans le menu **Extensions** de Gig Performer (le résultat
s'affiche dans le Script Logger et est enregistré pour les prochaines séances) :
- « couleur des boutons du haut, suivante / précédente » (les 17 couleurs de la charte) ;
- « voyants des boutons au repos plus forts / plus faibles » (éteints, sombre, moyen, vif, clair) ;
- « boutons du haut, alterner appui simple / bascule » ;
- « voyants des boutons selon les song parts, oui / non ».

Les CC ne sont pas renvoyés quand la case « Laisser les lumières à Komplete Kontrol »
est cochée (ou `KK_SetYield(true)`), puisque le clavier les envoie alors lui-même.

Test sans Gig Performer : installe Python, puis `pip install hidapi` et
`python tools/test_lightguide.py`. Le script liste les interfaces USB du clavier et
fait un balayage arc-en-ciel.

---

## 7. Fonctions GPScript

Utilisables dans les scripts de rackspace, de chanson, de gig et les scriptlets.

| Fonction | Rôle |
|---|---|
| `KK_SetKeyByName(note, name)` | allume une touche avec une couleur nommée : `KK_SetKeyByName(60, "bleu clair")` |
| `KK_SetRangeByName(low, high, name)` | allume une plage avec une couleur nommée |
| `KK_ColorByName(name)` | renvoie le numéro d'une couleur nommée (0 si le nom est inconnu) |
| `KK_SetKey(note, color)` | allume une touche (note MIDI ; 21 = A0, la plus grave du S88) |
| `KK_SetRange(low, high, color)` | allume une plage, bornes incluses |
| `KK_Clear()` | éteint tout |
| `KK_Color(hue, shade)` | renvoie une couleur par numéros : teinte 1 à 17, nuance 0 (sombre) à 3 (clair) |
| `KK_IsConnected()` | vrai si le clavier est détecté |
| `KK_SetAutoZones(bool)` | active ou désactive les zones automatiques (actives par défaut) |
| `KK_RefreshZones()` | relit les blocs MIDI In et réaffiche |
| `KK_SetZoneColor(handle, color)` | force la couleur de la zone d'un bloc MIDI In dans ce rackspace : `KK_SetZoneColor("Basse", KK_ColorByName("bleu clair"))` |
| `KK_SetYield(bool)` | `true` : laisse le light guide au plugin Komplete Kontrol dans ce rackspace |
| `KK_SetButtonCC(button, cc, channel)` | bouton du haut 1 à 8 → CC et canal (par défaut CC 112 à 119, canal 1) |
| `KK_SetButtonToggle(button, bool)` | `true` : chaque appui bascule entre 127 et 0 |
| `KK_SetButtonColor(button, idle, active)` | couleurs d'un bouton du haut (0 = tous) au repos et à l'appui |
| `KK_SetButtonLight(button, bool)` | allume ou éteint le voyant d'un bouton du haut |
| `KK_SetKnobCC(knob, cc, channel)` | bouton rotatif 1 à 8 → CC et canal (par défaut CC 14 à 21, canal 1) |
| `KK_SetKnobSensitivity(n)` | sensibilité des boutons rotatifs (4 par défaut, plus petit = plus rapide) |
| `KK_SetKnobValue(knob, value)` | valeur de départ 0 à 127 d'un bouton rotatif |
| `KK_SetKnobsToMidi(bool)` | active ou désactive l'envoi des boutons rotatifs en CC (actif par défaut) |
| `KK_SetKnobMidiDevice(name)` | entrée MIDI qui reçoit ces CC (vide = automatique) |
| `KK_SetAutoClear(bool)` | éteint tout à chaque rackspace (quand les zones automatiques sont désactivées) |

Exemple : `scripts/example_rackspace.gpscript`.

---

## 8. Compiler soi-même

**Extension** (dossier racine) :
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --install build --config Release   # copie la DLL dans le dossier Extensions
```

**Plugin** (dossier `plugin/`, JUCE 7.0.12 téléchargé automatiquement) :
```
cmake -S plugin -B build-plugin -DCMAKE_BUILD_TYPE=Release
cmake --build build-plugin --config Release
```

Sous Windows : Visual Studio 2022 et CMake. Depuis Linux, ajoute
`-DCMAKE_TOOLCHAIN_FILE=mingw-toolchain.cmake` (MinGW-w64) ; c'est ainsi que les
binaires de la release ont été produits.

## Organisation du code

| Dossier | Contenu |
|---|---|
| `src/` | Extension : `LibMain` (lien avec Gig Performer), `KontrolDevice` (USB HID), `Zones` (calcul des zones) |
| `plugin/` | Plugin VST3 Kontrol Lights Map (JUCE) |
| `shared/` | Format de la mémoire partagée entre l'extension et le plugin |
| `scripts/` | Exemple de script GPScript |
| `tools/` | Test Python du clavier, tests unitaires, génération de `docs/palette.svg` |
| `docs/` | Image de la charte de couleurs |

## Limites connues
- Le protocole USB du light guide n'est pas documenté par Native Instruments ; il
  vient de [SynthesiaKontrol](https://github.com/ojacques/SynthesiaKontrol).
- La palette affichée par le plugin est une approximation des couleurs du clavier.
- La transposition d'un bloc MIDI In n'est pas prise en compte : la zone affichée
  est la plage de notes acceptée par le bloc.
