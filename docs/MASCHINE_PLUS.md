# MODULE-SXT sur la Maschine+

MODULE-SXT en **instrument**, pour la **Maschine+** (système **2.4.0** ou plus récent). C'est le moteur de Surge XT, comme sous Windows, avec les **250 sons** dans le plugin.

## Installer

1. Télécharge `MODULE-SXT-MaschinePlus-Linux-x64.zip` dans la page **Releases** de MODULE-SXT, puis extrais-le.
2. Éteins la Maschine+ et mets sa carte SD dans l'ordinateur.
3. Sur la carte, ouvre `Native Instruments`, puis `VST`. Copie dedans le dossier **`MODULE-SXT`** tel quel.
4. Remets la carte, rallume, puis **SETTINGS → SYSTEM → ADVANCED → Custom VSTs → RESCAN** (bouton 6).

N'enlève jamais la carte pendant qu'un son utilise un de ces plugins : la Maschine+ planterait.

## Le charger

Dans un son vide, **SHIFT + BROWSER**, type **Instrument**, vendeur **ANKS Labs**, **MODULE-SXT**, **bouton 8** (LOAD). Joue avec les pads.

## Par où commencer

**Page 1** : choisis une **Famille** et un **Son**. Juste à côté : volume, fréquence et résonance du filtre, drive, attaque, relâche. **Page 2** : les huit macros. Quand l'auteur du son leur a donné un nom, il s'affiche devant la valeur ; certains sons n'en utilisent aucune.

## Les pages

| Page | Potards |
|---|---|
| **1 Son** | Famille, Son, Volume, Fréquence, Résonance, Drive, Attaque, Relâche |
| **2 Macros** | les 8 macros du son |
| **3, 4, 5 Oscillateurs** | un par page : son type, puis ses 7 réglages |
| **6 Accordage** | octave et accord de chaque oscillateur, hauteur, dérive |
| **7 Mélange** | niveaux des oscillateurs, bruit, ring, couleur, FM. À zéro, la source est coupée |
| **8 et 9 Filtres** | les deux filtres, branchement, balance, retour, saturation, trajet de la FM, pan |
| **10 Enveloppes** | déclin et maintien du volume, enveloppe du filtre, vélocité, glisse |
| **11 Jeu** | poly ou mono, nombre de voix, largeur, bend, scènes, effets |
| **12 et 13 LFO** | le premier potard choisit lequel des douze tu règles |
| **14 et 15 Effets** | le premier potard choisit lequel des seize emplacements tu règles |

- **Cible** et **Vers cible** (page 12) : ce que le LFO fait bouger, et de combien. **Rien** le débranche.
- **Je règle** (page 11) : 45 sons jouent deux synthés à la fois, la scène A et la scène B. Ce potard dit laquelle tu règles.
- **Un tiret** : ce potard ne sert pas avec ce type d'oscillateur ou d'effet.
- Quand tu changes de son, il y a un court silence, le temps de charger. Les notes jouées pendant ce temps sont gardées.

## Si ça craque

1. **Voix max** (page 11) : descends à 6 ou 4. C'est ce qui soulage le plus sur les nappes.
2. **Effets** (page 11) : coupe les envois, ou tout.

Les sons les plus lourds en accords : **Dubstep Snare**, **Sweeping Distorted Pad**, **Outerscapes**, **Keep Waiting**, **Ocean Shimmer 3**, **Too Huge For School**, **Musical Pulses**, **Black Lights & Nitrous Balloons**, **Morphestra**, **Melodic Grains**.

## Ce qui change par rapport à Windows

- Pas de KINETAKT, pas de pistes, pas de bounce : la Maschine fait déjà tout ça.
- On ne dessine pas les courbes des LFO à la main. Celles des sons jouent normalement.

Après 5 secondes de silence, l'instrument dort et ne coûte presque plus rien. Il a été testé sur ordinateur, pas encore sur une vraie Maschine+.
