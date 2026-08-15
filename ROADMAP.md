# Roadmap — Halloween 3D : monde constructible & serveur persistant

Document de travail. Cap fixé :

> Un **mode créatif** où l'on construit et creuse librement, dans un **nouveau format de monde
> évolutif** qui remplace le BSP, sur un **serveur de construction persistant** en instances.

---

## Décisions prises

| Sujet | Décision |
|---|---|
| Gameplay | **Créatif**, palette d'outils et de blocs illimitée (pas de ressources à collecter) |
| Monde | **Abandon du BSP.** Nouveau format de monde évolutif et versionné |
| Maps existantes | Servent de **point de départ**, converties vers le nouveau format |
| Réseau | **Serveur persistant**, en **instances**, peu de joueurs par instance au début |
| Rendu | **VBO + shaders GLSL 1.20 dans le contexte legacy GL 2.1** — voir justification ci-dessous |
| Ordre | **Blocs d'abord**, réseau ensuite |

### Justification du choix de rendu

Le moteur actuel envoie la géométrie sommet par sommet à chaque frame (`glBegin/glEnd`) avec un
éclairage figé non programmable. Un monde de blocs représente des centaines de milliers de faces :
ce chemin est deux ordres de grandeur trop lent. Le rendu moderne envoie la géométrie **une fois**
en mémoire GPU (VBO) et la dessine en un appel, avec un éclairage écrit en shaders.

Le premier réflexe serait de passer en **OpenGL 3.3 core**. C'est une impasse ici : macOS n'offre
**aucun profil de compatibilité** (uniquement legacy 2.1 ou core 3.2/4.1). Demander un contexte core
supprimerait `glBegin/glEnd` d'un coup, donc tout le rendu existant — BSP, modèles, UI, console,
menus. La coexistence serait impossible sur la plateforme de développement principale.

**Mesure faite sur la machine cible (M4 Max, profil legacy émulé sur Metal) :**

```
GL_VERSION : 2.1 Metal - 90.5        GLSL : 1.20      MAX_TEXTURE_SIZE : 16384
VBO oui   VAO oui   FBO oui   NPOT oui   occlusion query oui   texture array oui
```

Le profil legacy expose **tout ce dont le monde de blocs a besoin, texture arrays comprises**. Or le
gain de performance vient des VBO, pas du profil : la géométrie part une fois en mémoire GPU au lieu
d'être réémise sommet par sommet à chaque frame.

→ **On construit le nouveau renderer en VBO + GLSL 1.20 à l'intérieur du contexte legacy.** Migrer
tout en core maintenant reviendrait à porter le renderer BSP qu'on prévoit justement de supprimer.
Le passage en core redeviendra pertinent plus tard, quand la surface fixed-function restante se
limitera à l'UI et aux modèles.

### Stratégie de coexistence

On **ne supprime pas le BSP tout de suite**. L'ancien chemin (campagne, monstres, armes) continue
de tourner pendant que le mode construction grandit sur le nouveau. `bsptree.cpp`, la collision BSP,
les outils `vis`/`rad` et `shader.cpp` ne disparaissent que le jour où les maps converties sont
assez bonnes pour les remplacer. Le loader `bspfile.cpp` survit plus longtemps : il alimente le
convertisseur.

---

## Le format de monde `.hworld`

Un **répertoire**, pas un fichier monolithique — c'est ce qui rend le serveur persistant simple :
seuls les chunks modifiés sont réécrits, la sauvegarde est incrémentale, la sync réseau aussi.

```
h1m0.hworld/
  world.json        manifeste : version de format, palette de blocs, métadonnées,
                    spawns, règles de l'instance
  chunks/           x.y.z.chunk — blocs compressés, un fichier par chunk modifié
  props.json        instances de modèles statiques (tombes, arbres, décor)
  entities.json     entités et scripts (repris des .hsl)
  journal.log       journal append-only des éditions (voir plus bas)
```

**Évolutivité, concrètement :**
- Champ `version` + migrations au chargement.
- **Palette de blocs data-driven** dans le manifeste : ajouter un type de bloc = éditer des
  données, pas recompiler. (À l'opposé de l'enum en dur d'`objet.h`.)
- Sections optionnelles : un fichier absent = fonctionnalité non utilisée, pas une erreur.
- Empaquetable en zip pour la distribution.

**Le journal d'éditions** (`chunk, index, ancien type, nouveau type, auteur, horodatage`) est la
pièce qui sert partout : undo/redo en solo, sync incrémentale en réseau, rollback anti-grief sur le
serveur, et relecture de l'historique d'une construction.

---

## Chantier 1 — Le monde de blocs

**Stockage.** Chunks 16×16×16, table de hachage éparse. Un bloc = 1 octet de type + 4 bits de
lumière. Taille du bloc à calibrer sur le `Radius` du `PlayerEnt` (les échelles du moteur viennent
des bounding boxes de modèles, pas d'une unité fixe).

**Rendu.** Un VBO par chunk, faces cachées supprimées (voisin plein = face non émise) + greedy
meshing pour fusionner les quads coplanaires de même texture. Reconstruction du **seul chunk sali**
à l'édition, idéalement sur un thread de meshing. Culling : frustum au niveau chunk + distance de
rendu. Plus de PVS — inutile à cette échelle sur du matériel moderne.

**Lumière.** Flood-fill (lumière de ciel + sources ponctuelles) stockée par bloc, plus une passe
d'ambient occlusion aux sommets — c'est ce qui donne le relief d'un monde de blocs. Recalcul limité
au chunk sali et à ses voisins.

**Collision.** Traversée DDA de la grille + AABB balayé. Bien plus simple et rapide que le trace de
faces BSP actuel. Les props statiques gardent un collider de maillage.

**Interaction.** Raycast DDA depuis le viseur → bloc touché + normale de face → retirer le bloc, ou
poser sur la face voisine.

**Banque de meshes.** Un bloc ne stocke pas une apparence mais un **identifiant de type** (1 octet).
La palette traduit cet ID en définition. Conséquence recherchée : améliorer un mesh le met à jour
**partout où il est référencé**, sans toucher aux mondes déjà construits. La palette vivant dans le
manifeste, ajouter un type reste de la donnée.

Une définition de type porte donc un **mode** :
- **cube plein** — participe à la suppression des faces cachées et à la collision DDA de la grille ;
- **mesh libre** (tombe, grille, escalier, statue) — rendu comme un prop instancié à la position du
  bloc, avec son propre collider.

⚠️ La distinction n'est pas cosmétique : un mesh non cubique **casse** les deux hypothèses qui
rendent le monde de blocs rapide — « mon voisin plein cache ma face » et « une cellule pleine est un
cube ». D'où deux chemins de rendu distincts, et non un type unique.

## Chantier 2 — L'éditeur in-game

C'est lui qui transforme « poser des blocs » en « faire des maps » :
palette et sélecteur de blocs, outils de zone (ligne, rectangle, remplissage, remplacement),
copier/coller, **undo/redo adossé au journal**, vol libre créatif, placement de props et d'entités.

## Chantier 3 — Conversion des maps existantes

Outil hors-ligne `.map` + `.hsl` → `.hworld` : voxelisation des volumes, report des textures,
extraction des entités, spawns et scripts depuis le `.hsl`, et les modèles décoratifs conservés en
props plutôt que voxelisés.


### Décision : des formes alignées sur la grille, pas seulement des cubes

Le monde reste une grille — on modèle en posant des éléments qui s'y alignent — mais **un élément
n'est pas forcément un cube**. Pente, demi-dalle, coin, arête biseautée : autant de formes qui
occupent une cellule et se raccordent proprement à leurs voisines. C'est ce qui permet de repartir
des maps existantes sans détruire leur lecture, tout en gardant un monde éditable bloc à bloc.

⚠️ **Conséquence sur le stockage, à traiter avant d'ajouter des formes.** Aujourd'hui un bloc est un
octet qui confond deux notions : sa **forme** et sa **matière**. Les quatre orientations de pente ont
donc chacune leur entrée et leur texture, dupliquée. Avec une dizaine de formes et les ~200 matières
récupérées des maps, ce produit explose et ne tient plus dans un octet.

→ **Séparer forme et matière** : deux octets par bloc au lieu d'un. La palette devient combinatoire
— n'importe quelle forme avec n'importe quelle matière — au lieu d'énumérer les couples. Le coût est
de 4 Ko par chunk, négligeable au regard de ce que ça débloque.

Ce que ça touche, dans l'ordre :
1. le stockage du chunk et les accesseurs ;
2. le mailleur, qui aiguille déjà sur la forme pour les pentes — il devient une table de formes ;
3. la passe de peinture, qui affecte séparément la forme (déduite de la normale d'origine) et la
   matière (déduite de la texture) ;
4. le **format du journal**, qui enregistre aujourd'hui un seul type par édition : il faut monter sa
   version et écrire les deux champs. Les journaux existants restent lisibles en migration.

La collision suit : une forme porte son propre test, le cube gardant le chemin AABB actuel.

**Cubiser la map existante** (creuser dans les murs, percer des tunnels) repose sur une propriété
déjà présente dans le moteur : `bsp_FindCamera` renvoie -1 hors de toute feuille, c'est-à-dire dans
la matière. Échantillonner le centre de chaque cellule de la grille suffit donc à savoir si elle est
pleine — pas besoin d'écrire un test solide/vide.

⚠️ Mais cubiser ne rend pas la map creusable pour autant : **la géométrie BSP d'origine est toujours
là et continue de bloquer**. Un tunnel creusé dans les cubes reste infranchissable tant que la
collision BSP s'applique. D'où la cvar `blockonly`, qui la désactive et ne laisse que les blocs
arrêter le joueur. C'est la préfiguration exacte de l'abandon du BSP décidé plus haut : le jour où
la conversion couvre toute la map, `blockonly` devient le mode normal et le BSP disparaît.

⚠️ **La conversion sera une approximation.** Les murs en biais, les détails fins et les surfaces
courbes des maps d'origine ne survivent pas à une grille. Le bon cadrage : la conversion produit un
**brouillon fidèle en volume et en ambiance**, qu'on retouche ensuite dans l'éditeur in-game. Viser
le pixel-perfect serait une impasse.

## Chantier 4 — Le serveur persistant

Serveur autoritaire sur **ENet** (UDP, canaux fiables/non fiables, portable) — OpenPlay est
définitivement abandonné, mais la taxonomie de paquets de `net_common.h` reste une bonne base de
départ (handshake, add/remove entité, inputs, chat).

Chaque **instance** possède son répertoire `.hworld` et son journal. Une édition de bloc est un
**événement fiable et ordonné**, validé par le serveur puis diffusé en delta. À la connexion, le
client reçoit les chunks modifiés, puis suit le journal. Limite de clients par instance en cvar
(`NET_MAXPLAYER` valait 8 — à ajuster). Permissions basiques et rollback via le journal.

⇒ **Même en solo, l'édition doit être codée comme un événement journalisé.** C'est la condition
pour que le réseau se greffe sans réécriture.

---

## Ordre de marche

- **Phase 0 — Socle de rendu.** ✅ *Fait.* Module `gfx` (`HalloweenSrc/gfx.h`, `gfx.cpp`) :
  résolution portable des points d'entrée GL, détection des capacités (`gfxinfo` en console),
  compilation de programmes GLSL, garde d'état pour la coexistence avec le fixed-function, et un
  test de fumée VBO + shader + texture array piloté par la cvar `gfxsmoke`.
- **Phase 1 — Monde de blocs.** Format `.hworld`, chunks, meshing, collision DDA, raycast,
  poser/retirer, palette data-driven, sauvegarde incrémentale, journal.
- **Phase 2 — Éditeur in-game.** Palette, outils de zone, undo/redo, vol créatif, props.
- **Phase 3 — Conversion des maps.** Convertisseur hors-ligne + passe de retouche in-game.
- **Phase 4 — Qualité visuelle.** Lumière, AO, ciel et ambiance Halloween, brouillard.
- **Phase 5 — Serveur persistant.** ENet, autorité serveur, sync par journal, instances,
  permissions.

## Points encore ouverts

1. **Taille du bloc et distance de rendu** — à calibrer une fois le socle de rendu debout ;
   ça détermine tout le reste (fidélité de conversion, coût mémoire, budget d'affichage).
2. **Devenir de la campagne** : la fait-on migrer vers `.hworld` à terme, ou reste-t-elle sur
   l'ancien chemin en mode « legacy » ?
3. **Verticalité du monde** : hauteur bornée (comme les maps actuelles) ou monde ouvert ?
4. **Identité des joueurs** sur le serveur persistant : pseudo libre, ou comptes ?
