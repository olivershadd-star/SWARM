# SWARM / 01 — dossier technique / passation Codex

Version 0.15.1.

## Intention artistique

Synthétiseur à deux essaims et morphing, tourné vers les sons sombres, sales et métalliques. Depuis la 0.14, l'interface suit le modèle ANKS Labs de MORPHOR et MODULAR : noir, rouge, or, écrans ambrés, logo rouge. L'ancienne charte rose et verte est abandonnée à la demande de l'auteur. Aucune ressource de Native Instruments n'est utilisée.

**KICK reste indépendant.** Pas d'héritage ni refactoring du moteur Behringer : les deux projets ont des vocations différentes.

## Modules et routage v0.8

- **JUCE** : entrée MIDI, APVTS, quatre scènes de 80 valeurs, budget de voix
  et qualité par instance, sortie stéréo.
- **Moteur C++17** : jusqu’à 16 notes. Chaque note a jusqu’à sept oscillateurs
  dans chacune des deux banques, une enveloppe et une phase de modulation.
- **Bus partagé** : somme stéréo des notes → filtre TPT SVF → drive → délai
  croisé → niveau de sortie. Le LFO du filtre et la molette CC1 agissent ici.
- **Éditeur**. Le Morpher et le séquenceur se partagent la zone centrale.
  Modulation et délai se partagent la zone inférieure. Les potards de SWARM
  et du mix restent accessibles depuis le séquenceur.

## Notes et scènes

Les événements MIDI sont lus à leur position dans le bloc. La pédale et le
pitch bend sont traités par canal. Le sélecteur polyphonique borne les notes
actives, y compris celles en relâchement. En cas de dépassement, les notes en
relâchement et les notes sous pédale cèdent avant les notes tenues.

Le pad combine les scènes A–D par interpolation bilinéaire, en logarithmique
pour le cutoff. En jeu, chaque retouche déplace la valeur interpolée vers
une extrémité de la course du potard, en proportion de la marge disponible.
Les retouches sont sauvegardées séparément des scènes. L’édition d’un coin
s’ouvre avec **Éditer un coin**. Le thread
audio garde la dernière version complète si une écriture coïncide avec sa
lecture et réutilise le résultat quand ni les coins ni le XY n’ont bougé.

Les 24 champs de scène précédents gardent leur ordre. Les nouveaux routages
sont ajoutés en fin de scène. Les courbes d’automation de l’hôte gardent leur
conversion antérieure, les potards ont une courbe d’édition séparée.

Chaque banque règle la part de son oscillateur central par rapport aux
oscillateurs désaccordés. Leur somme de poids normalise le niveau. Pour
la forme Pulse, le moteur soustrait deux scies limitées en bande, avec
un décalage qui fixe la largeur d’impulsion et une moyenne nulle.

Le trajet par note ajoute une ADSR, un contour de timbre décroissant,
un filtre stéréo LP/BP/HP et deux connexions assignables. À zéro,
Filtre par note sélectionne le filtre stéréo commun. Aux positions
intermédiaires, le mix croise ces deux trajets. Les types des connexions
sont des choix du patch et les profondeurs suivent les quatre scènes.
Une valeur de Sustain égale à 100 % préserve la tenue des anciens sons.

Chaque oscillateur peut avoir un intervalle, un décalage stéréo et un
niveau propres. L'intervalle est converti en rapport de fréquence au
bloc audio. Les changements sont lissés pendant le jeu. Le dessin par
segments conserve jusqu'à 32 points par piste et reconstruit la même
table de 2 049 valeurs que celle utilisée pour le dessin libre et REC.

Le chorus stéréo utilise deux lectures interpolées déphasées et précède le
délai croisé. La réverbération emploie quatre lignes de délai avec
rétroaction orthogonale et amortissement, après le délai. Les tampons sont
alloués à la préparation. Les dosages nuls préservent les patches précédents.

## Séquenceur de modulation

Chaque piste contient une courbe de 2 049 valeurs sur un cycle. Le moteur
interpole entre les points et actualise les principales destinations
environ toutes les millisecondes. La phase dépend du nombre d’échantillons
traités. Le lissage DSP des paramètres amortit les changements brusques.

Les trois pistes agissent après le mélange des scènes. Un LFO ajoute un
déplacement autour de la position de base du potard, et les déplacements
des LFO s’additionnent. Un geste remplace la position de base à profondeur
maximale. Lorsque deux gestes commandent le même potard, celui de la piste
au numéro le plus élevé a la priorité. Les pistes utilisent la course
visuelle des potards, y compris les échelles logarithmiques.

L’enregistrement capture les gestes de l’utilisateur avec leur temps et
échantillonne les valeurs tenues pendant les pauses. La lecture agit
directement sur les valeurs du moteur. L’état sérialise chaque courbe et
les identifiants des potards liés, séparément des quatre scènes. Les
anciennes sauvegardes chargent les trois pistes à l’arrêt. L’audio lit
des versions cohérentes des pistes et garde sa dernière copie si un
tracé est en cours de publication.

## Rendu et validation

Le rendu ne fait aucune entrée-sortie ni allocation dynamique. Les tables
spectrales et le tampon du délai sont initialisés avant le rendu. Le filtre
met à jour ses coefficients tous les 16 échantillons lorsque nécessaire.

Voir [l’étude comparative et les mesures](RECHERCHE_SUPERSAW.md) pour le
trajet du bus et le coût relevé. La validation de cette version sous Windows
et dans Ableton reste propre à l’environnement cible.

## Moteur 0.14

- **Trajet** : essaims → métal (par note) → filtre (par note ou commun) → somme → grave propre / saleté → tôle → blocage du continu → chorus → délai → réverbération → volume → arrondi des crêtes au-dessus de 0,8.
- **Volumes** : la somme d'un essaim est normalisée par l'énergie (racine de la somme des carrés) et non plus par l'amplitude. La compensation de la saturation est calculée pour un signal de niveau courant à chaque changement de réglage, donc la compression reste audible. `soundGain` égalise les sons d'usine, coin par coin. Les valeurs viennent d'une mesure de sonie ITU-R BS.1770.
- **Vie** : chaque oscillateur suit une marche au hasard qui revient au centre, avec sa propre lenteur, plus une dérive commune à l'essaim. L'écart typique reste sous 10 centièmes. Les départs de phase, les temps d'enveloppe, le niveau et la coupure varient légèrement d'une note à l'autre. À zéro, deux notes sont identiques à l'échantillon près.
- **Filtres** : propre (SVF linéaire), crémeux (quatre pôles, saturation dans la boucle, grave en partie rendu), agressif (SVF dont la résonance bute sur son propre plafond). La résonance baisse dans le grave.
- **Grave propre** : séparation Linkwitz-Riley de 12 dB par octave, seule la partie haute passe dans la saleté. Anticrénelage du premier ordre en qualité Précis.
- **Métal** : trois sinus représentent chaque essaim et modulent l'autre, en anneau ou en FM tonale. La tôle est une banque de 16 modes aux rapports de plaque.
- **Compatibilité** : les nouveaux champs sont ajoutés à la fin. Leur valeur par défaut est neutre à l'ouverture d'un ancien état.
- **Mutator** : la même variation est appliquée aux potards et aux quatre coins. Chaque essai est écouté hors ligne par une copie du moteur, refusé s'il est muet, puis ramené au niveau du départ.

## Studio (0.15.0)

- `Studio` appartient au processeur et entoure le moteur : transport, 15 pistes, mixage, bounce, morceau. L'ordre d'un bloc audio est `beginBlock` (lecture du séquenceur, réglage des pistes), puis par échantillon `nextEvent` / `applyEvent`, le moteur, `mix`, et enfin `endBlock`.
- `lab::Engine` est la façade modifiable de KINETAKT, côté interface. Chaque modification publie une copie complète par `anks::kinetakt::Exchange`, sans verrou. Le `Player` ne lit que cette copie.
- Un seul projet pèse environ 3 Mo : ne jamais le poser sur la pile (1 Mo sous Windows). Les tests tournent aussi avec une pile de 1 Mo.
- Patterns 0 à 15 : A à P. 16 à 63 : variations de l'arrangement, avec leur pattern d'origine dans `PatternName::parent`.
- Un pas pilote SWARM par 8 potards (`knobTargets`) : un champ du patch, ou `targetPadX` / `targetPadY`. Le son est recalculé avant la note du même pas. Ordre : pad, courbes longues, potards des pas, puis les trois courbes de mouvement.
- Les réglages de la console sont dans un second `AudioProcessorValueTreeState`, pour que changer de son ne touche ni au mixage ni au tempo.
- Les échantillons sont échangés sous `getCallbackLock()`, et l'ancien est détruit après le verrou.
- Projet : marque `SWARMPRJ`, puis un ValueTree binaire. Le son y est un bloc au format 0.14.0, les pistes sont en FLAC (ou WAV flottant au-delà de 0 dBFS). Un état sans la marque est un projet d'avant la 0.15.0.
- L'export rend une seconde instance du processeur dans un fil séparé.
