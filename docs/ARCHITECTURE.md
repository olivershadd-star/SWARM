# SWARM / 01 — dossier technique / passation Codex

Version 0.12.0.

## Intention artistique

Synthétiseur à empilements de dents de scie et morphing, fidèle dans l'esprit graphique et l'ergonomie expressive au Super*Saw de Native Instruments, mais avec une identité ANKS originale. Design sombre, accents rose pour Swarm A et vert acide pour Swarm B, Morpher central. Ne pas transformer l'interface en machine industrielle noire/rouille, et ne pas copier pixels/ressources/propriétés intellectuelles NI.

**KICK reste indépendant.** Pas d'héritage ni refactoring du moteur Behringer : les deux projets ont des vocations différentes.

## Modules et routage v0.8

- **JUCE** : entrée MIDI, APVTS, quatre scènes de 56 valeurs, budget de voix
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
