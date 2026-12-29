# ANKS LABS / SWARM (version 0.14.0)

Un synthétiseur à deux essaims d'oscillateurs qui se frottent, se salissent et deviennent métal. Pour Windows 64 bits, en VST3 (Ableton Live) et en application autonome.

![L'écran des essaims](docs/images/essaims.png)

**[Télécharger la dernière version](https://github.com/olivershadd-star/SWARM/releases)**

## Installer

- **Application autonome** : télécharge le ZIP « Portable », clic droit, **Extraire tout**, puis lance `ANKS SWARM 01.exe`. Dans **Options**, choisis ta sortie son et ton clavier MIDI. Pour entendre quelque chose tout de suite, clique **ACCORD TEST** ou **PIANO**.
- **Ableton Live** : télécharge le ZIP « VST3 », extrais-le, puis copie le dossier `ANKS SWARM 01.vst3` dans `C:\Program Files\Common Files\VST3`. Relance l'analyse des plugins dans Live.

## Ce que change la 0.14.0

- **Des volumes justes.** Saturation, densité, caractère du filtre et métal changent la matière, presque plus le volume.
- **La vie.** Chaque essaim est **Stable** (chaque note identique, pour les basses) ou **Vivant** (chaque oscillateur dérive, chaque note est différente).
- **Le caractère.** Trois filtres : propre, crémeux, agressif. Le grave reste propre sous la saleté.
- **Le métal.** Les deux essaims se modulent l'un l'autre, en anneau ou en FM, et une plaque de tôle résonne derrière.
- **Le jeu.** Poly, mono ou lié, glissé, unisson jusqu'à 4 voix, amplitude de la molette réglable.
- **La recherche de sons.** Le Mutator cherche à ta place, et **Capter un geste** prend le mouvement d'un son enregistré.
- **16 presets sombres**, dans les rayons Métal et Textures.
- **Une nouvelle interface**, aux couleurs d'ANKS Labs.

Les 24 premiers presets sont toujours là, avec le nouveau moteur : leur son a donc changé. Un projet fait avec une version plus ancienne garde ses réglages, mais son volume peut être différent.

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

En **LIÉ**, une note glisse vers la suivante seulement si elles se chevauchent. L'**unisson** empile les voix : à 2, chaque note en utilise deux et demande deux fois plus de calcul. **VOIX MAX**, en haut, limite le total.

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
Source/DSP/SwarmEngine.h      moteur audio en C++17, sans JUCE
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
Tests/                        cinq tests, lancés à chaque compilation
```

## Dépendances et droits

- **Aucun code de KICK** ou de Native Instruments n'est utilisé dans ce prototype.
- Le moteur et l'interface créés ici sont destinés au développement privé ANKS Labs ; **ne pas supposer de licence open source** pour leur distribution.
- **JUCE est distribué sous double licence AGPLv3/commerciale** et n'est pas inclus dans cette archive. Il existe une formule Starter gratuite sous conditions d'éligibilité. Pour distribuer un **binaire fermé**, la licence JUCE applicable doit être vérifiée, même si le plugin est gratuit. Voir https://juce.com/get-juce/ et https://github.com/juce-framework/JUCE/blob/master/LICENSE.md.
- Le code de SWARM / 01 n'inclut ni sons, ni presets, ni ressources protégées de Native Instruments.

## Ce qui a été vérifié

Les cinq tests automatiques couvrent les volumes, la vie, le grave propre, le métal, le jeu lié, l'unisson, le Mutator, la capture de geste, les sauvegardes, tous les boutons et la place de chaque réglage à l'écran. Le chargement dans Ableton Live reste à vérifier sur ta machine.
