# Test DSP autonome

Le moteur `SwarmEngine.h` n'a **aucune dépendance JUCE**. Sous Windows (Developer Command Prompt Visual Studio) :

```cmd
cl /std:c++17 /EHsc /O2 Tests\test_dsp.cpp /Fe:swarm_test.exe
swarm_test.exe preview.wav
```

Sous Linux/macOS (sans installer JUCE) :

```sh
g++ -std=c++17 -O2 -Wall -Wextra -pedantic Tests/test_dsp.cpp -o swarm_test
./swarm_test preview.wav
```

Le programme vérifie les quatre coins du Morpher, la sortie audio numérique (aucun NaN) et écrit 4 secondes d'une séquence de test en WAV stéréo 16 bits.

Test de stress additionnel : `g++ -std=c++17 -O2 Tests/stress_dsp.cpp -o swarm_stress && ./swarm_stress`.


`test_quality.cpp` vérifie le repliement spectral du Saw/Pulse et du drive,
le plafond de notes, la pédale par canal et l’excursion de cutoff.
Compiler avec `g++ -std=c++17 -O3 Tests/test_quality.cpp -o swarm_quality`,
puis exécuter `./swarm_quality`. La suite `SwarmControls` nécessite JUCE
et vérifie aussi le chemin éditeur → paramètre → signal et la reprise d’état.

`Tests/test_character.cpp` vérifie le moteur 0.14 : volumes, vie, grave propre, métal, jeu lié, unisson et réglages au hasard. `Tests/test_controls.cpp` vérifie l'interface, le Mutator, la capture de geste et les sauvegardes. Sous Linux, ce dernier a besoin d'un écran, même virtuel (`xvfb-run`).

`Tests/test_studio.cpp` vérifie tout ce qui entoure le synthé depuis la 0.15.0 : pas à l'heure, boucles calées, bounce, mixage, morceau, export, synchro avec un hôte, souris et changements au hasard pendant qu'un fil audio joue. À lancer aussi avec `ulimit -s 1024`, qui imite la pile de Windows.
