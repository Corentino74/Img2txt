# Img2txt v4.0

**Convertisseur d'images en ASCII Art**, avec couleurs et multiples palettes !

![Img2txt v4.0](illustrations/app_icon.png)

## Installation rapide

### Windows

1. **ZIP portable** — dézippez `Img2txt-5.0-Windows.zip` et lancez `Img2txt_V5.0.exe`. Aucune installation, rien à configurer.
2. **Assistant d'installation** — lancez `Img2txt-5.0-Windows-x64.msi` (MSI) ou `Img2txt-5.0-Windows-x64.exe` (NSIS) et suivez l'assistant. Raccourcis du menu Démarrer créés, désinstallation gérée.
3. **Compilation à la main** :

### Linux

1. **Archive portable** — décompressez `Img2txt-5.0-Linux-x64.tar.gz` et lancez `bin/Img2txt_V5.0`.
2. **Compilation à la main** :
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="/chemin/vers/Qt"
cmake --build build -j$(nproc)
./build/Img2txt_V5.0
```

> L'application est **autonome** : toutes les dépendances Qt sont incluses dans les paquets (ZIP / MSI / tar.gz).


## Fonctionnalités

#### Mode de conversion **simple** (Monochrome)
-> Conversion en niveaux de gris avec une palette de caractères.
*Option **Inverser les couleurs** pour adapter à différents fonds*

#### Mode de conversion **couleur 1 cara** (Mono-caractère)
-> Utilise un unique caractère avec variations de couleurs.

#### Mode **Multi-caractères et couleur**
-> Combine **variations de caractères ET de couleurs**
Le rendu est plus détaillé et expressif !

#### Redimensionnement intelligent** avec préservation du ratio d'aspect

#### Aperçu en temps réel** dans l'interface

#### Export en .txt, .html et ANSI

---

## Algorithmes et fonctionnement

### 1. Chargement d'images

#### Images couleur (PNG, JPEG, etc.)
Utilise **stb_image.h** pour décoder les formats :
```cpp
int channels;
unsigned char* data = stbi_load(nomFichier.c_str(), &width, &height, &channels, 3);
// Force 3 canaux (RGB) même pour images avec alpha
```

#### Images PGM (niveaux de gris)
Lecture manuelle du format P5 (PGM binaire) :
- Lecture de l'en-tête : `P5 largeur hauteur maxval`
- Chargement des pixels en bloc
- Normalisation à 255 niveaux si nécessaire

### 2. Conversion en ASCII Art

#### Mode Simple (Monochrome)

**Algorithme de base** :
1. Pour chaque pixel `(x, y)` avec intensité `I` (0-255)
2. Calculer l'index dans la palette : `index = (I × (taille_palette - 1)) / 255`
3. Récupérer le caractère : `palette[index]`
4. **Sauter une ligne sur deux** : `y += 2` (correction ratio 2:1)

**Correction du ratio** : Les caractères ont un ratio hauteur/largeur ≈ 2:1. Pour éviter un étirement vertical, on saute une ligne d'image sur deux.

**Option Inverser** : Inverse l'ordre de la palette pour adapter aux fonds clairs/sombres.

#### Mode Couleur 1 cara (Mono-caractère)

**Algorithme** :
1. Pour chaque pixel `(x, y)` avec couleurs `(R, G, B)`
2. Utiliser **toujours le même caractère**
3. Trouver la couleur la plus proche dans la palette (algorithme ci-dessous)
4. Encoder avec codes couleur HTML/ANSI
5. **Sauter une ligne sur deux** : `y += 2`

#### Mode Couleur multi (Multi-caractères)

**Algorithme** :
1. Pour chaque pixel `(x, y)` avec couleurs `(R, G, B)`
2. Calculer la **luminosité** : `L = 0.299×R + 0.587×G + 0.114×B`
3. Choisir le caractère selon luminosité : `index_char = L × (nb_caractères - 1)`
4. Trouver la **couleur la plus proche** dans la palette
5. Encoder caractère + couleur
6. **Sauter une ligne sur deux** : `y += 2`

### 3. Recherche de couleur proche

Utilise la **distance euclidienne dans l'espace RGB** :

```cpp
int trouverCouleurProche(uint8_t r, uint8_t g, uint8_t b, const PaletteCouleur& palette) {
    int distanceMin = INT_MAX;
    int indexMin = 0;
    
    for (int i = 0; i < palette.couleurs.size(); ++i) {
        int dr = r - palette.couleurs[i].r;
        int dg = g - palette.couleurs[i].g;
        int db = b - palette.couleurs[i].b;
        int distance = dr*dr + dg*dg + db*db;
        
        if (distance < distanceMin) {
            distanceMin = distance;
            indexMin = i;
        }
    }
    
    return indexMin;
}
```

**Complexité** : O(n × m × p) où n = nb_pixels, m = nb_couleurs, p ≈ constante

### 4. Redimensionnement

Utilise un **moyennage par blocs** (box sampling) :

1. Calculer les ratios : `ratioX = largeur_old / largeur_new`
2. Pour chaque pixel de sortie `(x_out, y_out)` :
   - Calculer la zone source : `[x_start, x_end] × [y_start, y_end]`
   - Moyenner tous les pixels dans cette zone
   - Assigner la moyenne au pixel de sortie

**Avantages** :
- Évite l'aliasing (crénelage)
- Préserve les détails lors de la réduction
- Rapide (pas d'interpolation complexe)

### 5. Export des formats

#### Format .txt (Texte brut)
Écriture directe de la chaîne ASCII générée, sans métadonnées.

#### Format .html (Page web)
Structure complète avec :
- En-tête HTML5 avec charset UTF-8
- CSS inline pour style monospace : `font-family: 'Courier New', 'Consolas', monospace`
- Chaque caractère enrobé dans `<span style="color:rgb(R,G,B)">char</span>`
- Background personnalisable (noir/blanc)
- Line-height et letter-spacing optimisés pour rendu compact

#### Format .ansi (Terminal)
Utilise les **codes d'échappement ANSI** :
- True Color : `\033[38;2;R;G;Bm` pour définir la couleur du texte
- Reset : `\033[0m` en fin de ligne
- Compatible avec terminaux modernes (support 24-bit)

**Visualisation** :
```bash
cat fichier.ansi          # Afficher dans le terminal
less -R fichier.ansi      # Avec pagination
```

---

## Installation pour développement

### Dépendances

#### Linux (Ubuntu/Debian)
```bash
sudo apt update
sudo apt install build-essential cmake
sudo apt install qt6-base-dev qt6-base-dev-tools
sudo apt install libgl1-mesa-dev
```

#### Linux (Fedora/RHEL)
```bash
sudo dnf install gcc-c++ cmake
sudo dnf install qt6-qtbase-devel
sudo dnf install mesa-libGL-devel
```

#### Windows
2. Installer **Qt 6.10.1** (ou supérieur) via l'installateur officiel
3. Installer **CMake** 3.28 ou supérieur

#### macOS
```bash
brew install cmake qt@6
```

---

## Compilation

> Pré-requis : **CMake 3.16+**, **Qt 6** (testé avec 6.10), un compilateur **C++17** (MSVC 2022, GCC ou Clang).

### Compilation manuelle (toutes plateformes)
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="<chemin/vers/Qt>"
cmake --build build --config Release
```
L'exécutable produit est `Img2txt_V5.0` (dans `build/` sous Linux, `build/Release/` sous Windows).

### Dossier d'installation autonome (dépendances Qt incluses)
```bash
cmake --install build --prefix build/install
```
Produit sous `build/install/` un dossier complet (exe + DLLs Qt + plugins) directement exécutable.

### Générer les paquets — ZIP, MSI, installeur NSIS
Le packaging est entièrement géré par **CPack** : un seul fichier de configuration
(`CMakeLists.txt`), versions synchronisées automatiquement.
```powershell
# Windows : ZIP portable + MSI + installeur .exe
$env:WIX = "C:\Program Files (x86)\WiX Toolset v3.14\"   # requis pour le .msi
cd build ; cpack -C Release
```
```bash
# Linux : archive .tar.gz
cd build && cpack -C Release
```
Produit `Img2txt-5.0-<OS>-x64.{zip,msi,exe}`.

> Le `.msi` nécessite **WiX Toolset v3** et l'installeur `.exe` nécessite **NSIS**.
> Sans ces outils, seul le ZIP (Windows) / TGZ (Linux) est généré.

---

### Bibliothèques utilisées

- **Qt 6** : Framework d'interface graphique multiplateforme (LGPL v3)
  - [https://www.qt.io/](https://www.qt.io/)
  
- **stb_image.h** : Bibliothèque de chargement d'images (Public Domain)
  - Auteur : Sean Barrett
  - [https://github.com/nothings/stb](https://github.com/nothings/stb)

### Outils de développement

- **CMake** : Système de build multiplateforme
- **GCC/Clang/MSVC** : Compilateurs C++17
- **Git** : Gestion de versions

## Licence

Licence **MIT**
*Vous êtes les bienvenus pour toutes contribution au projet*


## Remerciements
- **stb_image** : Bibliothèque de chargement d'images de Sean Barrett
- **Qt Project** : Framework Qt6
- **Benjamin Albouy-Kissi**, pour l'idée originale
- **Arthur, Clément, Lucas et Mathis pour leurs soutient !**


## Contact
Pour toute question : corentinchitwood@gmail.com

<p align="center">
  Fait avec amour et beaucoup de caractères !
</p>

                              ???_~>i+?-+>l;,,,,,:;;;
                            +]-?{}]-<>i>>l;,,^^``''`,;
                          >><_?]_?->!I;;;II:,"^``'''''',
                        !-<>+-_++~!;,",,:;ll;:,"``````'^;
                        ;i__<}?+>l;!li<-[(trf/|1>;,^```'`;
                        :,;!<~--+>+}juXUQ0QJYzvxt]il:``''^
                        !+|nucvvcJLQ0ZZZO0LJUYcnxr{il;,"^^
                        i?cQ0OZmZZmwwwwqqmOQCCUcnjt{i;:,:",
                        l/LZwqdbbbddddddqw0LCCJzrt(?l,,^``"
                        (LwqqqddddbbdqmQLCQ0QCXj|({+;,"``"l
                        _Lww0CL0ZZZOLXf{~ii+}}-?1)()+:,"^>~
                        it1?+  [)xYUn{---[~,Ii+]])\\};l)/]+-
                         f1~-I,~?/0dJjnvuvunj||rucuj|-+1[j/|[
                         UcxuurxL0wdUtzJOOZOO00QCYvf|}+)-+\t~
                         QwdbbbbpOqwYxjXmqppppmQJXn\1]!)fff(
                        iQpdbpOzQ0qmUXvr(uvJ0QQXnf\){-!}tjj>
                         r0ZQx)YccYcf]<>)xUXjxcu/){}]+l+f)
                          nY/\YJvf1{]-1|/fjf\\\u|{}[]~;;
                           rrf(\)}{}}[[{}}tzXzUx{}[?_!:
                             vcUUXzYJcnunuzXXvj([[-~ii-<
                              fcJYzujjuczzYzx\[--+<<+_[-
                              i[nC0QLLLUYcnt)->i>_??])\
                               l<1nvuxrxjt{?+i<?]?]1\ff\>
                                 i--?--++~~+-????}|fjjjt{!
                                  ixr/)_~_-?--?{(/frxxxj\\)r\!
                                  nvxrxnxjffffrvYUUUYcnffrLLOmOQv~
                                 I)CCYununnnnnvYJCLLJYzvxX0OqbbppqZZj+
                              1whkcJLQCzccvvvczUJCCJYYXCZ0Zbhkbddpddbdpmc]!
                            OkhkahrzUCLJXccczYYUUJJYJmmZmdhhbkbdddbbbbhhkbbkbC
                        udahaahhahk/YJJJYccvvczYCZqwwwqbakdkkbdbdbbbkkhhhaao*ooakpO
                   w*##****ooaaakddpqqqmZmpdqqwwwpkahkkkkkbkdbdkbkbhh**o*#*oooooakp0_
               xk*####o##M###*oaoabpqwmmwwqpdbkhhbbhhhkkhkkbkbkbkhha**#*#**#**ohahkkbO
              o#####*#o##M##M######aooo**oakdbbbbhhhhhbhhbbdkbbbbhha#***###M##aka#*ohkd
           :J##M####**o*##M############***##*aahahhhhbbkkkkbkkkhbaao##oo#####ohbo###okdb
         IO#######**oo**######**#******#**ooo*o*oaahbkkkhkdkkhhbhao##oao###*abha*##*hwZp
        i*########*ooo*M#M##****o****oooooooo*###ohhhaaoakkhaakhao*#*oo##*oadhao##*ap0Zb
       "X*#######oo*ho###M##******oo*oooaoo*##*ookhko**ohko#ohao*###oa*#*oabpho*#*okwZqk
       |o*##M##*o***aa#####o**#****o*o****###**hkka*##*aka**ooa*##*aao##*akqdo**ooakqwba
      ;a*ooo##**oho*oa##*##oooo#*ooo*o**###**ohkbao*#*aha**ooa*#**ohh*##ohpmb#oaaoaakdpw
      {###ooo**ahh*#*oo####oooooo*oo**#*##*ohkdhho*##*hhao*oaooo*aaao*#ohdZqhoooooohpCUq




## Changelog v5.0

### FIXED Bug Chemins avec caractères spéciaux (é, ç, accents...) ne se chargeait pas

### FIXED Bug Désynchronisation de l'aperçu lors du redimensionnement

### FIXED Export ANSI enregistrait en .txt

### FEATURE Bouton "Copier dans le presse-papier"
-> Ajout d'un bouton permettant de copier le résultat ASCII directement dans le
presse-papier, via `QClipboard`.

### FEATURE Refonte de l'aperçu	ASCII								
-> Suppr du zoom/dézoom	
- L'aperçu affiche l'art "en entier", aussi grand que possible
- Le redimensionnement de l'image se fait désormais via **Ctrl + molette souris**

### FEAT Support multilingue (FR / EN / ES)
-> Langue détectée automatiquement au démarrage, avec possibilité de changer dans les
paramètres.

### TWEAKS Optimisation générale du code

### Setup d'un wizard d'installation MSI

