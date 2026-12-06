# ANKS LABS — SWARM / 01 (version v0.13.0)

Un **synthétiseur ANKS Labs** à deux essaims de dents de scie et morphing XY. Les banques rose et verte encadrent le pad central, dans l’esprit de l’organisation de Native Instruments Super*Saw.

**Statut.** Cette version reprend la passation ANKS Labs. Le projet cible
Windows x64 en VST3 et en standalone portable. Le chargement dans Ableton Live
doit être vérifié sur la machine cible.

## Fonctionnalités présentes dans le code

- Deux bancs A (rose) / B (vert), jusqu’à **7 oscillateurs chacun**, avec deux qualités DSP.
- Plafond de **1, 2, 4, 8, 12 ou 16 notes**, compteur de notes actives, pitch bend (±2 demi-tons), sustain CC64 et molette CC1.
- Detune (0–60 cents), écartement stéréo et mouvement libre par banc.
- Mélange A/B ; filtre passe-bas résonant SVF ; drive tanh ; enveloppe attack/release.
- MORPH XY : 4 scènes A, B, C, D ; interpolation bilinéaire ; fréquence de filtre interpolée logarithmiquement.
- Séquenceur interne à trois pistes, avec courbes libres, gestes enregistrés, boucle et routages multipotards.
- Commandes exposées à l'automatisation VST3 par APVTS ; sauvegarde/restauration du patch et des quatre scènes.
- Traitement audio sans allocation mémoire dynamique, verrous ou entrées-sorties disque.
- Interface originale noire / rose / vert acide, à taille adaptable.
- Cœur DSP indépendant de JUCE pour tester et réutiliser les composants ailleurs.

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

**Compilation GitHub Actions :** un workflow `.github/workflows/windows-build.yml` peut compiler automatiquement sur Windows 2022 et produire une archive VST3/Standalone lorsque le dossier est ajouté à un dépôt GitHub . Aucune publication automatique n’est prévue.

## Utilisation rapide

1. **Standalone** — choisissez une sortie audio dans les options. Cliquez sur
   le clavier ou sur **Jouer un accord**. Le bouton **Couper l’accord** relâche les notes.
   **Ableton** — placez SWARM sur une piste MIDI et lancez un clip.
2. **LIVE** — les molettes pilotent directement le signal. **A seul** et
   **B seul** amènent le mix à son extrémité correspondante pour isoler une banque.
   Les barres colorées représentent la distribution du désaccordage.
3. **CAP A–D** mémorise le patch LIVE. Les boutons A–D le rappellent en LIVE
   pour le jouer, le modifier ou le sauvegarder de nouveau.
4. **MORPH** active le pad XY. Les potards règlent directement le son à la
   position jouée. Une retouche suit le pad et **RAZ retouches** la retire.
   **A–D** amène le pad sur un coin. Pour modifier la scène d’un coin,
   ouvrez **Éditer un coin**, puis choisissez A–D. Le point blanc indique
   la valeur jouée pendant cette édition. **Retour au jeu** rétablit les
   commandes directes.
5. Enregistrez le projet Ableton pour conserver les paramètres, les scènes
   et les retouches du Morpher.

## Voix, essaims et presets

- **Voix** ajoute Déclin et Sustain à l’enveloppe de volume. Dosez **Filtre par note** pour passer du filtre partagé à un filtre par note. Type filtre traverse LP, BP et HP. Suivi clavier, Env. filtre et Déclin timbre façonnent chaque note.
- **Essaims** ajuste la courbe de dispersion des oscillateurs et la part de mouvement envoyée au panoramique et au niveau, banque par banque. Les trims à zéro rappellent le mouvement lié des versions précédentes.
- **Routage** propose deux liens par note. Choisissez une source, une destination et une profondeur signée. Pour une destination filtre par note, augmentez **Filtre par note** dans l’onglet Voix.
- **Oscillateurs** donne accès aux 7 oscillateurs de chaque banque. Accord individuel de -24 à +24 demi-tons, panoramique relatif et niveau de 0 à 200 %. Ces réglages sont communs aux quatre coins du Morpher et sauvegardés dans le preset.
- **Presets** propose Init et 24 sons originaux classés en six familles. **Ouvrir** et **Sauver** manipulent des fichiers `.swarm` avec leurs scènes et courbes. Choisir un preset d’usine recharge les quatre coins et les pistes. Les réglages de polyphonie et de qualité restent accessibles dans l’en-tête.

## Espace et tempo

- **Espace** regroupe le chorus stéréo, le délai croisé et la réverbération. Chorus et réverbération sont dosés séparément sur le bus de sortie. Quelques nappes d’usine permettent de les entendre immédiatement.
- Chaque piste choisit des secondes ou une durée de 1/4 à 16 temps. Le BPM interne de 30 à 300 fonctionne en autonome. **Tempo hote** suit le tempo et, lorsqu’il est disponible, la position du séquenceur hôte. Une piste réglée en secondes conserve sa vitesse. REC capture la durée en secondes et le retour arrière restaure le réglage précédent.

## Séquenceur interne

Le menu **Commun (LIVE) / Coin A–D** choisit la piste à éditer. Un coin
suit la piste commune jusqu’au premier changement. Sa variante peut
avoir une autre forme, une autre durée, d’autres destinations ou être
arrêtée. **Revenir au commun** retire cette variante. Avec **MORPH**
activé, le petit pad à côté de la courbe mélange les mouvements des
coins en continu. Le graphe montre la piste sélectionnée pour l’édition.

Pour écouter un exemple, chargez **Rebond**, lancez une note ou un accord,
ouvrez **Séquenceur** et activez **MORPH**. Le coin A balaie le filtre et
l’onde B. Le coin B anime le mélange des essaims, la largeur d’impulsion
et la réverbération. Le coin C est immobile sur cette piste. Le coin D
anime la saturation, le chorus et le filtre. Les anciens patches démarrent
avec leurs pistes communes et peuvent recevoir des variantes par coin.

**Segments** ouvre l’édition de points. Clique dans le graphe pour ajouter un point, puis déplace-le. La courbure agit sur le segment suivant. La grille facultative divise le cycle en 16 et **Retirer** supprime le point sélectionné. Le sélecteur de zoom agrandit la zone autour du point. La molette fait défiler la vue agrandie. **Copier** et **Coller** transfèrent la forme entre pistes, en gardant les destinations et la durée de la piste d’arrivée. La première édition en segments échantillonne la courbe existante. **Annuler** restaure le dernier état de la piste, y compris après REC. Le dessin libre reste disponible en désactivant Segments.


1. Ouvrez **Séquenceur** dans l’en-tête. Sur la piste 1, **Lecture** fait jouer
   l’exemple avec trois grandes montées, trois descentes et un petit rebond
   après chacune. La courbe agit sur le cutoff et la forme d’onde B. Jouez
   une note ou activez l’accord du standalone pour l’entendre.
2. Dessinez dans le graphe. **Maj** permet de déplacer le niveau plus finement.
   Les champs **Point** et **Niveau** permettent de choisir une position
   et de saisir sa valeur en pourcentage. **Rebond** recharge la courbe
   d’exemple. La durée d’une boucle va de **0,125 à 32 secondes**.
3. Cliquez sur **Lier** puis tournez un potard pour l’ajouter. Les menus
   permettent aussi de choisir directement les destinations. Chaque piste
   peut entraîner trois potards, avec une profondeur signée pour chacun.
   Une profondeur négative inverse le mouvement.
4. Sur une piste, cliquez sur **REC**, puis tournez le potard à enregistrer.
   La prise démarre au premier geste et garde les pauses. Cliquez à nouveau
   sur **REC** pour terminer. La prise remplace la courbe, garde les autres liens disponibles
   et rejoue votre geste en boucle. Utilisez une autre piste
   pour conserver un LFO en parallèle. À 32 secondes, l’enregistrement se
   termine automatiquement.

Le trait vertical suit la lecture et le point blanc sur chaque potard lié
indique la position jouée. Les courbes, les durées, les liens et l’état de
lecture sont sauvegardés avec le projet ou dans le fichier du standalone.

## Polyphonie, modulation et qualité v0.8

- En haut, **Voix** indique les notes réellement calculées, relâchements
  compris. Le menu fixe le plafond par instance. Essayez **4 + Éco** pour
  alléger une session et **8 ou 16 + Précis** pour des accords denses.
- **Modulation** donne accès au LFO triangle–sinus, à ses envois bipolaires
  vers Mix, Onde et Detune, à la transition global → par voix et aux routages
  de vélocité et de molette. Le filtre reste global. Le délai a son panneau.
- **Précis** réduit le repliement dans l’aigu et sur les fortes saturations.
  Les scènes contiennent les routages de modulation. Le budget de voix et la
  qualité sont enregistrés pour l’instance entière.
- Le geste sur les potards de fréquence et de temps est logarithmique.
  Maintenez **Maj** pour régler finement. Le double-clic revient à la valeur
  par défaut. Les paramètres d’automation existants gardent leur échelle hôte.
- Le bus stéréo traverse le filtre, le drive et le délai avant la sortie L/R
  du plugin. Dans Live, la destination suivante dépend du routage de la piste.

[Étude des références, mesures CPU/DSP et trajet du bus](docs/RECHERCHE_SUPERSAW.md)

## Courbes et réponse v0.6

Les banques affichent la forme théorique d’un oscillateur après le réglage
Saw/Pulse, ainsi que la répartition des oscillateurs. Les courbes d’attaque
et de relâchement partagent le même axe temporel. La séparation marque le
relâchement de la touche après trois constantes d’attaque. Le tracé montre
ensuite trois constantes de relâchement. Le panneau LFO affiche la
fréquence de coupure appliquée par le moteur. Le mix et la sortie utilisent
une constante de lissage de 4 ms. Les autres réglages conservent 12 ms.

## Banques et scènes d’usine

- Chaque banque peut être transposée sur deux octaves, passer progressivement
  d’un oscillateur à sept, et mélanger dent de scie et impulsion.
- **Centre** dose l’oscillateur central face aux six oscillateurs désaccordés.
  **Pulse %** règle la largeur de l’impulsion entre 8 et 92 %. Son effet
  augmente avec **Saw / Pulse**. Les deux réglages peuvent être liés aux
  courbes du séquenceur et capturés dans les scènes.
- Le délai stéréo croisé ajoute des répétitions d’un côté puis de l’autre.
- Les quatre coins d’usine explorent une basse resserrée, une nappe à l’octave,
  une texture mobile et un son pulsé. CAP A–D mémorise aussi les nouveaux réglages.
- Les identifiants d’automation et les 13 champs de scène d’origine gardent
  leur ordre. Les anciens snapshots chargent les nouvelles modulations au neutre.

## Test sans JUCE (réalisé)

Le moteur DSP peut être compilé indépendamment avec un compilateur C++17 :

```sh
g++ -std=c++17 -O2 -Wall -Wextra -pedantic Tests/test_dsp.cpp -o swarm_test
./swarm_test Tests/preview.wav
```

Le fichier `Tests/preview.wav` est inclus pour écouter le résultat du premier test d'accord et de morphing. Il ne remplace **pas** la validation en conditions réelles dans Ableton.

## Organisation

```
Source/DSP/SwarmEngine.h      moteur audio pur C++17
Source/PluginProcessor.*      VST3 / gestion MIDI / état / scènes
Source/PluginEditor.*         interface graphique JUCE
Source/MotionSequencer.*      lecture, routage et état des pistes
Source/SequencerEditor.*      dessin et capture des gestes
Tests/test_dsp.cpp            test DSP et rendu WAV
Tests/stress_dsp.cpp          stress audio en deux qualités
Tests/test_quality.cpp        spectre, voix et cutoff
Tests/preview.wav             rendu de test de 4 secondes
BUILD_WINDOWS.bat             compilation Windows en un clic
CMakeLists.txt                configuration CMake/JUCE
 docs/ARCHITECTURE.md          détails techniques et feuille de route
```

## Dépendances et droits

- **Aucun code de KICK** ou de Native Instruments n'est utilisé dans ce prototype.
- Le moteur et l'interface créés ici sont destinés au développement privé ANKS Labs ; **ne pas supposer de licence open source** pour leur distribution.
- **JUCE est distribué sous double licence AGPLv3/commerciale** et n'est pas inclus dans cette archive. Il existe une formule Starter gratuite sous conditions d'éligibilité. Pour distribuer un **binaire fermé**, la licence JUCE applicable doit être vérifiée, même si le plugin est gratuit. Voir https://juce.com/get-juce/ et https://github.com/juce-framework/JUCE/blob/master/LICENSE.md.
- Le code de SWARM / 01 n'inclut ni sons, ni presets, ni ressources protégées de Native Instruments.

## Validation restante

- Compiler cette version pour Windows et vérifier son utilisation dans Ableton Live et dans le standalone portable.
- Mesurer la charge en multi-instance, les automations rapides et l’aliasing en session musicale, en complément du banc Linux.
- Comparer les signatures sonores de SWARM et Super*Saw avec un même jeu de notes et des réglages comparables.
