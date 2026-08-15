/********************************************************
 *		Halloween - block : monde de blocs		*
 *							*
 *	Couche de blocs en surcouche du monde BSP,	*
 *	rendue par le chemin moderne (voir gfx.h).	*
 *	Voir ROADMAP.md, phase 1.			*
 ********************************************************/

#ifndef BLOCK_INCLUDED
#define BLOCK_INCLUDED

#include "alloween.h"


// Cote d'un chunk, en blocs. 16 est le compromis habituel : assez gros
// pour amortir le cout d'un draw call, assez petit pour que remailler un
// chunk apres une edition reste imperceptible.
#define BLK_CHUNK_DIM		16
#define BLK_CHUNK_BLOCKS	(BLK_CHUNK_DIM * BLK_CHUNK_DIM * BLK_CHUNK_DIM)

// Nombre max de chunks resident en memoire pour l'instant. La table de
// hachage est dimensionnee en puissance de deux au dessus.
// Cubiser une map entiere demande beaucoup plus de chunks qu'une simple
// zone de construction : 4096 chunks = 16 Mo de blocs, ce qui reste
// raisonnable et couvre largement les maps du jeu.
// VERSION DU GENERATEUR DE MONDE.
//
// A INCREMENTER des que la cubisation change de resultat : taille des
// blocs, choix des matieres, formes posees, hauteur du sol.
//
// Un fichier .blocks ne decrit pas un monde entier — il s'applique par
// dessus ce que le generateur vient de produire. Deux generateurs
// differents donnent donc deux mondes differents sous les memes
// editions : des murs dans le vide, des trous dans la pierre.
//
// Ce numero permet de refuser proprement une carte trop ancienne. Sans
// lui, le jour ou des joueurs s'echangeront des cartes, chaque
// changement de cubisation les casserait toutes en silence — deux lignes
// aujourd'hui, un probleme insoluble une fois que des gens auront
// publie.
#define BLK_GEN_VERSION		1

#define BLK_MAX_CHUNKS		4096
#define BLK_HASH_SIZE		8192


// Types de blocs. Provisoirement un enum : la ROADMAP prevoit une
// palette decrite en donnees dans le manifeste du monde, pour qu'ajouter
// un type ne demande pas de recompiler.
enum
{
	BLK_AIR = 0,
	BLK_PIERRE,
	BLK_TERRE,
	BLK_BOIS,
	BLK_CITROUILLE,
	BLK_SORTIE,		// marche dessus : passe a la map suivante
	BLK_LAVA,		// rendu par le shader anime
	BLK_SECRET,		// visible seulement sous l'effet de la fiole

	BLK_TYPE_COUNT
};

// Formes. Une cellule pleine porte une matiere ET une forme : c'est ce
// qui evite d'enumerer tous les couples. Ajouter une forme ne duplique
// plus la palette des matieres, et inversement.
enum
{
	BLK_FORME_CUBE = 0,
	BLK_FORME_PENTE_X_PLUS,		// monte vers X+
	BLK_FORME_PENTE_X_MOINS,
	BLK_FORME_PENTE_Z_PLUS,
	BLK_FORME_PENTE_Z_MOINS,

	// Demi-pentes : une rampe douce recoit sinon un biseau pleine
	// hauteur par cellule, ce qui la transforme en dents de scie. Le
	// profil est choisi d'apres le plan d'origine.
	BLK_FORME_PENTE_X_PLUS_BAS,
	BLK_FORME_PENTE_X_MOINS_BAS,
	BLK_FORME_PENTE_Z_PLUS_BAS,
	BLK_FORME_PENTE_Z_MOINS_BAS,
	BLK_FORME_PENTE_X_PLUS_HAUT,
	BLK_FORME_PENTE_X_MOINS_HAUT,
	BLK_FORME_PENTE_Z_PLUS_HAUT,
	BLK_FORME_PENTE_Z_MOINS_HAUT,

	BLK_FORME_COUNT
};


// Au dela des types integres, la cubisation cree un type par texture
// rencontree dans la map d'origine, pour que les niveaux restent
// reconnaissables. Un octet par bloc borne le total.
#define BLK_MAX_TYPES		192


typedef struct tag_blkchunk
{
	int		cx, cy, cz;		// coordonnees du chunk (en chunks)
	byte		blocks[BLK_CHUNK_BLOCKS];	// matiere, 0 = vide
	byte		shape[BLK_CHUNK_BLOCKS];	// forme, 0 = cube
	byte		glow[BLK_CHUNK_BLOCKS];		// lueur recue de la lave
	GLuint		vbo;
	int		vertex_count;
	// Les faces sont regroupees par type dans le VBO : un bind de
	// texture et un draw call par type reellement present.
	int		range_start[BLK_MAX_TYPES];
	int		range_count[BLK_MAX_TYPES];
	hBool		dirty;			// maillage a reconstruire
	hBool		used;
	int		hash_next;		// chainage dans la table, -1 si fin

} blkchunk_t;


// Taille d'un bloc en unites monde. Cvar pour pouvoir calibrer a l'oeil
// en jeu : une porte de map fait 90 unites, le joueur environ 65.
extern cvar_t	blocksize;


hBool	blk_Init();
void	blk_Shutdown();

// Lecture / ecriture en coordonnees de blocs (pas en unites monde).
byte	blk_Get(int x, int y, int z);
void	blk_Set(int x, int y, int z, byte type);

// Forme d'une cellule, et pose matiere + forme en une fois.
byte	blk_GetShape(int x, int y, int z);
void	blk_SetShaped(int x, int y, int z, byte type, byte shape);

// Propage la lueur des blocs de lave sur leur voisinage.
void	blk_ComputeLavaGlow();

// Edition joueur : pose le bloc ET l'inscrit au journal. C'est la seule
// porte d'entree a utiliser pour une modification volontaire du monde ;
// blk_Set sert a la generation, qui n'a pas a etre journalisee.
void	blk_Edit(int x, int y, int z, byte type);

// Journal d'editions : rejoue le fichier de la map courante, ou l'efface.
void	blk_JournalReplay();
void	blk_JournalReset();

// Reparation du decor : les cavites creusees pendant la partie se
// rebouchent au bout d'un moment. Reset a chaque chargement de map, les
// coordonnees notees n'ayant aucun sens dans une autre grille.
void	blk_ReparationProcess();
void	blk_ReparationReset();

// Repertoire de donnees de l'utilisateur : APPDATA sous Windows, HOME
// ailleurs. C'est la que vont les journaux d'edition et les releves.
const char *blk_DossierUtilisateur();

// Conversion unites monde -> coordonnees de blocs.
void	blk_WorldToBlock(vect_t pos, int *out_x, int *out_y, int *out_z);

// Dessine tous les chunks. A appeler pendant la passe 3D, camera posee.
void	blk_Draw();

// Construction : lit les touches de pose/retrait. A appeler une fois par
// frame de jeu, apres le traitement des entrees du moteur.
void	blk_ProcessInput();

// Replace le joueur au depart s'il est tombe sous la map.
void	blk_CheckFall();

// Affiche l'etat de construction (type courant) a l'ecran.
void	blk_DispHUD();

// Viseur + vignette. A appeler en toute fin de frame.
void	blk_DrawOverlay();

// Libelle de la selection courante (bloc ou entite).
const char *blk_SelectionName();

// Rabote un deplacement contre les blocs pleins. start est suppose
// valide ; end est ramene a une position legale, axe par axe.
hBool	blk_ClipMove(vect_t start, vect_t *end, vect_t radius);

// Variante qui renseigne la trace du moteur (col, impact, normale du
// plan). Indispensable : la physique s'en sert pour le sol et le
// glissement. Renvoie true si un axe a ete bloque.
hBool	blk_ClipMoveTrace(vect_t start, vect_t *end, vect_t radius, CTRACE *trace);

// Cubise la geometrie BSP autour d'une position, sur un rayon donne en
// blocs : tout point de la grille situe en espace solide devient un bloc.
void	blk_Blockify(vect_t center, int radius_blocks);

// Cubise la map entiere, en s'appuyant sur la boite englobante des
// feuilles BSP.
void	blk_BlockifyMap();

// Quand vrai, la collision BSP est ignoree : seuls les blocs arretent le
// joueur. Necessaire pour pouvoir reellement creuser un tunnel.
extern cvar_t	blockonly;

extern hBool	blk_move_projectile;

// Ciel procedural et champ d'herbe de la map centrale. Voir block.cpp.
extern cvar_t	skyshader;
extern cvar_t	grassshader;
extern cvar_t	grassdensity;

void	blk_DrawHerbe();
void	blk_DrawCiel();
hBool	blk_CielActif();

// La porte de la map centrale, prise de possession, et les quelques
// creatures lachees dans son herbe.
extern cvar_t	doorhaunt;
extern cvar_t	gunhand;
extern cvar_t	gunhandx;
extern cvar_t	gunhandy;
extern cvar_t	gunhandz;
extern cvar_t	gunhandrot;
extern cvar_t	gunhandsize;
extern cvar_t	gunhandflip;
extern cvar_t	gunhandaxe;
extern cvar_t	monsterspeed;
extern cvar_t	manoir;
extern cvar_t	blk_colle;
extern cvar_t	monstercadence;
extern cvar_t	spectreoeil;
extern cvar_t	cycledureee;
extern cvar_t	massuecoups;
extern cvar_t	brume;
extern cvar_t	roquette;
extern cvar_t	viseurcible;
extern float	blk_nuit;
void	blk_ManoirHante();
void	blk_Cratere(vect_t centre, float rayon);
void	blk_MassueCoup();
void	blk_DrawCible();
void	blk_LacheFantomes();
void	blk_DrawBrume();
void	blk_DrawFoudre();
void	blk_ProjecteursManoir(int sol);
void	blk_DrawLavis();
void	blk_FoudreFrappe();
void	blk_PorteDraw();
hBool	blk_SpectreBind(hBool actif);
hBool	blk_LettreBind(hBool actif);
void	blk_PorteHantee();
void	blk_PeuplerHub();

// Galerie des creatures : original et conversion Blender cote a cote.
void	blk_VueCreatures();
void	blk_VueArmes();
hBool	blk_IsReady();
void	blk_MarqueProjectiles();
hBool	blk_CelBegin();
void	blk_CelEnd();
void	blk_ZebatSurface(pEntity Ent);
hBool	blk_ZebatOccupee(pEntity Ent);
void	blk_MorbakSurface(pEntity Ent);
hBool	blk_MorbakAccrochee(pEntity Ent);

// Lance un rayon dans la grille (traversee DDA). Renvoie true si un bloc
// plein est touche ; hit = le bloc touche, prev = la cellule vide juste
// avant, celle ou l'on pose.
hBool	blk_LineOfSight(vect_t from, vect_t to);

hBool	blk_RayCast(vect_t origin, vect_t dir, float max_dist,
		int *hit_x, int *hit_y, int *hit_z,
		int *prev_x, int *prev_y, int *prev_z);

// L'etat du monde, ecrit d'un bloc plutot qu'un journal d'ajouts.
void	blk_EtatSauve();
hBool	blk_EtatCharge();
void	blk_EtatProcess();

#endif // BLOCK_INCLUDED
