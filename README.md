![Halloween3D](logo.png)
# Halloween 3D 🎃
Halloween 3D Shooter Game Engine

**Licence.** Les versions publiees jusqu'au commit `87e1330` inclus restent
sous GNU GPL v3 — cette autorisation est irrevocable et n'est pas retiree.
Les versions suivantes sont proprietaires : voir [LICENSE](LICENSE).

<a href="https://www.buymeacoffee.com/jmapp" target="_blank"><img src="https://cdn.buymeacoffee.com/buttons/default-orange.png" alt="Buy Me A Coffee" height="41" width="174"></a>

Work in progess !

Features :
Simple and easy to understand code in C++
OpenGL Rendering
Lights
Scene
Entities
Fontes
Files
Camera
Maths
Load mesh : OBJ, ASE (Textures, Camera, Lights, Brush)
Load Textures : PNG, JPEG, TGA
Load and compute BSP tree, Lightmaps from 3DS max / OBJ map object


[Game video](https://www.youtube.com/watch?v=NV0X2O-RyTU)

Collision detection lib by Amir Geva : https://github.com/amirgeva/coldet
(present dans le depot, mais compile dans aucun build)

Audio : SDL2 (licence zlib). Le moteur a utilise BASS d'un4seen par le
passe ; il n'en depend plus depuis que la couche son est passee a SDL2.

PYRA Forum : https://pyra-handheld.com/boards/threads/the-commercial-game-halloween-fps-for-linux-is-now-the-open-source-project.99588/

Thanks to : gbudny, Farox, pocak100

for the impressive work on Linux/Pyra version of the game

Additional assets here : https://github.com/brizzly/Halloween3D_Assets


HOW TO BUILD
============

### *Linux :* 

```
In alloween.h :

//#define H_MAC
#define H_LINUX
//#define H_WINDOWS
```

cd Halloween3D/HalloweenSrc
mkdir Build
cd Build
cmake ..
make

### *macOS :*

```
In alloween.h :

//#define H_MAC
#define H_LINUX
//#define H_WINDOWS
```

open project_mac/ xcode project

### *windows :*

```
In alloween.h :

//#define H_MAC
//#define H_LINUX
#define H_WINDOWS
```
open project_vc15/ visual C++ project