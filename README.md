# MODULE-SXT

**Synthétiseur gratuit et libre : le moteur de Surge XT, avec l'interface des machines ANKS Labs, un séquenceur et 250 presets Surge choisis pour la techno, l'indus, l'électro, l'ambient et l'IDM.** Plugin **VST3** pour Ableton Live et **application autonome**, pour Windows 64 bits. Par **ANKS Labs**.

[![Télécharger la dernière version](https://img.shields.io/badge/T%C3%A9l%C3%A9charger-derni%C3%A8re%20version-2ea44f?style=for-the-badge)](../../releases/latest)

[Mode d'emploi](MODE_D_EMPLOI.md) · [Installer](#installer-en-3-étapes) · [Ce qu'il y a dedans](#ce-quil-y-a-dedans) · [Historique](#historique-des-versions) · [Licence](#licence-et-crédits)

![MODULE-SXT : la page OSC](docs/cockpit.png)

![MODULE-SXT : la BANQUE](docs/banque.png)

## Ce que c'est

MODULE-SXT est pensé pour l'électro, la techno et l'industriel : basses, textures, nappes, sons robotiques ou malsains. Il tourne sur le moteur de **Surge XT** :

- **Trois oscillateurs** de Surge (Classic, Modern, Wavetable, Window, Sine, FM2, FM3, S&H, Alias, Twist), **deux filtres** parmi plus de 30 modèles, **plus de 40 saturations**, **12 LFO** (dont MSEG), **4 emplacements d'effets** parmi une trentaine (Nimbus, Combulator, Treemonster, Bonsai, réverbes, delays…).
- **8 pistes d'accompagnement** (boucles WAV calées sur le tempo, M / S / niveau) et le **BOUNCE** du synthé vers une piste vide, comme dans MODULAR. Chaque bounce est aussi enregistré en WAV.
- **L'interface des machines ANKS Labs** : pistes à gauche, synthé au centre (familles en onglets), séquenceur en bas. La fenêtre tient dans l'écran et se redimensionne.
- **Une BANQUE pour voyager dans les sons** : familles, recherche, flèches haut / bas pour écouter le suivant. Le séquenceur continue de jouer quand on change de son.
- **Un séquenceur** (jusqu'à 64 pas, 8 motifs, voie MOD) et le clavier à l'écran.
- **250 presets de Surge XT** choisis pour la techno, l'indus, l'électro, l'EBM, l'ambient et l'IDM, rangés en 8 familles, **dans le programme** : l'application autonome les a, rien à copier. Ils sonnent comme dans Surge, puisque c'est le même moteur.
- **Gratuit**, sans banque de sons. Dans Ableton, il apparaît sous *Plug-ins > VST3 > ANKS Labs*.

## Installer en 3 étapes

Clique sur le bouton vert **Télécharger** en haut de cette page. Dans « Assets » :

| Fichier | À quoi ça sert |
|---|---|
| `MODULE-SXT-Standalone-vX.exe` | **L'application autonome**, avec les 250 presets dedans. Tu la télécharges, tu la lances, rien à installer. |
| `MODULE-SXT-vX-Windows.zip` | Le **plugin VST3** pour Ableton, avec l'application, un LISEZ-MOI, le mode d'emploi et la licence. |
| `MODULE-SXT-MaschinePlus-Linux-x64.zip` | L'instrument pour la **Maschine+**, avec les 250 sons dedans. Installation et réglages : [docs/MASCHINE_PLUS.md](docs/MASCHINE_PLUS.md). |

**Plugin dans Ableton**
1. Télécharge `MODULE-SXT-vX-Windows.zip`, clic droit, *Extraire tout*.
2. Copie le dossier `MODULE-SXT.vst3` dans `C:\Program Files\Common Files\VST3`.
3. Dans Ableton : *Préférences > Plug-ins > Rescan*. MODULE-SXT est dans *Plug-ins > VST3 > ANKS Labs*.

**Application autonome** : double-clique, puis *Options > Audio/MIDI* pour choisir ta sortie audio. Bouton **CLAVIER** pour jouer avec les touches de l'ordinateur.

## Ce qu'il y a dedans

| Bloc | Contenu |
|---|---|
| **OSC 1 / 2 / 3** | Type au choix (Classic, Modern, Wavetable, Window, Sine, FM2, FM3, S&H, Alias, Twist). |
| **MIXEUR / FM** | Niveaux, bruit coloré, deux ring mods, FM entre oscillateurs. |
| **FILTRES / SATURATION** | 2 filtres (Ladder, OB-Xd, K35, Diode, Comb, Warp, Tri-pole…), 8 branchements, waveshaper, réinjection. |
| **ENVELOPPES / JEU** | Volume et filtre ; poly / mono, glide, bend, dérive, vélocité, largeur. |
| **LFO / SOURCES** | 6 LFO par note + 6 LFO de scène (formes, MSEG, enveloppe…), 28 sources à brancher sur les potards (clic droit). |
| **8 MACROS** | Comme dans MODULAR : manuel, geste enregistré (REC) en boucle, LFO, dessin ; Min / Max ; MIDI appris ; ASSIGNER puis tourner les potards à piloter. |
| **EFFETS** | 2 inserts + 2 globaux, une trentaine de types. |
| **PISTES** | 8 boucles WAV / AIFF / FLAC calées sur le tempo (1 à 16 mesures), M, S, niveau ; BOUNCE du synthé (1, 2, 4, 8 mesures) vers la 1re piste vide ; COUPER SYNTHE. |
| **KINETAKT** | Le séquenceur de MODULAR (façon Elektron) : pistes 1-8 = boucles, piste 16 = synthé ; 16 séquences, 1 à 64 pas, verrous, conditions, scènes, LIVE REC ; page **SONG** pour l'arrangement. Il continue quand on change de son. |
| **BANQUE** | Les 250 sons par famille, recherche, flèches haut / bas pour écouter le suivant. |

Tous les réglages du moteur sont automatisables dans Ableton.

## Historique des versions

| Version | Contenu |
|---|---|
| **1.3.1** | **MODULE-SXT sur la Maschine+** : le même moteur et les 250 sons, en instrument, joué par les pads et réglé par 15 pages de potards. Le son de la version Windows ne change pas. |
| **1.3.0** | **Repris de MODULAR** : les **8 macros** avec toutes leurs fonctions (geste REC, LFO, dessin, Min / Max, MIDI appris, ASSIGNER), le séquenceur **KINETAKT** (vue complète + bandeau de la piste synthé) à la place de l'ancien séquenceur, et sa page **SONG** pour l'arrangement. Les boucles 1-8 peuvent être déclenchées par les pas. Les anciens projets sont convertis. |
| **1.2.0** | **8 pistes d'accompagnement + BOUNCE** (comme MODULAR), **COUPER SYNTHE**, **PLAY / STOP et tempo** en haut. **Séquenceur** : swing, décalage, répétitions et conditions par pas, éditeur des voies. **Interface resserrée** : logo ANKS, familles en onglets, petits potards, les 3 oscillateurs côte à côte, plus de bande de couleur. Les presets (SAVE) ne contiennent plus le motif ni les pistes ; le projet Ableton, si. |
| **1.1.2** | **Oscillateurs 2 et 3** : ils étaient coupés dans le mixeur (réglage de départ de Surge). L'interrupteur **ACTIF / COUPE** est maintenant sur la page de chaque oscillateur, et toucher un niveau rallume la source coupée. L'Init a ses 3 oscillateurs actifs. |
| **1.1.1** | **Corrections** : plus de plantage quand on change de son pendant que le séquenceur joue, et le séquenceur ne s'arrête plus. **Nouvelle interface** sur le modèle des machines ANKS Labs (familles, deux écrans, macros, sortie, séquenceur toujours visible), qui tient dans l'écran. **BANQUE** : familles, recherche, flèches pour écouter. |
| **1.1.0** | **Moteur Surge seul** : l'oscillateur MS2 et tous les anciens sons MS sont retirés. **250 presets Surge** choisis (8 familles), rangés **dans le programme** : l'application autonome les a. |
| **1.0.1** | Le synthé prend le nom du dépôt : **MODULE-SXT** (nom dans Ableton, fichiers, en-tête). |
| 1.0.0 | **Première version dans ce dépôt** (encore nommée MS2) : le moteur est celui de Surge XT 1.3.4, avec l'oscillateur MS2 intégré au moteur ; page cockpit (types d'oscillateur, 2 filtres, waveshaper, 12 LFO, 4 effets, sources à glisser) ; séquenceur MS2 ; 56 sons de MS2 0.6 convertis + 8 sons HYBRIDE ; **2 383 presets de Surge XT** (menu SURGE > famille > auteur) ; anciens projets et presets MS2 convertis au chargement. Licence GPL-3.0. |
| *versions précédentes* | *dans le dépôt MS2 :* |
| 0.6.1 | Nom du preset relu, MES PRESETS, VARIER, courbe SUR LA MESURE, copier / coller de courbe. |
| 0.6.0 | Vue MOD sur chaque oscillateur (LFO + courbe à points), presets MOUVANT. |
| 0.5.x | Oscillateur C, MORPH sur 3 tables. Renommage MS0 → MS2. |

Les versions 0.x restent téléchargeables dans *Releases*.

## Licence et crédits

MODULE-SXT est un **logiciel libre sous licence GPL-3.0** (fichier [LICENSE](LICENSE)). Le séquenceur KINETAKT et les macros viennent de MODULAR (ANKS Labs) ; KINETAKT est sous **AGPL-3.0** ([third_party/kinetakt](third_party/kinetakt)). Son moteur est **Surge XT** (Surge Synth Team, https://github.com/surge-synthesizer/surge), à l'origine créé par Claes Johanson / Vember Audio, avec ses bibliothèques (sst-filters, sst-waveshapers, sst-effects, Mutable Instruments Plaits et Clouds, Airwindows, LuaJIT…). MODULE-SXT utilise Surge XT 1.3.4 sans modification (seul un petit correctif de compilation : [surge-patch/surge-build.patch](surge-patch/surge-build.patch)).

## Compiler soi-même

```
git clone --recursive https://github.com/olivershadd-star/MODULE-SXT
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target MS2_VST3 MS2_Standalone
```

## Attribution / Paternité

**Aniki Shad / ANKS Labs — MODULE-SXT.** Si vous réutilisez les contributions originales d'ANKS Labs lorsque la licence le permet, merci de citer leur auteur et [le projet source](https://github.com/olivershadd-star/MODULE-SXT). Respectez les licences et crédits des tiers. Cette mention ne change pas la licence du dépôt.

If you reuse original ANKS Labs contributions where permitted, please credit **Aniki Shad / ANKS Labs** and link to the original project. Preserve third-party notices and applicable licences. This notice does not grant additional rights or change the project's licence.
