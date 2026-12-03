# SWARM / 01 v0.8 — étude des supersaws et mesures

## Architectures retenues comme références

| Instrument | Conception documentée | Décision pour SWARM |
|---|---|---|
| **Native Instruments Super*Saw** | Deux stacks, modulation de hauteur, panoramique et amplitude par oscillateur, LFO par voix et Morpher qui capture aussi la modulation. Les huit voix de la référence peuvent servir à l’unisson. | Garder les deux banques et le XY au premier plan. Capturer les nouvelles profondeurs dans chaque coin. Laisser le plafond de notes et la qualité comme réglages de l’instance pour que le coût reste prévisible pendant le morphing. [Oscillateurs](https://docs.native-instruments.com/ni-tech-manuals/superstarsaw-guide/en/swarms) · [Modulation](https://docs.native-instruments.com/ni-tech-manuals/superstarsaw-guide/en/modulation) · [Morpher](https://docs.native-instruments.com/ni-tech-manuals/superstarsaw-guide/en/morpher) · [Voix](https://docs.native-instruments.com/ni-tech-manuals/superstarsaw-guide/en/voice-controls) |
| **Roland JP-8000 / JP-8080** | Sept dents de scie et deux gestes immédiats, écarter les fréquences et ajuster le poids du son central. | Préserver le repère visuel de l’oscillateur central, les commandes de detune et de densité, et l’accès direct aux deux banques. [Manuel Roland](https://static.roland.com/assets/media/pdf/JP-8080_OM.pdf#page=66) |
| **Access Virus TI HyperSaw** | Jusqu’à neuf oscillateurs parallèles par voix, avec réglage de la densité et de l’écart. | Distinguer une note polyphonique des oscillateurs qui l’épaississent. Une banque réglée à sept oscillateurs reste une composante d’une seule note. [Spécifications Access](https://www.virus.info/virusti/specs) |
| **LennarDigital Sylenth1** | Distinction entre notes et oscillateurs d’unisson. Son manuel traite la polyphonie et certaines options de saturation comme des leviers de charge. | Offrir un plafond de notes et une qualité explicites. Le mode précis intervient surtout quand l’oscillateur monte dans l’aigu ou que le drive devient fort. [Manuel Sylenth1](https://www.lennardigital.com/files/Sylenth1Manual.pdf#page=31) |
| **Surge XT** | Plafond de voix avec remplacement et distinction entre modulateurs de voix et de scène. | Calculer le LFO indépendamment pour chaque note quand le réglage LFO par voix est ouvert. Laisser le cutoff sur le filtre partagé afin de limiter le coût par note. [Manuel Surge XT](https://surge-synthesizer.github.io/manual-xt/) |

## Vérifications et décisions DSP

- **Polyphonie.** Le plafond est de 1, 2, 4, 8, 12 ou 16 notes. Chaque note a ses deux banques, ses phases, son enveloppe et une phase de modulation indépendante. La liste active borne la boucle de synthèse. Si le plafond baisse en cours d’accord, les notes relâchées sont retirées en priorité, puis les notes sous pédale, puis les notes tenues les moins fortes. Un résidu décroissant amortit le vol sans calculer d’oscillateur supplémentaire. Le nombre de notes actives comprend les relâchements.
- **Modulation.** Le LFO triangle–sinus dose le mix A/B, la forme d’onde et le detune avec des profondeurs bipolaires. Le réglage global → par voix concerne ces trois destinations. Le filtre partagé conserve son LFO global et reçoit aussi la molette MIDI CC1. La vélocité peut modifier Saw/Pulse par note. Les routages et profondeurs font partie des quatre scènes.
- **Oscillateurs.** Éco conserve PolyBLEP. Précis combine ce moteur et des tables harmoniques dans l’aigu. Le mélange commence à 3,5 % de la fréquence d’échantillonnage et atteint 100 % à 5,5 %. Le dernier harmonique s’efface en approchant de la limite. À l’extrême aigu, la note s’atténue avant Nyquist au lieu de changer de hauteur par écrêtage de l’incrément de phase. [Kleimola et Välimäki, Polynomial Transition Regions](https://research.aalto.fi/en/publications/reducing-aliasing-from-synthetic-audio-signals-using-polynomial-t/)
- **Drive.** En mode Précis, un calcul ADAA d’ordre 1 s’ajoute progressivement à la saturation tanh quand le Drive dépasse 25 %, jusqu’au traitement complet à 75 %. Il s’applique une fois au bus stéréo, pas par note. Le procédé change légèrement la réponse dans l’aigu. [Bilbao et al., Antiderivative Antialiasing](https://research.aalto.fi/en/publications/antiderivative-antialiasing-for-memoryless-nonlinearities/) · [Parker et al., Continuous-Time Convolution](https://www.dafx.de/paper-archive/details/vem_XXF5qBbfiWOH2RVVAA)
- **Légèreté.** Les coefficients et la lecture du Morpher sont réutilisés tant que leurs entrées restent stables. Un patch statique ne repasse pas dans la rampe de lissage à chaque échantillon. Avec un délai fermé, le tampon garde le signal sec et le feedback cesse de tourner. Les tables et tampons sont prêts avant le rendu et aucune allocation n’est ajoutée à la boucle DSP.
- **Potards.** Cutoff, vitesse du LFO, attaque, relâchement et temps de délai sont logarithmiques au geste. Par exemple, la moitié de la course du LFO représente environ **0,775 Hz**, tandis que la valeur d’automation hôte à 50 % reste **6,025 Hz**, comme en v0.7. Maj permet un geste fin et le double-clic restaure la valeur d’usine. Les anciens patches chargent les nouvelles modulations à zéro, le plafond à huit et le mode Éco.

## Bus audio

```mermaid
flowchart LR
    M["MIDI"] --> V["Voix actives<br/>Banques A + B, modulation, enveloppe"]
    V --> S["Somme stéréo"]
    S --> F["Filtre SVF commun"]
    F --> D["Drive tanh / ADAA"]
    D --> E["Délai stéréo croisé"]
    E --> O["Niveau de sortie"]
    O --> A["Bus L/R du VST3 ou sortie standalone"]
```

Le VST3 présente une sortie stéréo. Live reçoit cette sortie sur la piste instrument. La destination suivante dépend du routage de la piste dans Live. Les banques A et B se mélangent à l’intérieur du synthé.

## Mesures reproductibles

### Aliasing

`Tests/test_quality.cpp` mesure la part d’énergie hors des bins des harmoniques attendues sur des cycles cohérents. Les valeurs sont relatives à l’énergie totale du bloc. Les chiffres ci-dessous correspondent aux fréquences testées dans ce banc, pas à tout signal possible.

| Banc isolé à 48 kHz | Éco / traitement direct | Précis / ADAA |
|---|---:|---:|
| Saw/Pulse, 3,54–13,38 kHz, trois positions de forme | −34 à −14 dB | −114 à −98 dB |
| Drive tanh, sinus de 2,41 kHz | −43,4 dB | −49,0 dB |
| Drive tanh, sinus de 5,46 kHz | −19,9 dB | −26,4 dB |
| Drive tanh, sinus de 8,84 kHz | −11,6 dB | −17,8 dB |

Le drive reste une non-linéarité. Les résultats d’oscillateur seul ne garantissent pas le même niveau d’aliasing après saturation, accord, modulation, délai ou limitation du feedback.

### Coût du moteur

Banc Linux, GCC C++17 `-O3`, deux banques à densité maximale, notes tenues, blocs de 256. Médiane de cinq séries par scénario. Le coût est du temps CPU par seconde d’audio, mesuré sur un seul thread, hors hôte et interface.

| Scénario | 48 kHz | 96 kHz |
|---|---:|---:|
| 4 notes, patch standard, Éco | 40 ms/s | 67 ms/s |
| 8 notes, patch standard, Éco | 74 ms/s | 131 ms/s |
| 8 notes, patch standard, v0.7 | 80 ms/s | 142 ms/s |
| 8 notes aiguës, Pulse + LFO filtre + délai + Drive élevé, Éco | 110 ms/s | 196 ms/s |
| Même patch aigu, Précis | 166 ms/s | 212 ms/s |
| 16 notes, modulation par voix + délai + Drive élevé, Précis | 164 ms/s | 318 ms/s |

Pour reproduire les charges standard, jouer les notes MIDI successives à partir de 45. Pour le cas aigu, partir de 98, formes à 0,68, Drive à 0,87, profondeur filtre à 0,50 et délai à 0,35. Le scénario de modulation ajoute LFO Mix 0,45, LFO Onde 0,35, LFO Detune 0,35, Sinus et Par voix à 100 %. Le chrono inclut le passage du patch au moteur par bloc. Il exclut le chargement des tables. Les chiffres varient selon le processeur, le compilateur et la session.

## Vérification intégrée

- Rendu et stress numérique en deux modes à 8, 44,1, 48 et 96 kHz, y compris avec 16 notes et une baisse du plafond en pleine lecture.
- Mesure spectrale et contrôle des limites de cutoff, de la pédale par canal et de la libération de notes superposées.
- Éditeur : mesures audio sur les 31 commandes de scène, position log du potard, plafond choisi dans l’interface, édition d’un coin en jeu et chargement d’un ancien patch.
- VST3 chargé dans Pedalboard sous Linux. Sur un accord de 16 notes, leurs 16 fondamentales sont présentes avec un plafond de 16. En passant à quatre voix, l’énergie aux fréquences des 12 notes écartées baisse de 60 dB. Sur la note MIDI 117 avec un drive élevé, l’énergie hors harmoniques mesurée à la sortie du VST3 passe de −31,1 dB en Éco à −37,7 dB en Précis.
- Restent à mesurer sur la machine cible : temps de bloc d’Ableton, charge multi-instance et niveaux d’aliasing avec automations rapides en situation musicale.
