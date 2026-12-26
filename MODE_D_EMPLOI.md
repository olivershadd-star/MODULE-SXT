# MODULE-SXT — Mode d'emploi

*MODULE-SXT par ANKS Labs, version 1.2.x. Le moteur de Surge XT, avec l'interface des machines ANKS Labs, un séquenceur et 250 presets Surge choisis.*

---

## 1. En deux minutes

1. Ouvre MODULE-SXT dans Ableton (Plug-ins > VST3 > ANKS Labs > MODULE-SXT) et joue quelques notes.
2. Clique sur **BANQUE** : les 250 sons Surge sont rangés par famille (BASSES, SEQUENCES / STABS, RYTHMES / PERCUSSIONS, LEADS, NAPPES, AMBIENT / ATMOSPHERES, TEXTURES / INDUS, IDM / EXPERIMENTAL). Clique sur un son pour l'écouter, puis **flèches haut / bas** pour passer au suivant. La case de recherche trouve un son par son nom ou son auteur.
3. Les flèches `<` `>` passent d'un preset à l'autre ; **VARIER** fait bouger le son (Maj + clic = plus fort).
4. Tourne les potards : on glisse vers le haut ou le bas, **Maj** pour aller finement, **double-clic** pour revenir à la valeur par défaut.
5. Pour faire bouger un potard tout seul : **clic droit sur le potard > Brancher une source** (LFO 1, ENV FILTRE, MACRO 1…), ou page **SOURCES**.

---

## 2. L'écran

| Zone | Contenu |
|---|---|
| En-tête | logo, `<` **liste des presets** (rangée par famille) `>`, **BANQUE**, **SAVE**, **VARIER**, **PLAY / STOP**, **tempo**, **COUPER SYNTHE**, oscilloscope, **VOLUME**, vumètre |
| Gauche : PISTES | les **8 pistes d'accompagnement** et le **BOUNCE** |
| Centre | le synthé ; les onglets en haut choisissent la famille : **OSC, MIXEUR, FILTRES, ENV, LFO, EFFETS, JEU, SOURCES, BANQUE, MES PRESETS** |
| Bas | le **SÉQUENCEUR** : il continue de jouer quand tu changes de son |

La fenêtre s'ouvre à une taille qui tient dans ton écran. Tu peux l'agrandir ou la réduire en tirant le coin en bas à droite.

## 2 bis. Pistes d'accompagnement et bounce

- **Clic sur « vide - charger »** : choisis une boucle (WAV, AIFF, FLAC, jusqu'à 60 secondes). Sa longueur en mesures est estimée d'après sa durée et le tempo ; corrige-la dans la liste (1, 2, 4, 8, 16 m) si besoin. Clic sur le nom d'une piste pleine : charger un autre fichier, montrer le fichier, vider.
- Les pistes jouent avec **PLAY**, calées sur le tempo. À un autre tempo que celui d'origine, la boucle est accélérée ou ralentie (sa hauteur suit, comme sur un vieux sampler).
- **M** : muet. **S** : solo (on peut en mettre plusieurs). Réglette : niveau de la piste. **X** : vider. **NIVEAU DES PISTES** : toutes les pistes ensemble.
- **BOUNCE** : choisis la durée (1, 2, 4 ou 8 mesures) puis clic. La 1re piste vide est réservée. Si la lecture tourne, la capture part au **début de la mesure suivante** ; sinon, appuie sur PLAY. Le synthé est capturé avec ses effets, **jamais les pistes**. À la fin, la boucle arrive dans la piste et un **WAV** est enregistré dans `Documents\ANKS Labs\MODULE-SXT\Bounces` (bouton **DOSSIER**). Re-clic sur BOUNCE : annule.
- Arrêter la lecture, changer le tempo ou couper le synthé pendant la capture l'abandonne : rien n'est écrasé.
- **COUPER SYNTHE** (en haut) : on n'entend plus que les pistes, le séquenceur continue. Pratique pour préparer le son suivant.
- Les pistes sont enregistrées avec le **projet Ableton** (par leurs fichiers WAV), pas dans les presets.

Le moteur est celui de Surge XT : c'est la « scène A » de Surge qui joue. Tous ses réglages sont aussi visibles par Ableton (automation).

---

## 3. Les oscillateurs

Chaque oscillateur a un **type** (liste en haut à droite du bloc). Le bloc se réorganise selon le type choisi : il montre ses listes de choix puis ses potards, plus **OCTAVE** et **ACCORD**.

| Type | En deux mots |
|---|---|
| Classic, Modern | formes analogiques (scie, carré, triangle), sync, sous-oscillateur |
| Wavetable, Window | tables d'onde de Surge (tu peux charger les tiennes avec Surge) |
| Sine, FM2, FM3 | sinus et FM |
| S&H Noise, Alias | bruit échantillonné, sons numériques sales |
| Twist | les moteurs de synthèse du module Plaits (sauf les moteurs de modélisation physique) |

L'entrée audio et l'oscillateur String de Surge (modélisation physique) ne sont pas proposés.

---

## 4. Mixeur / FM

Chaque source (OSC 1, 2, 3, BRUIT, RING) a un interrupteur **ACTIF / COUPE** : une source coupée ne fait aucun son, même avec son niveau à fond. Il est aussi en haut de la page de chaque oscillateur. **Toucher le niveau d'une source coupée la rallume.**

- **OSC 1, OSC 2, OSC 3, BRUIT** : niveaux. **COULEUR** : couleur du bruit.
- **RING 1x2, RING 2x3** : modulation en anneau entre oscillateurs.
- **FM** et la liste à côté : qui module qui (2 > 1, 3 > 2 > 1, 2 et 3 > 1) et combien.

---

## 5. Filtres et saturation

- Deux filtres. Pour chacun : **type** (plus de 30 : passe-bas 12 / 24 dB, Ladder, OB-Xd, K35, Diode, Comb, Cutoff Warp, Resonance Warp, Tri-pole…), **variante**, **CUTOFF**, **RESO**, **ENV** (quantité d'enveloppe de filtre), **CLAVIER** (suivi de note).
- La liste en haut à droite choisit le **branchement** des deux filtres (série, parallèle, stéréo, en anneau…).
- La liste en dessous choisit le **waveshaper** (plus de 40 saturations, plis, fuzz…), **DRIVE** règle sa force.
- **BALANCE** : équilibre entre les deux filtres ; **RETOUR** : réinjection (sons qui sifflent ou grondent).

---

## 6. Enveloppes et jeu

- **ENVELOPPES** : en haut le volume, en bas le filtre (ATTAQUE, DECAY, MAINTIEN, RELACHE).
- **JEU** : POLY / MONO (plusieurs modes), GLIDE, BEND (plage du pitch bend), DERIVE (instabilité analogique), VELOCITE, PAN, LARGEUR, HAUTEUR.

---

## 7. Modulation

### Brancher une source

- **Clic droit sur un potard > Brancher une source** : la source choisie module ce potard à 25 %. Un arc violet autour du potard montre sa course. Le même menu liste les modulations déjà branchées, avec des quantités toutes prêtes et « Supprimer ».
- Page **SOURCES** : **glisse une pastille sur un potard** (des potards sont proposés sur la page même), ou **clic sur une pastille** pour l'« armer ». Tant qu'elle est armée, **glisser n'importe quel potard, sur n'importe quelle page, règle sa quantité de modulation** (de −100 % à +100 %) ; **double-clic** sur le potard enlève cette modulation. Re-clic sur la pastille pour la désarmer.

### Les sources

| Pastilles | Ce que c'est |
|---|---|
| LFO 1 à 6 | LFO par note (chaque note a le sien) |
| S-LFO 1 à 6 | LFO de scène (un seul pour toutes les notes) |
| ENV AMPLI, ENV FILTRE | les deux enveloppes |
| VELOCITE, NOTE, MOLETTE, AFTERTOUCH, ALEA, ALTERNE | jeu et hasard |
| MACRO 1 à 7 | les macros (automatisables dans Ableton) |
| SEQ MOD | la voie MOD du séquenceur |

### Régler un LFO

Page **LFO** : choisis le LFO avec les onglets **LFO 1 … LFO 6, S-LFO 1 … S-LFO 6**. Tu règles : la **forme** (sinus, triangle, carré, rampe, bruit, S&H, enveloppe, step seq, **MSEG**, formule), le **déclenchement** (à chaque note, libre, au hasard), **unipolaire** ou non, **VITESSE**, **QUANTITE**, **FORME** (déformation), **PHASE**, puis son enveloppe (DELAI, ATTAQUE, TENUE, DECAY, MAINTIEN, RELACHE).

Dans cette version, l'interface ne contient pas encore d'éditeur de MSEG point par point.

---

## 8. Effets

Quatre emplacements : **INSERT 1**, **INSERT 2** (sur le son du synthé) et **GLOBAL 1**, **GLOBAL 2** (à la fin). Pour chacun : la liste du type (Delay, Reverb 1 et 2, Spring Reverb, Phaser, Flanger, Chorus, Ensemble, Rotary, Distortion, Waveshaper, Bonsai, Tape, EQ, Exciter, Frequency Shifter, Ring Mod, Resonator, Combulator, Nimbus, Treemonster, Neuron, Airwindows…) puis ses réglages.

---

## 9. Séquenceur

Le séquenceur est en bas. La grille fait jusqu'à 4 mesures de 16 pas. **Il continue de jouer quand tu changes de son** : c'est fait pour écouter les presets sur une boucle.

- **Clic** sur un pas : l'allume ou l'éteint. **Glisser vers le haut / le bas** (ou molette) : change la note. **Clic droit** : efface.
- **PLAY / STOP** et le **tempo** sont en haut (calés sur Ableton quand il joue). **REC** : les notes jouées s'écrivent sur le pas le plus proche.
- Listes : longueur (**1 à 4 mesures**) et vitesse (**1/8, 1/16, 1/32**). **1 à 8** : les 8 motifs ; **<< >>** : décale le motif ; **EFFACER** : vide le motif.
- **GATE** : durée des notes ; **SWING** : retarde un pas sur deux (50 % = droit).
- **Les voies** (sous la grille) : choisis **NOTE, VELO, DUREE, PROBA, GLISSE, MOD, DECALAGE, REPETE** ou **CONDITION**, puis dessine les valeurs des 64 pas à la souris (clic droit = valeur de départ). **DECALAGE** avance ou retarde un pas (jusqu'à un demi-pas). **REPETE** rejoue la note 1 à 8 fois dans le pas. **CONDITION** : TOUJOURS, 1:2 (un tour sur deux), 2:2, 1:3 … 4:4, 1ER (seulement au premier tour), PAS 1ER.
- **CLAVIER** remplace la grille par un clavier à jouer à la souris.
- La voie **MOD** du séquenceur pilote la source **SEQ MOD** (macro 8).

---

## 10. Presets et VARIER

- **Les presets** : **Init** (un oscillateur Classic, point de départ), puis **250 sons de Surge XT** choisis pour la techno, l'indus, l'électro, l'EBM, l'ambient et l'IDM, rangés en 8 familles. Ils sont **dans le programme** (application autonome et VST3) : rien à copier. Ils sonnent comme dans Surge, puisque c'est le même moteur.
- **Trois façons de les parcourir** : la **liste en haut** (rangée par famille), les flèches `<` `>`, et la page **BANQUE** : boutons de famille, recherche par nom ou par auteur, clic pour charger, **flèches haut / bas du clavier** pour écouter le son suivant.
- Certains utilisent les deux scènes de Surge (deux sons superposés) : ils jouent normalement, mais l'interface ne montre que le premier.
- **SAVE** enregistre le son actuel (sans le motif du séquenceur ni les pistes). Page **MES PRESETS** : tes sons, et le bouton pour ouvrir leur dossier (Documents\ANKS Labs\MODULE-SXT\Presets).

---

## 11. Licence et crédits

MODULE-SXT est un logiciel libre sous licence **GPL-3.0**. Son moteur est celui de **Surge XT**, créé par Claes Johanson (Vember Audio) et développé par la Surge Synth Team (https://github.com/surge-synthesizer/surge), avec les bibliothèques sst-filters, sst-waveshapers, sst-effects, Mutable Instruments (Plaits, Clouds), Airwindows et d'autres listées dans le dépôt de Surge.
