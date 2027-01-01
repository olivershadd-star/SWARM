# ANKS LABS / SWARM (version 0.15.1)

Un synthétiseur à deux essaims d'oscillateurs qui se frottent, se salissent et deviennent métal. Pour Windows 64 bits, en VST3 (Ableton Live) et en application autonome.

![L'écran des essaims](docs/images/essaims.png)

**[Télécharger la dernière version](https://github.com/olivershadd-star/SWARM/releases)**

## Installer

- **Application autonome** : télécharge le ZIP « Portable », clic droit, **Extraire tout**, puis lance `ANKS SWARM 01.exe`. Dans **Options**, choisis ta sortie son et ton clavier MIDI. Pour entendre quelque chose tout de suite, clique **ACCORD TEST** ou **PIANO**.
- **Maschine+** : télécharge `SWARM-MaschinePlus-Linux-x64.zip` et suis [la notice](docs/MASCHINE_PLUS.md).
- **Ableton Live** : télécharge le ZIP « VST3 », extrais-le, puis copie le dossier `ANKS SWARM 01.vst3` dans `C:\Program Files\Common Files\VST3`. Relance l'analyse des plugins dans Live.

## Ce que change la 0.15.1

**SWARM pour la Maschine+** de Native Instruments : un VST à mettre sur sa carte SD, avec les 41 sons, le pad et les réglages sur les potards. [Installation et pages](docs/MASCHINE_PLUS.md). Sous Windows, rien ne change.

## Ce que change la 0.15.0

SWARM n'est plus seulement un synthé : on peut y faire un morceau entier. Quatre boutons en haut : **SYNTHÉ**, **KINÉTAKT**, **MIXAGE**, **ARRANGER**.

- **Kinétakt**, le même que dans MODULAR : 16 patterns de 64 pas au plus. Les pistes 1 à 15 jouent des sons, la piste 16 joue SWARM. Un pas peut aussi déplacer le pad ou n'importe quel potard.
- **Le bounce** : enregistre SWARM sur une piste, calé sur la mesure, puis change de son et recommence. **REPRENDRE** rouvre le synthé tel qu'il était, **REBOUNCER** remplace la piste.
- **Les boucles d'accompagnement** : un WAV ou un AIFF se cale au tempo sans changer de hauteur. On l'écoute avec le morceau avant de le poser.
- **La table de mix** : SWARM, 15 pistes, master avec compresseur et limiteur.
- **L'arrangement** : des blocs, des variations qui n'abîment pas l'original, une piste coupée dans un seul bloc, des courbes sur tout le morceau, et le WAV du morceau en un clic.
- **Un fichier de projet** garde tout : son, pas, boucles, mixage et morceau.

Les 41 presets sonnent exactement comme dans la 0.14.0. Tes sons et tes projets de la 0.14.0 s'ouvrent.

## Mode d'emploi

Survole un réglage : la ligne du bas dit ce qu'il fait. **Maj** règle finement, un **double-clic** revient à la valeur de départ, un **clic droit** relie le potard à une courbe.

### Essaims et pad

Chaque essaim a 7 oscillateurs. **SEUL** l'écoute sans l'autre. Le pad mélange quatre sons, un par coin. **PAD ACTIF** éteint : les potards commandent directement, et les lettres A à D rangent le son dans un coin. **PAD ACTIF** allumé : le son suit le pad. **MODIFIER UN COIN** règle un seul coin sans déplacer le pad. **RAZ** efface les retouches.

Dans les rayons Métal et Textures, les coins sont quatre gestes d'une même matière : impact, frottement, résonance, relâchement.

### Filtre, grave et métal

![Filtre, grave et métal](docs/images/filtre-metal.png)

- **POUSSER** envoie le son plus fort dans le filtre, qui sature de l'intérieur.
- **PAR NOTE** donne un filtre à chaque note. Il est nécessaire pour le type (bas, bande, haut), l'enveloppe et le clavier.
- **GRAVE PROPRE** fixe la frontière : ce qui est en dessous n'est jamais sali.
- **RAPPORT** règle la dissonance du métal. Loin d'un nombre rond, le son sort de la gamme.
- **TÔLE**, **TAILLE** et **RÉSONNE** règlent la plaque.

### Jeu, enveloppes et espace

![Jeu, enveloppes et espace](docs/images/jeu.png)

En **LIÉ**, une note glisse vers la suivante seulement si elles se chevauchent. L'**unisson** empile les voix : à 2, chaque note en utilise deux et demande deux fois plus de calcul. **VOIX MAX**, sous le volume, limite le total.

### Mutator et gestes

![Mutator et gestes](docs/images/mutator.png)

Verrouille ce que tu veux garder, règle la **FORCE**, clique **MUTER**. **GARDER** : les mutations suivantes partent de ce son. **JETER** : retour au dernier son gardé. Les essais sont ramenés au même volume pour comparer honnêtement. **ANNULER**, en haut, revient en arrière.

**CAPTER UN GESTE** lit un WAV, AIFF, FLAC ou OGG de 32 secondes au plus. Il en tire la force ou la brillance, puis pose cette courbe sur une piste. Le son lui-même n'est jamais utilisé.

### Courbes

![Le détail d'une courbe](docs/images/courbes.png)

Les trois pistes restent visibles en bas. Dessine directement dedans. **LIER** puis tourne un potard : la piste l'anime. **REC** puis tourne un potard : ton geste est rejoué en boucle. **DÉTAIL** ouvre les destinations, la durée, les segments et les points. **COIN A à D** donne à un coin du pad ses propres courbes.

### Presets

![Les presets](docs/images/presets.png)

Un clic charge le son et joue une note. Les flèches du clavier passent au suivant. L'étoile range un son dans les favoris. **ENREGISTRER** le place dans Documents / ANKS Labs / SWARM, et il apparaît dans **MES SONS**.

## Faire un morceau

**LECTURE** et **STOP** sont en haut, sur toutes les pages. **MORCEAU** éteint : LECTURE répète le pattern ouvert dans Kinétakt. **MORCEAU** allumé : elle joue l'arrangement. Le tempo, à droite, commande les pas, les boucles et les courbes réglées en temps.

### Kinétakt

![Kinétakt](docs/images/kinetakt.png)

Un clic sur une touche du bas pose un pas. Un **clic droit** tient le pas : les potards y écrivent alors leur valeur, pour ce pas seulement. Pour la piste 16, la page **SON** montre les 8 réglages que les pas peuvent bouger, avec le pad en premier. **Clic droit sur un potard** : choisir ce qu'il pilote. Un pas peut taper sur le coin Impact du pad, et le suivant frotter.

**PTN** choisit le pattern, **TRK** la piste. Sur une piste de son, **LECTURE** règle comment les pas la jouent, et la page **SRC** choisit le début et la fin : chaque pas peut lire un autre morceau de la boucle.

### Boucles d'accompagnement

![Les boucles](docs/images/boucles.png)

Glisse un ou plusieurs WAV ou AIFF sur les pistes, ou ouvre **BOUCLES** dans MIXAGE. Un clic écoute la boucle calée au tempo, un double-clic la pose. 60 secondes au plus par boucle.

SWARM lit le tempo dans le nom du fichier (« 125bpm ») ou dans le WAV. Sinon il le devine. S'il se trompe : **MOITIÉ**, **DOUBLE**, ou le nombre de **mesures**. **CALÉ** éteint : le son joue à sa vitesse, quand un pas le lance. C'est le cas d'office pour un son court, comme un kick.

Sans pas dans Kinétakt, une boucle calée tourne toute seule. Avec des pas, Kinétakt la découpe et la relance. Une boucle posée pendant la lecture attend le début de son cycle. Une boucle étirée très loin de son tempo d'origine s'abîme, surtout les percussions.

### Mixage et bounce

![Le mixage](docs/images/mixage.png)

Chaque piste a un gain d'entrée, trois bandes d'égaliseur, une place gauche-droite, **M** (coupée), **S** (seule), un fader et un niveau. Un double-clic sur un réglage le remet au neutre. **RÉGLER**, sur le master, ouvre le compresseur et le limiteur.

**BOUNCE VERS PISTE** enregistre 1, 2, 4 ou 8 mesures de SWARM. Si la lecture est arrêtée, le pattern fait d'abord un tour complet pour que la boucle se referme bien. Avec **COUPER SWARM APRÈS**, SWARM se tait ensuite : rallume son **M** pour jouer un autre son. **REPRENDRE** rouvre le son et les pas du bounce, **QUITTER** revient à ce que tu faisais.

### Arranger

![L'arrangement](docs/images/arrangement.png)

- Glisse un pattern du bas sur la ligne du temps, ou clique dessus. Tire le bord droit d'un bloc pour l'allonger. Glisse un bloc pour le déplacer.
- **RÉUTILISER** répète le bloc choisi, et les deux restent liés. **VARIATION** le répète avec une copie libre : B devient B2.
- Clique une case, puis **COUPER** : la piste se tait dans ce bloc seulement. Un clic droit sur la case fait pareil.
- **COURBE LONGUE** : choisis un réglage, puis pose des points. Un clic droit sur un point l'enlève. Huit courbes au plus.
- Double-clic sur un bloc : il s'ouvre dans Kinétakt. Clic droit : nom, longueur, couper en deux.
- Clic dans la règle : la lecture partira de là. **Ctrl + molette** : zoom. Double-clic dans la règle : tout revoir.
- **BOUNCE DU MORCEAU EN WAV** fabrique le fichier (24 bits) bien plus vite que la durée du morceau.
- **ANNULER** revient en arrière sur la page ouverte : le son sur SYNTHÉ, les pas sur KINÉTAKT, les blocs ici.

### Enregistrer

**ENREGISTRER** propose le projet entier ou le son seul. Les projets vont dans Documents / ANKS Labs / SWARM / Projets. Ils contiennent les boucles : tu peux déplacer ou effacer les fichiers d'origine.

## Compiler sur Windows 10/11

**Prérequis :**

- Visual Studio 2022 avec le workload *Desktop development with C++* (MSVC, SDK Windows).
- CMake 3.22 ou supérieur et Git disponibles dans le PATH.
- Accès à Internet **une fois** pour récupérer JUCE 8 (si JUCE n'est pas déjà disponible localement).

**Méthode rapide :** double-cliquer `BUILD_WINDOWS.bat`.

**Méthode manuelle (terminal PowerShell) :**

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cmake --build build --config Release --target swarm_windows_package
```

Pour réutiliser un JUCE déjà installé et éviter toute connexion réseau :

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DANKS_JUCE_PATH="C:/SDK/JUCE"
cmake --build build --config Release --parallel
```

Résultats attendus :

```
build/ANKS_Swarm_01_artefacts/Release/VST3/ANKS SWARM 01.vst3
build/ANKS_Swarm_01_artefacts/Release/Standalone/ANKS SWARM 01.exe
```

La cible `swarm_windows_package` prépare deux ZIP dans
`build/packages/Release/`. L’archive **Portable** contient l’application
standalone. Extraire son EXE dans un dossier accessible en écriture, puis le
lancer directement. Le patch et les réglages audio/MIDI sont conservés dans
`SWARM.settings`, à côté de l’EXE. Dans **Options**, sélectionner la sortie
audio et l’entrée MIDI. Pour déplacer le standalone avec ses réglages,
emporter l’EXE et ce fichier.

Le dossier `.vst3` est un bundle. Pour installer le VST3 sur Windows, copier ce bundle dans :

```
C:\Program Files\Common Files\VST3\
```

Puis lancer un nouveau scan des plugins VST3 dans Ableton Live. Avec Live Lite, vérifier que la version installée prend en charge les VST3.

## Organisation du code

```
Source/DSP/SwarmEngine.h      moteur audio, sans JUCE
Source/DSP/Character.h        filtres qui saturent, saleté, tôle
Source/DSP/BandLimited.h      ondes sans repliement
Source/DSP/SpaceEffects.h     chorus et réverbération
Source/PluginProcessor.*      MIDI, état, scènes, retour en arrière
Source/PresetLibrary.*        les 41 sons d'usine et les favoris
Source/Mutator.*              Mutator et lecture d'un geste
Source/MotionSequencer.*      lecture des courbes
Source/PluginEditor.*         interface
Source/SequencerEditor.*      détail d'une courbe
Source/AnksLook.*             couleurs, potards et logo ANKS Labs
Source/Studio.*               lecture, pistes, bounce, mixage, morceau, export
Source/Studio/                séquence, boucles, console et capture, repris de MODULAR
Source/StudioPages.*          pages Kinétakt, Mixage et Arranger
third_party/kinetakt/         écran et données de KINETAKT (AGPL-3.0)
Tests/                        six tests, lancés à chaque compilation
```

## Dépendances et droits

- Depuis la 0.15.0, SWARM contient **KINETAKT** (ANKS Labs), sous licence **AGPL-3.0**. Le programme entier est donc distribué sous cette licence : le code source est ouvert, dans ce dépôt. Texte complet : [LICENSE](LICENSE).
- Le séquenceur, les boucles, la console et le bounce viennent de **MODULAR** (ANKS Labs).
- **JUCE 8** est utilisé sous sa licence AGPLv3. Il est téléchargé à la compilation et n'est pas inclus dans ce dépôt.
- Aucun son, preset, code ou ressource de Native Instruments n'est utilisé.

## Ce qui a été vérifié

Les six tests automatiques couvrent le synthé, les pas, le calage des boucles, le bounce, le mixage, l'arrangement, l'export d'un morceau de 4 minutes, la synchro avec un hôte, les sauvegardes, l'usage à la souris et des changements au hasard pendant la lecture. Les 41 presets ont été comparés à la 0.14.0 : le son est identique. Le chargement dans Ableton Live reste à vérifier sur ta machine.
