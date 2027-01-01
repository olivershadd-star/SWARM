# SWARM sur la Maschine+

Un instrument VST pour la **Maschine+** de Native Instruments, système **2.4.0** ou plus récent : les deux essaims, les
41 sons, le pad et tous les réglages du son. Version expérimentale : elle n'a pas encore tourné sur une vraie Maschine+.

## Installer

1. Télécharge `SWARM-MaschinePlus-Linux-x64.zip` dans la page **Releases**, puis extrais-le.
2. Éteins la Maschine+ et mets sa carte SD dans l'ordinateur.
3. Sur la carte, ouvre `Native Instruments`, puis `VST` (crée `VST` s'il n'existe pas).
4. Copie dedans le dossier **`SWARM.vst3`** tel quel, sans l'ouvrir. Ne copie pas le grand dossier extrait du ZIP.
5. Remets la carte et rallume la Maschine+.
6. **SETTINGS → SYSTEM → ADVANCED** (bouton 2). La première fois, appuie sur **UNLOCK** : c'est définitif.
7. **Custom VSTs** sur **ON** (bouton 5), puis **RESCAN** (bouton 6).

**Le charger** : dans un son vide, **SHIFT + BROWSER**, type **Instrument**, vendeur **ANKS Labs**, **SWARM**.

**Dans LIST mais pas dans le menu ?** Refais **RESCAN**. Si ça ne suffit pas, éteins et rallume.

**Attention** : n'enlève jamais la carte SD pendant qu'un son utilise un de ces plugins. La Maschine+ planterait.

Derrière SWARM, tu peux empiler les effets de la Maschine et **MODULAR BRIQUE**.

## Les pages

| Page | Potards |
|---|---|
| **1 Son** | Famille, Son, Pad gauche-droite, Pad haut-bas, Pad actif, Volume, Jeu, Voix max |
| **2 Essaim A** | désaccord, densité, onde, impulsion, largeur, centre, mouvement, accord |
| **3 Essaim B** | les mêmes, pour B |
| **4 Vie** | vie, courbe du désaccord et mouvements, pour A puis B |
| **5 Filtre** | mélange A/B, coupure, résonance, caractère, pousser, par note, type, clavier |
| **6 Mouvement** | enveloppe du filtre, LFO et ses effets |
| **7 Liens** | deux liens : de quoi, vers quoi, dose |
| **8 Saleté et grave** | saleté, mordant, lissage, grave propre, gain du son |
| **9 Métal et tôle** | anneau, FM, rapport, plaque |
| **10 Jeu** | attaque, déclin, maintien, relâche, glissé, unisson |
| **11 et 12 Espace** | chorus, délai, réverbe, qualité |

- **Le pad** mélange quatre sons. Dans les familles **Métal** et **Textures**, les coins sont impact, frottement,
  résonance et relâchement. Tourne les deux potards du pad : les autres potards suivent.
- Pad sur **Non** : les deux potards du pad affichent « (eteint) » et ne font rien.
- **Voix max** démarre à 4, pour ménager la petite puce de la Maschine+. L'unisson en consomme : à 2, chaque note prend
  deux voix.
- Changer de **Son** recharge tous les réglages, sauf Voix max et Qualité.
- Tes réglages sont sauvés avec le projet Maschine.
- Kinétakt, le bounce, le mixage, l'arrangement et le Mutator restent sous Windows. Les courbes ne se dessinent pas ici,
  mais celles des sons tournent, au tempo de la Maschine.

## Pour les développeurs

`cmake -S Maschine -B build-maschine -DCMAKE_BUILD_TYPE=Release`, sous Ubuntu 22.04. Tests : cible `test_maschine`.
