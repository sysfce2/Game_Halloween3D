/********************************************************
 *		Halloween - block : monde de blocs		*
 *							*
 *	Voir block.h et ROADMAP.md (phase 1).		*
 ********************************************************/

#include "alloween.cpp"
#include "musicplayer.h"
#include "net_udp.h"

// En-tetes systeme. Le test porte sur _WIN32, fourni par le
// compilateur, et non sur H_WINDOWS : depuis que Windows compile par
// le chemin SDL, H_WINDOWS n'y est plus defini alors que l'on est
// bel et bien sous Windows.
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif


// Taille d'un bloc en unites monde. Repere de calibrage : dans les
// scripts de map, une porte s'ouvre de 90 unites et la distance
// d'activation vaut 45. Le joueur fait donc environ 65 de haut, ce qui
// place le bloc autour de 32 (joueur ~2 blocs, porte ~3).
cvar_t		blocksize = { BLOCKSIZE, "12", 12.0f, NULL };

// Ignore la collision BSP : seuls les blocs arretent le joueur. C'est la
// condition pour qu'un tunnel creuse dans une zone cubisee soit
// reellement praticable, la geometrie BSP d'origine etant toujours la.
cvar_t		blockonly = { BLOCKONLY, "0", 0.0f, NULL };

// Capture de la souris par le jeu. A 0, la souris reste libre : on joue
// a la manette et on garde la main sur le reste du bureau.
cvar_t		mousegrab = { MOUSEGRAB, "1", 1.0f, NULL };

// Visee a la souris, independante de la capture du curseur. Les deux
// etaient confondues : couper la capture coupait aussi la visee, et
// personne ne pouvait plus s'orienter au clavier. Separees, on peut
// avoir un curseur libre avec une visee active — ce dont un test
// automatise a besoin — sans imposer la capture au joueur.
cvar_t		mouselook = { MOUSELOOK, "1", 1.0f, NULL };

// Pose automatiquement la structure de test a l'entree dans une map.
// Evite d'avoir a ouvrir la console a chaque lancement pendant la mise
// au point de la phase 1.
cvar_t		blockdemo = { BLOCKDEMO, "0", 0.0f, NULL };

// Cubise toute la map au chargement, et bascule aussitot en mode
// creusable. C'est le mode "bac a sable" de la phase 3.
cvar_t		blockifyauto = { BLOCKIFYAUTO, "0", 0.0f, NULL };

// Taille d'une tuile de texture, en unites monde. Les UV sont projetees
// depuis les coordonnees monde et non par face : la texture redevient
// continue le long d'un mur, comme dans le niveau d'origine, au lieu de
// se repeter sur chaque cube.
cvar_t		blocktexsize = { BLOCKTEXSIZE, "128", 128.0f, NULL };

// Mode edition. A 0 on joue : ni construction, ni viseur de pose, ni
// vignette — le jeu se comporte normalement. A 1 on edite.
cvar_t		editmode = { EDITMODE, "1", 1.0f, NULL };

// Profondeur apparente du relief, en fraction de tuile. A 0 le
// parallaxe est inactif et la texture reste intacte.
//
// Desactive par defaut : sur les textures d'origine, dont la luminance
// fait un champ de hauteur bruite, le decalage brouille le detail de la
// pierre plus qu'il ne le creuse. Le code reste la, la cvar permet de
// juger — blockrelief 0.02 pour l'essayer.
cvar_t		blockrelief = { BLOCKRELIEF, "0", 0.0f, NULL };

// Force du parti pris graphique : quantification de l'eclairage, liisere
// d'aretes, lumiere de contour et saturation. 0 = rendu lisse.
cvar_t		blocktoon = { BLOCKTOON, "1", 1.0f, NULL };

// Ciel procedural et champ d'herbe de la map centrale. Separes : le
// ciel coute une passe plein ecran, l'herbe un gros VBO — on veut
// pouvoir couper l'un sans l'autre pour juger.
cvar_t		skyshader = { SKYSHADER, "1", 1.0f, NULL };
cvar_t		grassshader = { GRASSSHADER, "1", 1.0f, NULL };

// Brins par millier d'unites carrees de sol. Le budget total reste
// borne (BLK_HERBE_MAX_BRINS) : au dela, la densite plafonne.
cvar_t		grassdensity = { GRASSDENSITY, "11", 11.0f, NULL };

// La porte de la map centrale, prise de possession : elle bat et monte
// et descend de facon irreguliere, comme dans une maison hantee.
cvar_t		doorhaunt = { DOORHAUNT, "1", 1.0f, NULL };

// Le tromblon dans la main du Deplat, et son reglage dans cette main.
// Reglable en jeu : deplacer une arme de deux unites ne devrait pas
// demander une recompilation.
cvar_t		gunhand = { GUNHAND, "1", 1.0f, NULL };
cvar_t		gunhandx = { GUNHANDX, "0", 0.0f, NULL };
cvar_t		gunhandy = { GUNHANDY, "0", 0.0f, NULL };
cvar_t		gunhandz = { GUNHANDZ, "0", 0.0f, NULL };
cvar_t		gunhandrot = { GUNHANDROT, "0", 0.0f, NULL };
cvar_t		gunhandsize = { GUNHANDSIZE, "0.72", 0.72f, NULL };
cvar_t		gunhandflip = { GUNHANDFLIP, "1", 1.0f, NULL };

// Lequel des deux axes transverses de l'arme reste horizontal : celui
// des branches de l'arbalete. 1 = Y du modele, 0 = Z.
cvar_t		gunhandaxe = { GUNHANDAXE, "1", 1.0f, NULL };

// Vitesse de toutes les creatures, en facteur de leur allure d'origine.
// Chacune garde son temperament relatif — la chauve-souris reste plus
// vive que la momie — c'est l'ensemble qui ralentit.
cvar_t		monsterspeed = { MONSTERSPEED, "0.75", 0.75f, NULL };

// La map centrale rebatie en blocs : un manoir hante sur des collines.
// Coupee par defaut — c'est un autre monde que le hub d'origine, on
// choisit d'y aller.
cvar_t		manoir = { MANOIR, "0", 0.0f, NULL };

// A quelle fraction de son rayon une creature accrochee repose contre la
// paroi. Le rayon englobe les pattes tendues ; a un rayon plein, le
// corps flotte loin du mur.
cvar_t		blk_colle = { BLKCOLLE, "0.85", 0.85f, NULL };

// Delai minimal entre deux coups d'une creature armee, en millisecondes.
cvar_t		monstercadence = { MONSTERCADENCE, "1000", 1000.0f, NULL };

// Hauteur des yeux du fantome, en espace modele.
cvar_t		spectreoeil = { SPECTREOEIL, "15.8", 15.8f, NULL };

// Duree d'un cycle jour-nuit complet, en secondes.
cvar_t		cycledureee = { CYCLEDUREE, "120", 120.0f, NULL };

// Nombre de coups de massue pour abattre un bloc.
cvar_t		massuecoups = { MASSUECOUPS, "4", 4.0f, NULL };

// Brume au sol de la map centrale.
cvar_t		brume = { BRUME, "1", 1.0f, NULL };

// Le lance bombes tire des roquettes.
cvar_t		roquette = { ROQUETTEVAR, "1", 1.0f, NULL };

// Cerclage de la creature visee. Le viseur seul ne dit pas si l'on
// tient quelque chose.
cvar_t		viseurcible = { VISEURCIBLEVAR, "1", 1.0f, NULL };

// Avancee du cycle, relue par le reste du moteur pour accorder
// l'eclairage du decor a celui du ciel.
float		blk_nuit = 0.0f;


// L'etat du monde attend-il d'etre ecrit, et quand au plus tot.
// Declares ICI, en tete : blk_Journalise les marque bien avant
// l'endroit ou l'ecriture est definie.
static hBool	blk_etat_sale = false;
static float	blk_etat_prochain = 0.0f;

static blkchunk_t	*blk_chunks = NULL;
static int		blk_chunk_count = 0;
static int		blk_hash_head[BLK_HASH_SIZE];

static GLuint		blk_prog = 0;
static GLuint		blk_line_prog = 0;
static GLuint		blk_line_vbo = 0;
static hBool		blk_ready = false;
static hBool		blk_failed = false;
static hBool		blk_demo_done = false;
static hBool		blk_auto_done = false;
static float		blk_last_size = 0.0f;
static float		blk_last_texsize = 0.0f;
static hBool		blk_journal_replayed = false;
static byte		blk_pending_shape = BLK_FORME_CUBE;
static char		blk_loaded_map[256] = { 0 };
static int		blk_pending_map = -1;

static void		blk_ClearWorld();

// Le manoir est-il bati dans la grille courante ? Declare ici parce que
// blk_Draw, qui vide le monde au changement de map, doit pouvoir le
// desarmer.
static hBool		man_bati = false;

static void		blk_BuildTestStructure();
static hBool		blk_MenuInput();
static void		blk_DrawMenuPanels();
static void		blk_DrawMenuText();
static vect_t		blk_ViewDir();


//======================================================================
//	Palette
//
//	Provisoirement en dur. La ROADMAP prevoit de la decrire en donnees
//	dans le manifeste du monde, pour qu'ajouter un type de bloc ne
//	demande pas de recompiler.
//======================================================================

typedef struct tag_blktype
{
	float	r, g, b;

} blktype_t;

static const char	*blk_type_name[BLK_TYPE_COUNT] =
{
	"air", "pierre", "terre", "bois", "citrouille", "SORTIE (map suivante)", "lave"
};

// Type pose par la touche de construction.
static int		blk_current_type = BLK_PIERRE;
static int		blk_ab_vues = 0;
hBool			blk_move_projectile = false;

// Teinte appliquee sur la texture, pas couleur pleine.
static const blktype_t	blk_palette[BLK_TYPE_COUNT] =
{
	{ 0.00f, 0.00f, 0.00f },	// BLK_AIR, jamais dessine
	{ 1.00f, 1.00f, 1.00f },	// BLK_PIERRE
	{ 0.85f, 0.68f, 0.48f },	// BLK_TERRE
	{ 1.00f, 0.95f, 0.85f },	// BLK_BOIS
	{ 1.00f, 0.55f, 0.15f },	// BLK_CITROUILLE
	{ 0.35f, 1.00f, 0.55f },	// BLK_SORTIE, vert franc pour la reperer
	{ 1.00f, 1.00f, 1.00f }		// BLK_LAVA, teinte donnee par le shader
};

// Textures du jeu reutilisees par type. im_Load renvoie un index de la
// table du moteur, qui sert directement de nom d'objet GL.
static const char	*blk_tex_name[BLK_TYPE_COUNT] =
{
	NULL,			// BLK_AIR
	"murfinal.tga",		// BLK_PIERRE
	"Asphalt2.tga",		// BLK_TERRE
	"Oldwood.tga",		// BLK_BOIS
	"Oldwood.tga",		// BLK_CITROUILLE, teinte en orange
	"murfinal.tga",		// BLK_SORTIE
	NULL			// BLK_LAVA, texture prise sur la map
};

// Table dynamique : un type par texture. Les premiers slots sont les
// types integres, les suivants sont crees a la cubisation, un par
// texture rencontree dans la map.
static int		blk_tex[BLK_MAX_TYPES];
static blktype_t	blk_tint[BLK_MAX_TYPES];
static int		blk_type_count = BLK_TYPE_COUNT;


// Renvoie le type associe a une texture de map, en le creant au besoin.
static int blk_TypeForTexture(int gl_tex)
{
	int	i;

	for(i = 1; i < blk_type_count; i++)
	{
		if(blk_tex[i] == gl_tex)
			return i;
	}

	if(blk_type_count >= BLK_MAX_TYPES)
		return BLK_PIERRE;	// palette saturee, repli

	i = blk_type_count++;

	blk_tex[i] = gl_tex;
	blk_tint[i].r = 1.0f;
	blk_tint[i].g = 1.0f;
	blk_tint[i].b = 1.0f;

	return i;
}


//======================================================================
//	Shaders
//======================================================================

static const char *blk_vs =
	"#version 120\n"
	"attribute vec3 a_pos;\n"
	"attribute vec3 a_col;\n"
	"attribute vec2 a_uv;\n"
	"attribute vec2 a_wuv;\n"
	"attribute vec3 a_normal;\n"
	"attribute float a_glow;\n"
	"uniform mat4 u_mvp;\n"
	"varying vec3 v_col;\n"
	"varying vec2 v_uv;\n"
	"varying vec2 v_wuv;\n"
	"varying vec3 v_normal;\n"
	"varying vec3 v_world;\n"
	"varying float v_glow;\n"
	"void main()\n"
	"{\n"
	"	v_col = a_col;\n"
	"	v_uv = a_uv;\n"
	"	v_wuv = a_wuv;\n"
	"	v_normal = a_normal;\n"
	"	v_world = a_pos;\n"
	"	v_glow = a_glow;\n"
	"	gl_Position = u_mvp * vec4(a_pos, 1.0);\n"
	"}\n";

static const char *blk_fs =
	"#version 120\n"
	"uniform sampler2D u_tex;\n"
	"uniform vec3 u_eye;\n"
	"uniform float u_time;\n"
	"uniform float u_texel;\n"
	"uniform float u_relief;\n"
	"uniform float u_toon;\n"
	"uniform sampler2D u_norm;\n"
	"uniform float u_hasnorm;\n"
	"varying vec3 v_col;\n"
	"varying vec2 v_uv;\n"
	"varying vec2 v_wuv;\n"
	"varying vec3 v_normal;\n"
	"varying vec3 v_world;\n"
	"varying float v_glow;\n"
	"\n"
	"float hauteur(vec2 uv)\n"
	"{\n"
	"	// La luminance sert de champ de hauteur : le sombre est creux.\n"
	"	return dot(texture2D(u_tex, uv).rgb, vec3(0.299, 0.587, 0.114));\n"
	"}\n"
	"\n"
	"void main()\n"
	"{\n"
	"	vec3 n = normalize(v_normal);\n"
	"	vec3 ng = n;\n"
	"	vec3 up = (abs(n.y) > 0.9) ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);\n"
	"	vec3 tx = normalize(cross(up, n));\n"
	"	vec3 ty = cross(n, tx);\n"
	"\n"
	"	vec3 vdir = u_eye - v_world;\n"
	"	float dist = length(vdir);\n"
	"	vdir /= max(dist, 0.001);\n"
	"\n"
	"	// Vue exprimee dans le repere de la surface.\n"
	"	// Le plancher sur la composante normale borne le decalage : sans\n"
	"	// lui, un regard rasant etire la texture sur des dizaines de\n"
	"	// texels et la brouille au lieu de la creuser.\n"
	"	vec3 vts = vec3(dot(vdir, tx), dot(vdir, ty), max(dot(vdir, n), 0.55));\n"
	"\n"
	"	// Parallaxe par pas : on avance dans la texture jusqu'a passer\n"
	"	// sous le relief. C'est ce qui donne une profondeur reelle et\n"
	"	// pas seulement un ombrage — les pierres se creusent vraiment.\n"
	"	vec2 uv = v_wuv;\n"
	"	{\n"
	"		const int PAS = 8;\n"
	"		vec2 total = (vts.xy / vts.z) * u_relief;\n"
	"		vec2 dstep = total / float(PAS);\n"
	"		float couche = 1.0 / float(PAS);\n"
	"		float h = 1.0;\n"
	"		int i;\n"
	"\n"
	"		for(i = 0; i < PAS; i++)\n"
	"		{\n"
	"			if(hauteur(uv) >= h)\n"
	"				break;\n"
	"			uv -= dstep;\n"
	"			h -= couche;\n"
	"		}\n"
	"	}\n"
	"\n"
	"	vec3 t = texture2D(u_tex, uv).rgb;\n"
	"\n"
	"	// Normale : lue dans la carte derivee une fois pour la matiere,\n"
	"	// et ramenee dans le repere du monde par la base tangente.\n"
	"	if(u_hasnorm > 0.5)\n"
	"	{\n"
	"		vec3 nt = texture2D(u_norm, uv).rgb * 2.0 - 1.0;\n"
	"		n = normalize(tx * nt.x + ty * nt.y + n * nt.z);\n"
	"	}\n"
	"	else\n"
	"	{\n"
	"		float l0 = hauteur(uv + vec2(u_texel, 0.0));\n"
	"		float l1 = hauteur(uv - vec2(u_texel, 0.0));\n"
	"		float l2 = hauteur(uv + vec2(0.0, u_texel));\n"
	"		float l3 = hauteur(uv - vec2(0.0, u_texel));\n"
	"\n"
	"		n = normalize(n + (tx * (l1 - l0) + ty * (l3 - l2)) * 3.2);\n"
	"	}\n"
	"\n"
	"	// Lampe portee par le joueur, avec une pulsation de torche.\n"
	"	vec3 ldir = vdir;\n"
	"	float flicker = 0.93 + 0.07 * sin(u_time * 7.0) * sin(u_time * 3.1);\n"
	"	float atten = 1.0 / (1.0 + dist * dist * 0.0000012);\n"
	"	float diff = max(dot(n, ldir), 0.0);\n"
	"\n"
	"	// Quantification de l'eclairage : c'est elle qui fait le style.\n"
	"	// Un fondu etroit sur chaque marche evite l'escalier d'aliasing\n"
	"	// sans rendre le degrade continu.\n"
	"	{\n"
	"		float bandes = 4.0;\n"
	"		float e = diff * bandes;\n"
	"		float b = floor(e);\n"
	"		diff = (b + smoothstep(0.0, 0.35, fract(e))) / bandes;\n"
	"\n"
	"		float ea = atten * bandes;\n"
	"		float ba = floor(ea);\n"
	"		atten = mix(atten, (ba + smoothstep(0.0, 0.35, fract(ea))) / bandes, u_toon);\n"
	"	}\n"
	"\n"
	"	// Speculaire : la pierre accroche la lumiere en biais, c'est ce\n"
	"	// qui la fait paraitre mineralisee plutot que peinte.\n"
	"	vec3 hvec = normalize(ldir + vdir);\n"
	"	float spec = pow(max(dot(n, hvec), 0.0), 20.0) * 0.45;\n"
	"\n"
	"	vec3 torch = vec3(0.95, 0.66, 0.38) * (0.20 + 0.90 * diff) * atten * flicker;\n"
	"	// Cette ambiante remplace les lightmaps d'origine : reglee pour\n"
	"	// retrouver la luminosite d'avant, le relief et la torche venant\n"
	"	// en plus et non a la place.\n"
	"	vec3 ambient = vec3(1.48, 1.40, 1.52) * (0.74 + 0.26 * max(n.y, 0.0));\n"
	"\n"
	"	vec2 d = min(v_uv, vec2(1.0) - v_uv);\n"
	"	float edge = min(d.x, d.y);\n"
	"	float k = smoothstep(0.0, 0.04, edge);\n"
	"\n"
	"	// Lumiere de contour : un liisere froid sur les bords vus de\n"
	"	// biais, qui detache les volumes du fond.\n"
	"	// Sur la normale geometrique, pas la perturbee : celle ci devie\n"
	"	// partout et le contour s'allumerait sur toute la surface.\n"
	"	float rim = pow(1.0 - max(dot(ng, vdir), 0.0), 4.0);\n"
	"\n"
	"	vec3 c = t * v_col * (ambient + torch) * mix(0.80 - 0.18 * u_toon, 1.0, k);\n"
	"	c += vec3(1.0, 0.85, 0.65) * spec * atten * flicker;\n"
	"	c += vec3(0.30, 0.38, 0.58) * rim * u_toon * 0.14;\n"
	"\n"
	"	// Rougeoiement de la lave sur les parois voisines. La valeur\n"
	"	// vient de la grille, preparee a la cubisation : le fragment\n"
	"	// n'a pas a chercher ou sont les sources.\n"
	"	{\n"
	"		// Pas de carre ici : il ecrasait justement les valeurs\n"
	"		// faibles, c'est a dire tout le halo au dela du bord.\n"
	"		float braise = pow(v_glow, 1.25);\n"
	"		float onde = 0.80 + 0.20 * sin(u_time * 2.3 + v_world.x * 0.03 + v_world.z * 0.02);\n"
	"		c += vec3(1.00, 0.26, 0.05) * braise * onde * 1.9;\n"
	"	}\n"
	"\n"
	"	// Saturation legerement poussee : le style tient autant a la\n"
	"	// couleur qu'a la quantification.\n"
	"	{\n"
	"		float gris = dot(c, vec3(0.299, 0.587, 0.114));\n"
	"		c = mix(vec3(gris), c, 1.0 + 0.22 * u_toon);\n"
	"	}\n"
	"\n"
	"	gl_FragColor = vec4(c, 1.0);\n"
	"}\n";


// Programme dedie au surlignage du bloc vise : pas de texture, une
// couleur unie.
static const char *blk_line_vs =
	"#version 120\n"
	"attribute vec3 a_pos;\n"
	"uniform mat4 u_mvp;\n"
	"void main()\n"
	"{\n"
	"	gl_Position = u_mvp * vec4(a_pos, 1.0);\n"
	"}\n";

static const char *blk_line_fs =
	"#version 120\n"
	"uniform vec3 u_color;\n"
	"void main()\n"
	"{\n"
	"	gl_FragColor = vec4(u_color, 1.0);\n"
	"}\n";


//======================================================================
//	Chunks
//======================================================================

// Division entiere vers le bas : indispensable en coordonnees negatives,
// ou un simple / tronque vers zero et decale la grille d'un bloc.
static int blk_FloorDiv(int a, int b)
{
	int	q = a / b;

	if((a % b != 0) && ((a < 0) != (b < 0)))
		q--;

	return q;
}


static int blk_Mod(int a, int b)
{
	int	m = a % b;

	if(m < 0)
		m += b;

	return m;
}


static int blk_HashIndex(int cx, int cy, int cz)
{
	unsigned int	h;

	h = (unsigned int)(cx * 73856093) ^
	    (unsigned int)(cy * 19349663) ^
	    (unsigned int)(cz * 83492791);

	return (int)(h & (BLK_HASH_SIZE - 1));
}


static blkchunk_t *blk_FindChunk(int cx, int cy, int cz)
{
	int	i;

	if(blk_chunks == NULL)
		return NULL;

	i = blk_hash_head[blk_HashIndex(cx, cy, cz)];

	while(i >= 0)
	{
		if(blk_chunks[i].cx == cx &&
		   blk_chunks[i].cy == cy &&
		   blk_chunks[i].cz == cz)
			return &blk_chunks[i];

		i = blk_chunks[i].hash_next;
	}

	return NULL;
}


static blkchunk_t *blk_CreateChunk(int cx, int cy, int cz)
{
	blkchunk_t	*chunk;
	int		slot;
	int		bucket;

	if(blk_chunk_count >= BLK_MAX_CHUNKS)
	{
		m_ConsPrint((char *)"block: plus de slot de chunk libre (%d)", BLK_MAX_CHUNKS);
		return NULL;
	}

	slot = blk_chunk_count++;
	chunk = &blk_chunks[slot];

	memset(chunk, 0, sizeof(blkchunk_t));
	chunk->cx = cx;
	chunk->cy = cy;
	chunk->cz = cz;
	chunk->used = true;
	chunk->dirty = true;

	bucket = blk_HashIndex(cx, cy, cz);
	chunk->hash_next = blk_hash_head[bucket];
	blk_hash_head[bucket] = slot;

	return chunk;
}


byte blk_Get(int x, int y, int z)
{
	blkchunk_t	*chunk;
	int		lx, ly, lz;

	chunk = blk_FindChunk(blk_FloorDiv(x, BLK_CHUNK_DIM),
			      blk_FloorDiv(y, BLK_CHUNK_DIM),
			      blk_FloorDiv(z, BLK_CHUNK_DIM));

	if(chunk == NULL)
		return BLK_AIR;

	lx = blk_Mod(x, BLK_CHUNK_DIM);
	ly = blk_Mod(y, BLK_CHUNK_DIM);
	lz = blk_Mod(z, BLK_CHUNK_DIM);

	return chunk->blocks[(lz * BLK_CHUNK_DIM + ly) * BLK_CHUNK_DIM + lx];
}


byte blk_GetShape(int x, int y, int z)
{
	blkchunk_t	*chunk;
	int		lx, ly, lz;

	chunk = blk_FindChunk(blk_FloorDiv(x, BLK_CHUNK_DIM),
			      blk_FloorDiv(y, BLK_CHUNK_DIM),
			      blk_FloorDiv(z, BLK_CHUNK_DIM));

	if(chunk == NULL)
		return BLK_FORME_CUBE;

	lx = blk_Mod(x, BLK_CHUNK_DIM);
	ly = blk_Mod(y, BLK_CHUNK_DIM);
	lz = blk_Mod(z, BLK_CHUNK_DIM);

	return chunk->shape[(lz * BLK_CHUNK_DIM + ly) * BLK_CHUNK_DIM + lx];
}


void blk_Set(int x, int y, int z, byte type)
{
	blkchunk_t	*chunk;
	int		cx, cy, cz;
	int		lx, ly, lz;
	int		d;

	cx = blk_FloorDiv(x, BLK_CHUNK_DIM);
	cy = blk_FloorDiv(y, BLK_CHUNK_DIM);
	cz = blk_FloorDiv(z, BLK_CHUNK_DIM);

	chunk = blk_FindChunk(cx, cy, cz);

	if(chunk == NULL)
	{
		if(type == BLK_AIR)
			return;

		chunk = blk_CreateChunk(cx, cy, cz);
		if(chunk == NULL)
			return;
	}

	lx = blk_Mod(x, BLK_CHUNK_DIM);
	ly = blk_Mod(y, BLK_CHUNK_DIM);
	lz = blk_Mod(z, BLK_CHUNK_DIM);

	chunk->blocks[(lz * BLK_CHUNK_DIM + ly) * BLK_CHUNK_DIM + lx] = type;
	chunk->shape[(lz * BLK_CHUNK_DIM + ly) * BLK_CHUNK_DIM + lx] = blk_pending_shape;
	blk_pending_shape = BLK_FORME_CUBE;
	chunk->dirty = true;

	// Un bloc de bord change les faces visibles du chunk voisin.
	for(d = 0; d < 3; d++)
	{
		int	lo = (d == 0) ? lx : (d == 1) ? ly : lz;
		int	nx = cx, ny = cy, nz = cz;
		blkchunk_t *neighbour;

		if(lo != 0 && lo != BLK_CHUNK_DIM - 1)
			continue;

		if(d == 0)	nx += (lo == 0) ? -1 : 1;
		else if(d == 1)	ny += (lo == 0) ? -1 : 1;
		else		nz += (lo == 0) ? -1 : 1;

		neighbour = blk_FindChunk(nx, ny, nz);
		if(neighbour)
			neighbour->dirty = true;
	}
}


// Pose matiere et forme. blk_Set reste le chemin simple, qui pose un
// cube ; on passe par une variable intermediaire plutot que de dupliquer
// toute la logique de creation de chunk.
void blk_SetShaped(int x, int y, int z, byte type, byte shape)
{
	blk_pending_shape = shape;
	blk_Set(x, y, z, type);
	blk_pending_shape = BLK_FORME_CUBE;
}


void blk_WorldToBlock(vect_t pos, int *out_x, int *out_y, int *out_z)
{
	float	s = blocksize.value;

	if(s <= 0.0f)
		s = 32.0f;

	*out_x = (int)floor(pos.X / s);
	*out_y = (int)floor(pos.Y / s);
	*out_z = (int)floor(pos.Z / s);
}


// Hauteur des quatre coins pour chaque forme de pente, dans l'ordre
// (x,z) = (0,0) (1,0) (1,1) (0,1). Partagee par le mailleur et la
// collision : les deux doivent decrire exactement la meme surface.
static const float	blk_slope_h[12][4] =
{
	{ 0.0f, 1.0f, 1.0f, 0.0f },	// X+ pleine hauteur
	{ 1.0f, 0.0f, 0.0f, 1.0f },	// X-
	{ 0.0f, 0.0f, 1.0f, 1.0f },	// Z+
	{ 1.0f, 1.0f, 0.0f, 0.0f },	// Z-
	{ 0.0f, 0.5f, 0.5f, 0.0f },	// X+ moitie basse
	{ 0.5f, 0.0f, 0.0f, 0.5f },	// X-
	{ 0.0f, 0.0f, 0.5f, 0.5f },	// Z+
	{ 0.5f, 0.5f, 0.0f, 0.0f },	// Z-
	{ 0.5f, 1.0f, 1.0f, 0.5f },	// X+ moitie haute
	{ 1.0f, 0.5f, 0.5f, 1.0f },	// X-
	{ 0.5f, 0.5f, 1.0f, 1.0f },	// Z+
	{ 1.0f, 1.0f, 0.5f, 0.5f }	// Z-
};


//======================================================================
//	Maillage
//
//	Suppression des faces cachees uniquement : une face n'est emise que
//	si son voisin est de l'air. Le greedy meshing (fusion des quads
//	coplanaires) viendra ensuite.
//======================================================================

typedef struct tag_blkvertex
{
	float	x, y, z;
	float	r, g, b;
	float	u, v;	// 0..1 sur la face : sert au lisere d'aretes
	float	wu, wv;	// projection monde : sert a l'echantillonnage texture
	float	nx, ny, nz;	// normale : eclairage et relief
	float	glow;		// lueur recue de la lave

} blkvertex_t;

// Coordonnees de face pour le lisere d'aretes : les 4 coins du quad,
// dans l'ordre des coins de blk_face_corner.
static const float blk_corner_uv[4][2] =
{
	{ 0.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f }
};

// Variation deterministe par bloc : une paroi entiere de la meme teinte
// exacte ne laisse lire aucun volume.
static float blk_Jitter(int x, int y, int z)
{
	unsigned int	h;

	h = (unsigned int)(x * 73856093) ^
	    (unsigned int)(y * 19349663) ^
	    (unsigned int)(z * 83492791);

	h ^= h >> 13;
	h *= 1274126177u;
	h ^= h >> 16;

	return 0.92f + 0.16f * ((float)(h & 1023) / 1023.0f);
}

// Les 6 directions, et pour chacune les 4 coins de la face, exprimes en
// offsets 0/1 dans le cube unite.
static const int blk_face_dir[6][3] =
{
	{  1,  0,  0 }, { -1,  0,  0 },
	{  0,  1,  0 }, {  0, -1,  0 },
	{  0,  0,  1 }, {  0,  0, -1 }
};

static const float blk_face_shade[6] =
{
	0.80f, 0.80f,	// +X -X
	1.00f, 0.55f,	// +Y -Y  (dessus franchement plus clair que dessous)
	0.68f, 0.68f	// +Z -Z
};

static const int blk_face_corner[6][4][3] =
{
	{ {1,0,0}, {1,1,0}, {1,1,1}, {1,0,1} },	// +X
	{ {0,0,1}, {0,1,1}, {0,1,0}, {0,0,0} },	// -X
	{ {0,1,0}, {0,1,1}, {1,1,1}, {1,1,0} },	// +Y
	{ {0,0,1}, {0,0,0}, {1,0,0}, {1,0,1} },	// -Y
	{ {1,0,1}, {1,1,1}, {0,1,1}, {0,0,1} },	// +Z
	{ {0,0,0}, {0,1,0}, {1,1,0}, {1,0,0} }	// -Z
};


static void blk_BuildChunkMesh(blkchunk_t *chunk)
{
	// Majorant large : au pire chaque bloc emet ses 6 faces.
	static blkvertex_t	verts[BLK_CHUNK_BLOCKS * 6 * 6];
	int			count = 0;
	int			lx, ly, lz;
	int			pass;
	byte			present[BLK_MAX_TYPES];
	byte			neighbour[3][3][3];
	int			ao[4];
	int			face, corner;
	float			s = blocksize.value;
	float			ts = blocktexsize.value;

	if(s <= 0.0f)
		s = 32.0f;

	if(ts <= 0.0f)
		ts = 128.0f;

	// Un passage par type : les faces d'un meme type se retrouvent
	// contigues dans le VBO, ce qui permet un seul bind de texture et
	// un seul draw call par type present dans le chunk.
	//
	// Avec une palette qui peut atteindre 192 entrees, boucler sur tous
	// les types couterait 192 balayages du chunk. On repere donc
	// d'abord les types reellement presents.
	memset(chunk->range_start, 0, sizeof(chunk->range_start));
	memset(chunk->range_count, 0, sizeof(chunk->range_count));
	memset(present, 0, sizeof(present));

	for(lz = 0; lz < BLK_CHUNK_BLOCKS; lz++)
	{
		byte	t = chunk->blocks[lz];

		if(t != BLK_AIR && t < BLK_MAX_TYPES)
			present[t] = 1;
	}

	for(pass = 1; pass < BLK_MAX_TYPES; pass++)
	{
	if(present[pass] == 0)
		continue;

	chunk->range_start[pass] = count;

	for(lz = 0; lz < BLK_CHUNK_DIM; lz++)
	for(ly = 0; ly < BLK_CHUNK_DIM; ly++)
	for(lx = 0; lx < BLK_CHUNK_DIM; lx++)
	{
		int	cell = (lz * BLK_CHUNK_DIM + ly) * BLK_CHUNK_DIM + lx;
		byte	type = chunk->blocks[cell];
		byte	shape = chunk->shape[cell];
		float	lueur = (float)chunk->glow[cell] / 255.0f;
		int	bx, by, bz;

		if(type != (byte)pass)
			continue;

		bx = chunk->cx * BLK_CHUNK_DIM + lx;
		by = chunk->cy * BLK_CHUNK_DIM + ly;
		bz = chunk->cz * BLK_CHUNK_DIM + lz;

		// Voisinage complet lu une seule fois par bloc. Le relire par
		// face couterait six fois plus cher pour rien.
		{
			int	ox, oy, oz;

			for(ox = -1; ox <= 1; ox++)
			for(oy = -1; oy <= 1; oy++)
			for(oz = -1; oz <= 1; oz++)
				neighbour[ox + 1][oy + 1][oz + 1] =
					(blk_Get(bx + ox, by + oy, bz + oz) != BLK_AIR) ? 1 : 0;
		}

		// Biseau : le bloc n'est plus un cube, son maillage est ecrit a
		// part. La hauteur de chaque coin superieur vaut 0 du cote bas
		// de la pente et 1 du cote haut.
		if(shape != BLK_FORME_CUBE && shape < BLK_FORME_COUNT)
		{
			const float	(*slope_h)[4] = blk_slope_h;

			static const int	slope_xz[4][2] =
			{
				{ 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }
			};

			const float	*h = slope_h[shape - BLK_FORME_PENTE_X_PLUS];
			float		jit = blk_Jitter(bx, by, bz);
			int		quad[6] = { 0, 1, 2, 0, 2, 3 };
			int		k;

			// Rampe : le quad superieur incline.
			for(k = 0; k < 6; k++)
			{
				int	c = quad[k];

				verts[count].x = (float)(bx + slope_xz[c][0]) * s;
				verts[count].y = ((float)by + h[c]) * s;
				verts[count].z = (float)(bz + slope_xz[c][1]) * s;
				verts[count].r = blk_tint[type].r * 0.95f * jit;
				verts[count].g = blk_tint[type].g * 0.95f * jit;
				verts[count].b = blk_tint[type].b * 0.95f * jit;
				verts[count].u = (float)slope_xz[c][0];
				verts[count].v = (float)slope_xz[c][1];
				verts[count].wu = verts[count].x / ts;
				verts[count].wv = verts[count].z / ts;

				// Normale de la rampe : inclinee vers le cote bas.
				verts[count].nx = -(h[1] - h[0]);
				verts[count].ny = 1.0f;
				verts[count].nz = -(h[3] - h[0]);
				verts[count].glow = lueur;
				count++;
			}

			// Faces laterales et arriere, uniquement la ou il y a de la
			// matiere a fermer.
			for(k = 0; k < 4; k++)
			{
				int	c0 = k;
				int	c1 = (k + 1) & 3;
				int	seq[6] = { 0, 1, 2, 0, 2, 3 };
				int	q;

				// Arete entierement au sol : rien a fermer.
				if(h[c0] == 0.0f && h[c1] == 0.0f)
					continue;

				for(q = 0; q < 6; q++)
				{
					int	idx = seq[q];
					int	c = (idx == 0 || idx == 3) ? c0 : c1;
					float	hy = (idx == 0 || idx == 1) ? 0.0f
						: ((c == c0) ? h[c0] : h[c1]);

					verts[count].x = (float)(bx + slope_xz[c][0]) * s;
					verts[count].y = ((float)by + hy) * s;
					verts[count].z = (float)(bz + slope_xz[c][1]) * s;
					verts[count].r = blk_tint[type].r * 0.72f * jit;
					verts[count].g = blk_tint[type].g * 0.72f * jit;
					verts[count].b = blk_tint[type].b * 0.72f * jit;
					verts[count].u = (float)((idx == 0 || idx == 3) ? 0.0f : 1.0f);
					verts[count].v = hy;
					verts[count].wu = verts[count].x / ts;
					verts[count].wv = verts[count].y / ts;
					verts[count].nx = (float)(slope_xz[c0][0] == slope_xz[c1][0] ?
						(slope_xz[c0][0] ? 1 : -1) : 0);
					verts[count].ny = 0.0f;
					verts[count].nz = (float)(slope_xz[c0][1] == slope_xz[c1][1] ?
						(slope_xz[c0][1] ? 1 : -1) : 0);
					verts[count].glow = lueur;
					count++;
				}
			}

			// Dessous, si le bloc du dessous est vide.
			if(blk_Get(bx, by - 1, bz) == BLK_AIR)
			{
				int	seq[6] = { 0, 1, 2, 0, 2, 3 };
				int	q;

				for(q = 0; q < 6; q++)
				{
					int	c = seq[q];

					verts[count].x = (float)(bx + slope_xz[c][0]) * s;
					verts[count].y = (float)by * s;
					verts[count].z = (float)(bz + slope_xz[c][1]) * s;
					verts[count].r = blk_tint[type].r * 0.55f * jit;
					verts[count].g = blk_tint[type].g * 0.55f * jit;
					verts[count].b = blk_tint[type].b * 0.55f * jit;
					verts[count].u = (float)slope_xz[c][0];
					verts[count].v = (float)slope_xz[c][1];
					verts[count].wu = verts[count].x / ts;
					verts[count].wv = verts[count].z / ts;
					verts[count].nx = 0.0f;
					verts[count].ny = -1.0f;
					verts[count].nz = 0.0f;
					verts[count].glow = lueur;
					count++;
				}
			}

			continue;
		}

		for(face = 0; face < 6; face++)
		{
			float	shade;
			int	tri[6] = { 0, 1, 2, 0, 2, 3 };
			int	t;

			if(blk_Get(bx + blk_face_dir[face][0],
				   by + blk_face_dir[face][1],
				   bz + blk_face_dir[face][2]) != BLK_AIR)
				continue;

			shade = blk_face_shade[face];

			shade *= blk_Jitter(bx, by, bz);

			// Occlusion ambiante : chaque coin s'assombrit selon les
			// blocs qui l'entourent. C'est ce qui creuse les angles
			// et donne du relief a une paroi unie.
			{
				int	axis0 = -1, axis1 = -1, ax;
				int	dir[3];

				dir[0] = blk_face_dir[face][0];
				dir[1] = blk_face_dir[face][1];
				dir[2] = blk_face_dir[face][2];

				for(ax = 0; ax < 3; ax++)
				{
					if(dir[ax] != 0)
						continue;

					if(axis0 < 0)	axis0 = ax;
					else		axis1 = ax;
				}

				for(t = 0; t < 4; t++)
				{
					int	off[3];
					int	s0[3], s1[3], sc[3];
					int	a, side0, side1, diag;
					int	co[3];

					co[0] = blk_face_corner[face][t][0];
					co[1] = blk_face_corner[face][t][1];
					co[2] = blk_face_corner[face][t][2];

					for(a = 0; a < 3; a++)
						off[a] = dir[a];

					for(a = 0; a < 3; a++)
					{
						s0[a] = off[a];
						s1[a] = off[a];
						sc[a] = off[a];
					}

					s0[axis0] += (co[axis0] ? 1 : -1);
					s1[axis1] += (co[axis1] ? 1 : -1);
					sc[axis0] += (co[axis0] ? 1 : -1);
					sc[axis1] += (co[axis1] ? 1 : -1);

					side0 = neighbour[s0[0] + 1][s0[1] + 1][s0[2] + 1];
					side1 = neighbour[s1[0] + 1][s1[1] + 1][s1[2] + 1];
					diag = neighbour[sc[0] + 1][sc[1] + 1][sc[2] + 1];

					// Deux cotes pleins : le coin est enferme, pas
					// besoin de regarder la diagonale.
					if(side0 && side1)
						ao[t] = 0;
					else
						ao[t] = 3 - (side0 + side1 + diag);
				}
			}

			for(t = 0; t < 6; t++)
			{
				float	occ;

				corner = tri[t];
				occ = 0.55f + 0.15f * (float)ao[corner];

				verts[count].x = (float)(bx + blk_face_corner[face][corner][0]) * s;
				verts[count].y = (float)(by + blk_face_corner[face][corner][1]) * s;
				verts[count].z = (float)(bz + blk_face_corner[face][corner][2]) * s;
				verts[count].r = blk_tint[type].r * shade * occ;
				verts[count].g = blk_tint[type].g * shade * occ;
				verts[count].b = blk_tint[type].b * shade * occ;
				verts[count].u = blk_corner_uv[corner][0];
				verts[count].v = blk_corner_uv[corner][1];
				verts[count].nx = (float)blk_face_dir[face][0];
				verts[count].ny = (float)blk_face_dir[face][1];
				verts[count].nz = (float)blk_face_dir[face][2];

				// Projection planaire selon l'axe de la face :
				// deux blocs voisins prolongent le motif au
				// lieu de le redemarrer.
				if(face == 0 || face == 1)
				{
					verts[count].wu = verts[count].z / ts;
					verts[count].wv = verts[count].y / ts;
				}
				else if(face == 2 || face == 3)
				{
					verts[count].wu = verts[count].x / ts;
					verts[count].wv = verts[count].z / ts;
				}
				else
				{
					verts[count].wu = verts[count].x / ts;
					verts[count].wv = verts[count].y / ts;
				}

				count++;
			}
		}
	}

	chunk->range_count[pass] = count - chunk->range_start[pass];
	}

	if(chunk->vbo == 0)
		GFX_GenBuffers(1, &chunk->vbo);

	GFX_BindBuffer(GL_ARRAY_BUFFER, chunk->vbo);
	GFX_BufferData(GL_ARRAY_BUFFER, count * sizeof(blkvertex_t),
		count ? verts : NULL, GL_STATIC_DRAW);
	GFX_BindBuffer(GL_ARRAY_BUFFER, 0);

	chunk->vertex_count = count;
	chunk->dirty = false;
}




//======================================================================
//	Cartes de normales
//
//	Derivees une fois par matiere, a partir des textures du jeu relues
//	depuis le GPU. Deriver le relief par fragment, comme je le faisais,
//	echantillonne trop peu et trop bruite : ici on filtre correctement
//	(Sobel, bouclage sur les bords puisque les textures se repetent) et
//	le shader n'a plus qu'a lire une normale toute prete.
//======================================================================

static int	blk_norm[BLK_MAX_TYPES];
static hBool	blk_norm_done[BLK_MAX_TYPES];
static GLuint	blk_norm_next = 40000;	// noms GL hors de la plage du moteur


static float blk_Luma(const byte *px, int w, int h, int x, int y)
{
	const byte	*p;

	// Bouclage : les textures se repetent, un bord n'est pas une fin.
	x = (x % w + w) % w;
	y = (y % h + h) % h;

	p = px + (y * w + x) * 4;

	return (0.299f * (float)p[0] + 0.587f * (float)p[1] + 0.114f * (float)p[2]) / 255.0f;
}


// Fabrique la carte de normales d'une matiere. Renvoie 0 si la texture
// n'est pas lisible.
static int blk_BuildNormalMap(int gl_tex)
{
	GLint	w = 0, h = 0;
	byte	*src;
	byte	*dst;
	GLuint	id;
	int	x, y;

	if(gl_tex == 0)
		return 0;

	glBindTexture(GL_TEXTURE_2D, (GLuint)gl_tex);
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);

	if(w <= 0 || h <= 0 || w > 2048 || h > 2048)
		return 0;

	src = (byte *)malloc((size_t)w * (size_t)h * 4);
	dst = (byte *)malloc((size_t)w * (size_t)h * 3);

	if(src == NULL || dst == NULL)
	{
		free(src);
		free(dst);
		return 0;
	}

	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, src);

	for(y = 0; y < h; y++)
	for(x = 0; x < w; x++)
	{
		float	gx, gy, nz, inv;
		byte	*o = dst + (y * w + x) * 3;

		// Sobel : moins sensible au bruit qu'une simple difference.
		gx = (blk_Luma(src, w, h, x - 1, y - 1) + 2.0f * blk_Luma(src, w, h, x - 1, y) + blk_Luma(src, w, h, x - 1, y + 1))
		   - (blk_Luma(src, w, h, x + 1, y - 1) + 2.0f * blk_Luma(src, w, h, x + 1, y) + blk_Luma(src, w, h, x + 1, y + 1));

		gy = (blk_Luma(src, w, h, x - 1, y - 1) + 2.0f * blk_Luma(src, w, h, x, y - 1) + blk_Luma(src, w, h, x + 1, y - 1))
		   - (blk_Luma(src, w, h, x - 1, y + 1) + 2.0f * blk_Luma(src, w, h, x, y + 1) + blk_Luma(src, w, h, x + 1, y + 1));

		gx *= 1.8f;
		gy *= 1.8f;
		nz = 1.0f;

		inv = 1.0f / (float)sqrt((double)(gx * gx + gy * gy + nz * nz));

		o[0] = (byte)((gx * inv * 0.5f + 0.5f) * 255.0f);
		o[1] = (byte)((gy * inv * 0.5f + 0.5f) * 255.0f);
		o[2] = (byte)((nz * inv * 0.5f + 0.5f) * 255.0f);
	}

	id = blk_norm_next++;

	glBindTexture(GL_TEXTURE_2D, id);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, dst);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glBindTexture(GL_TEXTURE_2D, 0);

	free(src);
	free(dst);

	return (int)id;
}


static int blk_NormalMapFor(int type)
{
	if(type < 0 || type >= BLK_MAX_TYPES)
		return 0;

	if(blk_norm_done[type] == false)
	{
		blk_norm_done[type] = true;
		blk_norm[type] = blk_BuildNormalMap(blk_tex[type]);
	}

	return blk_norm[type];
}

//======================================================================
//	Lueur de la lave
//
//	La lave doit teinter les parois qui la bordent. Plutot que de le
//	chercher par fragment — il faudrait connaitre toutes les sources —
//	on prepare une valeur par bloc a la cubisation : chaque cellule de
//	lave arrose son voisinage, et le mailleur la transmet au shader.
//======================================================================

#define BLK_GLOW_RAYON	6

static void blk_GlowSplat(int x, int y, int z, byte valeur)
{
	blkchunk_t	*chunk;
	int		lx, ly, lz, idx;

	chunk = blk_FindChunk(blk_FloorDiv(x, BLK_CHUNK_DIM),
			      blk_FloorDiv(y, BLK_CHUNK_DIM),
			      blk_FloorDiv(z, BLK_CHUNK_DIM));

	if(chunk == NULL)
		return;

	lx = blk_Mod(x, BLK_CHUNK_DIM);
	ly = blk_Mod(y, BLK_CHUNK_DIM);
	lz = blk_Mod(z, BLK_CHUNK_DIM);
	idx = (lz * BLK_CHUNK_DIM + ly) * BLK_CHUNK_DIM + lx;

	if(chunk->glow[idx] < valeur)
	{
		chunk->glow[idx] = valeur;
		chunk->dirty = true;
	}
}


void blk_ComputeLavaGlow()
{
	int	i;
	int	sources = 0;

	if(blk_chunks == NULL)
		return;

	for(i = 0; i < blk_chunk_count; i++)
		memset(blk_chunks[i].glow, 0, sizeof(blk_chunks[i].glow));

	for(i = 0; i < blk_chunk_count; i++)
	{
		blkchunk_t	*chunk = &blk_chunks[i];
		int		lx, ly, lz;

		for(lz = 0; lz < BLK_CHUNK_DIM; lz++)
		for(ly = 0; ly < BLK_CHUNK_DIM; ly++)
		for(lx = 0; lx < BLK_CHUNK_DIM; lx++)
		{
			int	bx, by, bz;
			int	ox, oy, oz;

			if(chunk->blocks[(lz * BLK_CHUNK_DIM + ly) * BLK_CHUNK_DIM + lx] != BLK_LAVA)
				continue;

			sources++;

			bx = chunk->cx * BLK_CHUNK_DIM + lx;
			by = chunk->cy * BLK_CHUNK_DIM + ly;
			bz = chunk->cz * BLK_CHUNK_DIM + lz;

			for(ox = -BLK_GLOW_RAYON; ox <= BLK_GLOW_RAYON; ox++)
			for(oy = -BLK_GLOW_RAYON; oy <= BLK_GLOW_RAYON; oy++)
			for(oz = -BLK_GLOW_RAYON; oz <= BLK_GLOW_RAYON; oz++)
			{
				float	d = (float)sqrt((double)(ox * ox + oy * oy + oz * oz));
				float	f;

				if(d > (float)BLK_GLOW_RAYON)
					continue;

				// Decroissance douce, un peu plus large vers le
				// haut : une nappe de lave eclaire surtout ce
				// qui la surplombe.
				f = 1.0f - d / (float)(BLK_GLOW_RAYON + (oy > 0 ? 1 : 0));

				if(f <= 0.0f)
					continue;

				blk_GlowSplat(bx + ox, by + oy, bz + oz, (byte)(f * 255.0f));
			}
		}
	}

	m_ConsPrint((char *)"block: lueur de lave depuis %d sources", sources);
}

//======================================================================
//	Initialisation et rendu
//======================================================================

hBool blk_Init()
{
	int	i;

	if(blk_ready)
		return true;

	if(blk_failed)
		return false;

	if(gfx_Init() == false || gfx_caps.ready == false)
	{
		blk_failed = true;
		return false;
	}

	blk_prog = gfx_BuildProgram(blk_vs, blk_fs);
	if(blk_prog == 0)
	{
		blk_failed = true;
		return false;
	}

	blk_chunks = (blkchunk_t *)malloc(sizeof(blkchunk_t) * BLK_MAX_CHUNKS);
	if(blk_chunks == NULL)
	{
		m_ConsPrint((char *)"block: allocation des chunks impossible");
		blk_failed = true;
		return false;
	}

	memset(blk_chunks, 0, sizeof(blkchunk_t) * BLK_MAX_CHUNKS);

	for(i = 0; i < BLK_HASH_SIZE; i++)
		blk_hash_head[i] = -1;

	// Textures du jeu pour les types integres.
	for(i = 0; i < BLK_MAX_TYPES; i++)
	{
		blk_tex[i] = 0;
		blk_tint[i].r = 1.0f;
		blk_tint[i].g = 1.0f;
		blk_tint[i].b = 1.0f;
	}

	for(i = 0; i < BLK_TYPE_COUNT; i++)
	{
		blk_tint[i] = blk_palette[i];

		if(blk_tex_name[i] == NULL)
			continue;

		blk_tex[i] = im_Load((char *)blk_tex_name[i], -1,
			(int)picmip.value, false);
	}

	blk_type_count = BLK_TYPE_COUNT;

	blk_line_prog = gfx_BuildProgram(blk_line_vs, blk_line_fs);

	blk_chunk_count = 0;
	blk_ready = true;

	// Les degats en attente portaient sur la grille precedente.
	blk_ReparationReset();

	m_ConsPrint((char *)"block: monde de blocs pret (bloc = %d unites)", (int)blocksize.value);

	return true;
}


void blk_Shutdown()
{
	int	i;

	if(blk_chunks)
	{
		for(i = 0; i < blk_chunk_count; i++)
		{
			if(blk_chunks[i].vbo)
				GFX_DeleteBuffers(1, &blk_chunks[i].vbo);
		}

		free(blk_chunks);
		blk_chunks = NULL;
	}

	if(blk_prog)
	{
		GFX_DeleteProgram(blk_prog);
		blk_prog = 0;
	}

	blk_chunk_count = 0;
	blk_ready = false;
}




//======================================================================
//	Apercu 3D de la selection
//
//	Un petit cube qui tourne dans un coin de l'ecran, texture avec le
//	bloc selectionne : on voit ce qu'on s'apprete a poser au lieu de
//	lire un numero.
//======================================================================

static GLuint	blk_preview_vbo = 0;
static float	blk_preview_angle = 0.0f;

static void blk_DrawPreview()
{
	blkvertex_t	verts[36];
	float		mvp[16];
	float		ca, sa, ct, st;
	float		r[9];
	float		tilt = 0.5f;		// ~28 degres, pour voir trois faces
	float		scale = 0.16f;
	float		cx = 0.80f;
	float		cy = -0.66f;
	float		sx, sy;
	GLint		viewport[4];
	GLint		a_pos, a_col, a_uv, a_wuv, a_normal, a_glow, u_mvp, u_tex;
	int		face, corner, t, count = 0;
	int		tex_type;
	hBool		is_entity;

	if(blk_prog == 0)
		return;

	glGetIntegerv(GL_VIEWPORT, viewport);
	if(viewport[2] <= 0 || viewport[3] <= 0)
		return;

	is_entity = (blk_current_type >= blk_type_count) ? true : false;

	// Une entite n'est pas un cube : afficher un cube qui tourne
	// tromperait sur ce qui va etre pose. Tant que l'apercu ne sait pas
	// dessiner le modele, on n'affiche rien et le nom fait le travail.
	if(is_entity)
		return;

	tex_type = blk_current_type;

	blk_preview_angle += 0.6f;
	if(blk_preview_angle >= 360.0f)
		blk_preview_angle -= 360.0f;

	ca = (float)cos(blk_preview_angle * 3.14159265f / 180.0f);
	sa = (float)sin(blk_preview_angle * 3.14159265f / 180.0f);
	ct = (float)cos(tilt);
	st = (float)sin(tilt);

	// Rotation Y puis inclinaison X.
	r[0] = ca;		r[1] = 0.0f;	r[2] = sa;
	r[3] = st * sa;		r[4] = ct;	r[5] = -st * ca;
	r[6] = -ct * sa;	r[7] = st;	r[8] = ct * ca;

	// Cube unite centre sur l'origine.
	for(face = 0; face < 6; face++)
	{
		int	tri[6] = { 0, 1, 2, 0, 2, 3 };
		float	shade = blk_face_shade[face];

		for(t = 0; t < 6; t++)
		{
			float	px, py, pz;

			corner = tri[t];

			px = (float)blk_face_corner[face][corner][0] - 0.5f;
			py = (float)blk_face_corner[face][corner][1] - 0.5f;
			pz = (float)blk_face_corner[face][corner][2] - 0.5f;

			verts[count].x = px;
			verts[count].y = py;
			verts[count].z = pz;
			verts[count].r = blk_tint[tex_type].r * shade;
			verts[count].g = blk_tint[tex_type].g * shade;
			verts[count].b = blk_tint[tex_type].b * shade;
			verts[count].u = blk_corner_uv[corner][0];
			verts[count].v = blk_corner_uv[corner][1];
			// Texture entiere sur chaque face : c'est une vignette,
			// pas un morceau de mur.
			verts[count].wu = blk_corner_uv[corner][0];
			verts[count].wv = blk_corner_uv[corner][1];
			verts[count].nx = (float)blk_face_dir[face][0];
			verts[count].ny = (float)blk_face_dir[face][1];
			verts[count].nz = (float)blk_face_dir[face][2];
			verts[count].glow = 0.0f;
			count++;
		}
	}

	// Projection orthographique repliee dans un coin, ratio corrige
	// pour que le cube reste cubique.
	sy = scale;
	sx = scale * (float)viewport[3] / (float)viewport[2];

	memset(mvp, 0, sizeof(mvp));
	mvp[0] = sx * r[0];	mvp[4] = sx * r[1];	mvp[8]  = sx * r[2];	mvp[12] = cx;
	mvp[1] = sy * r[3];	mvp[5] = sy * r[4];	mvp[9]  = sy * r[5];	mvp[13] = cy;
	mvp[2] = 0.001f * r[6];	mvp[6] = 0.001f * r[7];	mvp[10] = 0.001f * r[8];	mvp[14] = 0.0f;
	mvp[15] = 1.0f;

	if(blk_preview_vbo == 0)
		GFX_GenBuffers(1, &blk_preview_vbo);

	GFX_BindBuffer(GL_ARRAY_BUFFER, blk_preview_vbo);
	GFX_BufferData(GL_ARRAY_BUFFER, count * sizeof(blkvertex_t), verts, GL_DYNAMIC_DRAW);

	GFX_UseProgram(blk_prog);

	u_mvp = GFX_GetUniformLocation(blk_prog, "u_mvp");
	if(u_mvp >= 0)
		GFX_UniformMatrix4fv(u_mvp, 1, GL_FALSE, mvp);

	{
		GLint	u_eye = GFX_GetUniformLocation(blk_prog, "u_eye");
		GLint	u_time = GFX_GetUniformLocation(blk_prog, "u_time");
		GLint	u_texel = GFX_GetUniformLocation(blk_prog, "u_texel");

		if(u_eye >= 0)
		{
			float	eye[3];

			eye[0] = gCamera.Pos.X;
			eye[1] = gCamera.Pos.Y;
			eye[2] = gCamera.Pos.Z;
			GFX_Uniform3fv(u_eye, 1, eye);
		}

		if(u_time >= 0)
			GFX_Uniform1f(u_time, (float)disp_GetClock() * 0.001f);

		// Pas d'echantillonnage du relief : un texel environ, exprime
		// dans le repere de la projection monde.
		if(u_texel >= 0)
			GFX_Uniform1f(u_texel, 1.0f / 256.0f);

		{
			GLint	u_relief = GFX_GetUniformLocation(blk_prog, "u_relief");
			GLint	u_toon = GFX_GetUniformLocation(blk_prog, "u_toon");

			if(u_relief >= 0)
				GFX_Uniform1f(u_relief, blockrelief.value);

			if(u_toon >= 0)
				GFX_Uniform1f(u_toon, blocktoon.value);
		}
	}

	u_tex = GFX_GetUniformLocation(blk_prog, "u_tex");
	if(u_tex >= 0)
	{
		GFX_ActiveTexture(GL_TEXTURE0);
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, (GLuint)blk_tex[tex_type]);
		GFX_Uniform1i(u_tex, 0);
	}

	a_pos = GFX_GetAttribLocation(blk_prog, "a_pos");
	a_col = GFX_GetAttribLocation(blk_prog, "a_col");
	a_uv = GFX_GetAttribLocation(blk_prog, "a_uv");
	a_wuv = GFX_GetAttribLocation(blk_prog, "a_wuv");
	a_normal = GFX_GetAttribLocation(blk_prog, "a_normal");
	a_glow = GFX_GetAttribLocation(blk_prog, "a_glow");

	if(a_pos >= 0)
	{
		GFX_EnableVertexAttribArray(a_pos);
		GFX_VertexAttribPointer(a_pos, 3, GL_FLOAT, GL_FALSE,
			sizeof(blkvertex_t), (void *)0);
	}
	if(a_col >= 0)
	{
		GFX_EnableVertexAttribArray(a_col);
		GFX_VertexAttribPointer(a_col, 3, GL_FLOAT, GL_FALSE,
			sizeof(blkvertex_t), (void *)(3 * sizeof(float)));
	}
	if(a_uv >= 0)
	{
		GFX_EnableVertexAttribArray(a_uv);
		GFX_VertexAttribPointer(a_uv, 2, GL_FLOAT, GL_FALSE,
			sizeof(blkvertex_t), (void *)(6 * sizeof(float)));
	}
	if(a_wuv >= 0)
	{
		GFX_EnableVertexAttribArray(a_wuv);
		GFX_VertexAttribPointer(a_wuv, 2, GL_FLOAT, GL_FALSE,
			sizeof(blkvertex_t), (void *)(8 * sizeof(float)));
	}

	if(a_normal >= 0)
	{
		GFX_EnableVertexAttribArray(a_normal);
		GFX_VertexAttribPointer(a_normal, 3, GL_FLOAT, GL_FALSE,
			sizeof(blkvertex_t), (void *)(10 * sizeof(float)));
	}

	if(a_glow >= 0)
	{
		GFX_EnableVertexAttribArray(a_glow);
		GFX_VertexAttribPointer(a_glow, 1, GL_FLOAT, GL_FALSE,
			sizeof(blkvertex_t), (void *)(13 * sizeof(float)));
	}

	// La vignette est hors du monde : on lui donne une lampe fixe et
	// proche, sinon elle serait eclairee selon la position du joueur.
	{
		GLint	u_eye = GFX_GetUniformLocation(blk_prog, "u_eye");

		if(u_eye >= 0)
		{
			float	eye[3] = { 0.6f, 0.8f, 1.2f };
			GFX_Uniform3fv(u_eye, 1, eye);
		}
	}

	// Depth test actif mais tampon local : le cube doit se cacher
	// lui meme sans etre masque par la scene.
	glClear(GL_DEPTH_BUFFER_BIT);
	glEnable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);

	glDrawArrays(GL_TRIANGLES, 0, count);

	if(a_pos >= 0)	GFX_DisableVertexAttribArray(a_pos);
	if(a_col >= 0)	GFX_DisableVertexAttribArray(a_col);
	if(a_uv >= 0)	GFX_DisableVertexAttribArray(a_uv);
	if(a_wuv >= 0)	GFX_DisableVertexAttribArray(a_wuv);
	if(a_normal >= 0)	GFX_DisableVertexAttribArray(a_normal);
	if(a_glow >= 0)		GFX_DisableVertexAttribArray(a_glow);
}


//======================================================================
//	Lave
//
//	Le moteur animait la lave par un simple defilement d'UV en
//	fixed-function. On la sort de ce chemin pour la rendre en GLSL :
//	deux couches de texture qui derivent en sens contraires, chacune
//	deformee par une sinusoide, plus une pulsation de braise.
//======================================================================

#define BLK_MAX_LAVA_FACES	512

typedef struct tag_blklava
{
	Face_t	*face;
	int	brush;		// index d'actionbrush, -1 si decor statique

} blklava_t;

static blklava_t	blk_lava_face[BLK_MAX_LAVA_FACES];
static int		blk_lava_count = 0;
static hBool		blk_lava_scanned = false;

// L'etat enregistre a-t-il ete relu ? S'il l'a ete, le monde est deja
// complet : ni cubisation, ni rejeu de journal.
static hBool		blk_etat_relu = false;
static hBool		blk_journal_rejoue = false;

// Faut-il ignorer le fichier d'etat ? Vrai quand la taille de bloc a
// change : le fichier parle alors en coordonnees d'une autre grille, et
// le relire poserait chaque bloc a cote.
static hBool		blk_etat_ignore = false;
static int		blk_lava_tex = 0;
static GLuint		blk_lava_prog = 0;
static GLuint		blk_lava_vbo = 0;

static const char *blk_lava_vs =
	"#version 120\n"
	"attribute vec3 a_pos;\n"
	"attribute vec2 a_uv;\n"
	"uniform mat4 u_mvp;\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	v_uv = a_uv;\n"
	"	gl_Position = u_mvp * vec4(a_pos, 1.0);\n"
	"}\n";

static const char *blk_lava_fs =
	"#version 120\n"
	"uniform sampler2D u_tex;\n"
	"uniform float u_time;\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	// Deux couches qui derivent en sens opposes : c'est le\n"
	"	// croisement des deux qui donne le brassage.\n"
	"	vec2 a = v_uv + vec2(u_time * 0.030, u_time * 0.017);\n"
	"	vec2 b = v_uv * 0.70 - vec2(u_time * 0.021, u_time * 0.011);\n"
	"	a += 0.030 * vec2(sin(v_uv.y * 12.0 + u_time * 1.7),\n"
	"			  cos(v_uv.x * 11.0 + u_time * 1.3));\n"
	"	b += 0.022 * vec2(cos(v_uv.x *  9.0 - u_time * 1.1),\n"
	"			  sin(v_uv.y * 10.0 - u_time * 0.9));\n"
	"	vec3 c = mix(texture2D(u_tex, a).rgb, texture2D(u_tex, b).rgb, 0.5);\n"
	"	// Pulsation de braise, decalee dans l'espace pour eviter que\n"
	"	// toute la surface batte en meme temps.\n"
	"	float glow = 0.78 + 0.34 * sin(u_time * 2.0 + v_uv.x * 6.0 + v_uv.y * 4.0);\n"
	"	c *= vec3(1.45, 0.80, 0.45) * glow;\n"
	"	gl_FragColor = vec4(c, 1.0);\n"
	"}\n";


static void blk_LavaCollectList(Face_t *list, int brush)
{
	Face_t	*f;

	for(f = list; f; f = f->Next)
	{
		if(f->Type != LAVA)
			continue;

		if(blk_lava_count >= BLK_MAX_LAVA_FACES)
			return;

		blk_lava_face[blk_lava_count].face = f;
		blk_lava_face[blk_lava_count].brush = brush;
		blk_lava_count++;

		if(blk_lava_tex == 0)
			blk_lava_tex = f->TextureID;
	}
}


static void blk_LavaScan()
{
	int	i;

	blk_lava_count = 0;
	blk_lava_tex = 0;

	if(LeafArray)
	{
		for(i = 0; i < gNb_Leafs; i++)
			blk_LavaCollectList(LeafArray[i].faceliste, -1);
	}

	for(i = 0; i < gNb_ActionBrush; i++)
		blk_LavaCollectList(ActionBrushTab[i].FaceList, i);

	if(blk_lava_prog == 0)
		blk_lava_prog = gfx_BuildProgram(blk_lava_vs, blk_lava_fs);

	if(blk_lava_count)
		m_ConsPrint((char *)"block: %d faces de lave", blk_lava_count);
}


static void blk_DrawLava_unused(const float *mvp)
{
	static blkvertex_t	verts[BLK_MAX_LAVA_FACES * 24];
	int			count = 0;
	int			i, v, t;
	float			ts = blocktexsize.value;
	GLint			a_pos, a_uv, u_mvp, u_tex, u_time;

	if(blk_lava_scanned == false)
	{
		blk_lava_scanned = true;
		blk_LavaScan();
	}

	if(blk_lava_count == 0 || blk_lava_prog == 0)
		return;

	if(ts <= 0.0f)
		ts = 128.0f;

	// Reconstruit a chaque frame : les faces portees par un actionbrush
	// se deplacent, et elles sont trop peu nombreuses pour que ca pese.
	for(i = 0; i < blk_lava_count; i++)
	{
		Face_t	*f = blk_lava_face[i].face;
		vect_t	off;

		off.X = off.Y = off.Z = 0.0f;

		if(blk_lava_face[i].brush >= 0)
			off = ActionBrushTab[blk_lava_face[i].brush].script.Pos;

		for(v = 1; v + 1 < f->NumberOfVertices; v++)
		{
			int	idx[3];

			idx[0] = 0;
			idx[1] = v;
			idx[2] = v + 1;

			for(t = 0; t < 3; t++)
			{
				Point_t	*pt = &f->Vertice[idx[t]];

				if(count >= BLK_MAX_LAVA_FACES * 24)
					break;

				verts[count].x = pt->X + off.X;
				verts[count].y = pt->Y + off.Y;
				verts[count].z = pt->Z + off.Z;
				verts[count].u = pt->U;
				verts[count].v = pt->V;
				verts[count].wu = pt->U;
				verts[count].wv = pt->V;
				verts[count].r = 1.0f;
				verts[count].g = 1.0f;
				verts[count].b = 1.0f;
				count++;
			}
		}
	}

	if(count == 0)
		return;

	if(blk_lava_vbo == 0)
		GFX_GenBuffers(1, &blk_lava_vbo);

	GFX_BindBuffer(GL_ARRAY_BUFFER, blk_lava_vbo);
	GFX_BufferData(GL_ARRAY_BUFFER, count * sizeof(blkvertex_t), verts, GL_DYNAMIC_DRAW);

	GFX_UseProgram(blk_lava_prog);

	u_mvp = GFX_GetUniformLocation(blk_lava_prog, "u_mvp");
	if(u_mvp >= 0)
		GFX_UniformMatrix4fv(u_mvp, 1, GL_FALSE, mvp);

	u_time = GFX_GetUniformLocation(blk_lava_prog, "u_time");
	if(u_time >= 0)
		GFX_Uniform1f(u_time, (float)disp_GetClock() * 0.001f);

	u_tex = GFX_GetUniformLocation(blk_lava_prog, "u_tex");
	if(u_tex >= 0)
	{
		GFX_ActiveTexture(GL_TEXTURE0);
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, (GLuint)blk_lava_tex);
		GFX_Uniform1i(u_tex, 0);
	}

	a_pos = GFX_GetAttribLocation(blk_lava_prog, "a_pos");
	a_uv = GFX_GetAttribLocation(blk_lava_prog, "a_uv");

	if(a_pos >= 0)
	{
		GFX_EnableVertexAttribArray(a_pos);
		GFX_VertexAttribPointer(a_pos, 3, GL_FLOAT, GL_FALSE,
			sizeof(blkvertex_t), (void *)0);
	}
	if(a_uv >= 0)
	{
		GFX_EnableVertexAttribArray(a_uv);
		GFX_VertexAttribPointer(a_uv, 2, GL_FLOAT, GL_FALSE,
			sizeof(blkvertex_t), (void *)(6 * sizeof(float)));
	}

	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	glDisable(GL_CULL_FACE);

	glDrawArrays(GL_TRIANGLES, 0, count);

	if(a_pos >= 0)	GFX_DisableVertexAttribArray(a_pos);
	if(a_uv >= 0)	GFX_DisableVertexAttribArray(a_uv);
}


// Seconde passe : les blocs de lave, avec leur programme anime. Ils sont
// deja dans le VBO des chunks, il suffit de redessiner leur plage.
static void blk_DrawLavaBlocks(const float *mvp)
{
	GLint	a_pos, a_uv, u_mvp, u_tex, u_time;
	int	i;

	if(blk_lava_prog == 0)
	{
		blk_lava_prog = gfx_BuildProgram(blk_lava_vs, blk_lava_fs);

		if(blk_lava_prog == 0)
			return;
	}

	if(blk_tex[BLK_LAVA] == 0)
		return;

	GFX_UseProgram(blk_lava_prog);

	u_mvp = GFX_GetUniformLocation(blk_lava_prog, "u_mvp");
	if(u_mvp >= 0)
		GFX_UniformMatrix4fv(u_mvp, 1, GL_FALSE, mvp);

	u_time = GFX_GetUniformLocation(blk_lava_prog, "u_time");
	if(u_time >= 0)
		GFX_Uniform1f(u_time, (float)disp_GetClock() * 0.001f);

	u_tex = GFX_GetUniformLocation(blk_lava_prog, "u_tex");
	if(u_tex >= 0)
	{
		GFX_ActiveTexture(GL_TEXTURE0);
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, (GLuint)blk_tex[BLK_LAVA]);
		GFX_Uniform1i(u_tex, 0);
	}

	a_pos = GFX_GetAttribLocation(blk_lava_prog, "a_pos");
	a_uv = GFX_GetAttribLocation(blk_lava_prog, "a_uv");

	for(i = 0; i < blk_chunk_count; i++)
	{
		blkchunk_t	*chunk = &blk_chunks[i];

		if(chunk->range_count[BLK_LAVA] <= 0)
			continue;

		GFX_BindBuffer(GL_ARRAY_BUFFER, chunk->vbo);

		if(a_pos >= 0)
		{
			GFX_EnableVertexAttribArray(a_pos);
			GFX_VertexAttribPointer(a_pos, 3, GL_FLOAT, GL_FALSE,
				sizeof(blkvertex_t), (void *)0);
		}

		// Le shader de lave echantillonne en coordonnees monde : on
		// lui passe donc wu/wv, pas l'UV de face.
		if(a_uv >= 0)
		{
			GFX_EnableVertexAttribArray(a_uv);
			GFX_VertexAttribPointer(a_uv, 2, GL_FLOAT, GL_FALSE,
				sizeof(blkvertex_t), (void *)(8 * sizeof(float)));
		}

		glDrawArrays(GL_TRIANGLES, chunk->range_start[BLK_LAVA],
			chunk->range_count[BLK_LAVA]);
	}

	if(a_pos >= 0)	GFX_DisableVertexAttribArray(a_pos);
	if(a_uv >= 0)	GFX_DisableVertexAttribArray(a_uv);
}

//======================================================================
//	Surlignage du bloc vise
//======================================================================

static void blk_DrawHighlight(const float *mvp)
{
	// 24 sommets pour les 12 aretes du cube, puis 8 pour les 4 aretes
	// de la face visee.
	float	verts[32 * 3];
	float	s = blocksize.value;
	float	m = 0.02f;	// leger gonflement, sinon les aretes z-fightent
	vect_t	dir;
	int	hx, hy, hz, px, py, pz;
	float	x0, y0, z0, x1, y1, z1;
	GLint	a_pos, u_mvp, u_color;
	int	n = 0;
	int	e;
	int	hit_face = -1;

	// Les 12 aretes du cube, en paires de sommets.
	static const int edge[12][6] =
	{
		{0,0,0, 1,0,0}, {1,0,0, 1,1,0}, {1,1,0, 0,1,0}, {0,1,0, 0,0,0},
		{0,0,1, 1,0,1}, {1,0,1, 1,1,1}, {1,1,1, 0,1,1}, {0,1,1, 0,0,1},
		{0,0,0, 0,0,1}, {1,0,0, 1,0,1}, {1,1,0, 1,1,1}, {0,1,0, 0,1,1}
	};

	if(blk_line_prog == 0)
		return;

	// Le contour du bloc vise n'a de sens qu'en edition : en mode jeu
	// on ne selectionne rien.
	if(editmode.value == 0.0f)
		return;

	if(s <= 0.0f)
		s = 32.0f;

	dir = blk_ViewDir();

	if(blk_RayCast(gCamera.Pos, dir, s * 8.0f, &hx, &hy, &hz, &px, &py, &pz) == false)
		return;

	x0 = ((float)hx - m) * s;	x1 = ((float)hx + 1.0f + m) * s;
	y0 = ((float)hy - m) * s;	y1 = ((float)hy + 1.0f + m) * s;
	z0 = ((float)hz - m) * s;	z1 = ((float)hz + 1.0f + m) * s;

	// La cellule vide precedant l'impact donne la face traversee, donc
	// le cote ou viendra se coller le prochain bloc.
	if(px - hx ==  1)	hit_face = 0;
	else if(px - hx == -1)	hit_face = 1;
	else if(py - hy ==  1)	hit_face = 2;
	else if(py - hy == -1)	hit_face = 3;
	else if(pz - hz ==  1)	hit_face = 4;
	else if(pz - hz == -1)	hit_face = 5;

	for(e = 0; e < 12; e++)
	{
		int	k;

		for(k = 0; k < 2; k++)
		{
			verts[n++] = edge[e][k * 3 + 0] ? x1 : x0;
			verts[n++] = edge[e][k * 3 + 1] ? y1 : y0;
			verts[n++] = edge[e][k * 3 + 2] ? z1 : z0;
		}
	}

	// Contour de la face visee, legerement decolle vers l'exterieur
	// pour ne pas se confondre avec les aretes du cube.
	if(hit_face >= 0)
	{
		float	push = s * 0.06f;
		int	k;

		for(k = 0; k < 4; k++)
		{
			int	c0 = k;
			int	c1 = (k + 1) & 3;
			int	corner[2];
			int	e;

			corner[0] = c0;
			corner[1] = c1;

			for(e = 0; e < 2; e++)
			{
				int	cc = corner[e];

				verts[n++] = (blk_face_corner[hit_face][cc][0] ? x1 : x0)
					+ blk_face_dir[hit_face][0] * push;
				verts[n++] = (blk_face_corner[hit_face][cc][1] ? y1 : y0)
					+ blk_face_dir[hit_face][1] * push;
				verts[n++] = (blk_face_corner[hit_face][cc][2] ? z1 : z0)
					+ blk_face_dir[hit_face][2] * push;
			}
		}
	}

	if(blk_line_vbo == 0)
		GFX_GenBuffers(1, &blk_line_vbo);

	GFX_BindBuffer(GL_ARRAY_BUFFER, blk_line_vbo);
	GFX_BufferData(GL_ARRAY_BUFFER, n * sizeof(float), verts, GL_DYNAMIC_DRAW);

	GFX_UseProgram(blk_line_prog);

	u_mvp = GFX_GetUniformLocation(blk_line_prog, "u_mvp");
	if(u_mvp >= 0)
		GFX_UniformMatrix4fv(u_mvp, 1, GL_FALSE, mvp);

	u_color = GFX_GetUniformLocation(blk_line_prog, "u_color");

	a_pos = GFX_GetAttribLocation(blk_line_prog, "a_pos");
	if(a_pos >= 0)
	{
		GFX_EnableVertexAttribArray(a_pos);
		GFX_VertexAttribPointer(a_pos, 3, GL_FLOAT, GL_FALSE,
			3 * sizeof(float), (void *)0);
	}

	glDisable(GL_TEXTURE_2D);

	// Le cube en trait sobre : il situe le bloc.
	if(u_color >= 0)
	{
		float	dim[3] = { 0.55f, 0.45f, 0.15f };
		GFX_Uniform3fv(u_color, 1, dim);
	}

	glLineWidth(1.5f);
	glDrawArrays(GL_LINES, 0, 24);

	// La face visee en trait vif : elle dit de quel cote se posera le
	// prochain bloc.
	if(hit_face >= 0)
	{
		if(u_color >= 0)
		{
			float	bright[3] = { 1.0f, 0.95f, 0.35f };
			GFX_Uniform3fv(u_color, 1, bright);
		}

		glLineWidth(3.0f);
		glDrawArrays(GL_LINES, 24, 8);
	}

	glLineWidth(1.0f);

	if(a_pos >= 0)
		GFX_DisableVertexAttribArray(a_pos);
}


// Viseur : quatre segments en croix, dessines directement en espace clip
// pour ne dependre ni de la camera ni des matrices du moteur. Il change
// de teinte quand un bloc est effectivement vise, ce qui evite d'appuyer
// dans le vide sans le savoir.
static void blk_DrawCrosshair(hBool on_target)
{
	float	verts[8 * 3];
	GLint	viewport[4];
	float	gap, len;
	float	sx, sy;
	GLint	a_pos, u_mvp, u_color;
	float	identity[16];
	int	n = 0;
	int	i;

	if(blk_line_prog == 0)
		return;

	glGetIntegerv(GL_VIEWPORT, viewport);

	if(viewport[2] <= 0 || viewport[3] <= 0)
		return;

	// Taille en pixels convertie en unites d'ecran, pour rester carre
	// quel que soit le format de la fenetre.
	sx = 2.0f / (float)viewport[2];
	sy = 2.0f / (float)viewport[3];

	gap = 4.0f;
	len = 12.0f;

	// Horizontal gauche / droite, vertical bas / haut.
	verts[n++] = -len * sx; verts[n++] = 0.0f; verts[n++] = 0.0f;
	verts[n++] = -gap * sx; verts[n++] = 0.0f; verts[n++] = 0.0f;

	verts[n++] =  gap * sx; verts[n++] = 0.0f; verts[n++] = 0.0f;
	verts[n++] =  len * sx; verts[n++] = 0.0f; verts[n++] = 0.0f;

	verts[n++] = 0.0f; verts[n++] = -len * sy; verts[n++] = 0.0f;
	verts[n++] = 0.0f; verts[n++] = -gap * sy; verts[n++] = 0.0f;

	verts[n++] = 0.0f; verts[n++] =  gap * sy; verts[n++] = 0.0f;
	verts[n++] = 0.0f; verts[n++] =  len * sy; verts[n++] = 0.0f;

	memset(identity, 0, sizeof(identity));
	identity[0] = identity[5] = identity[10] = identity[15] = 1.0f;

	if(blk_line_vbo == 0)
		GFX_GenBuffers(1, &blk_line_vbo);

	GFX_BindBuffer(GL_ARRAY_BUFFER, blk_line_vbo);
	GFX_BufferData(GL_ARRAY_BUFFER, n * sizeof(float), verts, GL_DYNAMIC_DRAW);

	GFX_UseProgram(blk_line_prog);

	u_mvp = GFX_GetUniformLocation(blk_line_prog, "u_mvp");
	if(u_mvp >= 0)
		GFX_UniformMatrix4fv(u_mvp, 1, GL_FALSE, identity);

	u_color = GFX_GetUniformLocation(blk_line_prog, "u_color");
	if(u_color >= 0)
	{
		float	col[3];

		if(on_target)
		{
			col[0] = 1.0f; col[1] = 0.95f; col[2] = 0.35f;
		}
		else
		{
			col[0] = 0.85f; col[1] = 0.85f; col[2] = 0.85f;
		}

		GFX_Uniform3fv(u_color, 1, col);
	}

	a_pos = GFX_GetAttribLocation(blk_line_prog, "a_pos");
	if(a_pos >= 0)
	{
		GFX_EnableVertexAttribArray(a_pos);
		GFX_VertexAttribPointer(a_pos, 3, GL_FLOAT, GL_FALSE,
			3 * sizeof(float), (void *)0);
	}

	glDisable(GL_TEXTURE_2D);
	glDisable(GL_DEPTH_TEST);
	glLineWidth(2.0f);
	glDrawArrays(GL_LINES, 0, 8);
	glLineWidth(1.0f);
	glEnable(GL_DEPTH_TEST);

	(void)i;

	if(a_pos >= 0)
		GFX_DisableVertexAttribArray(a_pos);
}

void blk_Draw()
{
	float	mvp[16];
	GLint	a_pos, a_col, a_uv, a_wuv, a_normal, a_glow, u_mvp, u_tex;
	int	i, t;

	if(blk_failed)
		return;

	if(blk_Init() == false)
		return;

	// Changement de map : le monde de blocs precedent n'a plus rien a
	// voir avec celui-ci. Sans cette remise a zero on garderait les
	// chunks de l'ancienne carte.
	if(strcmp(blk_loaded_map, mapfile.string) != 0)
	{
		strncpy(blk_loaded_map, mapfile.string, sizeof(blk_loaded_map) - 1);

		blk_ClearWorld();

		// Le manoir s'en va avec la grille. Son garde-fou « deja bati »
		// evite de le reconstruire a chaque chargement du hub ; sans
		// cette remise a zero, revenir d'une autre map le sautait
		// aussi, et la map centrale ne s'affichait plus du tout.
		man_bati = false;

		blk_auto_done = false;
		blk_demo_done = false;
		blk_journal_replayed = false;
		blk_journal_rejoue = false;
		blk_etat_relu = false;
		blk_etat_ignore = false;
		blk_lava_scanned = false;
	}

	// La taille de bloc du moment, avant toute comparaison.
	//
	// Elle valait zero au premier passage, donc � differente de la
	// taille courante � : le test plus bas vidait le monde et relancait
	// la cubisation dans la foulee de la premiere. Chaque premier
	// chargement cubisait donc DEUX fois.
	if(blk_last_size == 0.0f)
		blk_last_size = blocksize.value;

	/*
	 *	L'ETAT d'abord, la cubisation seulement s'il n'y en a pas.
	 *
	 *	Le fichier d'etat ne contient pas des retouches : c'est le monde
	 *	ENTIER, chaque bloc et chaque forme, y compris ceux que la
	 *	cubisation avait produits. On cubisait pourtant AVANT de le lire,
	 *	pour ensuite l'ecraser de bout en bout : un parcours complet du
	 *	BSP, plusieurs secondes, jete a chaque chargement.
	 *
	 *	Le vieux journal, lui, ne contient que des retouches. Il a donc
	 *	encore besoin d'une base cubisee sous lui.
	 */
	if(blk_journal_replayed == false)
	{
		blk_journal_replayed = true;

		chg_Etape(0.50f, "monde enregistre");

		blk_etat_relu = (blk_etat_ignore == false) && blk_EtatCharge();

		if(blk_etat_relu)
			blk_auto_done = true;
	}

	// Cubisation automatique de la map a la premiere frame. On enchaine
	// sur blockonly (sinon le BSP continue de bloquer et creuser ne sert
	// a rien) et on masque les faces BSP, qui feraient doublon avec les
	// cubes.
	if(blockifyauto.value != 0.0f && blk_auto_done == false
		&& !(manoir.value != 0.0f && MapDataFormat == MAP_POLYGONS))
	{
		blk_auto_done = true;

		chg_Etape(0.55f, "cubisation du monde");

		blk_BlockifyMap();

		chg_Etape(0.75f, "monde cubise");
	}

	if(blk_chunk_count > 0 && blockifyauto.value != 0.0f && blockonly.value == 0.0f)
	{
		blockonly.value = 1.0f;

		m_ConsPrint((char *)"block: monde de blocs en place, creusage actif");
	}

	// Le vieux journal ne sert plus qu'a REPRENDRE les mondes d'avant :
	// on le rejoue une derniere fois, on ecrit l'etat qui en resulte, et
	// il ne sera plus jamais lu.
	if(blk_etat_relu == false && blk_journal_rejoue == false)
	{
		blk_journal_rejoue = true;

		chg_Etape(0.78f, "blocs poses par le joueur");

		blk_JournalReplay();
		blk_EtatSauve();
	}

	if(blk_lava_scanned == false)
	{
		blk_lava_scanned = true;

		chg_Etape(0.85f, "lueur de la lave");

		blk_ComputeLavaGlow();
	}

	// Pose unique de la structure de test a l'entree dans la map, pour
	// n'avoir rien a taper en console pendant la mise au point.
	if(blockdemo.value != 0.0f && blk_demo_done == false)
	{
		blk_demo_done = true;
		blk_BuildTestStructure();
	}

	if(blk_chunk_count == 0)
		return;

	// Changer la taille de tuile ne touche qu'au placage : un simple
	// remaillage suffit.
	if(blocktexsize.value != blk_last_texsize)
	{
		blk_last_texsize = blocktexsize.value;

		for(i = 0; i < blk_chunk_count; i++)
			blk_chunks[i].dirty = true;
	}

	// Changer la taille de bloc, en revanche, change la grille elle
	// meme : les coordonnees stockees ne designent plus les memes
	// endroits du monde. Il faut refaire la cubisation, pas remailler.
	// Le manoir est bati une fois pour toutes, main dans la main avec la
	// taille de bloc du moment. La cubisation automatique n'a rien a
	// convertir sur une map de polygones — elle se contentait de vider
	// le monde derriere nous.
	if(manoir.value != 0.0f && MapDataFormat == MAP_POLYGONS)
	{
		blk_last_size = blocksize.value;
	}
	else if(blocksize.value != blk_last_size)
	{
		blk_last_size = blocksize.value;

		if(blk_auto_done)
		{
			blk_ClearWorld();
			blk_auto_done = false;
			blk_journal_replayed = false;

			// L'etat enregistre parle en coordonnees de l'ANCIENNE
			// grille : le relire poserait les blocs a cote. On repart
			// donc de la cubisation, et le nouvel etat remplacera
			// l'ancien.
			blk_etat_relu = false;
			blk_etat_ignore = true;
			blk_journal_rejoue = false;

			m_ConsPrint((char *)"block: taille changee, recubisation");
		}
	}

	/*
	 *	Maillage des morceaux en retard, AVANT de dessiner.
	 *
	 *	Il se faisait au fil de la boucle de dessin. On etait donc au
	 *	milieu d'une image, un nuanceur en service et un tampon lie :
	 *	impossible d'envoyer quoi que ce soit a l'ecran entre deux
	 *	morceaux. Et comme le maillage est le plus long des travaux du
	 *	chargement (trois cents morceaux de terrain, chacun parcouru bloc
	 *	par bloc), c'est justement la que le jeu paraissait mort.
	 *
	 *	Sorti de la boucle, il peut donner des nouvelles. La boucle de
	 *	dessin garde son filet de securite ; il ne sert plus qu'aux
	 *	morceaux salis par une edition en cours de partie.
	 */
	{
		int	sales = 0;
		int	fait = 0;

		for(i = 0; i < blk_chunk_count; i++)
			if(blk_chunks[i].used && blk_chunks[i].dirty)
				sales++;

		for(i = 0; i < blk_chunk_count && sales > 0; i++)
		{
			if(blk_chunks[i].used == false || blk_chunks[i].dirty == false)
				continue;

			blk_BuildChunkMesh(&blk_chunks[i]);
			fait++;

			// Une image tous les seize morceaux : en donner une par
			// morceau couterait plus cher que le maillage lui meme.
			if((fait % 16) == 0)
				chg_Etape(0.85f + 0.15f * (float)fait / (float)sales,
					"terrain");
		}
	}

	// Les matrices doivent etre lues avant de toucher a l'etat GL.
	gfx_GetMVP(mvp);

	gfx_BeginModern();

	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_LIGHTING);
	// Culling volontairement desactive tant que le mailleur n'est pas
	// fige : une erreur d'orientation rendrait la geometrie invisible
	// et couterait une session de debug pour rien.
	glDisable(GL_CULL_FACE);

	GFX_UseProgram(blk_prog);

	u_mvp = GFX_GetUniformLocation(blk_prog, "u_mvp");
	if(u_mvp >= 0)
		GFX_UniformMatrix4fv(u_mvp, 1, GL_FALSE, mvp);

	u_tex = GFX_GetUniformLocation(blk_prog, "u_tex");

	a_pos = GFX_GetAttribLocation(blk_prog, "a_pos");
	a_col = GFX_GetAttribLocation(blk_prog, "a_col");
	a_uv = GFX_GetAttribLocation(blk_prog, "a_uv");
	a_wuv = GFX_GetAttribLocation(blk_prog, "a_wuv");

	for(i = 0; i < blk_chunk_count; i++)
	{
		blkchunk_t	*chunk = &blk_chunks[i];

		if(chunk->used == false)
			continue;

		if(chunk->dirty)
			blk_BuildChunkMesh(chunk);

		if(chunk->vertex_count == 0)
			continue;

		GFX_BindBuffer(GL_ARRAY_BUFFER, chunk->vbo);

		if(a_pos >= 0)
		{
			GFX_EnableVertexAttribArray(a_pos);
			GFX_VertexAttribPointer(a_pos, 3, GL_FLOAT, GL_FALSE,
				sizeof(blkvertex_t), (void *)0);
		}

		if(a_col >= 0)
		{
			GFX_EnableVertexAttribArray(a_col);
			GFX_VertexAttribPointer(a_col, 3, GL_FLOAT, GL_FALSE,
				sizeof(blkvertex_t), (void *)(3 * sizeof(float)));
		}

		if(a_uv >= 0)
		{
			GFX_EnableVertexAttribArray(a_uv);
			GFX_VertexAttribPointer(a_uv, 2, GL_FLOAT, GL_FALSE,
				sizeof(blkvertex_t), (void *)(6 * sizeof(float)));
		}

		if(a_wuv >= 0)
		{
			GFX_EnableVertexAttribArray(a_wuv);
			GFX_VertexAttribPointer(a_wuv, 2, GL_FLOAT, GL_FALSE,
				sizeof(blkvertex_t), (void *)(8 * sizeof(float)));
		}

		if(a_normal >= 0)
		{
			GFX_EnableVertexAttribArray(a_normal);
			GFX_VertexAttribPointer(a_normal, 3, GL_FLOAT, GL_FALSE,
				sizeof(blkvertex_t), (void *)(10 * sizeof(float)));
		}

		if(a_glow >= 0)
		{
			GFX_EnableVertexAttribArray(a_glow);
			GFX_VertexAttribPointer(a_glow, 1, GL_FLOAT, GL_FALSE,
				sizeof(blkvertex_t), (void *)(13 * sizeof(float)));
		}

		for(t = 1; t < BLK_MAX_TYPES; t++)
		{
			if(chunk->range_count[t] <= 0)
				continue;

			// La lave a son propre programme : elle est traitee
			// dans une seconde passe.
			if(t == BLK_LAVA)
				continue;

			if(u_tex >= 0)
			{
				GFX_ActiveTexture(GL_TEXTURE0);
				glEnable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, (GLuint)blk_tex[t]);
				GFX_Uniform1i(u_tex, 0);
			}

			{
				GLint	u_norm = GFX_GetUniformLocation(blk_prog, "u_norm");
				GLint	u_hasnorm = GFX_GetUniformLocation(blk_prog, "u_hasnorm");
				int	nm = blk_NormalMapFor(t);

				if(u_norm >= 0 && nm)
				{
					GFX_ActiveTexture(GL_TEXTURE1);
					glEnable(GL_TEXTURE_2D);
					glBindTexture(GL_TEXTURE_2D, (GLuint)nm);
					GFX_Uniform1i(u_norm, 1);
					GFX_ActiveTexture(GL_TEXTURE0);
				}

				if(u_hasnorm >= 0)
					GFX_Uniform1f(u_hasnorm, nm ? 1.0f : 0.0f);
			}

			glDrawArrays(GL_TRIANGLES, chunk->range_start[t],
				chunk->range_count[t]);
		}
	}

	if(a_pos >= 0)	GFX_DisableVertexAttribArray(a_pos);
	if(a_col >= 0)	GFX_DisableVertexAttribArray(a_col);
	if(a_uv >= 0)	GFX_DisableVertexAttribArray(a_uv);
	if(a_wuv >= 0)	GFX_DisableVertexAttribArray(a_wuv);

	// Lave animee : seconde passe, avec son programme.
	blk_DrawLavaBlocks(mvp);

	// Contour du bloc vise, par dessus la geometrie.
	blk_DrawHighlight(mvp);

	gfx_EndModern();
}



//======================================================================
//	Blocs-entites
//
//	Certaines entrees de la palette ne posent pas un cube mais font
//	apparaitre une entite du moteur : lampe, monstre, arme. C'est la
//	premiere marche vers la banque de meshes de la ROADMAP — le monde
//	stocke une reference, le moteur resout ce qu'elle designe.
//======================================================================

typedef struct tag_blkentity
{
	int		id;
	const char	*name;

} blkentity_t;

static const blkentity_t	blk_entity[] =
{
	{ LAMPE,	"lampe" },
	{ MLAMPE,	"lampe murale" },
	{ PUMPKIN,	"citrouille" },
	{ DEPLA,	"monstre depla" },
	{ ZEBAT,	"monstre chauve-souris" },
	{ MORBAK,	"monstre morbak" },
	{ GUN1,		"arme hache" },
	{ GUN2,		"arme arbalete" },
	{ GUN3,		"arme tromblon" },
	{ AMO1,		"munitions fleches" },
	{ AMO2,		"munitions bombes" },
	{ FIOLE1,	"fiole" }
};

#define BLK_ENTITY_COUNT	((int)(sizeof(blk_entity) / sizeof(blk_entity[0])))


// Fait apparaitre l'entite au centre de la cellule visee.
static void blk_SpawnEntity(int kind, int x, int y, int z)
{
	ANIMENTITY	anim;
	float		s = blocksize.value;

	if(kind < 0 || kind >= BLK_ENTITY_COUNT)
		return;

	// Garde-fou : une entite dont ni le maillage ni le squelette ne sont
	// charges ferait planter le rendu. Toutes ne sont pas presentes dans
	// toutes les maps.
	if(gEntitiesLoadedList == NULL)
		return;

	if(gEntitiesLoadedList[blk_entity[kind].id].FaceList == NULL &&
	   blk_entity[kind].id != DEPLA &&
	   blk_entity[kind].id != MORBAK &&
	   blk_entity[kind].id != ZEBAT)
	{
		m_ConsPrint((char *)"block: %s indisponible dans cette map",
			blk_entity[kind].name);
		return;
	}

	if(s <= 0.0f)
		s = 32.0f;

	o_ClearAnimFields(&anim);

	anim.Pos.X = ((float)x + 0.5f) * s;
	anim.Pos.Y = ((float)y + 0.5f) * s;
	anim.Pos.Z = ((float)z + 0.5f) * s;
	anim.Rot.Y = gCamera.Rot.Y;

	o_AddEntityToList(blk_entity[kind].id, -1, anim, false);

	m_ConsPrint((char *)"block: %s pose en (%d %d %d)",
		blk_entity[kind].name, x, y, z);
}


#define BLK_RAY_INFINITE	1.0e30f

// Ligne de vue dans la grille : traverse les cellules de "from" vers
// "to" et s'arrete des qu'un bloc plein barre le passage. C'est ce qui
// remplace le PVS du BSP en mode cubise — sans ce test, toutes les
// entites de la map seraient dessinees, y compris a travers les murs.
hBool blk_LineOfSight(vect_t from, vect_t to)
{
	float	s = blocksize.value;
	int	x, y, z;
	int	tx, ty, tz;
	int	stepx, stepy, stepz;
	float	tmaxx, tmaxy, tmaxz;
	float	tdeltax, tdeltay, tdeltaz;
	vect_t	dir;
	int	guard = 0;

	if(blk_ready == false || blk_chunk_count == 0)
		return true;

	if(s <= 0.0f)
		s = 32.0f;

	dir.X = to.X - from.X;
	dir.Y = to.Y - from.Y;
	dir.Z = to.Z - from.Z;

	x = (int)floor(from.X / s);
	y = (int)floor(from.Y / s);
	z = (int)floor(from.Z / s);

	tx = (int)floor(to.X / s);
	ty = (int)floor(to.Y / s);
	tz = (int)floor(to.Z / s);

	stepx = (dir.X > 0.0f) ? 1 : ((dir.X < 0.0f) ? -1 : 0);
	stepy = (dir.Y > 0.0f) ? 1 : ((dir.Y < 0.0f) ? -1 : 0);
	stepz = (dir.Z > 0.0f) ? 1 : ((dir.Z < 0.0f) ? -1 : 0);

	if(stepx != 0)
	{
		tmaxx = (((stepx > 0) ? (float)(x + 1) : (float)x) * s - from.X) / dir.X;
		tdeltax = s / (float)fabs(dir.X);
	}
	else { tmaxx = BLK_RAY_INFINITE; tdeltax = BLK_RAY_INFINITE; }

	if(stepy != 0)
	{
		tmaxy = (((stepy > 0) ? (float)(y + 1) : (float)y) * s - from.Y) / dir.Y;
		tdeltay = s / (float)fabs(dir.Y);
	}
	else { tmaxy = BLK_RAY_INFINITE; tdeltay = BLK_RAY_INFINITE; }

	if(stepz != 0)
	{
		tmaxz = (((stepz > 0) ? (float)(z + 1) : (float)z) * s - from.Z) / dir.Z;
		tdeltaz = s / (float)fabs(dir.Z);
	}
	else { tmaxz = BLK_RAY_INFINITE; tdeltaz = BLK_RAY_INFINITE; }

	while(guard++ < 256)
	{
		// Arrive sur la cellule de l'entite : on ne la teste pas, une
		// lampe fixee a un mur occupe justement une cellule pleine.
		if(x == tx && y == ty && z == tz)
			return true;

		if(tmaxx < tmaxy && tmaxx < tmaxz)	{ x += stepx; tmaxx += tdeltax; }
		else if(tmaxy < tmaxz)			{ y += stepy; tmaxy += tdeltay; }
		else					{ z += stepz; tmaxz += tdeltaz; }

		if(x == tx && y == ty && z == tz)
			return true;

		if(blk_Get(x, y, z) != BLK_AIR)
			return false;
	}

	// Trop loin pour trancher : on laisse visible, le culling de
	// distance du moteur fera le reste.
	return true;
}

//======================================================================
//	Raycast et construction
//======================================================================

hBool blk_RayCast(vect_t origin, vect_t dir, float max_dist,
	int *hit_x, int *hit_y, int *hit_z,
	int *prev_x, int *prev_y, int *prev_z)
{
	float	s = blocksize.value;
	int	x, y, z;
	int	prevx, prevy, prevz;
	int	stepx, stepy, stepz;
	float	tmaxx, tmaxy, tmaxz;
	float	tdeltax, tdeltay, tdeltaz;
	float	t = 0.0f;
	int	guard = 0;

	if(s <= 0.0f)
		s = 32.0f;

	x = (int)floor(origin.X / s);
	y = (int)floor(origin.Y / s);
	z = (int)floor(origin.Z / s);

	prevx = x;
	prevy = y;
	prevz = z;

	stepx = (dir.X > 0.0f) ? 1 : ((dir.X < 0.0f) ? -1 : 0);
	stepy = (dir.Y > 0.0f) ? 1 : ((dir.Y < 0.0f) ? -1 : 0);
	stepz = (dir.Z > 0.0f) ? 1 : ((dir.Z < 0.0f) ? -1 : 0);

	// Distance jusqu'a la premiere frontiere de cellule sur chaque axe,
	// puis distance entre deux frontieres successives (Amanatides & Woo).
	if(stepx != 0)
	{
		tmaxx = (((stepx > 0) ? (float)(x + 1) : (float)x) * s - origin.X) / dir.X;
		tdeltax = s / (float)fabs(dir.X);
	}
	else { tmaxx = BLK_RAY_INFINITE; tdeltax = BLK_RAY_INFINITE; }

	if(stepy != 0)
	{
		tmaxy = (((stepy > 0) ? (float)(y + 1) : (float)y) * s - origin.Y) / dir.Y;
		tdeltay = s / (float)fabs(dir.Y);
	}
	else { tmaxy = BLK_RAY_INFINITE; tdeltay = BLK_RAY_INFINITE; }

	if(stepz != 0)
	{
		tmaxz = (((stepz > 0) ? (float)(z + 1) : (float)z) * s - origin.Z) / dir.Z;
		tdeltaz = s / (float)fabs(dir.Z);
	}
	else { tmaxz = BLK_RAY_INFINITE; tdeltaz = BLK_RAY_INFINITE; }

	while(t <= max_dist && guard++ < 1024)
	{
		if(blk_Get(x, y, z) != BLK_AIR)
		{
			*hit_x = x;   *hit_y = y;   *hit_z = z;
			*prev_x = prevx; *prev_y = prevy; *prev_z = prevz;
			return true;
		}

		prevx = x;
		prevy = y;
		prevz = z;

		if(tmaxx < tmaxy && tmaxx < tmaxz)	{ x += stepx; t = tmaxx; tmaxx += tdeltax; }
		else if(tmaxy < tmaxz)			{ y += stepy; t = tmaxy; tmaxy += tdeltay; }
		else					{ z += stepz; t = tmaxz; tmaxz += tdeltaz; }
	}

	*hit_x = x;   *hit_y = y;   *hit_z = z;
	*prev_x = prevx; *prev_y = prevy; *prev_z = prevz;

	return false;
}


// Direction de visee, reconstruite comme le fait cam_Move.
static vect_t blk_ViewDir()
{
	vect_t	dir;

	dir.X = 0.0f;
	dir.Y = 0.0f;
	dir.Z = -1.0f;

	dir = m_RotateX(dir, cam_RotationCycle(-gCamera.Rot.X));
	dir = m_RotateY(dir, cam_RotationCycle(gCamera.Rot.Y));

	return dir;
}



// Cherche, le long du rayon, la premiere cellule vide qui touche deja un
// bloc plein. C'est ce qui permet de prolonger un sol au dessus du vide :
// on vise le vide au bord, et le bloc vient s'accrocher a l'arete plutot
// que de flotter tout seul a distance fixe.
static hBool blk_RayAttach(vect_t origin, vect_t dir, float max_dist,
	int *out_x, int *out_y, int *out_z)
{
	float	s = blocksize.value;
	int	x, y, z;
	int	stepx, stepy, stepz;
	float	tmaxx, tmaxy, tmaxz;
	float	tdeltax, tdeltay, tdeltaz;
	float	t = 0.0f;
	int	guard = 0;

	if(s <= 0.0f)
		s = 32.0f;

	x = (int)floor(origin.X / s);
	y = (int)floor(origin.Y / s);
	z = (int)floor(origin.Z / s);

	stepx = (dir.X > 0.0f) ? 1 : ((dir.X < 0.0f) ? -1 : 0);
	stepy = (dir.Y > 0.0f) ? 1 : ((dir.Y < 0.0f) ? -1 : 0);
	stepz = (dir.Z > 0.0f) ? 1 : ((dir.Z < 0.0f) ? -1 : 0);

	if(stepx != 0)
	{
		tmaxx = (((stepx > 0) ? (float)(x + 1) : (float)x) * s - origin.X) / dir.X;
		tdeltax = s / (float)fabs(dir.X);
	}
	else { tmaxx = BLK_RAY_INFINITE; tdeltax = BLK_RAY_INFINITE; }

	if(stepy != 0)
	{
		tmaxy = (((stepy > 0) ? (float)(y + 1) : (float)y) * s - origin.Y) / dir.Y;
		tdeltay = s / (float)fabs(dir.Y);
	}
	else { tmaxy = BLK_RAY_INFINITE; tdeltay = BLK_RAY_INFINITE; }

	if(stepz != 0)
	{
		tmaxz = (((stepz > 0) ? (float)(z + 1) : (float)z) * s - origin.Z) / dir.Z;
		tdeltaz = s / (float)fabs(dir.Z);
	}
	else { tmaxz = BLK_RAY_INFINITE; tdeltaz = BLK_RAY_INFINITE; }

	while(t <= max_dist && guard++ < 1024)
	{
		if(blk_Get(x, y, z) == BLK_AIR)
		{
			int	d;

			for(d = 0; d < 6; d++)
			{
				if(blk_Get(x + blk_face_dir[d][0],
					   y + blk_face_dir[d][1],
					   z + blk_face_dir[d][2]) != BLK_AIR)
				{
					*out_x = x;
					*out_y = y;
					*out_z = z;
					return true;
				}
			}
		}

		if(tmaxx < tmaxy && tmaxx < tmaxz)	{ x += stepx; t = tmaxx; tmaxx += tdeltax; }
		else if(tmaxy < tmaxz)			{ y += stepy; t = tmaxy; tmaxy += tdeltay; }
		else					{ z += stepz; t = tmaxz; tmaxz += tdeltaz; }
	}

	return false;
}


// Refuse de poser un bloc a l'endroit ou se tient le joueur : sinon on
// s'emmure soi meme d'une pression de touche.
static hBool blk_CellFreeForPlayer(int x, int y, int z)
{
	pEntity	PlayerEnt = o_FindEntity(PERSO);
	vect_t	radius;
	float	s = blocksize.value;
	int	px0, px1, py0, py1, pz0, pz1;

	if(PlayerEnt == NULL)
		return true;

	if(s <= 0.0f)
		s = 32.0f;

	radius = PlayerEnt->Radius;

	px0 = (int)floor((gCamera.Pos.X - radius.X) / s);
	px1 = (int)floor((gCamera.Pos.X + radius.X) / s);
	py0 = (int)floor((gCamera.Pos.Y - radius.Y) / s);
	py1 = (int)floor((gCamera.Pos.Y + radius.Y) / s);
	pz0 = (int)floor((gCamera.Pos.Z - radius.Z) / s);
	pz1 = (int)floor((gCamera.Pos.Z + radius.Z) / s);

	if(x >= px0 && x <= px1 && y >= py0 && y <= py1 && z >= pz0 && z <= pz1)
		return false;

	return true;
}


/* ---------------------------------------------------------------------
   Cartographie de navigation.

   Julien : « si c'est plus simple, n'analyse pas les images de rendu,
   mets-toi en 3D dans la map ». On raisonne donc directement dans la
   grille de blocs. Un parcours en largeur depuis les pieds du joueur
   donne, sans jouer une seule frame, toutes les cellules ou l'on peut
   se tenir, celles qui exigent un saut, et le chemin vers chaque
   objectif. C'est mesurable et reproductible, contrairement a la
   lecture d'une capture ou la lave s'anime toute seule.
   --------------------------------------------------------------------- */

static int	blk_bnd_x0 = 0, blk_bnd_x1 = -1;
static int	blk_bnd_y0 = 0, blk_bnd_y1 = -1;
static int	blk_bnd_z0 = 0, blk_bnd_z1 = -1;

static hBool	blk_saut_arme = true;
static hBool	blk_carto_arme = true;
static hBool	blk_saut_encours = false;
static float	blk_saut_y0 = 0.0f, blk_saut_hmax = 0.0f;

// Etat de la derniere cartographie, garde pour le pilotage.
static int	*blk_nav_parent = NULL;
static byte	*blk_nav_interdit = NULL;
static byte	*blk_nav_move = NULL;		// 0 inconnu, 1 marche, 2 saut, 3 chute
static int	blk_nav_nx = 0, blk_nav_ny = 0, blk_nav_nz = 0;
static int	blk_nav_start = -1;

// Pilote automatique : il suit le chemin calcule au lieu de tourner a
// l'aveugle contre les murs, et note la route suivie pour la refaire.
static hBool	blk_auto_on = false;
static hBool	blk_auto_arme = true;
static int	*blk_auto_route = NULL;
static int	blk_auto_nb = 0, blk_auto_i = 0;
static int	blk_auto_cible = -1;
static char	blk_auto_nom[32] = "";
static int	blk_auto_faits[64];
static int	blk_auto_nbfaits = 0;
static float	blk_auto_patience = 0.0f;
static int	blk_auto_derniere = -1;
static int	blk_auto_annonce = -1;
static float	blk_auto_horloge = 0.0f;
static float	blk_auto_trace = 0.0f;
static int	blk_auto_bloque = -1;
static int	blk_inventaire_fait = 0;
static float	blk_inventaire_horloge = 0.0f;
static char	blk_inventaire_map[64] = "";
static long	blk_clip_appels = 0;
static long	blk_solid_cellules = 0;
static int	blk_trace_x = 1 << 30, blk_trace_y = 0, blk_trace_z = 0;
static FILE	*blk_trace_f = NULL;
static FILE	*blk_auto_journal = NULL;

#define BLK_NAV_CHUTE_MAX	24
// 3,19 blocs mesures en jeu : on garde 3, la derniere marche etant
// tout juste atteignable.
#define BLK_NAV_SAUT_MAX	3

static int blk_NavIndex(int x, int y, int z)
{
	if(x < blk_bnd_x0 || x > blk_bnd_x1) return -1;
	if(y < blk_bnd_y0 || y > blk_bnd_y1) return -1;
	if(z < blk_bnd_z0 || z > blk_bnd_z1) return -1;

	return ((y - blk_bnd_y0) * blk_nav_nz + (z - blk_bnd_z0)) * blk_nav_nx
		+ (x - blk_bnd_x0);
}

static hBool blk_NavSolide(int x, int y, int z)
{
	byte	t = blk_Get(x, y, z);

	return (hBool)(t != BLK_AIR && t != BLK_LAVA);
}

// Peut-on tenir debout ici ? Les pieds en (x,y,z), la tete juste au
// dessus. Une cellule de pente porte le joueur tout en etant pleine :
// on s'y tient donc les pieds dedans, avec deux cellules libres au
// dessus.
static hBool blk_NavPosable(int x, int y, int z)
{
	byte	sous;

	if(blk_Get(x, y, z) == BLK_AIR)
	{
		if(blk_Get(x, y + 1, z) != BLK_AIR)
			return false;

		sous = blk_Get(x, y - 1, z);
		if(sous == BLK_AIR || sous == BLK_LAVA)
			return false;

		return true;
	}

	// Pente : on marche dessus, pas dedans.
	if(blk_GetShape(x, y, z) != BLK_FORME_CUBE
		&& blk_Get(x, y, z) != BLK_LAVA)
	{
		if(blk_Get(x, y + 1, z) != BLK_AIR) return false;
		if(blk_Get(x, y + 2, z) != BLK_AIR) return false;
		return true;
	}

	return false;
}

static hBool blk_NavEstPente(int x, int y, int z)
{
	if(blk_Get(x, y, z) == BLK_AIR) return false;
	return (hBool)(blk_GetShape(x, y, z) != BLK_FORME_CUBE);
}

// Cellule ou se tient reellement le joueur : sous la camera, aux pieds.
static hBool blk_NavPiedsJoueur(int *px, int *py, int *pz)
{
	pEntity	Player = o_FindEntity(PERSO);
	vect_t	pieds = gCamera.Pos;
	int	x, y, z, d;

	if(Player)
		pieds.Y -= Player->Radius.Y;

	blk_WorldToBlock(pieds, &x, &y, &z);

	// On peut etre a cheval sur deux cellules : on descend jusqu'a
	// trouver la premiere ou l'on tient debout.
	for(d = 0; d <= 3; d++)
	{
		if(blk_NavPosable(x, y - d, z))
		{
			*px = x; *py = y - d; *pz = z;
			return true;
		}
	}

	return false;
}

void blk_CartographieEx(hBool verbeux)
{
	static const int	dx[4] = { 1, -1, 0, 0 };
	static const int	dz[4] = { 0, 0, 1, -1 };
	static const char	*nom_obj[] = { "H", "A", "L", "O", "W", "E", "N" };
	static const int	id_obj[] = { H, A, L, O, W, E, N };

	int	*file;
	int	tete = 0, queue = 0;
	int	total, sx, sy, sz, i;
	int	n_marche = 0, n_saut = 0, n_chute = 0;
	pEntity	Ent;
	char	chemin[512];
	int	meilleur_pas;
	FILE	*f;

	if(blk_ready == false || blk_bnd_x1 < blk_bnd_x0)
	{
		m_ConsPrint((char *)"carto: pas de monde de blocs");
		return;
	}

	blk_nav_nx = blk_bnd_x1 - blk_bnd_x0 + 1;
	blk_nav_ny = blk_bnd_y1 - blk_bnd_y0 + 1;
	blk_nav_nz = blk_bnd_z1 - blk_bnd_z0 + 1;
	total = blk_nav_nx * blk_nav_ny * blk_nav_nz;

	if(blk_NavPiedsJoueur(&sx, &sy, &sz) == false)
	{
		m_ConsPrint((char *)"carto: le joueur ne tient debout nulle part");
		return;
	}

	if(blk_nav_parent) free(blk_nav_parent);
	if(blk_nav_move) free(blk_nav_move);

	blk_nav_parent = (int *)malloc(sizeof(int) * total);
	blk_nav_move = (byte *)malloc(total);
	file = (int *)malloc(sizeof(int) * total);

	// Les cellules apprises impraticables survivent aux recalculs :
	// c'est la memoire du pilote, ce qu'il a essaye et qui ne passe pas.
	if(blk_nav_interdit == NULL)
	{
		blk_nav_interdit = (byte *)malloc(total);
		if(blk_nav_interdit) memset(blk_nav_interdit, 0, total);
	}

	if(!blk_nav_parent || !blk_nav_move || !file)
	{
		m_ConsPrint((char *)"carto: memoire insuffisante");
		if(file) free(file);
		return;
	}

	for(i = 0; i < total; i++)
		blk_nav_parent[i] = -2;			// -2 = jamais atteint

	memset(blk_nav_move, 0, total);

	blk_nav_start = blk_NavIndex(sx, sy, sz);
	blk_nav_parent[blk_nav_start] = -1;		// -1 = depart
	file[queue++] = blk_nav_start;

	while(tete < queue)
	{
		int	cur = file[tete++];
		int	rest = cur;
		int	cx, cy, cz, d;

		cx = blk_bnd_x0 + (rest % blk_nav_nx);	rest /= blk_nav_nx;
		cz = blk_bnd_z0 + (rest % blk_nav_nz);	rest /= blk_nav_nz;
		cy = blk_bnd_y0 + rest;

		for(d = 0; d < 4; d++)
		{
			int	nx = cx + dx[d];
			int	nz = cz + dz[d];
			int	dy, idx;

			// Du plus haut au plus bas. Le joueur saute 38,3 unites,
			// soit 3,19 blocs (mesure en jeu, cvar jumpstep 0.25) :
			// limiter la montee a une seule marche declarait la map
			// close alors qu'elle ne l'est pas.
			for(dy = BLK_NAV_SAUT_MAX; dy >= -BLK_NAV_CHUTE_MAX; dy--)
			{
				int	ny = cy + dy;
				int	h;
				byte	type;

				if(dy > 0)
				{
					// Il faut de la place au dessus de la tete sur
					// toute la montee, sinon on se cogne au plafond.
					for(h = 2; h <= dy + 1; h++)
						if(blk_Get(cx, cy + h, cz) != BLK_AIR)
							break;

					if(h <= dy + 1)
						continue;
				}

				if(blk_NavPosable(nx, ny, nz) == false)
					continue;

				// Pour descendre ou marcher a plat, il faut d'abord
				// pouvoir SORTIR par le cote, a hauteur d'homme. Sans
				// cette regle le parcours voyait un sol dix blocs plus
				// bas sous un surplomb et croyait pouvoir s'y rendre :
				// le pilote poussait contre le mur sans avancer.
				if(dy <= 0)
				{
					if(blk_Get(nx, cy, nz) != BLK_AIR) continue;
					if(blk_Get(nx, cy + 1, nz) != BLK_AIR) continue;
				}

				idx = blk_NavIndex(nx, ny, nz);
				if(idx < 0 || blk_nav_parent[idx] != -2)
					break;			// deja connu : rien a ajouter

				if(blk_nav_interdit && blk_nav_interdit[idx])
					continue;		// appris comme impraticable

				if(dy > 0)
					type = (dy == 1 && blk_NavEstPente(nx, ny, nz)) ? 1 : 2;
				else if(dy == 0)
					type = 1;
				else
					type = 3;

				blk_nav_parent[idx] = cur;
				blk_nav_move[idx] = type;
				file[queue++] = idx;

				if(type == 1) n_marche++;
				else if(type == 2) n_saut++;
				else n_chute++;

				break;
			}
		}
	}

	// On reordonne : marcher a plat doit primer sur monter. La boucle
	// ci-dessus part de dy=1 ; on l'accepte car une marche montante et
	// un plat ne sont jamais tous deux praticables vers la meme case.

	free(file);

	// Diagnostic : de quoi la zone atteignable est-elle bordee ? Sans
	// cela on ne sait pas si l'on est bloque par un mur legitime, par
	// une marche trop haute, par la lave ou par un plafond trop bas.
	if(verbeux)
	{
		int	bx0 = 1 << 30, bx1 = -(1 << 30);
		int	by0 = 1 << 30, by1 = -(1 << 30);
		int	bz0 = 1 << 30, bz1 = -(1 << 30);
		int	mur = 0, haut = 0, lave = 0, plafond = 0, vide = 0;
		int	exemples = 0;
		int	j;

		for(j = 0; j < total; j++)
		{
			int	rest, cx, cy, cz, d;

			if(blk_nav_parent[j] == -2)
				continue;

			rest = j;
			cx = blk_bnd_x0 + (rest % blk_nav_nx);	rest /= blk_nav_nx;
			cz = blk_bnd_z0 + (rest % blk_nav_nz);	rest /= blk_nav_nz;
			cy = blk_bnd_y0 + rest;

			if(cx < bx0) bx0 = cx;	if(cx > bx1) bx1 = cx;
			if(cy < by0) by0 = cy;	if(cy > by1) by1 = cy;
			if(cz < bz0) bz0 = cz;	if(cz > bz1) bz1 = cz;

			for(d = 0; d < 4; d++)
			{
				int	nx = cx + dx[d];
				int	nz = cz + dz[d];
				int	dy, ok = 0;

				for(dy = BLK_NAV_SAUT_MAX; dy >= -BLK_NAV_CHUTE_MAX; dy--)
				{
					if(blk_NavPosable(nx, cy + dy, nz) == false) continue;
					if(dy <= 0 && (blk_Get(nx, cy, nz) != BLK_AIR
						|| blk_Get(nx, cy + 1, nz) != BLK_AIR)) continue;
					ok = 1;
					break;
				}

				if(ok)
					continue;

				// Pourquoi ce voisin est-il refuse ?
				if(blk_Get(nx, cy, nz) == BLK_LAVA
					|| blk_Get(nx, cy - 1, nz) == BLK_LAVA)
					lave++;
				else if(blk_Get(nx, cy, nz) != BLK_AIR
					&& blk_Get(nx, cy + 1, nz) != BLK_AIR)
					mur++;
				else if(blk_NavPosable(nx, cy + 4, nz)
					|| blk_NavPosable(nx, cy + 5, nz))
				{
					haut++;
					if(exemples < 12)
					{
						fprintf(stderr, "carto:   marche trop haute en "
							"(%d,%d,%d) depuis (%d,%d,%d)\n",
							nx, cy + 4, nz, cx, cy, cz);
						exemples++;
					}
				}
				else if(blk_Get(nx, cy, nz) == BLK_AIR
					&& blk_Get(nx, cy + 1, nz) != BLK_AIR)
					plafond++;
				else
				{
					// Vide : on cherche ce qu'il y a au fond, sinon on
					// ne sait pas si c'est un lac de lave ou un simple
					// denivele que la limite de chute masquait.
					int	p, fond = 0;

					for(p = 1; p <= 40; p++)
					{
						byte	t = blk_Get(nx, cy - p, nz);

						if(t == BLK_LAVA) { fond = -1; break; }
						if(t != BLK_AIR) { fond = p; break; }
					}

					vide++;

					if(exemples < 12)
					{
						if(fond == -1)
							fprintf(stderr, "carto:   vide sur lave en "
								"(%d,%d,%d)\n", nx, cy, nz);
						else if(fond == 0)
							fprintf(stderr, "carto:   gouffre sans fond en "
								"(%d,%d,%d)\n", nx, cy, nz);
						else
							fprintf(stderr, "carto:   denivele de %d blocs "
								"en (%d,%d,%d)\n", fond, nx, cy, nz);
						exemples++;
					}
				}
			}
		}

		if(verbeux)
		fprintf(stderr, "carto: zone atteignable x[%d..%d] y[%d..%d] z[%d..%d]\n",
			bx0, bx1, by0, by1, bz0, bz1);
		if(verbeux)
		fprintf(stderr, "carto: bordures -> mur %d, marche trop haute %d, "
			"lave %d, plafond bas %d, vide %d\n",
			mur, haut, lave, plafond, vide);
	}

	snprintf(chemin, sizeof(chemin), "%s/.halloween/nav-map%d.txt",
		blk_DossierUtilisateur(), (int)startmap.value);

	f = verbeux ? fopen(chemin, "w") : NULL;

	if(verbeux)
	fprintf(stderr, "carto: depart (%d,%d,%d), %d cellules atteignables "
		"(%d a plat, %d en sautant, %d en tombant)\n",
		sx, sy, sz, queue, n_marche, n_saut, n_chute);

	if(f)
		fprintf(f, "depart %d %d %d\natteignables %d\nplat %d\nsauts %d\nchutes %d\n",
			sx, sy, sz, queue, n_marche, n_saut, n_chute);

	// Inventaire brut de la liste d'entites. Sans lui on ne sait pas si
	// un objectif manque parce qu'il est injoignable ou parce qu'il
	// n'existe tout simplement pas.
	if(verbeux)
	{
		int	compte[64];
		int	k;

		for(k = 0; k < 64; k++) compte[k] = 0;

		for(Ent = gEntitiesList; Ent; Ent = Ent->Next)
			if(Ent->entity_id >= 0 && Ent->entity_id < 64)
				compte[Ent->entity_id]++;

		fprintf(stderr, "carto: entites presentes :");
		for(k = 0; k < 64; k++)
			if(compte[k]) fprintf(stderr, " id%d x%d", k, compte[k]);
		fprintf(stderr, "\n");
		fprintf(stderr, "carto: lettres H..N = ids 33..39, presentes : "
			"%d %d %d %d %d %d %d\n",
			compte[H], compte[A], compte[L], compte[O],
			compte[W], compte[E], compte[N]);
	}

	// Objectifs : lettres et monstres. On dit pour chacun s'il est
	// joignable et en combien de pas.
	blk_auto_cible = -1;
	meilleur_pas = 1 << 30;

	for(Ent = gEntitiesList; Ent; Ent = Ent->Next)
	{
		int	ex, ey, ez, idx, k, pas, trouve = -1;
		const char	*nom = NULL;

		for(k = 0; k < 7; k++)
			if(Ent->entity_id == id_obj[k]) nom = nom_obj[k];

		if(nom == NULL)
		{
			if(Ent->entity_id == MORBAK) nom = "morbak";
			else if(Ent->entity_id == ZEBAT) nom = "zebat";
			else if(Ent->entity_id == FANTOME) nom = "fantome";
			else if(Ent->entity_id == ZEMUMMY) nom = "momie";
			else if(Ent->entity_id == SUBZERAT) nom = "subzerat";
			else if(Ent->entity_id == STOP2) nom = "sortie";
			else continue;
		}

		blk_WorldToBlock(Ent->ent_anim.Pos, &ex, &ey, &ez);

		// L'entite ne repose pas forcement sur le centre d'une cellule
		// atteignable : elle flotte, ou son point de reference tombe
		// dans un mur. On balaie donc un petit voisinage et on garde la
		// cellule atteignable la plus proche.
		{
			int	rayon, ox, oy, oz, meilleur = 1 << 30;

			for(rayon = 0; rayon <= 3 && trouve < 0; rayon++)
			{
				for(oy = -6; oy <= 6; oy++)
				for(ox = -rayon; ox <= rayon; ox++)
				for(oz = -rayon; oz <= rayon; oz++)
				{
					int	d2;

					if(abs(ox) != rayon && abs(oz) != rayon)
						continue;

					idx = blk_NavIndex(ex + ox, ey + oy, ez + oz);
					if(idx < 0 || blk_nav_parent[idx] == -2)
						continue;

					d2 = ox * ox + oy * oy + oz * oz;
					if(d2 < meilleur) { meilleur = d2; trouve = idx; }
				}
			}
		}

		if(trouve < 0)
		{
			if(verbeux)
			fprintf(stderr, "carto: %-8s (%d,%d,%d) HORS D'ATTEINTE\n",
				nom, ex, ey, ez);
			if(f) fprintf(f, "objectif %s %d %d %d injoignable\n", nom, ex, ey, ez);
			continue;
		}

		pas = 0;
		for(idx = trouve; idx >= 0 && blk_nav_parent[idx] >= 0;
			idx = blk_nav_parent[idx]) pas++;

		// Cible du pilote : l'objectif joignable le plus proche parmi
		// ceux qu'on n'a pas deja atteints.
		{
			int	j, deja = 0;

			for(j = 0; j < blk_auto_nbfaits; j++)
				if(blk_auto_faits[j] == trouve) deja = 1;

			if(deja == 0 && pas > 0
				&& (blk_auto_cible < 0 || pas < meilleur_pas))
			{
				blk_auto_cible = trouve;
				meilleur_pas = pas;
				snprintf(blk_auto_nom, sizeof(blk_auto_nom), "%s", nom);
			}
		}

		if(verbeux)
		fprintf(stderr, "carto: %-8s (%d,%d,%d) joignable en %d pas\n",
			nom, ex, ey, ez, pas);
		if(f) fprintf(f, "objectif %s %d %d %d joignable %d\n", nom, ex, ey, ez, pas);
	}

	// Carte ASCII vue de dessus, autour de la zone atteignable. C'est le
	// « se mettre en 3D dans la map » demande par Julien : on lit la
	// geometrie reelle plutot que d'interpreter un rendu.
	if(f)
	{
		int	mx0 = sx - 40, mx1 = sx + 40;
		int	mz0 = sz - 40, mz1 = sz + 40;
		int	cx, cz;

		if(mx0 < blk_bnd_x0) mx0 = blk_bnd_x0;
		if(mx1 > blk_bnd_x1) mx1 = blk_bnd_x1;
		if(mz0 < blk_bnd_z0) mz0 = blk_bnd_z0;
		if(mz1 > blk_bnd_z1) mz1 = blk_bnd_z1;

		fprintf(f, "\ncarte x %d..%d  z %d..%d  (une ligne par z)\n",
			mx0, mx1, mz0, mz1);
		fprintf(f, "  @ depart  * atteignable  . posable mais isole  "
			"~ lave  # plein  espace vide\n\n");

		for(cz = mz0; cz <= mz1; cz++)
		{
			fprintf(f, "z%+04d ", cz);

			for(cx = mx0; cx <= mx1; cx++)
			{
				int	cy, best = -1000, idx, atteint = 0, lave = 0;

				// On resume la colonne par la surface la plus haute
				// ou l'on pourrait poser les pieds.
				for(cy = blk_bnd_y0; cy <= blk_bnd_y1 - 2; cy++)
				{
					if(blk_Get(cx, cy, cz) == BLK_LAVA) lave = 1;

					if(blk_NavPosable(cx, cy, cz) == false)
						continue;

					idx = blk_NavIndex(cx, cy, cz);

					if(idx >= 0 && blk_nav_parent[idx] != -2)
					{
						best = cy;
						atteint = 1;
					}
					else if(atteint == 0)
						best = cy;
				}

				if(cx == sx && cz == sz)
					fputc('@', f);
				else if(atteint)
					fputc('*', f);
				else if(lave)
					fputc('~', f);
				else if(best > -1000)
					fputc('.', f);
				else if(blk_Get(cx, sy, cz) != BLK_AIR)
					fputc('#', f);
				else
					fputc(' ', f);
			}

			fputc('\n', f);
		}
	}

	if(f) fclose(f);

	if(verbeux)
		m_ConsPrint((char *)"carto: %d cellules atteignables, %d sauts",
			queue, n_saut);
}


void blk_Cartographie()
{
	blk_CartographieEx(true);
}

// Centre monde d'une cellule, pour viser un point de passage.
static vect_t blk_NavCentre(int idx)
{
	vect_t	v;
	int	rest = idx;
	int	cx, cy, cz;
	float	s = blocksize.value;

	cx = blk_bnd_x0 + (rest % blk_nav_nx);	rest /= blk_nav_nx;
	cz = blk_bnd_z0 + (rest % blk_nav_nz);	rest /= blk_nav_nz;
	cy = blk_bnd_y0 + rest;

	v.X = (cx + 0.5f) * s;
	v.Y = (cy + 0.5f) * s;
	v.Z = (cz + 0.5f) * s;

	return v;
}

// Reconstruit le chemin depuis le depart jusqu'a la cible, dans l'ordre
// de parcours.
static hBool blk_AutoTrace(int cible)
{
	int	n = 0, idx;

	for(idx = cible; idx >= 0; idx = blk_nav_parent[idx])
	{
		n++;
		if(blk_nav_parent[idx] < 0) break;
		if(n > 100000) return false;
	}

	if(blk_auto_route) free(blk_auto_route);

	blk_auto_route = (int *)malloc(sizeof(int) * n);
	if(!blk_auto_route) return false;

	blk_auto_nb = n;
	blk_auto_i = 0;

	for(idx = cible; idx >= 0; idx = blk_nav_parent[idx])
	{
		blk_auto_route[--n] = idx;
		if(blk_nav_parent[idx] < 0) break;
	}

	return true;
}

// Un tour de pilote. Appele a chaque frame quand le pilote est actif.
static void blk_AutoPilote()
{
	pEntity	Player = o_FindEntity(PERSO);
	int	px, py, pz, ici, j, vise;
	vect_t	but;
	float	dx, dz, angle, ecart, pas;

	if(!Player)
		return;

	if(blk_NavPiedsJoueur(&px, &py, &pz) == false)
		return;					// en l'air : on laisse retomber

	ici = blk_NavIndex(px, py, pz);

	// Le chemin est recalcule en continu depuis la position courante.
	// Le garder fige ne marche pas : des qu'on derive d'une case, la
	// position ne figure plus dans la route et le pilote vise un point
	// derriere lui. Repartir de la ou l'on est supprime le probleme,
	// et le parcours coute assez peu pour etre refait souvent.
	blk_auto_horloge += gFrameTime_msec;

	if(blk_auto_nb == 0 || blk_auto_i >= blk_auto_nb - 1
		|| blk_auto_horloge > 1000.0f)
	{
		blk_auto_horloge = 0.0f;

		blk_CartographieEx(false);

		if(blk_auto_cible < 0)
		{
			fprintf(stderr, "pilote: plus aucun objectif joignable\n");
			blk_auto_on = false;
			return;
		}

		if(blk_AutoTrace(blk_auto_cible) == false)
		{
			blk_auto_on = false;
			return;
		}

		if(blk_auto_cible != blk_auto_annonce)
		{
			blk_auto_annonce = blk_auto_cible;
			fprintf(stderr, "pilote: cap sur %s, %d points de passage\n",
				blk_auto_nom, blk_auto_nb);
		}

		blk_auto_i = 0;
	}

	// On avance l'index tant que le chemin passe pres de nous : cela
	// evite de revenir en arriere apres une chute ou un glissement.
	for(j = blk_auto_nb - 1; j >= 0; j--)
	{
		if(blk_auto_route[j] == ici)
		{
			if(j > blk_auto_i) blk_auto_i = j;
			break;
		}
	}

	// Journal de la route reellement suivie : c'est la cartographie de
	// ce qu'on a fait, pour pouvoir le refaire.
	if(ici != blk_auto_derniere)
	{
		blk_auto_derniere = ici;

		if(blk_auto_journal)
			fprintf(blk_auto_journal, "%d %d %d\n", px, py, pz);
	}

	// On vise quelques cases plus loin : suivre case par case fait
	// zigzaguer, alors qu'un cap un peu anticipe donne une trajectoire
	// lisible.
	vise = blk_auto_i + 3;
	if(vise > blk_auto_nb - 1) vise = blk_auto_nb - 1;

	but = blk_NavCentre(blk_auto_route[vise]);

	dx = but.X - Player->ent_anim.Pos.X;
	dz = but.Z - Player->ent_anim.Pos.Z;

	if(dx * dx + dz * dz < 1.0f)
		return;

	// Le deplacement vaut (sin(rot), cos(rot)) : le cap se lit donc
	// atan2(dx, dz), en degres comme le reste du moteur.
	angle = (float)(atan2((double)dx, (double)dz) * 180.0 / 3.14159265358979);
	ecart = angle - Player->ent_anim.Rot.Y;

	while(ecart > 180.0f) ecart -= 360.0f;
	while(ecart < -180.0f) ecart += 360.0f;

	pas = gFrameTime_msec * 0.25f;
	if(pas > (float)fabs(ecart)) pas = (float)fabs(ecart);

	r_TourneY(&gCamera, (ecart > 0.0f) ? -pas : pas, Player);

	// Trace : sans elle on ne sait pas si le pilote vise mal, tourne
	// sans fin ou pousse contre un mur.
	blk_auto_trace += gFrameTime_msec;

	if(blk_auto_trace > 1500.0f)
	{
		int	rest = blk_auto_route[vise];
		int	tx, ty, tz;

		blk_auto_trace = 0.0f;

		tx = blk_bnd_x0 + (rest % blk_nav_nx);	rest /= blk_nav_nx;
		tz = blk_bnd_z0 + (rest % blk_nav_nz);	rest /= blk_nav_nz;
		ty = blk_bnd_y0 + rest;

		fprintf(stderr, "pilote: en (%d,%d,%d) vers (%d,%d,%d) "
			"reste %d, cap %.0f ecart %.0f, vitesse %.2f\n",
			px, py, pz, tx, ty, tz, blk_auto_nb,
			Player->ent_anim.Rot.Y, ecart,
			(float)sqrt(Player->ent_anim.Pos_Vel.X * Player->ent_anim.Pos_Vel.X
				+ Player->ent_anim.Pos_Vel.Z * Player->ent_anim.Pos_Vel.Z));
	}

	// Tant qu'on n'est pas a peu pres face au but, on tourne sans
	// avancer : foncer de travers finit contre un mur.
	if((float)fabs(ecart) > 50.0f)
		return;

	MoveEntity_Forward(Player);

	// Saut quand le point suivant est plus haut, ou quand on n'avance
	// plus : un bloc sous les pieds ne se voit pas, il se franchit.
	{
		int	suiv = blk_auto_i + 1;
		int	monte = 0;

		if(suiv <= blk_auto_nb - 1)
		{
			vect_t	c = blk_NavCentre(blk_auto_route[suiv]);

			if(c.Y > Player->ent_anim.Pos.Y - Player->Radius.Y + 2.0f)
				monte = 1;
		}

		if(ici == blk_auto_bloque)
			blk_auto_patience += gFrameTime_msec;
		else
		{
			blk_auto_bloque = ici;
			blk_auto_patience = 0.0f;
		}

		// D'abord sauter : un bloc sous les pieds ne se voit pas, il se
		// franchit.
		if((monte || blk_auto_patience > 700.0f) && Player->JumpPossible)
		{
			JumpCreature(PERSO);
			Player->JumpPossible = false;
		}

		// Toujours au meme endroit apres trois secondes : le chemin
		// ment. On marque la case visee comme impraticable et on
		// recalcule, ce qui fait apprendre le pilote au lieu de le
		// laisser pousser indefiniment.
		if(blk_auto_patience > 3000.0f)
		{
			int	k;

			for(k = 1; k <= 3 && blk_auto_i + k < blk_auto_nb; k++)
				if(blk_nav_interdit)
					blk_nav_interdit[blk_auto_route[blk_auto_i + k]] = 1;

			fprintf(stderr, "pilote: bloque en (%d,%d,%d), "
				"passage marque impraticable\n", px, py, pz);

			blk_auto_patience = 0.0f;
			blk_auto_nb = 0;
			blk_auto_horloge = 9999.0f;
		}
	}

	// Objectif atteint ? Le chemin etant recalcule depuis nos pieds, sa
	// longueur est la distance restante.
	if(blk_auto_nb <= 3)
	{
		if(blk_auto_nbfaits < 64)
			blk_auto_faits[blk_auto_nbfaits++] = blk_auto_cible;

		fprintf(stderr, "pilote: %s atteint (%d,%d,%d)\n",
			blk_auto_nom, px, py, pz);

		blk_auto_nb = 0;
	}
}


/* ---------------------------------------------------------------------
   Comportements de surface, appuyes sur la grille de blocs.

   Deux demandes de Julien : que les chauves-souris se posent, restent
   un moment immobiles puis repartent ; que les araignees marchent au
   sol, aux murs et au plafond. La grille donne les surfaces exactes,
   ce que le BSP ne permettait pas simplement.
   --------------------------------------------------------------------- */

#define MST_LIBRE	0	/* vol ou marche au sol, comportement d'origine */
#define MST_MONTE	1	/* la chauve-souris rejoint son perchoir */
#define MST_POSE	2	/* accrochee, immobile */
#define MST_ENVOL	3	/* elle repart */

// Premiere cellule pleine au dessus, dans la limite donnee.
static int blk_PlafondAuDessus(vect_t pos, int limite)
{
	int	x, y, z, k;

	blk_WorldToBlock(pos, &x, &y, &z);

	for(k = 1; k <= limite; k++)
		if(blk_Get(x, y + k, z) != BLK_AIR)
			return y + k;

	return -100000;
}

// La chauve-souris : vol, approche du perchoir, suspension, envol.
void blk_ZebatSurface(pEntity Ent)
{
	int	plafond;

	if(!Ent || blk_ready == false)
		return;

	Ent->mst_timer -= gFrameTime_msec;

	switch(Ent->mst_etat)
	{
		case MST_LIBRE:
		// De temps en temps, elle cherche un plafond ou se pendre.
		if(Ent->mst_timer > 0.0f)
			return;

		Ent->mst_timer = 2000.0f + (float)(rand() % 4000);

		plafond = blk_PlafondAuDessus(Ent->ent_anim.Pos, 8);
		if(plafond < -50000)
			return;

		Ent->mst_etat = MST_MONTE;
		Ent->mst_normale.Y = (float)plafond * blocksize.value;
		break;

		case MST_MONTE:
		{
			// Elle monte vers le dessous du bloc, sans a-coups.
			float	but = Ent->mst_normale.Y - Ent->Radius.Y * 1.2f;
			float	reste = but - Ent->ent_anim.Pos.Y;

			Ent->ent_anim.Pos_Vel.X *= 0.85f;
			Ent->ent_anim.Pos_Vel.Z *= 0.85f;

			if(reste > 1.0f)
			{
				Ent->ent_anim.Pos.Y += gFrameTime_msec * 0.06f;
			}
			else
			{
				Ent->mst_etat = MST_POSE;
				Ent->mst_timer = 1500.0f + (float)(rand() % 3000);
			}

			// Trop longtemps sans y arriver : on abandonne.
			if(Ent->mst_timer < -4000.0f)
			{
				Ent->mst_etat = MST_LIBRE;
				Ent->mst_timer = 3000.0f;
			}
		}
		break;

		case MST_POSE:
		// Suspendue : immobile, sans derive.
		Ent->ent_anim.Pos_Vel.X = 0.0f;
		Ent->ent_anim.Pos_Vel.Y = 0.0f;
		Ent->ent_anim.Pos_Vel.Z = 0.0f;

		if(Ent->mst_timer <= 0.0f)
		{
			Ent->mst_etat = MST_ENVOL;
			Ent->mst_timer = 900.0f;
		}
		break;

		case MST_ENVOL:
		// Elle se laisse tomber puis reprend son vol.
		Ent->ent_anim.Pos.Y -= gFrameTime_msec * 0.05f;

		if(Ent->mst_timer <= 0.0f)
		{
			Ent->mst_etat = MST_LIBRE;
			Ent->mst_timer = 4000.0f + (float)(rand() % 6000);
		}
		break;
	}
}

// Vrai quand la chauve-souris ne doit plus etre pilotee par l'IA
// habituelle : elle est en train de se poser, posee, ou de repartir.
hBool blk_ZebatOccupee(pEntity Ent)
{
	if(!Ent) return false;
	return (hBool)(Ent->mst_etat != MST_LIBRE);
}

// L'araignee marche sur la surface qu'elle touche : la paroi devient
// son sol. Sa « verticale » est la normale de cette surface, stockee
// dans mst_normale.
//
// La premiere version se contentait d'ajouter de la hauteur quand un
// mur etait a cote. Vu de la salle, cela donnait une araignee qui saute
// verticalement — ce que Julien a decrit. Il faut au contraire la
// coller a la paroi et la deplacer DANS le plan de cette paroi.

// La cellule pleine dans la direction opposee a la normale existe-t-elle
// encore ? C'est le test « ai-je toujours du sol sous les pattes ».
// La distance de sonde doit etre EXACTEMENT celle qui a servi a
// s'accrocher. Avec deux distances differentes, la surface est trouvee
// a l'accrochage puis introuvable a la verification : la creature se
// decroche a l'image suivante, se raccroche a la suivante, et vibre.
// Distance a laquelle une creature accrochee repose contre la paroi.
//
// Ce n'est PAS la portee de sonde. Celle-ci porte une marge, pour
// atteindre le bloc sous la surface ; s'en servir aussi pour poser la
// bete la faisait flotter d'autant. Et le rayon d'une araignee englobe
// ses pattes tendues, bien au dela de son corps : c'est le corps qu'on
// veut voir toucher, pas l'enveloppe.
static float blk_DistancePose(pEntity Ent, vect_t n)
{
	float	r;

	// A la VERTICALE, pas de rapprochement.
	//
	// blk_colle existe parce que le rayon horizontal englobe les pattes
	// tendues, bien au dela du corps : la bete flottait loin du mur.
	// Verticalement, le rayon est la demi hauteur du corps, et le
	// raccourcir enfonce la creature dans le plafond — de 15 % de sa
	// demi hauteur a 0,85, soit assez pour que la resolution de
	// collision la pousse a travers et qu'elle en ressorte par dessus.
	if((float)fabs(n.Y) > 0.5f)
		return Ent->Radius.Y;

	if((float)fabs(n.X) > 0.5f)
		r = Ent->Radius.X;
	else
		r = Ent->Radius.Z;

	return r * blk_colle.value;
}


static float blk_PorteeSonde(pEntity Ent, vect_t n)
{
	float	s = blocksize.value;
	float	r;

	if((float)fabs(n.Y) > 0.5f)
		r = Ent->Radius.Y;
	else if((float)fabs(n.X) > 0.5f)
		r = Ent->Radius.X;
	else
		r = Ent->Radius.Z;

	return r + s * 0.6f;
}

// Y a-t-il un polygone de la map juste sous ce point ?
//
// La map centrale n'est pas cubisee : elle n'a aucune grille a
// interroger, et c'est pour cela que les araignees n'y grimpaient nulle
// part. On sonde donc la geometrie elle-meme, en cherchant une face
// proche dont le plan regarde vers nous.
static hBool blk_SurfacePolygone(vect_t point, vect_t n, float portee)
{
	Face_t	*f;
	float	limite = portee + 6.0f;

	if(PolyList == NULL)
		return false;

	// Plus de sonde polygonale des que la grille remplace le decor.
	//
	// Cette sonde n'existe que pour le hub laisse en polygones. Sur le
	// manoir, les polygones d'origine sont toujours en memoire mais ne
	// sont plus ni dessines ni solides : les araignees s'accrochaient au
	// batiment INVISIBLE d'autrefois — d'ou des pattes plaquees dans le
	// vide, superposees a l'ancienne geometrie — et delaissaient les
	// murs du manoir, qui eux sont des blocs.
	if(blockonly.value != 0.0f || manoir.value != 0.0f)
		return false;

	for(f = PolyList; f; f = f->Next)
	{
		float	d, dx, dy, dz;

		// La face doit nous faire face : une paroi vue de dos ne porte
		// personne.
		if(f->Plan.VecteurNormal.X * n.X
			+ f->Plan.VecteurNormal.Y * n.Y
			+ f->Plan.VecteurNormal.Z * n.Z < 0.5f)
			continue;

		// Rejet rapide sur le premier sommet : sans lui, on parcourrait
		// mille faces par sonde et par araignee.
		dx = f->Vertice[0].X - point.X;
		dy = f->Vertice[0].Y - point.Y;
		dz = f->Vertice[0].Z - point.Z;

		if(dx * dx + dy * dy + dz * dz > 200.0f * 200.0f)
			continue;

		// Distance au PLAN de la face.
		d = (point.X - f->Plan.PointOnPlane.X) * f->Plan.VecteurNormal.X
			+ (point.Y - f->Plan.PointOnPlane.Y) * f->Plan.VecteurNormal.Y
			+ (point.Z - f->Plan.PointOnPlane.Z) * f->Plan.VecteurNormal.Z;

		if(d < -2.0f || d > limite)
			continue;

		// Et dans l'emprise de la face, pas seulement de son plan
		// infini : on se contente du rayon de son premier sommet, ce
		// qui suffit pour des murs de map.
		{
			float	cx = 0.0f, cy = 0.0f, cz = 0.0f;
			float	r2 = 0.0f;
			int	v;

			for(v = 0; v < f->NumberOfVertices; v++)
			{
				cx += f->Vertice[v].X;
				cy += f->Vertice[v].Y;
				cz += f->Vertice[v].Z;
			}
			cx /= (float)f->NumberOfVertices;
			cy /= (float)f->NumberOfVertices;
			cz /= (float)f->NumberOfVertices;

			for(v = 0; v < f->NumberOfVertices; v++)
			{
				float	ex = f->Vertice[v].X - cx;
				float	ey = f->Vertice[v].Y - cy;
				float	ez = f->Vertice[v].Z - cz;
				float	e2 = ex * ex + ey * ey + ez * ez;

				if(e2 > r2)
					r2 = e2;
			}

			dx = point.X - cx; dy = point.Y - cy; dz = point.Z - cz;

			if(dx * dx + dy * dy + dz * dz <= r2)
				return true;
		}
	}

	return false;
}


static hBool blk_SurfacePresente(pEntity Ent, vect_t n)
{
	int	x, y, z;
	vect_t	sous;
	float	p = blk_PorteeSonde(Ent, n);

	sous.X = Ent->ent_anim.Pos.X - n.X * p;
	sous.Y = Ent->ent_anim.Pos.Y - n.Y * p;
	sous.Z = Ent->ent_anim.Pos.Z - n.Z * p;

	// Sans grille de blocs — la map centrale — on interroge les
	// polygones.
	if(blk_ready == false || blk_chunk_count == 0)
		return blk_SurfacePolygone(sous, n, p);

	blk_WorldToBlock(sous, &x, &y, &z);

	return (hBool)(blk_Get(x, y, z) != BLK_AIR);
}

// Oriente le modele pour que sa verticale soit la normale donnee.
// Le dessin applique le cap d'abord, puis Rot.X, puis Rot.Z : les
// inclinaisons sont donc exprimees dans le repere deja tourne. En
// roulant d'un quart de tour sur l'axe avant, le haut du modele part
// vers son cote gauche ; on choisit donc le cap pour que ce cote gauche
// tombe exactement sur la normale.
static void blk_OrienteSurSurface(pEntity Ent, vect_t n)
{
	const double	rad = 180.0 / 3.14159265358979;

	if(n.Y > 0.7f)					// sol
	{
		Ent->ent_anim.Rot.X = 0.0f;
		Ent->ent_anim.Rot.Z = 0.0f;
		return;
	}

	if(n.Y < -0.7f)					// plafond
	{
		Ent->ent_anim.Rot.X = 0.0f;
		Ent->ent_anim.Rot.Z = 180.0f;
		return;
	}

	// Paroi verticale. Apres un roulis de +90 degres, le haut du modele
	// vaut (-cos(cap), 0, sin(cap)). On veut qu'il vaille la normale.
	Ent->ent_anim.Rot.Y = (float)(atan2((double)n.Z, (double)-n.X) * rad);
	Ent->ent_anim.Rot.X = 0.0f;
	Ent->ent_anim.Rot.Z = 90.0f;
}

void blk_MorbakSurface(pEntity Ent)
{
	static const int	dx[4] = { 1, -1, 0, 0 };
	static const int	dz[4] = { 0, 0, 1, -1 };
	pEntity	Joueur;
	vect_t	n;
	int	x, y, z, d;
	float	s;

	if(!Ent || blk_ready == false)
		return;

	s = blocksize.value;
	Joueur = o_FindEntity(PERSO);
	n = Ent->mst_normale;

	// Filet : une araignee passee sous le monde revient chez elle.
	//
	// Grimper suppose de lacher le sol, et une prise manquee la fait
	// tomber sans fin — le releve en donnait cinq a Y = -4096, le fond du
	// monde, dix secondes apres le chargement. Les causes de la chute ont
	// ete corrigees une a une, mais aucune correction ne rendra la
	// collision infaillible : une bete perdue doit pouvoir revenir, plutot
	// que de disparaitre de la partie.
	if(Ent->ent_anim.Pos.Y < -3000.0f)
	{
		int	i, trouve = 0;

		for(i = 0; i < gNb_Respawn; i++)
		{
			if(RespawnTab[i].entity_id != Ent->entity_id)
				continue;
			if(RespawnTab[i].list_id != Ent->ent_anim.id_list)
				continue;

			Ent->ent_anim.Pos = RespawnTab[i].entity_pos;
			trouve = 1;
			break;
		}

		// Sans fiche de reapparition — les araignees lachees dans le
		// hub n'en ont pas — on la remet au dessus du joueur.
		if(!trouve && Joueur)
		{
			Ent->ent_anim.Pos = Joueur->ent_anim.Pos;
			Ent->ent_anim.Pos.Y += s * 6.0f;
		}

		Ent->ent_anim.Pos_Vel.X = 0.0f;
		Ent->ent_anim.Pos_Vel.Y = 0.0f;
		Ent->ent_anim.Pos_Vel.Z = 0.0f;
		Ent->mst_etat = 0;

		return;
	}

	// Trace bornee : sait-on seulement si cette fonction est appelee,
	// et ce que l'araignee a autour d'elle ?
	{
		static float	h = 0.0f;
		static int	dit = 0;

		h += gFrameTime_msec;

		if(h > 1500.0f && dit < 12)
		{
			int	ax, ay, az;

			h = 0.0f; dit++;
			blk_WorldToBlock(Ent->ent_anim.Pos, &ax, &ay, &az);
			fprintf(stderr, "araignee: en (%d,%d,%d) etat %d, "
				"cotes %d%d%d%d, dessous %d, dessus %d\n",
				ax, ay, az, Ent->mst_etat,
				(int)(blk_Get(ax + 1, ay, az) != BLK_AIR),
				(int)(blk_Get(ax - 1, ay, az) != BLK_AIR),
				(int)(blk_Get(ax, ay, az + 1) != BLK_AIR),
				(int)(blk_Get(ax, ay, az - 1) != BLK_AIR),
				(int)(blk_Get(ax, ay - 1, az) != BLK_AIR),
				(int)(blk_Get(ax, ay + 1, az) != BLK_AIR));
		}
	}

	// Etat initial : au sol.
	if(n.X == 0.0f && n.Y == 0.0f && n.Z == 0.0f)
	{
		n.X = 0.0f; n.Y = 1.0f; n.Z = 0.0f;
		Ent->mst_normale = n;
		Ent->mst_etat = MST_LIBRE;
	}

	blk_WorldToBlock(Ent->ent_anim.Pos, &x, &y, &z);

	// --- Deja accrochee ailleurs qu'au sol ---------------------------
	if(Ent->mst_etat != MST_LIBRE)
	{
		vect_t	vers;
		float	l;

		// La paroi s'arrete : elle retombe.
		if(blk_SurfacePresente(Ent, n) == false)
		{
			Ent->mst_etat = MST_LIBRE;
			Ent->mst_normale.X = 0.0f;
			Ent->mst_normale.Y = 1.0f;
			Ent->mst_normale.Z = 0.0f;
			Ent->ent_anim.Rot.X = 0.0f;
			Ent->ent_anim.Rot.Z = 0.0f;
			return;
		}

		// Elle se plaque : on la maintient a un rayon de la paroi, ni
		// dedans ni flottante.
		{
			int	bx, by, bz;
			vect_t	face;

			float	p = blk_PorteeSonde(Ent, n);

			face.X = Ent->ent_anim.Pos.X - n.X * p;
			face.Y = Ent->ent_anim.Pos.Y - n.Y * p;
			face.Z = Ent->ent_anim.Pos.Z - n.Z * p;
			blk_WorldToBlock(face, &bx, &by, &bz);

			// Bord du bloc du cote de l'araignee, plus sa distance de
			// pose — plus courte que son rayon, pour que les pattes
			// touchent.
			{
				float	d = blk_DistancePose(Ent, n);

				if(n.X > 0.5f)  Ent->ent_anim.Pos.X = (float)(bx + 1) * s + d;
				if(n.X < -0.5f) Ent->ent_anim.Pos.X = (float)bx * s - d;
				if(n.Z > 0.5f)  Ent->ent_anim.Pos.Z = (float)(bz + 1) * s + d;
				if(n.Z < -0.5f) Ent->ent_anim.Pos.Z = (float)bz * s - d;
				if(n.Y < -0.5f) Ent->ent_anim.Pos.Y = (float)by * s - d;
			}
		}

		// Elle avance vers le joueur, mais uniquement DANS le plan de
		// la paroi : c'est ce qui fait qu'elle marche dessus au lieu de
		// s'en detacher.
		if(Joueur)
		{
			float	dist3d;

			vers.X = Joueur->ent_anim.Pos.X - Ent->ent_anim.Pos.X;
			vers.Y = Joueur->ent_anim.Pos.Y - Ent->ent_anim.Pos.Y;
			vers.Z = Joueur->ent_anim.Pos.Z - Ent->ent_anim.Pos.Z;

			dist3d = (float)sqrt(vers.X * vers.X + vers.Y * vers.Y
				+ vers.Z * vers.Z);

			// On retire la composante le long de la normale.
			l = vers.X * n.X + vers.Y * n.Y + vers.Z * n.Z;
			vers.X -= n.X * l;
			vers.Y -= n.Y * l;
			vers.Z -= n.Z * l;

			l = (float)sqrt(vers.X * vers.X + vers.Y * vers.Y + vers.Z * vers.Z);

			// Elle voit le joueur : elle lache prise. Une araignee qui
			// crache sa toile depuis un mur, plaquee de travers et
			// flottant en l'air, ne tient pas debout — Julien l'a vu.
			// Elle se laisse donc tomber, se recoit sur ses pattes et
			// avance au sol. La gravite et l'IA d'origine reprennent
			// la main des qu'elle est detachee.
			// Le sursis s'ecoule d'abord.
			if(Ent->mst_timer < 0.0f)
				Ent->mst_timer += gFrameTime_msec;

			if(Ent->mst_timer >= 0.0f
				&& dist3d < s * 14.0f
				&& blk_LineOfSight(Ent->ent_anim.Pos, Joueur->ent_anim.Pos))
			{
				Ent->mst_etat = MST_LIBRE;
				Ent->mst_normale.X = 0.0f;
				Ent->mst_normale.Y = 1.0f;
				Ent->mst_normale.Z = 0.0f;
				Ent->ent_anim.Rot.X = 0.0f;
				Ent->ent_anim.Rot.Z = 0.0f;

				// Elle se decolle franchement de la paroi, sinon elle
				// glisse le long en tombant et s'y recolle.
				Ent->ent_anim.Pos.X += n.X * s * 0.5f;
				Ent->ent_anim.Pos.Z += n.Z * s * 0.5f;

				Ent->mst_timer = 3000.0f;

				{
					static int	dit = 0;

					if(dit < 8)
					{
						dit++;
						fprintf(stderr, "araignee: lache prise en "
							"(%.0f,%.0f,%.0f), normale (%.0f,%.0f,%.0f)\n",
							Ent->ent_anim.Pos.X, Ent->ent_anim.Pos.Y,
							Ent->ent_anim.Pos.Z, n.X, n.Y, n.Z);
					}
				}

				return;
			}
			// Hors de vue, elle vaque a ses affaires : sur une paroi,
			// elle monte vers le plafond ; au plafond, elle marche un
			// moment puis s'immobilise, comme une vraie araignee a
			// l'affut. C'est la « appetence » demandee par Julien, et
			// c'est aussi ce qui les rend inquietantes avant l'attaque.
			else if((float)fabs(n.Y) < 0.5f)
			{
				// Paroi : cap vers le haut.
				vers.X = 0.0f;
				vers.Y = 1.0f;
				vers.Z = 0.0f;
				l = 1.0f;

				// Plafond atteint : elle bascule dessus.
				{
					vect_t	haut2 = Ent->ent_anim.Pos;
					int	tx, ty, tz;

					haut2.Y += Ent->Radius.Y + s * 0.6f;
					blk_WorldToBlock(haut2, &tx, &ty, &tz);

					if(blk_Get(tx, ty, tz) != BLK_AIR)
					{
						Ent->mst_normale.X = 0.0f;
						Ent->mst_normale.Y = -1.0f;
						Ent->mst_normale.Z = 0.0f;
						Ent->mst_etat = MST_POSE;
						Ent->mst_timer = 2000.0f + (float)(rand() % 3000);
						blk_OrienteSurSurface(Ent, Ent->mst_normale);
						return;
					}
				}
			}
			else
			{
				// Plafond : alternance de marche et d'attente.
				Ent->mst_timer -= gFrameTime_msec;

				if(Ent->mst_timer > 0.0f)
				{
					// A l'affut : immobile.
					l = 0.0f;
				}
				else
				{
					// Elle se deplace vers l'aplomb du joueur, ce qui
					// la garde menacante sans la faire descendre.
					if(l < s * 0.5f)
					{
						if(Ent->mst_timer < -4000.0f)
							Ent->mst_timer = 2000.0f + (float)(rand() % 3000);

						vers.X = 1.0f; vers.Y = 0.0f; vers.Z = 0.0f;
						l = 1.0f;
					}
				}
			}

			if(l > 0.01f)
			{
				float	pas = gFrameTime_msec * 0.010f;

				Ent->ent_anim.Pos.X += vers.X / l * pas;
				Ent->ent_anim.Pos.Y += vers.Y / l * pas;
				Ent->ent_anim.Pos.Z += vers.Z / l * pas;
			}
		}

		// Arrivee au sol en descendant la paroi : elle reprend une vie
		// normale, gravite comprise.
		if((float)fabs(n.Y) < 0.5f)
		{
			vect_t	bas = Ent->ent_anim.Pos;
			int	bx3, by3, bz3;

			bas.Y -= Ent->Radius.Y + s * 0.4f;
			blk_WorldToBlock(bas, &bx3, &by3, &bz3);

			if(blk_Get(bx3, by3, bz3) != BLK_AIR)
			{
				Ent->mst_etat = MST_LIBRE;
				Ent->mst_normale.X = 0.0f;
				Ent->mst_normale.Y = 1.0f;
				Ent->mst_normale.Z = 0.0f;
				Ent->ent_anim.Rot.X = 0.0f;
				Ent->ent_anim.Rot.Z = 0.0f;

				// Delai avant de pouvoir se recoller. Sans lui elle
				// retrouve le mur juste a cote en touchant le sol et
				// remonte aussitot : elle ne descendrait jamais
				// vraiment jusqu'a toi.
				Ent->mst_timer = 2500.0f;
				return;
			}
		}

		// La physique ne doit pas la tirer ailleurs.
		Ent->ent_anim.Pos_Vel.X = 0.0f;
		Ent->ent_anim.Pos_Vel.Y = 0.0f;
		Ent->ent_anim.Pos_Vel.Z = 0.0f;

		blk_OrienteSurSurface(Ent, n);
		return;
	}

	// --- Au sol : cherche-t-elle a prendre une paroi ? ---------------
	{
		// Delai apres une redescente : elle reste au sol un moment.
		if(Ent->mst_timer > 0.0f)
		{
			Ent->mst_timer -= gFrameTime_msec;
			blk_OrienteSurSurface(Ent, n);
			return;
		}

		// Une paroi a portee suffit : l'araignee la prend pour sol.
		// Conditionner l'escalade au fait que le joueur soit plus haut
		// etait une erreur — sur la capture de Julien les araignees
		// etaient AU DESSUS de lui, donc la condition etait fausse et
		// aucune ne s'accrochait jamais.
		blk_OrienteSurSurface(Ent, n);

		// On sonde a la distance du corps, pas a une cellule du centre :
		// le centre d'une araignee peut etre a plus d'un bloc de la
		// paroi qu'elle touche. La trace le montrait — toutes les
		// cellules voisines rapportees vides alors qu'elles evoluent
		// bien dans des couloirs.
		for(d = 0; d < 4; d++)
		{
			vect_t	sonde = Ent->ent_anim.Pos;
			int	sx, sy, sz;

			sonde.X += (float)dx[d] * (Ent->Radius.X + s * 0.6f);
			sonde.Z += (float)dz[d] * (Ent->Radius.Z + s * 0.6f);
			blk_WorldToBlock(sonde, &sx, &sy, &sz);

			if(blk_Get(sx, sy, sz) == BLK_AIR)
				continue;

			// Normale : du mur vers l'araignee.
			Ent->mst_normale.X = (float)-dx[d];
			Ent->mst_normale.Y = 0.0f;
			Ent->mst_normale.Z = (float)-dz[d];
			Ent->mst_etat = MST_MONTE;

			// Sursis : pendant deux secondes et demie elle ne lachera
			// pas prise meme si elle voit le joueur. Sans lui, une
			// araignee qui grimpe le mur qu'elle vient de rencontrer
			// se detacherait a l'image suivante et on ne verrait
			// jamais l'escalade.
			Ent->mst_timer = -2500.0f;

			blk_OrienteSurSurface(Ent, Ent->mst_normale);

			{
				static int	dit = 0;

				if(dit < 8)
				{
					dit++;
					fprintf(stderr, "araignee: accrochee, normale "
						"(%.0f,%.0f,%.0f), cap %.0f rotZ %.0f\n",
						Ent->mst_normale.X, Ent->mst_normale.Y,
						Ent->mst_normale.Z, Ent->ent_anim.Rot.Y,
						Ent->ent_anim.Rot.Z);
				}
			}

			return;
		}

		// Pas de paroi mais un plafond au dessus et le vide dessous :
		// elle passe au plafond. Meme remarque, on sonde a la distance
		// du corps.
		{
			vect_t	haut = Ent->ent_anim.Pos;
			vect_t	bas = Ent->ent_anim.Pos;
			int	hx, hy, hz, bx2, by2, bz2;

			haut.Y += Ent->Radius.Y + s * 0.6f;
			bas.Y -= Ent->Radius.Y + s * 0.6f;
			blk_WorldToBlock(haut, &hx, &hy, &hz);
			blk_WorldToBlock(bas, &bx2, &by2, &bz2);

			if(blk_Get(hx, hy, hz) == BLK_AIR
				|| blk_Get(bx2, by2, bz2) != BLK_AIR)
				return;
		}

		{
			Ent->mst_normale.X = 0.0f;
			Ent->mst_normale.Y = -1.0f;
			Ent->mst_normale.Z = 0.0f;
			Ent->mst_etat = MST_POSE;
			blk_OrienteSurSurface(Ent, Ent->mst_normale);
		}
	}
}

// L'araignee est-elle accrochee ailleurs qu'au sol ? Dans ce cas la
// gravite ne doit plus s'appliquer.
hBool blk_MorbakAccrochee(pEntity Ent)
{
	if(!Ent) return false;
	return (hBool)(Ent->mst_etat != MST_LIBRE);
}


/* ---------------------------------------------------------------------
   Meme lumiere pour les portes, les plateformes et le decor mobile.

   Les murs passent par le rendu par blocs et recoivent leurs bandes de
   lumiere ; les portes et les plateformes, elles, restent dessinees par
   le chemin d'origine et gardent un eclairage plat. C'est ce decalage
   que Julien voit, et repeindre les textures une par une ne le comble
   jamais vraiment : une porte qui s'ouvre change d'orientation, et une
   texture peinte ne le sait pas.

   On encadre donc leur rendu par un programme qui reproduit exactement
   l'eclairage des murs. La normale est deduite des derivees de la
   position : le code d'origine ne fournit pas de normales par sommet,
   et les demander l'aurait oblige a changer sa facon de dessiner.
   --------------------------------------------------------------------- */

static const char *blk_cel_vs =
	"varying vec3 v_pos;\n"
	"varying vec2 v_uv;\n"
	"varying vec4 v_col;\n"
	"void main()\n"
	"{\n"
	"	vec4 p = gl_ModelViewMatrix * gl_Vertex;\n"
	"	v_pos = p.xyz;\n"
	"	v_uv = gl_MultiTexCoord0.xy;\n"
	"	v_col = gl_Color;\n"
	"	gl_Position = gl_ProjectionMatrix * p;\n"
	"}\n";

static const char *blk_cel_fs =
	"uniform sampler2D u_tex;\n"
	"uniform float u_time;\n"
	"varying vec3 v_pos;\n"
	"varying vec2 v_uv;\n"
	"varying vec4 v_col;\n"
	"void main()\n"
	"{\n"
	"	vec4 t = texture2D(u_tex, v_uv);\n"
	"\n"
	"	// Normale geometrique, deduite de la surface elle meme.\n"
	"	vec3 n = normalize(cross(dFdx(v_pos), dFdy(v_pos)));\n"
	"	vec3 vdir = normalize(-v_pos);\n"
	"	if(dot(n, vdir) < 0.0) n = -n;\n"
	"\n"
	"	float dist = length(v_pos);\n"
	"	float flicker = 0.93 + 0.07 * sin(u_time * 7.0) * sin(u_time * 3.1);\n"
	"	float atten = 1.0 / (1.0 + dist * dist * 0.0000012);\n"
	"	float diff = max(dot(n, vdir), 0.0);\n"
	"\n"
	"	// Meme quantification que les murs : quatre marches, avec un\n"
	"	// fondu etroit sur chacune pour eviter l'escalier d'aliasing.\n"
	"	float bandes = 4.0;\n"
	"	float e = diff * bandes;\n"
	"	diff = (floor(e) + smoothstep(0.0, 0.35, fract(e))) / bandes;\n"
	"	float ea = atten * bandes;\n"
	"	atten = (floor(ea) + smoothstep(0.0, 0.35, fract(ea))) / bandes;\n"
	"\n"
	"	vec3 hvec = normalize(vdir + vdir);\n"
	"	float spec = pow(max(dot(n, hvec), 0.0), 20.0) * 0.45;\n"
	"\n"
	"	vec3 torch = vec3(0.95, 0.66, 0.38) * (0.20 + 0.90 * diff) * atten * flicker;\n"
	"	vec3 ambient = vec3(1.48, 1.40, 1.52) * (0.74 + 0.26 * max(n.y, 0.0));\n"
	"\n"
	"	float rim = pow(1.0 - max(dot(n, vdir), 0.0), 4.0);\n"
	"\n"
	"	vec3 c = t.rgb * v_col.rgb * (ambient + torch);\n"
	"	c += vec3(1.0, 0.85, 0.65) * spec * atten * flicker;\n"
	"	c += vec3(0.30, 0.38, 0.58) * rim * 0.14;\n"
	"\n"
	"	gl_FragColor = vec4(c, t.a * v_col.a);\n"
	"}\n";

static GLuint	blk_cel_prog = 0;
static int	blk_cel_tente = 0;
static GLint	blk_cel_u_tex = -1, blk_cel_u_time = -1;

// Encadre un rendu du chemin d'origine pour lui donner l'eclairage des
// murs. Renvoie faux si le programme n'a pas pu etre construit : dans
// ce cas l'appelant dessine normalement, sans style mais sans casse.
// Le monde de blocs est-il pret pour la map courante ?

/* ---------------------------------------------------------------------
   Le ciel et l'herbe de la map centrale, par shaders.

   La premiere tentative d'herbe etait fausse a la racine : les brins
   etaient poses a l'altitude des PIEDS DU JOUEUR, faute de grille a
   interroger — le hub n'est pas cubise. Ils sautaient donc avec lui.

   Ici le sol vient de la geometrie de la map elle-meme : on parcourt
   les polygones, on retient ceux qui regardent vers le haut et qui
   portent une texture d'herbe (gazon.tga, Grass2.tga dans mapbonus0),
   et on seme les brins DANS ces triangles. Ils sont donc a leur place
   par construction, et le champ est bati une seule fois dans un VBO
   statique.

   Le reste est du ressort du shader, sur le modele de celui de la lave :
   vent calcule par sommet, degrade le long du brin, occlusion a la base,
   translucidite a contre-jour, et epaississement avec la distance pour
   tuer le scintillement des brins d'un pixel.
   --------------------------------------------------------------------- */

// Etendue du terrain, en blocs. 225 de cote coutait les trois quarts
// des images par seconde pour du relief qu'on ne voit meme pas.
#define MAN_RAYON	76

// Types de blocs propres au manoir, pris sur les textures de la map.
static byte	man_herbe, man_terre, man_pierre, man_pave;
static byte	man_bois, man_tuile, man_fer;

// Un brin = 3 segments : deux quads et une pointe triangulaire.
#define BLK_HERBE_VERTS		15
#define BLK_HERBE_MAX_BRINS	96000

// Creatures lachees dans le pre du hub, pour l'ambiance.
#define BLK_HERBE_CREATURES	8

// Araignees posees contre les parois de l'edifice.
#define BLK_HERBE_ARAIGNEES	5

// 10 flottants par sommet, voir blk_herbe_v.
#define BLK_HERBE_FLOATS	10

typedef struct
{
	float	bx, by, bz;	// pied du brin, en unites monde
	float	t, cote, graine;
	float	dx, dz, haut, larg;

} blkherbe_v;

static GLuint	blk_herbe_prog = 0;
static GLuint	blk_herbe_vbo = 0;
static int	blk_herbe_verts = 0;
static int	blk_herbe_tente = 0;
static Face_t	*blk_herbe_liste = NULL;

static GLuint	blk_ciel_prog = 0;
static GLuint	blk_ciel_vbo = 0;
static int	blk_ciel_tente = 0;


static const char *blk_herbe_vs =
	"#version 120\n"
	"attribute vec3 a_base;\n"
	"attribute vec3 a_forme;\n"		// t, cote, graine
	"attribute vec4 a_brin;\n"		// dirX, dirZ, hauteur, largeur
	"uniform mat4 u_mvp;\n"
	"uniform float u_time;\n"
	"uniform vec3 u_cam;\n"
	"uniform float u_portee;\n"
	"varying float v_t;\n"
	"varying float v_graine;\n"
	"varying float v_fondu;\n"
	"varying float v_plaque;\n"
	"varying vec3 v_normal;\n"
	"varying vec3 v_vue;\n"
	"// Bruit de valeur, deux octaves : sert a decouper le pre en\n"
	"// plaques de teintes differentes. Un pre d'une seule couleur se\n"
	"// lit comme un tapis ; ce sont les zones seches et les coins plus\n"
	"// sombres qui lui donnent son grain.\n"
	"float alea(vec2 p)\n"
	"{\n"
	"	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);\n"
	"}\n"
	"float bruit(vec2 p)\n"
	"{\n"
	"	vec2 i = floor(p);\n"
	"	vec2 f = fract(p);\n"
	"	f = f * f * (3.0 - 2.0 * f);\n"
	"	return mix(mix(alea(i), alea(i + vec2(1.0, 0.0)), f.x),\n"
	"		   mix(alea(i + vec2(0.0, 1.0)), alea(i + vec2(1.0, 1.0)),\n"
	"		       f.x), f.y);\n"
	"}\n"
	"void main()\n"
	"{\n"
	"	float t = a_forme.x;\n"
	"	float cote = a_forme.y;\n"
	"	float graine = a_forme.z;\n"
	"	vec2 dir = a_brin.xy;\n"
	"	float haut = a_brin.z;\n"
	"	float larg = a_brin.w;\n"
	"	vec3 base = a_base;\n"
	"	float dist = distance(base, u_cam);\n"
	"	// Un brin large de deux pixels scintille des qu'il s'eloigne.\n"
	"	// On l'epaissit avec la distance, et le fondu vers la teinte du\n"
	"	// sol remplace l'antialiasing qu'on n'a pas.\n"
	"	larg *= 1.0 + dist * 0.0060;\n"
	"	float fondu = 1.0 - smoothstep(u_portee * 0.55, u_portee, dist);\n"
	"	// Vent : une houle lente traverse le pre, une onde rapide agite\n"
	"	// chaque brin. Le pied reste plante, la pointe balaye : d'ou t*t.\n"
	"	float phase = dot(base.xz, vec2(0.011, 0.014)) + graine * 6.2831;\n"
	"	float rafale = 0.45 + 0.55 * sin(u_time * 0.27\n"
	"		+ dot(base.xz, vec2(0.0015, 0.0019)));\n"
	"	float onde = sin(u_time * 1.9 + phase) * 0.62\n"
	"		+ sin(u_time * 3.7 + phase * 1.7) * 0.22;\n"
	"	float courbe = 0.30 + 0.55 * fract(graine * 7.31);\n"
	"	float flechi = (courbe + onde * rafale * 0.85) * t * t;\n"
	"	vec3 p = base;\n"
	"	p.y += t * haut;\n"
	"	p.xz += dir * flechi * haut * 0.55;\n"
	"	// Largeur effilee vers la pointe, avec un leger renflement au\n"
	"	// tiers : c'est ce profil qui fait lire un brin, pas un ruban.\n"
	"	float e = (1.0 - t) * (1.0 + 0.35 * t) * larg;\n"
	"	vec2 travers = vec2(-dir.y, dir.x);\n"
	"	p.xz += travers * cote * e;\n"
	"	// Normale : perpendiculaire a la largeur et a la tangente, puis\n"
	"	// bombee en travers pour que le brin ne s'aplatisse pas.\n"
	"	vec3 tang = normalize(vec3(dir.x * flechi * 1.6, 1.0,\n"
	"				  dir.y * flechi * 1.6));\n"
	"	vec3 lat = vec3(travers.x, 0.0, travers.y);\n"
	"	vec3 n = normalize(cross(lat, tang));\n"
	"	n = normalize(n + lat * cote * 0.55);\n"
	"	v_t = t;\n"
	"	v_graine = graine;\n"
	"	v_fondu = fondu;\n"
	"	// Deux echelles : de larges zones, et des taches plus serrees\n"
	"	// a l'interieur.\n"
	"	v_plaque = bruit(base.xz * 0.0045) * 0.68\n"
	"		+ bruit(base.xz * 0.019) * 0.32;\n"
	"	v_normal = n;\n"
	"	v_vue = u_cam - p;\n"
	"	// Hors de portee le brin se retracte dans le sol.\n"
	"	if(fondu <= 0.0)\n"
	"		p = base;\n"
	"	gl_Position = u_mvp * vec4(p, 1.0);\n"
	"}\n";

static const char *blk_herbe_fs =
	"#version 120\n"
	"uniform vec3 u_lum;\n"
	"uniform vec3 u_sol;\n"
	"uniform float u_nuit;\n"
	"varying float v_t;\n"
	"varying float v_graine;\n"
	"varying float v_fondu;\n"
	"varying float v_plaque;\n"
	"varying vec3 v_normal;\n"
	"varying vec3 v_vue;\n"
	"void main()\n"
	"{\n"
	"	vec3 n = normalize(v_normal);\n"
	"	vec3 v = normalize(v_vue);\n"
	"	// Teinte propre au brin : sans variation, un pre entier vire au\n"
	"	// tapis de billard.\n"
	"	float g = fract(v_graine * 13.17);\n"
	"	// Quatre teintes echelonnees le long de la plaque : vert sombre\n"
	"	// et un peu bleute a l'ombre, vert franc, olive, puis paille la\n"
	"	// ou l'herbe a seche. Le brin tire ensuite sa propre nuance\n"
	"	// autour de celle de sa plaque, pour qu'aucune zone ne soit\n"
	"	// unie non plus.\n"
	"	float q = clamp(v_plaque, 0.0, 1.0);\n"
	"	vec3 t0 = vec3(0.16, 0.34, 0.19);\n"
	"	vec3 t1 = vec3(0.28, 0.50, 0.15);\n"
	"	vec3 t2 = vec3(0.46, 0.52, 0.14);\n"
	"	vec3 t3 = vec3(0.60, 0.55, 0.22);\n"
	"	vec3 teinte = mix(mix(t0, t1, smoothstep(0.00, 0.42, q)),\n"
	"			  mix(t2, t3, smoothstep(0.62, 1.00, q)),\n"
	"			  smoothstep(0.38, 0.72, q));\n"
	"	teinte *= 0.84 + 0.32 * g;\n"
	"	teinte.g *= 0.94 + 0.12 * fract(v_graine * 5.71);\n"
	"	// L'espece du brin — la meme que celle dont le CPU a tire sa\n"
	"	// taille — decale encore la teinte : le gazon ras est plus\n"
	"	// sombre, le roseau tire au bleu, la tige seche a la paille.\n"
	"	float esp = floor(v_graine * 5.0);\n"
	"	if(esp < 0.5)\n"
	"		teinte *= vec3(0.72, 0.86, 0.66);\n"
	"	else if(esp < 2.5 && esp > 1.5)\n"
	"		teinte *= vec3(0.70, 0.95, 0.92);\n"
	"	else if(esp > 2.5 && esp < 3.5)\n"
	"		teinte *= vec3(1.10, 1.04, 0.72);\n"
	"	else if(esp > 3.5)\n"
	"		teinte *= vec3(1.25, 1.06, 0.60);\n"
	"	vec3 racine = teinte * vec3(0.26, 0.30, 0.34);\n"
	"	vec3 pointe = teinte;\n"
	"	// Le vert monte vers la pointe, la base reste dans l'ombre du\n"
	"	// couvert : c'est cette occlusion qui donne l'epaisseur au pre.\n"
	"	vec3 col = mix(racine, pointe, pow(v_t, 0.75));\n"
	"	col *= 0.35 + 0.65 * pow(v_t, 0.6);\n"
	"	// Diffus adouci : une herbe fine ne s'eteint jamais net.\n"
	"	float diff = clamp(dot(n, u_lum) * 0.5 + 0.5, 0.0, 1.0);\n"
	"	diff = 0.30 + 0.70 * diff;\n"
	"	// Translucidite : la lumiere traverse le brin par l'arriere.\n"
	"	// C'est ce terme qui fait toute la difference a contre-jour.\n"
	"	float trans = pow(clamp(dot(v, -u_lum), 0.0, 1.0), 3.0);\n"
	"	vec3 jour = vec3(1.15, 0.72, 0.26) * trans * (0.20 + 0.80 * v_t);\n"
	"	// Reflet satine sur le flanc.\n"
	"	vec3 demi = normalize(u_lum + v);\n"
	"	float spec = pow(clamp(abs(dot(n, demi)), 0.0, 1.0), 26.0);\n"
	"	vec3 lumiere = vec3(1.20, 0.72, 0.42);\n"
	"	vec3 ambiant = vec3(0.24, 0.22, 0.28);\n"
	"	col = col * (ambiant + lumiere * diff)\n"
	"		+ jour * col * 1.4\n"
	"		+ lumiere * spec * 0.30 * v_t;\n"
	"	// Fondu lointain vers la teinte du sol : le pre se ferme au lieu\n"
	"	// de s'effilocher en points scintillants.\n"
	"	col = mix(u_sol, col, clamp(v_fondu, 0.0, 1.0));\n"
	"	// La nuit : on assombrit, et on refroidit. Baisser seulement\n"
	"	// la luminosite donnerait un vert sale ; c'est le glissement\n"
	"	// vers le bleu qui fait lire l'obscurite.\n"
	"	col = mix(col, col * vec3(0.16, 0.21, 0.34), u_nuit);\n"
	"	gl_FragColor = vec4(col, 1.0);\n"
	"}\n";


// Le spectre du fantome, en GLSL.
//
// Les creatures sont soumises par le chemin fixed function, ce qui
// semblait interdire un shader. Mais en GLSL 1.20 sur un contexte de
// compatibilite, gl_Vertex et les matrices integrees restent accessibles
// depuis un programme : il suffit donc de le lier autour du dessin, sans
// toucher a la soumission des sommets.
//
// La normale ne fait pas partie de ce que le moteur envoie. On la
// reconstruit dans le fragment par les derivees de la position en espace
// oeil — ce qui donne la normale de FACETTE, exacte ici puisque le
// modele est facette de toute facon.
static const char *blk_spectre_vs =
	"#version 120\n"
	"varying vec3 v_oeil;\n"
	"varying vec3 v_obj;\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	v_uv = gl_MultiTexCoord0.xy;\n"
	"	vec4 e = gl_ModelViewMatrix * gl_Vertex;\n"
	"	v_oeil = e.xyz;\n"
	"	v_obj = gl_Vertex.xyz;\n"
	"	gl_Position = gl_ProjectionMatrix * e;\n"
	"}\n";

static const char *blk_spectre_fs =
	"#version 120\n"
	"uniform float u_time;\n"
	"uniform float u_oeil;\n"
	"uniform float u_att;\n"
	"uniform float u_voile;\n"
	"varying vec3 v_oeil;\n"
	"varying vec3 v_obj;\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	vec3 n = normalize(cross(dFdx(v_oeil), dFdy(v_oeil)));\n"
	"	vec3 v = normalize(-v_oeil);\n"
	"	// Fresnel : un spectre est presque invisible de face et vif\n"
	"	// sur ses bords. C'est ce contraste qui le fait lire comme\n"
	"	// une presence et non comme un objet vert.\n"
	"	float f = pow(1.0 - abs(dot(n, v)), 2.4);\n"
	"	// Deux ondes lentes remontent le corps : l'ectoplasme coule.\n"
	"	float o1 = 0.5 + 0.5 * sin(v_obj.y * 0.34 - u_time * 2.3);\n"
	"	float o2 = 0.5 + 0.5 * sin(v_obj.y * 0.11 + u_time * 0.8);\n"
	"	// Filaments verticaux, pour que la matiere ne soit pas lisse.\n"
	"	float fil = 0.5 + 0.5 * sin(atan(v_obj.z, v_obj.x) * 7.0\n"
	"		+ v_obj.y * 0.2 - u_time * 1.1);\n"
	"	float corps = 0.045 + 0.075 * o1 * o2 + 0.03 * fil;\n"
	"	float bord = f * (0.80 + 0.20 * sin(u_time * 3.1));\n"
	"	vec3 vert = vec3(0.10, 1.00, 0.28);\n"
	"	vec3 clair = vec3(0.62, 1.00, 0.78);\n"
	"	vec3 col = mix(vert, clair, bord);\n"
	"	// Le visage, sans geometrie : yeux et bouche.\n"\
	"	//\n"\
	"	// Le shader connait la position en espace modele, donc on y\n"\
	"	// dessine directement. Le rendu est CARTOON : des paliers\n"\
	"	// francs plutot qu'un degrade, un cerne noir autour de chaque\n"\
	"	// forme, et un point de lumiere fixe dans l'oeil. C'est le\n"\
	"	// cerne qui fait le dessin anime — sans lui, une tache claire\n"\
	"	// sur une tache sombre ne se lit pas.\n"\
	"	//\n"\
	"	// Pas de test sur le SENS de la face : le fantome est dessine\n"\
	"	// sans elimination des faces arriere et sans ecriture de\n"\
	"	// profondeur, donc son visage se voit aussi de dos, au travers\n"\
	"	// — ce qu'on veut quand il est efface et qu'il ne reste que le\n"\
	"	// regard.\n"\
	"	float orbite = 0.0;\n"\
	"	float pupille = 0.0;\n"\
	"	float cerne = 0.0;\n"\
	"	float lisere = 0.0;\n"\
	"	if(v_obj.z > 0.0)\n"\
	"	{\n"\
	"		// UNE seule face, a l'avant.\n"\
	"		//\n"\
	"		// Je prenais la valeur absolue de z pour la rendre visible\n"\
	"		// de dos : cela la dessinait aussi DERRIERE, donc quatre\n"\
	"		// yeux. Inutile — le fantome est rendu sans elimination\n"\
	"		// des faces arriere et sans ecriture de profondeur, donc\n"\
	"		// le visage de devant se voit deja au travers.\n"\
	"		vec3 g = vec3(-3.6, u_oeil, 0.0);\n"\
	"		vec3 d = vec3( 3.6, u_oeil, 0.0);\n"\
	"		vec2 q2 = v_obj.xy;\n"\
	"		float m = min(length(q2 - g.xy), length(q2 - d.xy));\n"\
	"		// Paliers francs : blanc de l'oeil, cerne, puis rien.\n"\
	"		orbite = 1.0 - step(2.6, m);\n"\
	"		cerne = orbite * step(2.0, m);\n"\
	"		pupille = 1.0 - step(1.1, m);\n"\
	"		// Le reflet, decale en haut a gauche : c'est ce point\n"\
	"		// unique qui rend le regard vivant plutot que fixe.\n"\
	"		float eclat = 1.0 - step(0.5,\n"\
	"			min(length(q2 - g.xy - vec2(-0.6, 0.6)),\n"\
	"			    length(q2 - d.xy - vec2(-0.6, 0.6))));\n"\
	"		// La bouche : un large ovale sous les yeux. Elle ne\n"\
	"		// dependait que de z et n'apparaissait presque jamais ;\n"\
	"		// elle se place maintenant en x et y, comme les yeux.\n"\
	"		// La bouche s'ouvre et se referme.\n"\
	"		//\n"\
	"		// Seule la demi hauteur respire ; la largeur reste fixe.\n"\
	"		// Faire varier les deux donnerait un ballon qui gonfle,\n"\
	"		// pas une machoire. Et le bas descend plus que le haut ne\n"\
	"		// monte : c'est la machoire qui s'abaisse.\n"\
	"		float ouv = 0.5 + 0.5 * sin(u_time * 2.2);\n"\
	"		ouv = ouv * ouv;\n"\
	"		float hb = 2.2 + 4.4 * ouv;\n"\
	"		float cy = u_oeil - 6.6 - 2.0 * ouv;\n"\
	"		vec2 b = (q2 - vec2(0.0, cy)) / vec2(6.8, hb);\n"\
	"		float mb = length(b);\n"\
	"		float bouche = 1.0 - step(1.0, mb);\n"\
	"		// Un contour EPAIS, comme autour des yeux, plus un\n"\
	"		// lisere clair juste au dehors. Le trait sombre seul se\n"\
	"		// confondait avec l'ombre du corps ; c'est le contraste\n"\
	"		// sombre-puis-clair qui detache la bouche.\n"\
	"		float cerne_b = bouche * step(0.68, mb);\n"\
	"		float halo_b = (1.0 - step(1.16, mb)) * step(1.0, mb);\n"\
	"		// La langue n'est plus dessinee ici : elle est modelee\n"\
	"		// en 3D, avec son propre os et sa propre animation. Un\n"\
	"		// ovale peint restait plat et ne pouvait pas sortir de\n"\
	"		// la bouche.\n"	"		orbite = max(orbite, bouche);\n"\
	"		cerne = max(cerne, cerne_b);\n"\
	"		lisere = max(lisere, halo_b);\n"\
	"		pupille = max(pupille * 0.35, eclat);\n"\
	"	}\n"	"	// La langue, en ROSE.\n"\
	"	//\n"\
	"	// Elle est modelee en 3D et bouge avec son os : on ne peut\n"\
	"	// donc pas la reperer a une position fixe. Mais elle est la\n"\
	"	// seule matiere qui depasse en avant du corps, au niveau de\n"\
	"	// la bouche — ce critere suffit, et il suit l'animation.\n"\
	"	// Deux zones marquees a l'UV par le maillage.\n"\
	"	//\n"\
	"	// Les reperer par leur position attrapait aussi la surface du\n"\
	"	// visage ; un UV, lui, appartient au sommet et ne bouge pas\n"\
	"	// avec les os.\n"\
	"	//   0.985 : l'interieur de la bouche, VRAIMENT creuse dans le\n"\
	"	//           maillage — il se voit donc de profil.\n"\
	"	//   0.935 : le feston du bas de la jupe.\n"\
	"	float cavite = step(0.97, v_uv.x);\n"\
	"	float ourlet = step(0.92, v_uv.x) * (1.0 - step(0.97, v_uv.x));\n"\
	"	// L'interieur de l'oeil et de la bouche : un vide sombre, le\n"\
	"	// cerne plus noir encore, et l'eclat en plein blanc.\n"\
	"	col = mix(col, vec3(0.04, 0.16, 0.07), orbite * 0.95);\n"\
	"	col = mix(col, vec3(0.00, 0.02, 0.01), cerne);\n"\
	"	// Le lisere clair, pose PAR DESSUS le cerne : c'est lui qui\n"\
	"	// decoupe la bouche sur le corps.\n"\
	"	col = mix(col, vec3(0.75, 1.00, 0.82), lisere * 0.9);\n"\
	"	col += vec3(0.85, 1.00, 0.90) * pupille * 3.2;\n"\
	"	// Le rose, pose EN DERNIER : il doit couvrir le vert du corps\n"\
	"	// comme le noir de la bouche.\n"\
	"	// Le fond de la bouche : sombre, et son pourtour souligne.\n"\
	"	col = mix(col, vec3(0.05, 0.02, 0.03), cavite * 0.92);\n"\
	"	// L'ourlet du bas : un contour clair qui detache la jupe du\n"\
	"	// decor. Sans lui, les festons se perdent sur un fond sombre.\n"\
	"	col = mix(col, vec3(0.62, 1.00, 0.72), ourlet * 0.85);\n"
	"	// L'attaque : des halos se propagent sur le corps.\n"\
	"	//\n"\
	"	// L'embrasement precedent ne faisait qu'eclaircir la creature\n"\
	"	// — on le confondait avec un changement de lumiere. Ici des\n"\
	"	// ANNEAUX partent du visage et se propagent vers le bas et\n"\
	"	// vers les bords, comme une onde de choc a la surface. Un\n"\
	"	// motif qui SE DEPLACE se lit toujours mieux qu'une variation\n"\
	"	// d'intensite.\n"\
	"	//\n"\
	"	// Ils naissent au visage, la ou part le coup, et leur teinte\n"\
	"	// vire du vert au blanc puis a l'orange : trois couleurs sur\n"\
	"	// une seule onde, ce qui donne l'impression de chaleur.\n"\
	"	if(u_att > 0.001)\n"\
	"	{\n"\
	"		float souffle = u_att * u_att;\n"\
	"		// Distance au visage, en espace modele.\n"\
	"		float dv = length(v_obj - vec3(0.0, u_oeil, 4.0));\n"\
	"		// Trois anneaux qui s'ecartent, de plus en plus fins.\n"\
	"		float onde = 0.0;\n"\
	"		int i;\n"\
	"		for(i = 0; i < 3; i++)\n"\
	"		{\n"\
	"			float ph = float(i) * 0.33;\n"\
	"			float r = fract(u_att * 1.6 + ph) * 34.0;\n"\
	"			float e = 2.6 - float(i) * 0.5;\n"\
	"			onde += (1.0 - smoothstep(0.0, e, abs(dv - r)))\n"\
	"				* (1.0 - fract(u_att * 1.6 + ph));\n"\
	"		}\n"\
	"		onde = clamp(onde, 0.0, 1.0) * souffle;\n"\
	"		// La couleur suit l'age de l'onde : blanche au coeur,\n"\
	"		// orange sur sa retombee.\n"\
	"		vec3 chaud = mix(vec3(1.00, 1.00, 0.92),\n"\
	"				 vec3(1.00, 0.42, 0.08), 1.0 - souffle);\n"\
	"		corps += onde * 1.5;\n"\
	"		bord *= 1.0 + souffle * 1.4;\n"\
	"		col = mix(col, chaud, onde);\n"\
	"		// Le regard s'embrase aussi, sinon la tete reste terne au\n"\
	"		// milieu de l'onde.\n"\
	"		col += vec3(1.00, 0.55, 0.14) * pupille * souffle * 2.4;\n"\
	"	}\n"	"	// L'effacement : le corps s'en va, le regard reste.\n"
	"	//\n"
	"	// C'est de ne PAS tout faire disparaitre qui rend la chose\n"
	"	// inquietante — deux yeux suspendus dans le vide en disent\n"
	"	// plus qu'une absence.\n"
	"	// Un facteur qui tend vers zero ne suffit pas : le lisere de\n"
	"	// Fresnel est vif, et il en restait un contour fantomatique\n"
	"	// bien lisible. On coupe donc NET des que l'effacement est\n"
	"	// engage, et la pupille redouble pour rester seule au monde.\n"
	"	float reste = 1.0 - smoothstep(0.0, 0.55, u_voile);\n"
	"	// La langue reste visible quand le corps s'efface : c'est une\n"\
	"	// matiere, pas un reflet.\n"\
	"	// La bouche creusee et l'ourlet restent visibles quand le\n"\
	"	// corps s'efface : ce sont des formes, pas des reflets.\n"\
	"	corps = max(corps * reste, ourlet * 0.7);\n"\
	"	bord *= reste;\n"\
	"	// Efface, il ne reste QUE le visage — et il brille plus fort.\n"\
	"	pupille *= 1.0 + u_voile * 2.4;\n"\
	"	orbite *= 1.0 + u_voile * 1.2;\n"\
	"	cerne *= 1.0 - u_voile * 0.85;\n"\
	"	lisere *= 1.0 + u_voile * 1.6;\n"\

	"	// Melange additif : l'alpha ne fait que doser l'apport.\n"
	"	float a = clamp(corps + bord + pupille * 0.9\n"\
	"		+ orbite * u_voile * 0.55 + lisere * 0.8\n"\
	"		, 0.0, 1.0);\n"
	"	gl_FragColor = vec4(col * (corps + bord * 1.35 + pupille * 1.8\n"\
	"			+ orbite * u_voile * 0.5 + lisere * 1.4\n"\
	"			),\n"
	"			    a);\n"
	"}\n";

static GLuint	blk_spectre_prog = 0;
static int	blk_spectre_tente = 0;


// Lie ou delie le programme du spectre. Rend faux s'il n'a pas pu etre
// bati : l'appelant retombe alors sur le rendu ordinaire.
hBool blk_SpectreBind(hBool actif)
{
	if(gfx_caps.ready == false)
		return false;

	if(actif == false)
	{
		if(blk_spectre_prog)
			GFX_UseProgram(0);
		return true;
	}

	if(blk_spectre_tente == 0)
	{
		blk_spectre_tente = 1;
		blk_spectre_prog = gfx_BuildProgram(blk_spectre_vs, blk_spectre_fs);
	}

	if(blk_spectre_prog == 0)
		return false;

	GFX_UseProgram(blk_spectre_prog);
	GFX_Uniform1f(GFX_GetUniformLocation(blk_spectre_prog, "u_time"),
		(float)disp_GetClock() * 0.001f);

	// Hauteur des orbites, en espace modele.
	//
	// L'exporteur RECENTRE le modele sur sa boite avant d'ecrire : les
	// yeux, dessines a 25 dans le generateur, se retrouvent plus bas
	// dans le fichier. La valeur est donc reglable en jeu plutot que
	// devinee — « spectreoeil 16 » suffit a les remonter.
	GFX_Uniform1f(GFX_GetUniformLocation(blk_spectre_prog, "u_oeil"),
		spectreoeil.value);

	GFX_Uniform1f(GFX_GetUniformLocation(blk_spectre_prog, "u_att"),
		msk_spectre_attaque);

	GFX_Uniform1f(GFX_GetUniformLocation(blk_spectre_prog, "u_voile"),
		msk_spectre_voile);

	return true;
}


// Les lettres de HALLOWEEN, en GLSL.
//
// Elles etaient rendues par la reflexion d'environnement fixed function :
// un chrome gris, le meme sous tous les ciels, qui ne les distinguait pas
// d'un objet quelconque. Ce sont pourtant les neuf objectifs du jeu — il
// faut les reperer de loin et avoir envie d'aller les chercher.
//
// Meme principe que le spectre du fantome : le programme est lie autour
// du dessin, la soumission des sommets ne change pas, et la normale est
// reconstruite dans le fragment par les derivees de la position en espace
// oeil.
static const char *blk_lettre_vs =
	"#version 120\n"
	"varying vec3 v_oeil;\n"
	"varying vec3 v_obj;\n"
	"void main()\n"
	"{\n"
	"	vec4 e = gl_ModelViewMatrix * gl_Vertex;\n"
	"	v_oeil = e.xyz;\n"
	"	v_obj = gl_Vertex.xyz;\n"
	"	gl_Position = gl_ProjectionMatrix * e;\n"
	"}\n";

static const char *blk_lettre_fs =
	"#version 120\n"
	"uniform float u_time;\n"
	"uniform float u_nuit;\n"
	"varying vec3 v_oeil;\n"
	"varying vec3 v_obj;\n"
	"void main()\n"
	"{\n"
	"	vec3 n = normalize(cross(dFdx(v_oeil), dFdy(v_oeil)));\n"
	"	vec3 v = normalize(-v_oeil);\n"
	"	// Fresnel : presque rien de face, vif sur les aretes. C'est lui\n"
	"	// qui donne le volume — la lettre n'a aucun eclairage — ET\n"
	"	// l'opacite, si bien qu'on voit a travers sans la perdre.\n"
	"	float f = pow(1.0 - abs(dot(n, v)), 2.4);\n"
	"	// Deux ondes remontent la lettre a des vitesses differentes :\n"
	"	// une seule se lirait comme une bande qui defile.\n"
	"	float o1 = 0.5 + 0.5 * sin(v_obj.y * 0.34 - u_time * 2.3);\n"
	"	float o2 = 0.5 + 0.5 * sin(v_obj.y * 0.11 + u_time * 0.8);\n"
	"	float coule = o1 * 0.45 + o2 * 0.55;\n"
	"	// Filaments, pour que la matiere ne soit pas lisse.\n"
	"	float fil = 0.5 + 0.5 * sin(v_obj.x * 0.9 + v_obj.z * 0.7\n"
	"			+ u_time * 1.1);\n"
	"	fil = pow(fil, 3.0);\n"
	"	vec3 vif = vec3(0.16, 1.00, 0.42);\n"
	"	vec3 pale = vec3(0.62, 1.00, 0.78);\n"
	"	vec3 col = vif * (0.30 + 0.55 * coule);\n"
	"	col += pale * fil * 0.35;\n"
	"	col += pale * f * 1.7;\n"
	"	// Battement lent, comme une respiration.\n"
	"	col *= 0.86 + 0.14 * sin(u_time * 2.0);\n"
	"	// La nuit, on pousse un peu : ce sont les objectifs du jeu, ils\n"
	"	// doivent rester reperables quand le manoir s'eteint.\n"
	"	col *= 1.0 + 0.45 * u_nuit;\n"
	"	float a = 0.20 + 0.62 * f + 0.16 * coule;\n"
	"	gl_FragColor = vec4(col, clamp(a, 0.0, 1.0));\n"
	"}\n";

static GLuint	blk_lettre_prog = 0;
static int	blk_lettre_tente = 0;


hBool blk_LettreBind(hBool actif)
{
	if(gfx_caps.ready == false)
		return false;

	if(actif == false)
	{
		if(blk_lettre_prog)
			GFX_UseProgram(0);
		return true;
	}

	if(blk_lettre_tente == 0)
	{
		blk_lettre_tente = 1;
		blk_lettre_prog = gfx_BuildProgram(blk_lettre_vs, blk_lettre_fs);
	}

	if(blk_lettre_prog == 0)
		return false;

	GFX_UseProgram(blk_lettre_prog);
	GFX_Uniform1f(GFX_GetUniformLocation(blk_lettre_prog, "u_time"),
		(float)disp_GetClock() * 0.001f);
	GFX_Uniform1f(GFX_GetUniformLocation(blk_lettre_prog, "u_nuit"),
		blk_nuit);

	return true;
}


// Brume au sol.
//
// Des nappes horizontales empilees juste au dessus du terrain, dont la
// matiere est entierement calculee dans le fragment : deux octaves de
// bruit qui derivent a des vitesses differentes, ce qui evite le motif
// qui se repete quand une seule couche glisse.
//
// Trois nappes plutot qu'une : c'est leur superposition, vue de biais,
// qui donne l'epaisseur. Une seule couche se lit toujours comme une
// decalcomanie posee sur le sol.
//
// La transparence tombe vers les bords de chaque nappe et augmente avec
// la distance : la brume doit noyer l'horizon sans masquer ce qui est
// sous notre nez.
static const char *blk_brume_vs =
	"#version 120\n"
	"varying vec3 v_monde;\n"
	"varying vec3 v_oeil;\n"
	"void main()\n"
	"{\n"
	"	v_monde = gl_Vertex.xyz;\n"
	"	vec4 e = gl_ModelViewMatrix * gl_Vertex;\n"
	"	v_oeil = e.xyz;\n"
	"	gl_Position = gl_ProjectionMatrix * e;\n"
	"}\n";

static const char *blk_brume_fs =
	"#version 120\n"
	"uniform float u_time;\n"
	"uniform float u_nuit;\n"
	"uniform float u_couche;\n"
	"float alea(vec2 p)\n"
	"{\n"
	"	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);\n"
	"}\n"
	"float bruit(vec2 p)\n"
	"{\n"
	"	vec2 i = floor(p);\n"
	"	vec2 f = fract(p);\n"
	"	f = f * f * (3.0 - 2.0 * f);\n"
	"	return mix(mix(alea(i), alea(i + vec2(1.0, 0.0)), f.x),\n"
	"		   mix(alea(i + vec2(0.0, 1.0)),\n"
	"		       alea(i + vec2(1.0, 1.0)), f.x), f.y);\n"
	"}\n"
	"float fbm(vec2 p)\n"
	"{\n"
	"	float v = 0.0, a = 0.5;\n"
	"	int i;\n"
	"	for(i = 0; i < 4; i++)\n"
	"	{\n"
	"		v += a * bruit(p);\n"
	"		p *= 2.03;\n"
	"		a *= 0.5;\n"
	"	}\n"
	"	return v;\n"
	"}\n"
	"varying vec3 v_monde;\n"
	"varying vec3 v_oeil;\n"
	"void main()\n"
	"{\n"
	"	vec2 p = v_monde.xz * 0.0045;\n"
	"	float t = u_time * 0.035 + u_couche * 3.7;\n"
	"	// Deux derives de vitesses et de directions differentes : une\n"
	"	// seule donnerait un tapis qui glisse.\n"
	"	float n1 = fbm(p + vec2(t, t * 0.42));\n"
	"	float n2 = fbm(p * 1.9 + vec2(-t * 0.63, t * 0.21));\n"
	"	float d = n1 * 0.68 + n2 * 0.32;\n"
	"	// Le seuil creuse des trouees : une brume pleine cache tout,\n"
	"	// une brume trouee laisse deviner ce qu'il y a derriere.\n"
	"	float m = smoothstep(0.30, 0.74, d);\n"
	"	// Epaisseur TRAVERSEE, et non densite de surface.\n"
	"	//\n"
	"	// Une nappe plate vue de dessus ne fait qu'un voile ; vue de\n"
	"	// biais on en traverse une grande longueur, et c'est cette\n"
	"	// longueur qui doit epaissir la brume. On la deduit de\n"
	"	// l'inclinaison du rayon : c'est le terme qui donne le rendu\n"
	"	// volumetrique, sans avoir a marcher le long du rayon.\n"
	"	vec3 vue = normalize(v_oeil);\n"
	"	float rasant = 1.0 / max(abs(vue.y), 0.10);\n"
	"	rasant = min(rasant, 7.0);\n"
	"	// Elle s'epaissit aussi avec la distance.\n"
	"	float dist = length(v_oeil);\n"
	"	float loin = smoothstep(80.0, 1500.0, dist);\n"
	"	float a = m * (0.10 + 0.30 * loin) * rasant * 0.55\n"
	"		* (1.0 - u_couche * 0.10);\n"
	"	// Les volutes les plus denses s'eclairent : une brume epaisse\n"
	"	// renvoie la lumiere au lieu de s'assombrir.\n"
	"	float coeur = smoothstep(0.55, 0.95, d);\n"
	"	// Violette la nuit, blanche autrement.\n"
	"	vec3 jour = vec3(0.94, 0.93, 0.90);\n"
	"	vec3 nuit = vec3(0.46, 0.26, 0.72);\n"
	"	vec3 col = mix(jour, nuit, u_nuit);\n"
	"	col += mix(vec3(0.06), vec3(0.30, 0.14, 0.42), u_nuit) * coeur;\n"
	"	gl_FragColor = vec4(col, clamp(a, 0.0, 1.0));\n"
	"}\n";

static GLuint	blk_brume_prog = 0;
static int	blk_brume_tente = 0;


// Trois nappes de brume au dessus du terrain.
void blk_DrawBrume()
{
	float	s = blocksize.value;
	float	etendue = 96.0f * s;
	int	sol, k;

	if(brume.value == 0.0f || manoir.value == 0.0f)
		return;

	if(gfx_caps.ready == false || blk_ready == false)
		return;

	if(blk_brume_tente == 0)
	{
		blk_brume_tente = 1;
		blk_brume_prog = gfx_BuildProgram(blk_brume_vs, blk_brume_fs);
	}

	if(blk_brume_prog == 0)
		return;

	sol = (int)(-330.0f / s);

	GFX_UseProgram(blk_brume_prog);
	GFX_Uniform1f(GFX_GetUniformLocation(blk_brume_prog, "u_time"),
		(float)disp_GetClock() * 0.001f);
	GFX_Uniform1f(GFX_GetUniformLocation(blk_brume_prog, "u_nuit"), blk_nuit);

	glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_LIGHTING);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);

	// Profondeur testee mais NON ecrite : les nappes ne doivent pas
	// s'occulter entre elles, ni cacher ce qui sera dessine apres.
	glDepthMask(GL_FALSE);

	// Six nappes au lieu de trois, et plus rapprochees : c'est le
	// nombre de couches traversees qui fait le volume, pas l'opacite de
	// chacune.
	for(k = 0; k < 6; k++)
	{
		float	y = (float)(sol + 1) * s + (float)k * s * 0.85f;

		GFX_Uniform1f(GFX_GetUniformLocation(blk_brume_prog, "u_couche"),
			(float)k);

		glBegin(GL_QUADS);
		glVertex3f(-etendue, y, -etendue);
		glVertex3f( etendue, y, -etendue);
		glVertex3f( etendue, y,  etendue);
		glVertex3f(-etendue, y,  etendue);
		glEnd();
	}

	glDepthMask(GL_TRUE);
	glPopAttrib();

	GFX_UseProgram(0);
}


static int man_Relief(int x, int z);


// Les projecteurs au pied du manoir.
//
// Des cones de lumiere qui montent du sol et lechent la facade, comme
// devant un batiment mis en valeur la nuit. Le nerf de l'effet n'est pas
// le cone lui meme mais son DEGRADE : vif au sol, eteint en hauteur.
// Un cone d'intensite constante ferait un cornet de papier.
//
// Melange additif et profondeur non ecrite : le faisceau s'ajoute a ce
// qu'il eclaire au lieu de le masquer, et les cones se traversent.
//
// Ils ne s'allument que la nuit, ce qui leur donne un role : de jour ils
// ne feraient que delaver la facade.
static const char *blk_projo_vs =
	"#version 120\n"
	"varying float v_h;\n"
	"void main()\n"
	"{\n"
	"	v_h = gl_MultiTexCoord0.y;\n"
	"	gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
	"}\n";

static const char *blk_projo_fs =
	"#version 120\n"
	"uniform vec3 u_col;\n"
	"uniform float u_force;\n"
	"uniform float u_time;\n"
	"varying float v_h;\n"
	"void main()\n"
	"{\n"
	"	// Le degrade : le faisceau se perd en montant.\n"
	"	float f = pow(1.0 - clamp(v_h, 0.0, 1.0), 2.1);\n"
	"	// Un souffle lent, pour que la lumiere ne soit pas figee.\n"
	"	float b = 0.88 + 0.12 * sin(u_time * 1.3 + v_h * 2.0);\n"
	"	gl_FragColor = vec4(u_col * f * b * u_force, f * u_force * 0.55);\n"
	"}\n";

static GLuint	blk_projo_prog = 0;
static int	blk_projo_tente = 0;


// Lavis de lumiere plaques sur les facades.
//
// Le premier essai dessinait des cones en volume : ils se lisaient comme
// des cornets translucides plantes devant le batiment. On plaque donc
// des panneaux CONTRE les murs, a quelques centimetres devant. Il n'y a
// plus de volume a voir — seulement une surface qui s'eclaircit, ce qui
// est exactement ce que fait un projecteur sur une facade.
//
// Le degrade fait tout : vif en bas, eteint en haut, et attenue vers les
// extremites de chaque pan pour que la lumiere ne s'arrete pas net a
// l'angle.
static const char *blk_lavis_vs =
	"#version 120\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	v_uv = gl_MultiTexCoord0.xy;\n"
	"	gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
	"}\n";

static const char *blk_lavis_fs =
	"#version 120\n"
	"uniform vec3 u_col;\n"
	"uniform float u_force;\n"
	"uniform float u_time;\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	// En hauteur : le lavis se perd en montant.\n"
	"	float h = pow(1.0 - clamp(v_uv.y, 0.0, 1.0), 2.3);\n"
	"	// En largeur : il s'eteint vers les bords du pan, sinon la\n"
	"	// lumiere s'arreterait net a l'angle du mur.\n"
	"	float l = sin(clamp(v_uv.x, 0.0, 1.0) * 3.14159);\n"
	"	l = pow(l, 0.7);\n"
	"	float b = 0.9 + 0.1 * sin(u_time * 1.1 + v_uv.x * 5.0);\n"
	"	float a = h * l * u_force * b;\n"
	"	gl_FragColor = vec4(u_col * a * 1.6, a);\n"
	"}\n";

static GLuint	blk_lavis_prog = 0;
static int	blk_lavis_tente = 0;


// Un pan de lumiere, de (x0,z0) a (x1,z1), monte de « haut » blocs.
static void blk_LavisPan(float x0, float z0, float x1, float z1,
	float base, float haut)
{
	glTexCoord2f(0.0f, 0.0f);
	glVertex3f(x0, base, z0);
	glTexCoord2f(1.0f, 0.0f);
	glVertex3f(x1, base, z1);
	glTexCoord2f(1.0f, 1.0f);
	glVertex3f(x1, base + haut, z1);
	glTexCoord2f(0.0f, 1.0f);
	glVertex3f(x0, base + haut, z0);
}


void blk_DrawLavis()
{
	float	s = blocksize.value;
	float	dx = 22.0f, dz = 15.0f;	// demi emprise du manoir
	float	e = 0.35f * s;		// devant le mur, pas dedans
	float	col[3];
	float	base, haut;
	int	sol, k;

	if(manoir.value == 0.0f || blk_ready == false)
		return;

	if(gfx_caps.ready == false || blk_nuit < 0.04f)
		return;

	if(blk_lavis_tente == 0)
	{
		blk_lavis_tente = 1;
		blk_lavis_prog = gfx_BuildProgram(blk_lavis_vs, blk_lavis_fs);
	}

	if(blk_lavis_prog == 0)
		return;

	sol = (int)(-330.0f / s);
	base = (float)sol * s;
	haut = 30.0f * s;

	GFX_UseProgram(blk_lavis_prog);
	GFX_Uniform1f(GFX_GetUniformLocation(blk_lavis_prog, "u_time"),
		(float)disp_GetClock() * 0.001f);

	glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDisable(GL_LIGHTING);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glDepthMask(GL_FALSE);

	// L'intensite suit le carre de la nuit : les projecteurs se
	// revelent quand elle tombe et s'effacent au ciel orange.
	GFX_Uniform1f(GFX_GetUniformLocation(blk_lavis_prog, "u_force"),
		blk_nuit * blk_nuit * 0.85f);

	// La facade, en bleu franc.
	col[0] = 0.30f; col[1] = 0.62f; col[2] = 1.00f;
	GFX_Uniform3fv(GFX_GetUniformLocation(blk_lavis_prog, "u_col"), 1, col);

	glBegin(GL_QUADS);
	blk_LavisPan(-dx * s, (dz * s) + e, dx * s, (dz * s) + e, base, haut);
	blk_LavisPan(dx * s, -(dz * s) - e, -dx * s, -(dz * s) - e, base, haut);
	glEnd();

	// Les flancs, en turquoise : c'est le contraste des deux teintes
	// qui donne son relief au batiment.
	col[0] = 0.26f; col[1] = 1.00f; col[2] = 0.92f;
	GFX_Uniform3fv(GFX_GetUniformLocation(blk_lavis_prog, "u_col"), 1, col);

	glBegin(GL_QUADS);
	blk_LavisPan((dx * s) + e, dz * s, (dx * s) + e, -dz * s, base, haut);
	blk_LavisPan(-(dx * s) - e, -dz * s, -(dx * s) - e, dz * s, base, haut);
	glEnd();

	// Les deux tours des jeux bonus, ceinturees de pans.
	col[0] = 0.34f; col[1] = 0.70f; col[2] = 1.00f;
	GFX_Uniform3fv(GFX_GetUniformLocation(blk_lavis_prog, "u_col"), 1, col);

	glBegin(GL_QUADS);

	for(k = 0; k < 2; k++)
	{
		float	cx = (k == 0 ? -46.0f : 46.0f) * s;
		float	cz = 30.0f * s;
		float	r = 8.0f * s + e;
		float	b2 = (float)(sol + man_Relief(k == 0 ? -46 : 46, 30)) * s;
		int	i;

		for(i = 0; i < 12; i++)
		{
			float	a0 = 6.2831853f * (float)i / 12.0f;
			float	a1 = 6.2831853f * (float)(i + 1) / 12.0f;

			blk_LavisPan(cx + (float)cos((double)a0) * r,
				cz + (float)sin((double)a0) * r,
				cx + (float)cos((double)a1) * r,
				cz + (float)sin((double)a1) * r,
				b2, 26.0f * s);
		}
	}

	glEnd();

	glDepthMask(GL_TRUE);
	glPopAttrib();

	GFX_UseProgram(0);
}


// Eclaire les murs par le BAS, sans faisceau visible.
//
// Le premier essai dessinait de vrais cones de lumiere. Ils se voyaient
// comme de la geometrie — des cornets translucides plantes devant la
// facade — alors que ce qu'on veut voir, c'est le MUR qui s'eclaircit.
//
// On depose donc la lueur dans les blocs eux memes, par le meme canal
// que la lave : chaque projecteur illumine les blocs pleins dans son
// rayon, d'autant plus fort qu'ils sont bas et proches. Rien n'est
// ajoute a la scene, c'est le decor qui s'allume.
//
// Fait UNE FOIS a la construction, pas par image : repeindre la lueur a
// chaque frame salirait tous les chunks et forcerait leur reconstruction
// en continu.
void blk_ProjecteursManoir(int sol)
{
	// x et z en blocs : les quatre coins du manoir, la facade, et le
	// pied des deux tours des jeux bonus.
	static const int	projo[8][2] =
	{
		{ -26,  18 }, {  26,  18 },
		{ -26, -18 }, {  26, -18 },
		{  -8,  24 }, {   8,  24 },
		{ -46,  38 }, {  46,  38 }
	};
	const int	portee = 16;
	const int	hauteur = 22;
	int		k, x, y, z;

	for(k = 0; k < 8; k++)
	for(y = 0; y < hauteur; y++)
	for(z = -portee; z <= portee; z++)
	for(x = -portee; x <= portee; x++)
	{
		int	bx = projo[k][0] + x;
		int	bz = projo[k][1] + z;
		int	by = sol + man_Relief(projo[k][0], projo[k][1]) + y;
		float	d, f2, h;
		int	v;

		if(blk_Get(bx, by, bz) == BLK_AIR)
			continue;

		d = (float)sqrt((double)(x * x + z * z));

		if(d > (float)portee)
			continue;

		// Deux attenuations : avec l'eloignement, et avec la HAUTEUR.
		// C'est la seconde qui fait l'eclairage par le bas — sans
		// elle, le mur s'allumerait uniformement et l'on croirait a
		// une texture plus claire.
		f2 = 1.0f - d / (float)portee;
		h = 1.0f - (float)y / (float)hauteur;
		h = h * h;

		v = (int)(f2 * h * 235.0f);

		if(v > 255) v = 255;
		if(v > 8)
			blk_GlowSplat(bx, by, bz, (byte)v);
	}
}


// La foudre : un eclair qui frappe le sol et le creuse.
//
// Le trace est une ligne brisee construite une fois par coup, du ciel au
// point d'impact, avec un ecart lateral qui DIMINUE vers le bas : un
// eclair erre en altitude et se resout en arrivant. Une jitter uniforme
// donnerait un zigzag decoratif, pas une decharge.
//
// Chaque segment est dessine en quad tourne vers la camera. Le shader y
// met un coeur blanc et une frange violette, plus un scintillement : le
// nerf de l'effet est le CONTRASTE entre ce coeur sature et la frange,
// pas la couleur elle meme.
#define BLK_FOUDRE_PTS	18

static float	blk_foudre_pt[BLK_FOUDRE_PTS][3];
// Les gravats projetes par l'impact.
//
// De vrais cubes, simules et dessines ici, plutot que les entites SMOKE
// du premier essai : la fumee est un sprite translucide, elle ne se lit
// pas comme de la matiere arrachee. Ce sont ces blocs qui font l'impact,
// davantage que le trait lumineux.
#define BLK_GRAVATS	26

typedef struct
{
	float	pos[3];
	float	vel[3];
	float	rot[3];
	float	rvel[3];
	float	taille;
	float	vie;

} blkgravat_t;

static blkgravat_t	blk_gravat[BLK_GRAVATS];

static float	blk_foudre_vie = 0.0f;
static float	blk_foudre_flash = 0.0f;
static GLuint	blk_foudre_prog = 0;
static int	blk_foudre_tente = 0;

static const char *blk_foudre_vs =
	"#version 120\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	v_uv = gl_MultiTexCoord0.xy;\n"
	"	gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
	"}\n";

static const char *blk_foudre_fs =
	"#version 120\n"
	"uniform float u_vie;\n"
	"uniform float u_time;\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	// v_uv.x traverse le segment : 0.5 est l'axe de l'eclair.\n"
	"	float d = abs(v_uv.x - 0.5) * 2.0;\n"
	"	float coeur = pow(1.0 - d, 14.0);\n"
	"	float frange = pow(1.0 - d, 2.2);\n"
	"	// Scintillement : une decharge n'est jamais stable.\n"
	"	float sc = 0.72 + 0.28 * sin(u_time * 90.0 + v_uv.y * 24.0);\n"
	"	vec3 col = vec3(0.55, 0.32, 0.95) * frange * 1.5\n"
	"		+ vec3(1.0, 0.96, 1.0) * coeur * 2.4;\n"
	"	float a = clamp(frange * 0.55 + coeur, 0.0, 1.0)\n"
	"		* u_vie * sc;\n"
	"	gl_FragColor = vec4(col * sc, a);\n"
	"}\n";


// Declenche un coup de foudre sur le terrain.
void blk_FoudreFrappe()
{
	float	s = blocksize.value;
	int	sol = (int)(-330.0f / s);
	vect_t	impact;
	float	ax, az, dd;
	int	i;

	if(manoir.value == 0.0f || blk_ready == false)
		return;

	// Un point au hasard sur le terrain, a l'ecart du manoir : la
	// foudre doit se voir tomber, pas demolir la facade a chaque coup.
	ax = (float)(rand() % 628) * 0.01f;
	dd = 34.0f + (float)(rand() % 40);

	impact.X = (float)cos((double)ax) * dd * s;
	impact.Z = (float)sin((double)ax) * dd * s;
	impact.Y = (float)(sol + man_Relief((int)(impact.X / s),
			(int)(impact.Z / s))) * s;

	// Le trace, du ciel au sol.
	for(i = 0; i < BLK_FOUDRE_PTS; i++)
	{
		float	t = (float)i / (float)(BLK_FOUDRE_PTS - 1);
		// L'ecart se resserre en descendant.
		float	e = (1.0f - t) * (1.0f - t) * 46.0f * s * 0.25f;

		blk_foudre_pt[i][0] = impact.X
			+ (float)(rand() % 200 - 100) * 0.01f * e;
		blk_foudre_pt[i][1] = impact.Y + (1.0f - t) * 90.0f * s;
		blk_foudre_pt[i][2] = impact.Z
			+ (float)(rand() % 200 - 100) * 0.01f * e;
	}

	blk_foudre_pt[BLK_FOUDRE_PTS - 1][0] = impact.X;
	blk_foudre_pt[BLK_FOUDRE_PTS - 1][2] = impact.Z;

	blk_foudre_vie = 1.0f;
	blk_foudre_flash = 1.0f;

	// Elle creuse, et projette.
	blk_Cratere(impact, 30.0f);

	fx_Particule(impact, 40, GLYELLOW);
	fx_Particule(impact, 26, GLBLUE);

	// Les gravats. Ils partent d'un CONE vers le haut plutot qu'en
	// tous sens : une gerbe se lit, une dispersion spherique ne fait que
	// du bruit visuel.
	for(i = 0; i < BLK_GRAVATS; i++)
	{
		float	a2 = (float)(rand() % 628) * 0.01f;
		float	pente = 0.55f + (float)(rand() % 100) * 0.004f;
		float	force = (0.9f + (float)(rand() % 100) * 0.014f) * s;

		blk_gravat[i].pos[0] = impact.X
			+ (float)(rand() % 200 - 100) * 0.012f * s;
		blk_gravat[i].pos[1] = impact.Y + s * 0.4f;
		blk_gravat[i].pos[2] = impact.Z
			+ (float)(rand() % 200 - 100) * 0.012f * s;

		blk_gravat[i].vel[0] = (float)cos((double)a2) * force
			* (1.0f - pente);
		blk_gravat[i].vel[1] = force * pente * 2.2f;
		blk_gravat[i].vel[2] = (float)sin((double)a2) * force
			* (1.0f - pente);

		blk_gravat[i].rot[0] = (float)(rand() % 360);
		blk_gravat[i].rot[1] = (float)(rand() % 360);
		blk_gravat[i].rot[2] = (float)(rand() % 360);

		blk_gravat[i].rvel[0] = (float)(rand() % 200 - 100) * 0.004f;
		blk_gravat[i].rvel[1] = (float)(rand() % 200 - 100) * 0.004f;
		blk_gravat[i].rvel[2] = (float)(rand() % 200 - 100) * 0.004f;

		blk_gravat[i].taille = s * (0.18f
			+ (float)(rand() % 100) * 0.0024f);
		blk_gravat[i].vie = 1.0f;
	}

	ds_PlaySound3D(19, impact, impact);
}


// L'eclair, et l'embrasement du ciel qui l'accompagne.
void blk_DrawFoudre()
{
	float	s = blocksize.value;
	vect_t	cam;
	int	i;

	// Les gravats survivent au trait : on ne sort pas tant que l'un
	// d'eux vole encore.
	if(blk_foudre_vie <= 0.0f && blk_gravat[0].vie <= 0.0f)
		return;

	// Le trait tient plus longtemps que l'embrasement.
	//
	// A 0,0022 par milliseconde il s'eteignait en moins d'une demi
	// seconde : on entendait le coup sans avoir le temps de tourner la
	// tete. Ici il dure environ une seconde et demie, tandis que le
	// flash de l'ecran reste bref — c'est lui qui doit surprendre, pas
	// le trait, qui doit se laisser REGARDER.
	blk_foudre_vie -= gFrameTime_msec * 0.00068f;
	blk_foudre_flash -= gFrameTime_msec * 0.0022f;

	if(blk_foudre_vie < 0.0f)
		blk_foudre_vie = 0.0f;
	if(blk_foudre_flash < 0.0f)
		blk_foudre_flash = 0.0f;

	if(gfx_caps.ready == false)
		return;

	if(blk_foudre_tente == 0)
	{
		blk_foudre_tente = 1;
		blk_foudre_prog = gfx_BuildProgram(blk_foudre_vs, blk_foudre_fs);
	}

	if(blk_foudre_prog == 0)
		return;

	cam = gCamera.Pos;

	GFX_UseProgram(blk_foudre_prog);
	GFX_Uniform1f(GFX_GetUniformLocation(blk_foudre_prog, "u_vie"),
		blk_foudre_vie);
	GFX_Uniform1f(GFX_GetUniformLocation(blk_foudre_prog, "u_time"),
		(float)disp_GetClock() * 0.001f);

	glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDisable(GL_LIGHTING);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glDepthMask(GL_FALSE);

	glBegin(GL_QUADS);

	for(i = 0; blk_foudre_vie > 0.0f && i < BLK_FOUDRE_PTS - 1; i++)
	{
		float	*a = blk_foudre_pt[i];
		float	*b = blk_foudre_pt[i + 1];
		float	dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2];
		float	vx = a[0] - cam.X, vy = a[1] - cam.Y, vz = a[2] - cam.Z;
		float	px, py, pz, n;
		// Plus epais, et il s'affine vers le sol : une decharge est
		// large en altitude et se resout en pointe a l'impact.
		float	larg = s * (1.9f - 1.1f * (float)i
				/ (float)(BLK_FOUDRE_PTS - 1));

		// La largeur est portee par le produit vectoriel du segment et
		// de l'axe camera : le ruban reste ainsi toujours de face,
		// quelle que soit la position du joueur.
		px = dy * vz - dz * vy;
		py = dz * vx - dx * vz;
		pz = dx * vy - dy * vx;

		n = (float)sqrt((double)(px * px + py * py + pz * pz));

		if(n < 0.0001f)
			continue;

		px = px / n * larg;
		py = py / n * larg;
		pz = pz / n * larg;

		glTexCoord2f(0.0f, (float)i);
		glVertex3f(a[0] - px, a[1] - py, a[2] - pz);
		glTexCoord2f(1.0f, (float)i);
		glVertex3f(a[0] + px, a[1] + py, a[2] + pz);
		glTexCoord2f(1.0f, (float)(i + 1));
		glVertex3f(b[0] + px, b[1] + py, b[2] + pz);
		glTexCoord2f(0.0f, (float)(i + 1));
		glVertex3f(b[0] - px, b[1] - py, b[2] - pz);
	}

	glEnd();

	glDepthMask(GL_TRUE);
	glPopAttrib();

	GFX_UseProgram(0);

	// Les gravats : chute, rotation, et une teinte qui refroidit.
	{
		int	k;

		glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_LIGHTING);
		glDisable(GL_BLEND);
		glEnable(GL_CULL_FACE);

		for(k = 0; k < BLK_GRAVATS; k++)
		{
			float	c, t2;

			if(blk_gravat[k].vie <= 0.0f)
				continue;

			blk_gravat[k].vie -= gFrameTime_msec * 0.00040f;

			blk_gravat[k].vel[1] -= gFrameTime_msec * 0.0026f * s;

			blk_gravat[k].pos[0] += blk_gravat[k].vel[0]
				* gFrameTime_msec * 0.05f;
			blk_gravat[k].pos[1] += blk_gravat[k].vel[1]
				* gFrameTime_msec * 0.05f;
			blk_gravat[k].pos[2] += blk_gravat[k].vel[2]
				* gFrameTime_msec * 0.05f;

			blk_gravat[k].rot[0] += blk_gravat[k].rvel[0]
				* gFrameTime_msec;
			blk_gravat[k].rot[1] += blk_gravat[k].rvel[1]
				* gFrameTime_msec;
			blk_gravat[k].rot[2] += blk_gravat[k].rvel[2]
				* gFrameTime_msec;

			t2 = blk_gravat[k].taille;

			// Braise a la naissance, pierre en retombant : c'est ce
			// refroidissement qui raconte l'arrachement.
			c = blk_gravat[k].vie;
			glColor3f(0.34f + 0.66f * c * c,
				  0.30f + 0.32f * c * c,
				  0.27f + 0.10f * c);

			glPushMatrix();
			glTranslatef(blk_gravat[k].pos[0], blk_gravat[k].pos[1],
				blk_gravat[k].pos[2]);
			glRotatef(blk_gravat[k].rot[0], 1.0f, 0.0f, 0.0f);
			glRotatef(blk_gravat[k].rot[1], 0.0f, 1.0f, 0.0f);
			glRotatef(blk_gravat[k].rot[2], 0.0f, 0.0f, 1.0f);

			glBegin(GL_QUADS);
			glVertex3f(-t2,-t2, t2); glVertex3f( t2,-t2, t2);
			glVertex3f( t2, t2, t2); glVertex3f(-t2, t2, t2);
			glVertex3f( t2,-t2,-t2); glVertex3f(-t2,-t2,-t2);
			glVertex3f(-t2, t2,-t2); glVertex3f( t2, t2,-t2);
			glVertex3f(-t2, t2,-t2); glVertex3f(-t2, t2, t2);
			glVertex3f( t2, t2, t2); glVertex3f( t2, t2,-t2);
			glVertex3f(-t2,-t2, t2); glVertex3f(-t2,-t2,-t2);
			glVertex3f( t2,-t2,-t2); glVertex3f( t2,-t2, t2);
			glVertex3f( t2,-t2, t2); glVertex3f( t2,-t2,-t2);
			glVertex3f( t2, t2,-t2); glVertex3f( t2, t2, t2);
			glVertex3f(-t2,-t2,-t2); glVertex3f(-t2,-t2, t2);
			glVertex3f(-t2, t2, t2); glVertex3f(-t2, t2,-t2);
			glEnd();

			glPopMatrix();
		}

		glPopAttrib();
	}

	// L'embrasement du ciel, une fraction de seconde apres le trait.
	if(blk_foudre_flash > 0.0f)
		fx_ColorScreen(60, blk_foudre_flash * 0.55f,
			0.75f, 0.70f, 1.0f, false);
}


static const char *blk_ciel_vs =
	"#version 120\n"
	"attribute vec2 a_ndc;\n"
	"uniform vec3 u_droite;\n"
	"uniform vec3 u_haut;\n"
	"uniform vec3 u_avant;\n"
	"varying vec3 v_dir;\n"
	"void main()\n"
	"{\n"
	"	v_dir = u_avant + a_ndc.x * u_droite + a_ndc.y * u_haut;\n"
	"	gl_Position = vec4(a_ndc, 0.0, 1.0);\n"
	"}\n";

static const char *blk_ciel_fs =
	"#version 120\n"
	"uniform float u_time;\n"
	"uniform float u_nuit;\n"
	"uniform sampler2D u_lune;\n"
	"uniform float u_course;\n"
	"uniform vec3 u_soleil;\n"
	"varying vec3 v_dir;\n"
	"float alea(vec2 p)\n"
	"{\n"
	"	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);\n"
	"}\n"
	"float bruit(vec2 p)\n"
	"{\n"
	"	vec2 i = floor(p);\n"
	"	vec2 f = fract(p);\n"
	"	vec2 u = f * f * (3.0 - 2.0 * f);\n"
	"	return mix(mix(alea(i), alea(i + vec2(1.0, 0.0)), u.x),\n"
	"		   mix(alea(i + vec2(0.0, 1.0)),\n"
	"		       alea(i + vec2(1.0, 1.0)), u.x), u.y);\n"
	"}\n"
	"float fbm(vec2 p)\n"
	"{\n"
	"	float v = 0.0;\n"
	"	float a = 0.5;\n"
	"	int i;\n"
	"	for(i = 0; i < 6; i++)\n"
	"	{\n"
	"		v += a * bruit(p);\n"
	"		p = p * 2.03 + vec2(3.7, 1.3);\n"
	"		a *= 0.5;\n"
	"	}\n"
	"	return v;\n"
	"}\n"
	"void main()\n"
	"{\n"
	"	vec3 d = normalize(v_dir);\n"
	"	float h = clamp(d.y, -1.0, 1.0);\n"
	"	float mh = max(h, 0.0);\n"
	"	// Le cycle : le crepuscule bascule dans la nuit, puis revient.\n"
	"	//\n"
	"	// u_nuit vaut 0 au couchant et 1 au coeur de la nuit. La\n"
	"	// bascule n'est pas lineaire : le jour tient, la nuit tombe\n"
	"	// vite — smoothstep sur une sinusoide donne ce palier haut et\n"
	"	// ce palier bas, avec un passage franc entre les deux, ce qui\n"
	"	// est le rythme d'un vrai crepuscule.\n"
	"	// Degrade : braise a l'horizon, sang caille au zenith. La nuit\n"
	"	// eteint la braise et fait virer le zenith au bleu profond.\n"
	"	vec3 chaud_bas = vec3(1.05, 0.34, 0.07);\n"
	"	vec3 chaud_haut = vec3(0.30, 0.055, 0.10);\n"
	"	vec3 nuit_bas = vec3(0.055, 0.075, 0.155);\n"
	"	vec3 nuit_haut = vec3(0.010, 0.016, 0.045);\n"
	"	vec3 c_bas = mix(chaud_bas, nuit_bas, u_nuit);\n"
	"	vec3 c_haut = mix(chaud_haut, nuit_haut, u_nuit);\n"
	"	vec3 ciel = mix(c_bas, c_haut, pow(mh, 0.55));\n"
	"	ciel = mix(ciel, mix(vec3(0.10, 0.02, 0.05),\n"
	"			     vec3(0.004, 0.008, 0.028), u_nuit),\n"
	"		   pow(mh, 2.4) * 0.55);\n"
	"	// La lune a tete de mort, prise sur une image.\n"\
	"	//\n"\
	"	// La version procedurale ne tenait pas : un crane creuse au\n"\
	"	// bruit donne une tache, pas un visage. On echantillonne donc\n"\
	"	// la texture, projetee sur le disque comme sur une sphere —\n"\
	"	// sans quoi les traits s'ecraseraient au bord.\n"\
	"	//\n"\
	"	// L'image est un crane blanc sur fond noir : le fond sert donc\n"\
	"	// de masque, et il n'y a pas de canal alpha a gerer.\n"\
	"	if(u_nuit > 0.02)\n"\
	"	{\n"\
	"		// Elle se leve, traverse le ciel, se couche.\n"\
	"		//\n"\
	"		// Sa course est calee sur u_course, qui avance avec le\n"\
	"		// cycle : elle sort de terre au crepuscule, culmine au\n"\
	"		// milieu de la nuit et retombe a l'aube. Un simple\n"\
	"		// mouvement independant l'aurait fait se coucher en\n"\
	"		// pleine nuit, ou monter sous le ciel orange.\n"\
	"		//\n"\
	"		// Elle passe SOUS l'horizon aux extremites : le disque\n"\
	"		// est alors coupe par le sol, et l'on voit un lever.\n"\
	"		float ph = u_course * 3.14159;\n"\
	"		vec3 axe = normalize(vec3(cos(ph) * 0.95,\n"\
	"					 sin(ph) * 0.85 - 0.12,\n"\
	"					 -0.55));\n"\
	"		vec3 rd = normalize(v_dir);\n"\
	"		float md = dot(rd, axe);\n"\
	"		if(md > 0.968)\n"\
	"		{\n"\
	"			vec3 tx = normalize(cross(vec3(0.0, 1.0, 0.0), axe));\n"\
	"			vec3 ty = cross(axe, tx);\n"\
	"			float R = 0.21;\n"\
	"			vec2 q = vec2(dot(rd, tx), dot(rd, ty)) / R;\n"\
	"			float r2 = dot(q, q);\n"\
	"			if(r2 < 1.0)\n"\
	"			{\n"\
	"				vec3 t = texture2D(u_lune, q * 0.5 + 0.5).rgb;\n"\
	"				// Tres lumineuse, et legerement bleutee : une\n"\
	"				// lune neutre parait grise a cote d'un ciel\n"\
	"				// colore.\n"\
	"				// Lune d'or : on la garde CHAUDE plutot que de la\n"\
	"				// bleuir comme la precedente. C'est elle qui donne\n"\
	"				// sa couleur a la nuit, et un halo froid sur un\n"\
	"				// disque dore se verrait aussitot.\n"\
	"				vec3 lc = t * vec3(1.16, 1.02, 0.72) * 2.1;\n"\
	"				float b = 1.0 - smoothstep(0.90, 1.0, r2);\n"\
	"				ciel = mix(ciel, lc, b * u_nuit);\n"\
	"			}\n"\
	"			// Le halo, qui deborde du disque et la fait lire\n"\
	"			// comme une SOURCE et non comme un objet eclaire.\n"\
	"			float h = (md - 0.968) / 0.032;\n"\
	"			ciel += vec3(1.00, 0.80, 0.42)\n"\
	"				* pow(clamp(h, 0.0, 1.0), 2.6) * 0.55 * u_nuit;\n"\
	"		}\n"\
	"	}\n"\
	"	// Les etoiles ne sortent que la nuit, et scintillent a peine.\n"
	"	if(u_nuit > 0.05)\n"
	"	{\n"
	"		vec2 gr = floor(v_dir.xz * 220.0 / max(abs(v_dir.y), 0.15));\n"
	"		float e = alea(gr);\n"
	"		float etoile = smoothstep(0.9975, 1.0, e)\n"
	"			* (0.65 + 0.35 * sin(u_time * 2.3 + e * 40.0));\n"
	"		ciel += vec3(0.85, 0.92, 1.00) * etoile\n"
	"			* u_nuit * smoothstep(0.0, 0.35, mh);\n"
	"	}\n"
	"	// Halo du soleil bas, plus une lueur large qui chauffe tout un\n"
	"	// pan du ciel : c'est elle qui donne sa direction a la lumiere.\n"
	"	float s = max(dot(d, u_soleil), 0.0);\n"
	"	// Le halo du soleil s'eteint ; une lune froide prend le relais.\n"
	"	ciel += vec3(1.10, 0.42, 0.10) * pow(s, 4.0) * 0.55\n"
	"		* (1.0 - u_nuit);\n"
	"	ciel += mix(vec3(1.60, 0.90, 0.45), vec3(0.70, 0.80, 1.00),\n"
	"		    u_nuit) * pow(s, 420.0);\n"
	"	// Deux couches de nuages projetees sur des plans d'altitudes\n"
	"	// differentes : leur parallaxe donne la profondeur.\n"
	"	float ah = max(h, 0.035);\n"
	"	vec2 p1 = d.xz / ah;\n"
	"	vec2 p2 = d.xz / ah * 0.42;\n"
	"	float t = u_time;\n"
	"	// Deformation du domaine : sans elle le fbm reste une moquette\n"
	"	// reguliere ; avec elle les nuages s'etirent et s'enroulent.\n"
	"	vec2 w = vec2(fbm(p1 * 0.35 + vec2(t * 0.012, t * 0.007)),\n"
	"		      fbm(p1 * 0.35 + vec2(5.2, 1.3) - vec2(t * 0.009, 0.0)));\n"
	"	float bas = fbm(p1 * 0.55 + w * 1.8 + vec2(t * 0.020, t * 0.008));\n"
	"	float haut = fbm(p2 * 0.90 + vec2(t * 0.035, t * 0.012));\n"
	"	float couv_bas = smoothstep(0.42, 0.86, bas);\n"
	"	float couv_haut = smoothstep(0.50, 0.80, haut) * 0.55;\n"
	"	// Eclairage des nuages : ventre sombre, bord tourne vers le\n"
	"	// soleil incandescent. L'epaisseur sert de fausse extinction.\n"
	"	float lum = pow(clamp(bas, 0.0, 1.0), 1.6);\n"
	"	vec3 nuage = mix(mix(vec3(0.085, 0.020, 0.045),\n"
	"			     vec3(0.020, 0.026, 0.058), u_nuit),\n"
	"			 mix(vec3(1.25, 0.52, 0.16),\n"
	"			     vec3(0.16, 0.20, 0.34), u_nuit), lum);\n"
	"	nuage += vec3(1.30, 0.60, 0.20) * pow(s, 3.0) * 0.45 * lum;\n"
	"	vec3 cirrus = mix(vec3(0.35, 0.10, 0.09),\n"
	"			  vec3(1.35, 0.70, 0.32),\n"
	"			  pow(clamp(haut, 0.0, 1.0), 1.4));\n"
	"	// Les nuages s'ecrasent a l'approche de l'horizon : la\n"
	"	// projection sur plan y devient une bouillie etiree.\n"
	"	float voile = smoothstep(0.02, 0.30, h);\n"
	"	ciel = mix(ciel, cirrus, couv_haut * voile);\n"
	"	ciel = mix(ciel, nuage, couv_bas * voile * 0.92);\n"
	"	// Brume au ras du sol : elle noie le raccord avec le decor.\n"
	"	ciel = mix(vec3(0.62, 0.22, 0.08), ciel, smoothstep(-0.06, 0.16, h));\n"
	"	ciel = mix(ciel, vec3(0.16, 0.05, 0.04), smoothstep(0.0, -0.35, h));\n"
	"	// Tramage : sans lui un degrade aussi doux se strie en bandes.\n"
	"	ciel += (alea(gl_FragCoord.xy) - 0.5) * (1.0 / 200.0);\n"
	"	gl_FragColor = vec4(ciel, 1.0);\n"
	"}\n";


// Bruit deterministe : meme case, meme brin, a jamais. Un tirage par
// image ferait grouiller le pre.
static float blk_Hasard(int x, int z, int graine)
{
	int	n = x * 73856093 ^ z * 19349663 ^ graine * 83492791;

	n = (n << 13) ^ n;
	n = n * (n * n * 15731 + 789221) + 1376312589;

	return (float)(n & 0x7fffffff) / 2147483647.0f;
}


static hBool blk_NomContient(const char *nom, const char *motif)
{
	int	i, j;

	if(!nom || !motif)
		return false;

	for(i = 0; nom[i]; i++)
	{
		for(j = 0; motif[j]; j++)
		{
			char	a = nom[i + j];
			char	b = motif[j];

			if(a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
			if(b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
			if(a != b)
				break;
		}
		if(motif[j] == '\0')
			return true;
	}
	return false;
}


// Une face porte-t-elle de l'herbe ? Elle doit regarder vers le haut ET
// etre habillee d'une texture d'herbe : semer sur toutes les faces
// horizontales couvrirait aussi les toits et les dalles de pierre.
static hBool blk_HerbeFaceSol(Face_t *f)
{
	const char	*nom;

	if(!f || f->NumberOfVertices < 3)
		return false;

	if(f->Plan.VecteurNormal.Y < 0.75f && f->Plan.VecteurNormal.Y > -0.75f)
		return false;

	if(f->TextureID < 0 || TextureList == NULL)
		return false;

	nom = TextureList[f->TextureID].name;

	return blk_NomContient(nom, "gazon")
		|| blk_NomContient(nom, "grass")
		|| blk_NomContient(nom, "herbe");
}


static void blk_HerbeSommet(blkherbe_v *v, const float *pied, float t,
	float cote, float graine, float dx, float dz, float haut, float larg)
{
	v->bx = pied[0];
	v->by = pied[1];
	v->bz = pied[2];
	v->t = t;
	v->cote = cote;
	v->graine = graine;
	v->dx = dx;
	v->dz = dz;
	v->haut = haut;
	v->larg = larg;
}


// Cinq especes d'herbe, tirees de la graine du brin.
//
// La graine sert deja de phase de vent et de nuance dans le shader ; en
// faire aussi l'espece evite d'ajouter un attribut de sommet, et surtout
// garantit que le CPU et le shader designent le MEME brin — la taille
// est calculee ici, la couleur la-bas.
//
//   0 gazon ras     1 brin commun   2 roseau haut
//   3 feuille large 4 tige seche
static void blk_HerbeEspece(float graine, float *k_haut, float *k_larg)
{
	int	e = (int)(graine * 5.0f);

	if(e < 0) e = 0;
	if(e > 4) e = 4;

	switch(e)
	{
		case 0:	*k_haut = 0.45f; *k_larg = 1.25f; break;
		case 1:	*k_haut = 1.00f; *k_larg = 1.00f; break;
		case 2:	*k_haut = 1.70f; *k_larg = 0.70f; break;
		case 3:	*k_haut = 0.80f; *k_larg = 1.90f; break;
		default:*k_haut = 1.35f; *k_larg = 0.55f; break;
	}
}


// Un brin : deux quads empiles puis une pointe. La largeur tend vers
// zero dans le shader, la pointe n'est donc qu'un triangle.
static void blk_HerbeBrin(blkherbe_v *tampon, int *n, const float *pied,
	float dx, float dz, float haut, float larg, float graine)
{
	static const float	niveaux[4] = { 0.0f, 0.42f, 0.75f, 1.0f };
	int			seg;

	for(seg = 0; seg < 3; seg++)
	{
		float	a = niveaux[seg];
		float	b = niveaux[seg + 1];

		if(seg < 2)
		{
			blk_HerbeSommet(&tampon[(*n)++], pied, a, -1.0f, graine, dx, dz, haut, larg);
			blk_HerbeSommet(&tampon[(*n)++], pied, a, +1.0f, graine, dx, dz, haut, larg);
			blk_HerbeSommet(&tampon[(*n)++], pied, b, +1.0f, graine, dx, dz, haut, larg);

			blk_HerbeSommet(&tampon[(*n)++], pied, a, -1.0f, graine, dx, dz, haut, larg);
			blk_HerbeSommet(&tampon[(*n)++], pied, b, +1.0f, graine, dx, dz, haut, larg);
			blk_HerbeSommet(&tampon[(*n)++], pied, b, -1.0f, graine, dx, dz, haut, larg);
		}
		else
		{
			blk_HerbeSommet(&tampon[(*n)++], pied, a, -1.0f, graine, dx, dz, haut, larg);
			blk_HerbeSommet(&tampon[(*n)++], pied, a, +1.0f, graine, dx, dz, haut, larg);
			blk_HerbeSommet(&tampon[(*n)++], pied, b,  0.0f, graine, dx, dz, haut, larg);
		}
	}
}


// Parcourt les polygones du sol et seme le champ dans un VBO statique.
// Deux passes : la premiere mesure l'aire couverte, la seconde repartit
// le budget de brins dessus — sinon une grande map se retrouve avec un
// gazon ras et une petite avec une jungle.
// Seme les brins sur le dessus des blocs d'herbe.
//
// Meme principe que sur les polygones — position deterministe, VBO
// statique — mais la surface vient de la grille. Chaque colonne du
// terrain porte quelques brins sur sa face superieure.
static void blk_HerbeSurBlocs()
{
	blkherbe_v	*tampon;
	float		s = blocksize.value;
	int		n = 0, colonnes = 0, brins = 0;
	int		x, z, y;

	if(s <= 0.0f)
		s = 12.0f;

	brins = BLK_HERBE_MAX_BRINS;
	tampon = (blkherbe_v *)malloc(sizeof(blkherbe_v) * brins * BLK_HERBE_VERTS);
	if(!tampon)
		return;

	for(z = -MAN_RAYON; z <= MAN_RAYON && n + BLK_HERBE_VERTS * 4 < brins * BLK_HERBE_VERTS; z++)
	for(x = -MAN_RAYON; x <= MAN_RAYON && n + BLK_HERBE_VERTS * 4 < brins * BLK_HERBE_VERTS; x++)
	{
		int	k, sommet = -1000;
		int	sol_h = (int)(-330.0f / s);

		// Le dessus de la colonne : le premier bloc plein rencontre en
		// descendant depuis le ciel.
		for(y = 40; y > -40; y--)
		{
			if(blk_Get(x, y, z) == man_herbe)
			{
				sommet = y;
				break;
			}
			if(blk_Get(x, y, z) != BLK_AIR)
				break;		// pierre, bois : pas d'herbe dessus
		}

		if(sommet < -900)
			continue;

		// Uniquement sur le terrain, jamais sur les batiments.
		//
		// La colonne s'arrete au premier bloc plein en descendant : un
		// plancher de bois ou une terrasse en haut d'une tour arretait
		// la descente et se retrouvait coiffee d'herbe, d'ou des touffes
		// en plein ciel. Le relief ne depasse pas une quinzaine de blocs
		// au dessus du sol ; au dela, ce n'est plus de la terre.
		if(sommet > sol_h + 16 || sommet < sol_h - 8)
			continue;

		colonnes++;

		for(k = 0; k < 3; k++)
		{
			float	pied[3], ang, dx, dz, haut, larg, graine;

			graine = blk_Hasard(x, z, k * 13 + 1);

			pied[0] = ((float)x + blk_Hasard(x, z, k) ) * s;
			pied[1] = (float)(sommet + 1) * s;
			pied[2] = ((float)z + blk_Hasard(x, z, k + 21)) * s;

			ang = graine * 6.2831853f;
			dx = (float)cos(ang);
			dz = (float)sin(ang);

			haut = 5.0f + blk_Hasard(x, z, k + 31) * 7.0f;
			larg = 0.55f + blk_Hasard(x, z, k + 41) * 0.5f;

			{
				float	kh, kl;

				blk_HerbeEspece(graine, &kh, &kl);
				haut *= kh;
				larg *= kl;
			}

			blk_HerbeBrin(tampon, &n, pied, dx, dz, haut, larg, graine);
		}
	}

	if(n > 0)
	{
		if(blk_herbe_vbo == 0)
			GFX_GenBuffers(1, &blk_herbe_vbo);

		GFX_BindBuffer(GL_ARRAY_BUFFER, blk_herbe_vbo);
		GFX_BufferData(GL_ARRAY_BUFFER, n * sizeof(blkherbe_v),
			tampon, GL_STATIC_DRAW);
		GFX_BindBuffer(GL_ARRAY_BUFFER, 0);

		blk_herbe_verts = n;
	}

	free(tampon);

	m_ConsPrint((char *)"herbe: %d colonnes, %d brins sur les blocs\n",
		colonnes, n / BLK_HERBE_VERTS);
}


static void blk_HerbeConstruit()
{
	blkherbe_v	*tampon;
	Face_t		*f;
	double		aire = 0.0;
	float		densite;
	int		n = 0, faces = 0, brins = 0;
	int		iface;

	blk_herbe_verts = 0;

	// Le manoir remplace le sol par une grille : l'herbe se seme alors
	// sur le dessus des blocs d'herbe, pas sur des polygones caches.
	if(manoir.value != 0.0f)
	{
		blk_HerbeSurBlocs();
		return;
	}

	if(MapDataFormat != MAP_POLYGONS || PolyList == NULL)
		return;

	for(f = PolyList; f; f = f->Next)
	{
		int	v;

		if(blk_HerbeFaceSol(f) == false)
			continue;

		faces++;

		for(v = 1; v + 1 < f->NumberOfVertices; v++)
		{
			float	ax = f->Vertice[v].X - f->Vertice[0].X;
			float	az = f->Vertice[v].Z - f->Vertice[0].Z;
			float	bx = f->Vertice[v + 1].X - f->Vertice[0].X;
			float	bz = f->Vertice[v + 1].Z - f->Vertice[0].Z;

			aire += fabs((double)(ax * bz - az * bx)) * 0.5;
		}
	}

	if(faces == 0 || aire < 1.0)
	{
		m_ConsPrint((char *)"herbe: aucune face de sol herbue");
		return;
	}

	// Budget fixe reparti sur l'aire reelle. La cvar permet de juger a
	// l'oeil sans recompiler.
	brins = (int)(aire * (double)grassdensity.value / 1000.0);

	if(brins > BLK_HERBE_MAX_BRINS)
		brins = BLK_HERBE_MAX_BRINS;
	if(brins < 1)
		return;

	densite = (float)(brins / aire);

	tampon = (blkherbe_v *)malloc(sizeof(blkherbe_v) * brins * BLK_HERBE_VERTS);
	if(!tampon)
		return;

	iface = 0;

	for(f = PolyList; f; f = f->Next)
	{
		int	v;

		if(blk_HerbeFaceSol(f) == false)
			continue;

		iface++;

		for(v = 1; v + 1 < f->NumberOfVertices; v++)
		{
			Point_t	*A = &f->Vertice[0];
			Point_t	*B = &f->Vertice[v];
			Point_t	*C = &f->Vertice[v + 1];
			float	ax = B->X - A->X, ay = B->Y - A->Y, az = B->Z - A->Z;
			float	bx = C->X - A->X, by = C->Y - A->Y, bz = C->Z - A->Z;
			float	aire_tri = (float)(fabs((double)(ax * bz - az * bx)) * 0.5);
			float	exact = aire_tri * densite;
			int	nb, k;

			// Arrondi stochastique : sans lui, tous les petits
			// triangles tombent a zero brin et le pre se troue.
			nb = (int)exact;
			if(blk_Hasard(iface, v, 991) < exact - (float)nb)
				nb++;

			for(k = 0; k < nb; k++)
			{
				float	pied[3];
				float	u = blk_Hasard(iface * 977 + v, k, 1);
				float	w = blk_Hasard(iface * 977 + v, k, 2);
				float	ang, dx, dz, haut, larg, graine;

				if(u + w > 1.0f)
				{
					u = 1.0f - u;
					w = 1.0f - w;
				}

				pied[0] = A->X + ax * u + bx * w;
				pied[1] = A->Y + ay * u + by * w;
				pied[2] = A->Z + az * u + bz * w;

				graine = blk_Hasard(iface * 977 + v, k, 3);
				ang = graine * 6.2831853f;
				dx = (float)cos(ang);
				dz = (float)sin(ang);

				// Plus courts et plus larges que mon premier
				// reglage : en hauteur et en finesse, des brins
				// espaces se lisent comme des piques plantees,
				// pas comme un pre.
				haut = 6.5f + blk_Hasard(iface * 977 + v, k, 4) * 8.5f;
				larg = 0.75f + blk_Hasard(iface * 977 + v, k, 5) * 0.65f;

				{
					float	kh, kl;

					blk_HerbeEspece(graine, &kh, &kl);
					haut *= kh;
					larg *= kl;
				}

				if(n + BLK_HERBE_VERTS > brins * BLK_HERBE_VERTS)
					break;

				blk_HerbeBrin(tampon, &n, pied, dx, dz, haut, larg, graine);
			}
		}
	}

	if(n > 0)
	{
		if(blk_herbe_vbo == 0)
			GFX_GenBuffers(1, &blk_herbe_vbo);

		GFX_BindBuffer(GL_ARRAY_BUFFER, blk_herbe_vbo);
		GFX_BufferData(GL_ARRAY_BUFFER, n * sizeof(blkherbe_v),
			tampon, GL_STATIC_DRAW);
		GFX_BindBuffer(GL_ARRAY_BUFFER, 0);

		blk_herbe_verts = n;
	}

	free(tampon);

	m_ConsPrint((char *)"herbe: %d faces, aire %d, %d brins, %d sommets\n",
		faces, (int)aire, n / BLK_HERBE_VERTS, n);
}


void blk_DrawHerbe()
{
	GLint	a_base, a_forme, a_brin;
	GLint	u_mvp, u_time, u_cam, u_portee, u_lum, u_sol;
	float	mvp[16];
	float	portee = 2600.0f;

	if(grassshader.value == 0.0f)
		return;

	// La map centrale uniquement. On teste le format de la map et non
	// gMapIntro : ce drapeau est remis a faux par game_Init quand on
	// revient au menu, alors que la map, elle, est toujours la — le
	// ciel virait au noir et l'herbe disparaissait.
	if(MapDataFormat != MAP_POLYGONS)
		return;

	if(gfx_Init() == false || gfx_caps.has_vbo == false)
		return;

	// Chargement de map : la liste de polygones est liberee puis
	// reconstruite. Se fier au NOM de la map ne suffit pas — revenir sur
	// la meme map le laisse inchange alors que toute la geometrie a ete
	// remplacee. On se cale donc sur la liste elle-meme.
	if(PolyList != blk_herbe_liste)
	{
		blk_herbe_liste = PolyList;
		blk_herbe_verts = 0;
		blk_herbe_tente = 0;
	}

	if(blk_herbe_tente == 0)
	{
		blk_herbe_tente = 1;

		if(blk_herbe_prog == 0)
			blk_herbe_prog = gfx_BuildProgram(blk_herbe_vs, blk_herbe_fs);

		if(blk_herbe_prog)
			blk_HerbeConstruit();
		else
			m_ConsPrint((char *)"herbe: shader indisponible");
	}

	if(blk_herbe_prog == 0 || blk_herbe_verts == 0)
		return;

	gfx_GetMVP(mvp);
	gfx_BeginModern();

	GFX_UseProgram(blk_herbe_prog);

	u_mvp = GFX_GetUniformLocation(blk_herbe_prog, "u_mvp");
	if(u_mvp >= 0)
		GFX_UniformMatrix4fv(u_mvp, 1, GL_FALSE, mvp);

	u_time = GFX_GetUniformLocation(blk_herbe_prog, "u_time");
	if(u_time >= 0)
		GFX_Uniform1f(u_time, (float)disp_GetClock() * 0.001f);

	u_portee = GFX_GetUniformLocation(blk_herbe_prog, "u_portee");
	if(u_portee >= 0)
		GFX_Uniform1f(u_portee, portee);

	u_cam = GFX_GetUniformLocation(blk_herbe_prog, "u_cam");
	if(u_cam >= 0)
	{
		float	c[3];

		c[0] = gCamera.Pos.X;
		c[1] = gCamera.Pos.Y;
		c[2] = gCamera.Pos.Z;
		GFX_Uniform3fv(u_cam, 1, c);
	}

	// La nuit du ciel doit gagner le pre : une herbe restee en plein
	// jour sous un ciel noir trahit aussitot le procede.
	{
		GLint	u_nuit = GFX_GetUniformLocation(blk_herbe_prog, "u_nuit");

		if(u_nuit >= 0)
			GFX_Uniform1f(u_nuit, blk_nuit);
	}

	u_lum = GFX_GetUniformLocation(blk_herbe_prog, "u_lum");
	if(u_lum >= 0)
	{
		// Meme direction que le soleil du ciel : les deux shaders
		// doivent raconter la meme lumiere, sinon l'herbe flotte.
		float	l[3] = { -0.55f, 0.26f, -0.79f };

		GFX_Uniform3fv(u_lum, 1, l);
	}

	u_sol = GFX_GetUniformLocation(blk_herbe_prog, "u_sol");
	if(u_sol >= 0)
	{
		float	s[3] = { 0.20f, 0.27f, 0.13f };

		GFX_Uniform3fv(u_sol, 1, s);
	}

	GFX_BindBuffer(GL_ARRAY_BUFFER, blk_herbe_vbo);

	a_base = GFX_GetAttribLocation(blk_herbe_prog, "a_base");
	a_forme = GFX_GetAttribLocation(blk_herbe_prog, "a_forme");
	a_brin = GFX_GetAttribLocation(blk_herbe_prog, "a_brin");

	if(a_base >= 0)
	{
		GFX_EnableVertexAttribArray(a_base);
		GFX_VertexAttribPointer(a_base, 3, GL_FLOAT, GL_FALSE,
			sizeof(blkherbe_v), (void *)0);
	}
	if(a_forme >= 0)
	{
		GFX_EnableVertexAttribArray(a_forme);
		GFX_VertexAttribPointer(a_forme, 3, GL_FLOAT, GL_FALSE,
			sizeof(blkherbe_v), (void *)(3 * sizeof(float)));
	}
	if(a_brin >= 0)
	{
		GFX_EnableVertexAttribArray(a_brin);
		GFX_VertexAttribPointer(a_brin, 4, GL_FLOAT, GL_FALSE,
			sizeof(blkherbe_v), (void *)(6 * sizeof(float)));
	}

	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	glDisable(GL_CULL_FACE);		// un brin se voit des deux cotes

	glDrawArrays(GL_TRIANGLES, 0, blk_herbe_verts);

	if(a_base >= 0)		GFX_DisableVertexAttribArray(a_base);
	if(a_forme >= 0)	GFX_DisableVertexAttribArray(a_forme);
	if(a_brin >= 0)		GFX_DisableVertexAttribArray(a_brin);

	gfx_EndModern();
}


// Le ciel procedural remplace-t-il le dome d'origine ? objet.cpp s'en
// sert pour ne pas dessiner les deux l'un sur l'autre.
hBool blk_CielActif()
{
	if(skyshader.value == 0.0f)
		return false;

	if(MapDataFormat != MAP_POLYGONS)
		return false;

	if(gfx_caps.ready == false || gfx_caps.has_vbo == false)
		return false;

	return blk_ciel_prog != 0;
}


// Ciel procedural, dessine en tout premier sur un quad plein ecran.
//
// Pas de dome en geometrie : on reconstruit la direction du rayon a
// partir des matrices que le moteur vient de poser. Le ciel partage donc
// exactement la camera du jeu, sans dupliquer sa trigonometrie.
void blk_DrawCiel()
{
	static const float	quad[8] =
	{
		-1.0f, -1.0f,	 1.0f, -1.0f,
		 1.0f,  1.0f,	-1.0f,  1.0f
	};

	float	mv[16], pr[16];
	float	droite[3], haut[3], avant[3];
	float	soleil[3] = { -0.55f, 0.26f, -0.79f };
	GLint	a_ndc, u_droite, u_haut, u_avant, u_time, u_soleil;

	if(skyshader.value == 0.0f)
		return;

	if(MapDataFormat != MAP_POLYGONS)
		return;

	if(gfx_Init() == false || gfx_caps.has_vbo == false)
		return;

	if(blk_ciel_tente == 0)
	{
		blk_ciel_tente = 1;
		blk_ciel_prog = gfx_BuildProgram(blk_ciel_vs, blk_ciel_fs);

		if(blk_ciel_prog == 0)
			m_ConsPrint((char *)"ciel: shader indisponible");
		else
			m_ConsPrint((char *)"ciel: dome procedural actif");
	}

	if(blk_ciel_prog == 0)
		return;

	glGetFloatv(GL_MODELVIEW_MATRIX, mv);
	glGetFloatv(GL_PROJECTION_MATRIX, pr);

	if(pr[0] == 0.0f || pr[5] == 0.0f)
		return;

	// La partie rotation de la modelview envoie le monde vers l'oeil.
	// Sa transposee ramene donc les axes de l'oeil dans le monde : ses
	// lignes sont exactement les vecteurs droite / haut / avant.
	droite[0] = mv[0] / pr[0];
	droite[1] = mv[4] / pr[0];
	droite[2] = mv[8] / pr[0];

	haut[0] = mv[1] / pr[5];
	haut[1] = mv[5] / pr[5];
	haut[2] = mv[9] / pr[5];

	avant[0] = -mv[2];
	avant[1] = -mv[6];
	avant[2] = -mv[10];

	gfx_BeginModern();

	if(blk_ciel_vbo == 0)
	{
		GFX_GenBuffers(1, &blk_ciel_vbo);
		GFX_BindBuffer(GL_ARRAY_BUFFER, blk_ciel_vbo);
		GFX_BufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
	}
	else
		GFX_BindBuffer(GL_ARRAY_BUFFER, blk_ciel_vbo);

	GFX_UseProgram(blk_ciel_prog);

	u_droite = GFX_GetUniformLocation(blk_ciel_prog, "u_droite");
	if(u_droite >= 0) GFX_Uniform3fv(u_droite, 1, droite);

	u_haut = GFX_GetUniformLocation(blk_ciel_prog, "u_haut");
	if(u_haut >= 0) GFX_Uniform3fv(u_haut, 1, haut);

	u_avant = GFX_GetUniformLocation(blk_ciel_prog, "u_avant");
	if(u_avant >= 0) GFX_Uniform3fv(u_avant, 1, avant);

	u_time = GFX_GetUniformLocation(blk_ciel_prog, "u_time");
	if(u_time >= 0) GFX_Uniform1f(u_time, (float)disp_GetClock() * 0.001f);

	// Avancee du cycle jour-nuit, entre 0 (couchant) et 1 (nuit noire).
	// Le palier tenu de part et d'autre vient du smoothstep : le jour
	// dure, la nuit tombe vite.
	{
		GLint	u_nuit = GFX_GetUniformLocation(blk_ciel_prog, "u_nuit");

		if(u_nuit >= 0)
		{
			float	duree = (cycledureee.value > 1.0f)
					? cycledureee.value : 120.0f;
			float	t = (float)disp_GetClock() * 0.001f / duree;
			float	c = 0.5f - 0.5f * (float)cos(t * 6.2831853f);

			c = c * c * (3.0f - 2.0f * c);
			GFX_Uniform1f(u_nuit, c);
			blk_nuit = c;

			// Les deux ambiances se croisent au meme rythme que le
			// ciel : c'est la SEULE valeur qui commande le cycle,
			// donc image et son ne peuvent pas se desaccorder.
			// La sourdine passe AUSSI par ici.
			//
			// Le manoir a sa propre musique, fondue entre jour et nuit
			// par mp_VolumeBase — un chemin qui ignore le volume de
			// canal. Couper le son laissait donc l'ambiance jouer, ce qui
			// est precisement ce qu'on entend le plus.
			mp_VolumeBase(ds_VolumeMusique() / 100.0f);
			mp_Fondu(c);
		}
	}

	// La texture de la lune, sur l'unite 0.
	{
		static int	tex = -2;
		GLint		u_lune;

		if(tex == -2)
			tex = im_Load((char *)"lune.tga", -1,
				(int)picmip.value, false);

		// Avancee de la lune sur sa course, de 0 (levant) a 1
		// (couchant). Elle suit la MEME horloge que le cycle jour
		// nuit, decalee d'un quart de periode : la lune se leve
		// quand le soleil se couche.
		{
			GLint	u_course = GFX_GetUniformLocation(blk_ciel_prog,
					"u_course");

			if(u_course >= 0)
			{
				float	duree = (cycledureee.value > 1.0f)
						? cycledureee.value : 120.0f;
				float	t2 = (float)disp_GetClock() * 0.001f / duree;

				GFX_Uniform1f(u_course, (float)fmod((double)t2, 1.0));
			}
		}

		u_lune = GFX_GetUniformLocation(blk_ciel_prog, "u_lune");

		if(u_lune >= 0 && tex >= 0)
		{
			GFX_ActiveTexture(GL_TEXTURE0);
			gl_BindTexture(tex);
			GFX_Uniform1i(u_lune, 0);
		}
	}

	u_soleil = GFX_GetUniformLocation(blk_ciel_prog, "u_soleil");
	if(u_soleil >= 0) GFX_Uniform3fv(u_soleil, 1, soleil);

	a_ndc = GFX_GetAttribLocation(blk_ciel_prog, "a_ndc");
	if(a_ndc >= 0)
	{
		GFX_EnableVertexAttribArray(a_ndc);
		GFX_VertexAttribPointer(a_ndc, 2, GL_FLOAT, GL_FALSE,
			2 * sizeof(float), (void *)0);
	}

	// Le ciel est le fond : ni test ni ecriture de profondeur, tout le
	// reste de la scene se dessine par dessus.
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_BLEND);
	glDisable(GL_CULL_FACE);

	glDrawArrays(GL_QUADS, 0, 4);

	glDepthMask(GL_TRUE);
	glEnable(GL_DEPTH_TEST);

	if(a_ndc >= 0)
		GFX_DisableVertexAttribArray(a_ndc);

	gfx_EndModern();
}


/* ---------------------------------------------------------------------
   La porte possedee de la map centrale.

   Le hub n'est pas un BSP : il n'a ni brosse scriptee ni porte animee,
   sa porte n'est qu'un paquet de polygones fixes. On la fait donc bouger
   la ou elle vit, en deplacant ses sommets — comme le shader de ciel
   fait deriver ses coordonnees de texture.

   Les positions d'origine sont gardees a part et la porte est recalculee
   a partir d'elles a chaque image : rien ne derive, et couper l'effet la
   remet exactement en place. Le plan de chaque face est recalcule aussi,
   sinon la collision resterait sur l'ancienne position.
   --------------------------------------------------------------------- */

#define BLK_PORTE_MAX_FACES	96
#define BLK_PORTE_MAX_GROUPES	6

typedef struct
{
	Face_t	*face;
	Point_t	origine[8];
	int	groupe;

} blkporte_t;

static blkporte_t	blk_porte[BLK_PORTE_MAX_FACES];
static int		blk_porte_count = 0;
static int		blk_porte_groupes = 0;
static vect_t		blk_porte_gond[BLK_PORTE_MAX_GROUPES];
static int		blk_porte_scan = 0;
static Face_t		*blk_porte_liste = NULL;


// Chaos deterministe : une respiration lente, et de temps a autre un
// coup sec qui s'amortit. C'est l'irregularite du second qui fait la
// maison hantee — une oscillation reguliere ne ferait qu'un pendule.
static void blk_PorteAgitation(float t, int graine, float *angle, float *dy)
{
	float	fen = t * 0.31f + (float)graine * 3.7f;
	int	k = (int)fen;
	float	u = fen - (float)k;
	float	r = blk_Hasard(k, graine, 7717);
	float	force = (r > 0.62f) ? (r - 0.62f) / 0.38f : 0.0f;
	float	choc = force * (float)exp(-(double)u * 7.0) * (float)sin(u * 34.0f);
	float	g = (float)graine * 1.9f;

	*angle = 5.0f * ((float)sin(t * 0.83f + g) * 0.6f
			+ (float)sin(t * 1.47f + g * 2.0f) * 0.4f)
		+ choc * 26.0f;

	*dy = 2.2f * (float)sin(t * 0.61f + g)
		+ 1.4f * (float)sin(t * 1.09f + g * 3.0f)
		+ choc * 7.0f;
}


static hBool blk_PorteFace(Face_t *f)
{
	const char	*nom;

	if(!f || f->NumberOfVertices < 3)
		return false;

	if(f->TextureID < 0 || TextureList == NULL)
		return false;

	nom = TextureList[f->TextureID].name;

	return blk_NomContient(nom, "porte");
}


// Regroupe les faces par proximite : une map peut porter plusieurs
// portes, et les faire battre du meme gond n'aurait aucun sens.
static void blk_PorteScan()
{
	Face_t	*f;
	int	i, v, g;
	float	cx[BLK_PORTE_MAX_GROUPES], cz[BLK_PORTE_MAX_GROUPES];
	int	nb[BLK_PORTE_MAX_GROUPES];

	blk_porte_count = 0;
	blk_porte_groupes = 0;

	if(MapDataFormat != MAP_POLYGONS || PolyList == NULL)
		return;

	for(f = PolyList; f; f = f->Next)
	{
		float	fx = 0.0f, fz = 0.0f;

		if(blk_PorteFace(f) == false)
			continue;

		if(blk_porte_count >= BLK_PORTE_MAX_FACES)
			break;

		for(v = 0; v < f->NumberOfVertices; v++)
		{
			fx += f->Vertice[v].X;
			fz += f->Vertice[v].Z;
		}
		fx /= (float)f->NumberOfVertices;
		fz /= (float)f->NumberOfVertices;

		for(g = 0; g < blk_porte_groupes; g++)
		{
			float	dx = fx - cx[g] / (float)nb[g];
			float	dz = fz - cz[g] / (float)nb[g];

			if(dx * dx + dz * dz < 200.0f * 200.0f)
				break;
		}

		if(g == blk_porte_groupes)
		{
			if(blk_porte_groupes >= BLK_PORTE_MAX_GROUPES)
				continue;

			blk_porte_groupes++;
			cx[g] = 0.0f;
			cz[g] = 0.0f;
			nb[g] = 0;
		}

		cx[g] += fx;
		cz[g] += fz;
		nb[g]++;

		blk_porte[blk_porte_count].face = f;
		blk_porte[blk_porte_count].groupe = g;

		for(v = 0; v < f->NumberOfVertices; v++)
			blk_porte[blk_porte_count].origine[v] = f->Vertice[v];

		blk_porte_count++;
	}

	// Le gond : le bord vertical d'un cote de la porte. On prend le
	// grand cote horizontal comme largeur, et l'extremite basse de cet
	// axe comme axe de rotation.
	for(g = 0; g < blk_porte_groupes; g++)
	{
		float	x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f;

		for(i = 0; i < blk_porte_count; i++)
		{
			if(blk_porte[i].groupe != g)
				continue;

			for(v = 0; v < blk_porte[i].face->NumberOfVertices; v++)
			{
				float	x = blk_porte[i].origine[v].X;
				float	z = blk_porte[i].origine[v].Z;

				if(x < x0) x0 = x;
				if(x > x1) x1 = x;
				if(z < z0) z0 = z;
				if(z > z1) z1 = z;
			}
		}

		if(x1 - x0 >= z1 - z0)
		{
			blk_porte_gond[g].X = x0;
			blk_porte_gond[g].Z = (z0 + z1) * 0.5f;
		}
		else
		{
			blk_porte_gond[g].X = (x0 + x1) * 0.5f;
			blk_porte_gond[g].Z = z0;
		}
		blk_porte_gond[g].Y = 0.0f;
	}

	if(blk_porte_count)
		m_ConsPrint((char *)"porte: %d faces, %d porte(s) possedee(s)",
			blk_porte_count, blk_porte_groupes);
}


static int man_Relief(int x, int z);


// Amene les portes dans les embrasures du manoir.
//
// Elles appartiennent au fichier de map et se tiennent donc la ou etait
// l'ancien batiment — lequel n'existe plus.
//
// Les poser ne suffit pas : il faut aussi les TOURNER. Chaque porte
// garde l'orientation qu'elle avait dans l'ancien decor, si bien qu'une
// fois translatee elle se presentait de biais, voire de dos — d'ou
// l'impression qu'elles etaient jetees au hasard. On aligne donc leur
// normale sur celle de l'embrasure avant de les mettre en place.
//
// La hauteur suit le relief. Le terrain n'est aplani que dans un rayon
// de 46 blocs : les deux tours, a 55 du centre, sont sur la pente, et
// viser « sol » y enterrait ou suspendait leur porte.
//
// Le placement est ABSOLU : on mesure le groupe et on le porte sur sa
// cible. Rappeler la fonction ne deplace donc rien de plus.
static void blk_PorteVersManoir()
{
	// x et z en blocs ; les memes reperes que le constructeur. Les trois
	// embrasures ouvrent au sud, leur normale pointe donc vers +Z.
	static const int	cible[3][2] =
	{
		{   0, 15 },
		{ -46, 38 },
		{  46, 38 }
	};
	float	s = blocksize.value;
	int	sol = (int)(-330.0f / s);
	int	g, i, v;

	for(g = 0; g < blk_porte_groupes && g < 3; g++)
	{
		float	cx = 0.0f, cy = 0.0f, cz = 0.0f;
		float	nx = 0.0f, nz = 0.0f;
		float	co, si, ln;
		float	x0, x1, y0, y1;
		float	tx, ty, tz;
		int	n = 0, nf = 0;

		for(i = 0; i < blk_porte_count; i++)
		{
			if(blk_porte[i].groupe != g)
				continue;

			nx += blk_porte[i].face->Plan.VecteurNormal.X;
			nz += blk_porte[i].face->Plan.VecteurNormal.Z;
			nf++;

			for(v = 0; v < blk_porte[i].face->NumberOfVertices; v++)
			{
				cx += blk_porte[i].origine[v].X;
				cy += blk_porte[i].origine[v].Y;
				cz += blk_porte[i].origine[v].Z;
				n++;
			}
		}

		if(n == 0 || nf == 0)
			continue;

		cx /= (float)n; cy /= (float)n; cz /= (float)n;

		// Rotation autour de Y qui amene la normale moyenne sur +Z.
		ln = (float)sqrt((double)(nx * nx + nz * nz));

		if(ln < 0.001f)
		{
			co = 1.0f; si = 0.0f;
		}
		else
		{
			nx /= ln; nz /= ln;
			// (nx,nz) -> (0,1) : c'est la transposee de la matrice qui
			// enverrait (0,1) sur (nx,nz).
			co = nz; si = -nx;
		}

		for(i = 0; i < blk_porte_count; i++)
		{
			vect_t	*vn;

			if(blk_porte[i].groupe != g)
				continue;

			for(v = 0; v < blk_porte[i].face->NumberOfVertices; v++)
			{
				float	dx = blk_porte[i].origine[v].X - cx;
				float	dz = blk_porte[i].origine[v].Z - cz;

				blk_porte[i].origine[v].X = cx + dx * co + dz * si;
				blk_porte[i].origine[v].Z = cz - dx * si + dz * co;
			}

			vn = &blk_porte[i].face->Plan.VecteurNormal;
			{
				float	ax = vn->X, az = vn->Z;

				vn->X = ax * co + az * si;
				vn->Z = -ax * si + az * co;
			}
		}

		{
			float	dx = blk_porte_gond[g].X - cx;
			float	dz = blk_porte_gond[g].Z - cz;

			blk_porte_gond[g].X = cx + dx * co + dz * si;
			blk_porte_gond[g].Z = cz - dx * si + dz * co;
		}

		// Une fois droite, on mesure la porte : c'est son bas qu'on pose
		// sur le seuil, pas son centre — une porte centree s'enfonce de
		// la moitie de sa hauteur.
		x0 = y0 = 1.0e9f;
		x1 = y1 = -1.0e9f;

		for(i = 0; i < blk_porte_count; i++)
		{
			if(blk_porte[i].groupe != g)
				continue;

			for(v = 0; v < blk_porte[i].face->NumberOfVertices; v++)
			{
				float	px = blk_porte[i].origine[v].X;
				float	py = blk_porte[i].origine[v].Y;

				if(px < x0) x0 = px;
				if(px > x1) x1 = px;
				if(py < y0) y0 = py;
				if(py > y1) y1 = py;
			}
		}

		tx = (float)cible[g][0] * s - cx;
		tz = (float)cible[g][1] * s - cz;
		ty = (float)(sol + man_Relief(cible[g][0], cible[g][1])) * s - y0;

		for(i = 0; i < blk_porte_count; i++)
		{
			if(blk_porte[i].groupe != g)
				continue;

			blk_porte[i].face->Plan.PointOnPlane.X += tx;
			blk_porte[i].face->Plan.PointOnPlane.Y += ty;
			blk_porte[i].face->Plan.PointOnPlane.Z += tz;

			for(v = 0; v < blk_porte[i].face->NumberOfVertices; v++)
			{
				blk_porte[i].origine[v].X += tx;
				blk_porte[i].origine[v].Y += ty;
				blk_porte[i].origine[v].Z += tz;
				blk_porte[i].face->Vertice[v] = blk_porte[i].origine[v];
			}
		}

		blk_porte_gond[g].X += tx;
		blk_porte_gond[g].Y += ty;
		blk_porte_gond[g].Z += tz;

		m_ConsPrint((char *)"porte %d: %d x %d blocs, posee en %d %d\n",
			g, (int)((x1 - x0) / s + 0.5f), (int)((y1 - y0) / s + 0.5f),
			cible[g][0], cible[g][1]);
	}
}


// Dessine les portes. Necessaire des que la grille remplace le decor
// d'origine : bsp_DrawMap n'est plus appele, et c'est lui qui les
// affichait.
void blk_PorteDraw()
{
	int	i;

	if(blk_porte_count == 0)
		return;

	for(i = 0; i < blk_porte_count; i++)
		gl_RenderFace(blk_porte[i].face, NULL, false,
			1.0f, 1.0f, 1.0f, 1.0f);
}


void blk_PorteHantee()
{
	float	t;
	int	i, v, g;
	float	angle[BLK_PORTE_MAX_GROUPES], dy[BLK_PORTE_MAX_GROUPES];
	float	co[BLK_PORTE_MAX_GROUPES], si[BLK_PORTE_MAX_GROUPES];

	// On garde des POINTEURS de faces. La liste est liberee a chaque
	// chargement de map : revenir sur le hub laissait le nom de map
	// inchange, donc aucun nouveau balayage, et la porte se dessinait
	// avec des sommets lus dans de la memoire rendue — d'ou la texture
	// qui partait en vrille des qu'on lancait une map.
	if(PolyList != blk_porte_liste)
	{
		blk_porte_liste = PolyList;
		blk_porte_count = 0;
		blk_porte_scan = 0;
	}

	if(MapDataFormat != MAP_POLYGONS || PolyList == NULL)
		return;

	if(blk_porte_scan == 0)
	{
		blk_porte_scan = 1;
		blk_PorteScan();

		if(manoir.value != 0.0f)
			blk_PorteVersManoir();
	}

	if(blk_porte_count == 0)
		return;

	// Effet coupe : on repose la porte a sa place exacte, une fois.
	if(doorhaunt.value == 0.0f)
	{
		static int	remise = 0;

		if(remise)
			return;

		remise = 1;

		for(i = 0; i < blk_porte_count; i++)
		for(v = 0; v < blk_porte[i].face->NumberOfVertices; v++)
			blk_porte[i].face->Vertice[v] = blk_porte[i].origine[v];

		return;
	}

	t = (float)disp_GetClock() * 0.001f;

	for(g = 0; g < blk_porte_groupes; g++)
	{
		float	rad;

		blk_PorteAgitation(t, g, &angle[g], &dy[g]);

		rad = angle[g] * 0.0174532925f;
		co[g] = (float)cos(rad);
		si[g] = (float)sin(rad);
	}

	for(i = 0; i < blk_porte_count; i++)
	{
		Face_t	*f = blk_porte[i].face;

		g = blk_porte[i].groupe;

		for(v = 0; v < f->NumberOfVertices; v++)
		{
			float	dx = blk_porte[i].origine[v].X - blk_porte_gond[g].X;
			float	dz = blk_porte[i].origine[v].Z - blk_porte_gond[g].Z;

			f->Vertice[v] = blk_porte[i].origine[v];
			f->Vertice[v].X = blk_porte_gond[g].X + dx * co[g] - dz * si[g];
			f->Vertice[v].Z = blk_porte_gond[g].Z + dx * si[g] + dz * co[g];
			f->Vertice[v].Y = blk_porte[i].origine[v].Y + dy[g];
		}

		// Le plan sert a la collision : sans ca on se cognerait a la
		// porte restee ou elle etait.
		f->Plan.VecteurNormal = GetFaceNormal(f->Vertice[0],
			f->Vertice[1], f->Vertice[2]);
		f->Plan.PointOnPlane.X = f->Vertice[0].X;
		f->Plan.PointOnPlane.Y = f->Vertice[0].Y;
		f->Plan.PointOnPlane.Z = f->Vertice[0].Z;
	}
}


/* ---------------------------------------------------------------------
   Quelques creatures lachees dans l'herbe du hub.

   Elles sont posees sur les memes triangles de sol que les brins : leur
   altitude vient donc de la geometrie, comme celle de l'herbe, et non
   d'une valeur devinee.
   --------------------------------------------------------------------- */

// Qui rode dans le pre. Melange volontaire : deux especes qui marchent,
// une momie et un rat, pour que le hub ne se lise pas comme une seule
// bestiole dupliquee.
static const int	blk_bestiaire[BLK_HERBE_CREATURES] =
{
	DEPLA, MORBAK, ZEMUMMY, FANTOME,
	SUBZERAT, MORBAK, FANTOME, MORBAK
};


static void blk_PeupleMurs();


static void blk_PoseCreature(int type, vect_t pos)
{
	ANIMENTITY	anim;
	int		i;

	// Meme appareillage que les creatures lues dans le fichier de map.
	// Sans entree dans la table de respawn leur identifiant vaudrait
	// zero, et o_FindRespawn renverrait la premiere case venue.
	for(i = 0; i < MAX_RESPAWN_OBJ; i++)
		if(RespawnTab[i].used == false)
			break;

	if(i >= MAX_RESPAWN_OBJ)
		return;

	o_ClearAnimFields(&anim);
	anim.Pos = pos;

	RespawnTab[i].list_id = pos.X + 8.0f * pos.Y + 70.0f * pos.Z;
	RespawnTab[i].entity_id = type;
	RespawnTab[i].used = true;
	RespawnTab[i].pickedup = false;
	RespawnTab[i].entity_pos = pos;
	RespawnTab[i].Timer = 0;
	RespawnTab[i].RotY = 0;

	anim.id_list = RespawnTab[i].list_id;

	o_AddEntityToList(type, -1, anim, false);
}


// Seme les creatures sur le terrain du manoir.
static void blk_PeuplerManoir()
{
	vect_t	pose[BLK_HERBE_CREATURES];
	float	s = blocksize.value;
	int	sol = (int)(-330.0f / s);
	int	essai, poses = 0;

	for(essai = 0; essai < 900 && poses < BLK_HERBE_CREATURES; essai++)
	{
		int	bx = (int)((blk_Hasard(essai, 7, 401) * 2.0f - 1.0f)
				* (float)(MAN_RAYON - 10));
		int	bz = (int)((blk_Hasard(essai, 9, 403) * 2.0f - 1.0f)
				* (float)(MAN_RAYON - 10));
		vect_t	p;
		int	deja, ok = 1;

		// Ni dans le manoir, ni dans une tour bonus.
		if(abs(bx) < 28 && abs(bz) < 26)
			continue;
		if(abs(abs(bx) - 46) < 11 && abs(bz - 30) < 11)
			continue;

		p.X = (float)bx * s;
		p.Z = (float)bz * s;
		p.Y = (float)(sol + man_Relief(bx, bz) + 2) * s;

		for(deja = 0; deja < poses; deja++)
		{
			float	dx = p.X - pose[deja].X;
			float	dz = p.Z - pose[deja].Z;

			if(dx * dx + dz * dz < (14.0f * s) * (14.0f * s))
			{
				ok = 0;
				break;
			}
		}

		if(!ok)
			continue;

		pose[poses] = p;
		blk_PoseCreature(blk_bestiaire[poses], p);
		poses++;
	}

	m_ConsPrint((char *)"manoir: %d creatures lachees sur le terrain\n", poses);
}


// Trois fantomes dans chaque map.
//
// Aucun besoin de leur trouver un sol : ils volent et traversent la
// matiere, ce qui les dispense de la contrainte qui complique le semis
// des autres creatures. On les repartit donc autour du point de depart,
// a des caps et des altitudes differents, et ils iront eux memes ou bon
// leur semble.
void blk_LacheFantomes()
{
	int	i;

	if(gIsMultiplayer)
		return;

	for(i = 0; i < 3; i++)
	{
		ANIMENTITY	anim;
		float		a = blk_Hasard(i, 61, 907) * 6.2831853f;
		float		d = 180.0f + blk_Hasard(i, 67, 911) * 460.0f;

		o_ClearAnimFields(&anim);

		anim.Pos.X = gStart.X + (float)cos((double)a) * d;
		anim.Pos.Z = gStart.Z + (float)sin((double)a) * d;
		anim.Pos.Y = gStart.Y + 40.0f
			+ blk_Hasard(i, 71, 919) * 220.0f;

		anim.Siz.X = 1.0f;
		anim.Siz.Y = 1.0f;
		anim.Siz.Z = 1.0f;

		o_AddEntityToList(FANTOME, -1, anim, false);
	}

	m_ConsPrint((char *)"fantomes: 3 laches\n");
}


void blk_PeuplerHub()
{
	vect_t	pose[BLK_HERBE_CREATURES];
	Face_t	*f;
	int	poses = 0;
	int	essai, iface;

	// Appelee une fois par chargement, juste apres que la liste des
	// entites a ete videe : pas de garde a poser, sinon revenir sur le
	// hub le laisserait desert.
	if(MapDataFormat != MAP_POLYGONS || PolyList == NULL)
		return;

	// Sur le manoir, le sol n'est plus fait de polygones.
	//
	// Les creatures etaient semees sur les faces du hub d'origine. Une
	// bonne part d'entre elles tombe HORS du terrain rebati — le journal
	// montrait des araignees en z = -85 ou x = 113, pour un terrain de
	// rayon 76 — et n'ayant plus rien sous les pieds, elles chutaient
	// sans fin. D'ou un pre desert.
	if(manoir.value != 0.0f)
	{
		blk_PeuplerManoir();
		return;
	}

	// 200 tirages suffisent largement a placer une poignee de creatures
	// en les gardant a distance les unes des autres.
	for(essai = 0; essai < 400 && poses < BLK_HERBE_CREATURES; essai++)
	{
		int	cible = (int)(blk_Hasard(essai, 13, 101) * 40.0f);
		int	vu = 0;

		iface = 0;

		for(f = PolyList; f; f = f->Next)
		{
			Point_t	*A, *B, *C;
			float	u, w;
			vect_t	p;
			int	deja, ok;

			if(blk_HerbeFaceSol(f) == false)
				continue;

			iface++;

			if(vu++ < cible % 6)
				continue;

			A = &f->Vertice[0];
			B = &f->Vertice[1];
			C = &f->Vertice[2];

			u = blk_Hasard(essai, iface, 211);
			w = blk_Hasard(essai, iface, 307);

			if(u + w > 1.0f)
			{
				u = 1.0f - u;
				w = 1.0f - w;
			}

			p.X = A->X + (B->X - A->X) * u + (C->X - A->X) * w;
			p.Y = A->Y + (B->Y - A->Y) * u + (C->Y - A->Y) * w;
			p.Z = A->Z + (B->Z - A->Z) * u + (C->Z - A->Z) * w;

			// Un peu au dessus du sol : elles retombent dessus a la
			// premiere image, plutot que de naitre encastrees.
			p.Y += 25.0f;

			ok = 1;

			for(deja = 0; deja < poses; deja++)
			{
				float	dx = p.X - pose[deja].X;
				float	dz = p.Z - pose[deja].Z;

				if(dx * dx + dz * dz < 350.0f * 350.0f)
				{
					ok = 0;
					break;
				}
			}

			// Et pas sur le pas de la porte du joueur.
			{
				float	dx = p.X - gStart.X;
				float	dz = p.Z - gStart.Z;

				if(dx * dx + dz * dz < 420.0f * 420.0f)
					ok = 0;
			}

			if(ok)
			{
				pose[poses] = p;
				blk_PoseCreature(blk_bestiaire[poses], p);
				poses++;
			}

			break;
		}
	}

	if(poses)
		m_ConsPrint((char *)"herbe: %d creatures lachees dans le pre\n", poses);

	blk_PeupleMurs();
}


// Des araignees au pied des murs de l'edifice.
//
// Semees dans l'herbe elles n'auraient aucune raison d'aller grimper :
// on les pose contre une paroi verticale, a portee de leur accrochage.
static void blk_PeupleMurs()
{
	Face_t	*f;
	int	poses = 0;
	int	saut = 0;

	if(MapDataFormat != MAP_POLYGONS || PolyList == NULL)
		return;

	for(f = PolyList; f && poses < BLK_HERBE_ARAIGNEES; f = f->Next)
	{
		vect_t	p;
		float	haut = -1e30f, bas = 1e30f;
		int	v;

		// Une paroi verticale, et assez haute pour qu'y grimper se
		// voie.
		if(f->Plan.VecteurNormal.Y > 0.25f
			|| f->Plan.VecteurNormal.Y < -0.25f)
			continue;

		for(v = 0; v < f->NumberOfVertices; v++)
		{
			if(f->Vertice[v].Y > haut) haut = f->Vertice[v].Y;
			if(f->Vertice[v].Y < bas) bas = f->Vertice[v].Y;
		}

		if(haut - bas < 60.0f)
			continue;

		// Une paroi sur trente : sinon elles se retrouvent toutes
		// collees au meme mur.
		if(++saut % 30)
			continue;

		p.X = p.Y = p.Z = 0.0f;
		for(v = 0; v < f->NumberOfVertices; v++)
		{
			p.X += f->Vertice[v].X;
			p.Y += f->Vertice[v].Y;
			p.Z += f->Vertice[v].Z;
		}
		p.X /= (float)f->NumberOfVertices;
		p.Y /= (float)f->NumberOfVertices;
		p.Z /= (float)f->NumberOfVertices;

		// Legerement DEVANT la paroi, du cote ou elle regarde.
		p.X += f->Plan.VecteurNormal.X * 14.0f;
		p.Y  = bas + 12.0f;
		p.Z += f->Plan.VecteurNormal.Z * 14.0f;

		blk_PoseCreature(MORBAK, p);
		poses++;
	}

	if(poses)
		m_ConsPrint((char *)"murs: %d araignees posees contre l'edifice",
			poses);
}

hBool blk_IsReady()
{
	return blk_ready;
}

hBool blk_CelBegin()
{
	{
		static int	dit = 0;

		if(dit == 0)
		{
			dit = 1;
			fprintf(stderr, "cel: blockonly=%g blocktoon=%g vbo=%d\n",
				blockonly.value, blocktoon.value, (int)gfx_caps.has_vbo);
		}
	}

	if(blockonly.value == 0.0f || blocktoon.value == 0.0f)
		return false;

	if(gfx_caps.has_vbo == false)
		return false;

	if(blk_cel_tente == 0)
	{
		blk_cel_tente = 1;
		blk_cel_prog = gfx_BuildProgram(blk_cel_vs, blk_cel_fs);

		if(blk_cel_prog)
		{
			blk_cel_u_tex = GFX_GetUniformLocation(blk_cel_prog, "u_tex");
			blk_cel_u_time = GFX_GetUniformLocation(blk_cel_prog, "u_time");
			m_ConsPrint((char *)"block: eclairage unifie pour portes et plateformes");
		}
		else
			m_ConsPrint((char *)"block: eclairage unifie indisponible");
	}

	if(blk_cel_prog == 0)
		return false;

	GFX_UseProgram(blk_cel_prog);

	if(blk_cel_u_tex >= 0) GFX_Uniform1i(blk_cel_u_tex, 0);
	if(blk_cel_u_time >= 0) GFX_Uniform1f(blk_cel_u_time, gTotalTime_msec * 0.001f);

	return true;
}

void blk_CelEnd()
{
	GFX_UseProgram(0);
}


// Marque chaque projectile par un cube plein, dessine en direct comme
// le cube de selection de l'editeur.
//
// C'est un test propose par Julien, et il tranche une question a lui
// seul : si le cube apparait, l'entite existe, sa position est bonne et
// elle atteint bien l'etape de rendu — le defaut est alors dans son
// modele. Si rien n'apparait, elle est ecartee avant, et c'est du cote
// de o_RenderEntitiesList qu'il faut chercher.
void blk_MarqueProjectiles()
{
	pEntity	Ent;
	float	r = blocksize.value * 0.25f;

	if(blk_ready == false)
		return;

	glDisable(GL_TEXTURE_2D);
	glDisable(GL_LIGHTING);
	glDepthMask(GL_FALSE);
	glDisable(GL_BLEND);

	for(Ent = gEntitiesList; Ent; Ent = Ent->Next)
	{
		float	x, y, z;

		// Le modele d'arme tenu par le joueur est une entite comme les
		// autres, mais son parent est le personnage et sa position
		// reste fixe : c'est lui qu'on voyait fige au plafond, pas le
		// projectile lance.
		if(Ent->player_holded || Ent->parent_id == PERSO)
			continue;

		// Une entite restee a l'origine du monde n'a jamais ete placee.
		// La map etant entierement sous Y = 0, elle apparait « tout en
		// haut » et se confond avec un projectile fige : c'est ce que
		// Julien voyait.
		if(Ent->ent_anim.Pos.X == 0.0f && Ent->ent_anim.Pos.Y == 0.0f
			&& Ent->ent_anim.Pos.Z == 0.0f)
			continue;

		if(Ent->entity_id != BOMBE && Ent->entity_id != FLECHE
			&& Ent->entity_id != SMOKE && Ent->entity_id != SPIKE
			&& Ent->entity_id != EXPLOSION)
			continue;

		x = Ent->ent_anim.Pos.X;
		y = Ent->ent_anim.Pos.Y;
		z = Ent->ent_anim.Pos.Z;

		// Une couleur par nature de projectile, pour les distinguer
		// d'un coup d'oeil.
		if(Ent->entity_id == FLECHE)		glColor4f(0.3f, 1.0f, 0.3f, 1.0f);
		else if(Ent->entity_id == BOMBE)	glColor4f(1.0f, 0.4f, 0.1f, 1.0f);
		else if(Ent->entity_id == SMOKE)	glColor4f(0.8f, 0.8f, 1.0f, 1.0f);
		else					glColor4f(1.0f, 1.0f, 0.2f, 1.0f);

		glBegin(GL_QUADS);
		glVertex3f(x-r,y-r,z-r); glVertex3f(x+r,y-r,z-r);
		glVertex3f(x+r,y+r,z-r); glVertex3f(x-r,y+r,z-r);

		glVertex3f(x-r,y-r,z+r); glVertex3f(x+r,y-r,z+r);
		glVertex3f(x+r,y+r,z+r); glVertex3f(x-r,y+r,z+r);

		glVertex3f(x-r,y-r,z-r); glVertex3f(x-r,y-r,z+r);
		glVertex3f(x-r,y+r,z+r); glVertex3f(x-r,y+r,z-r);

		glVertex3f(x+r,y-r,z-r); glVertex3f(x+r,y-r,z+r);
		glVertex3f(x+r,y+r,z+r); glVertex3f(x+r,y+r,z-r);

		glVertex3f(x-r,y+r,z-r); glVertex3f(x+r,y+r,z-r);
		glVertex3f(x+r,y+r,z+r); glVertex3f(x-r,y+r,z+r);

		glVertex3f(x-r,y-r,z-r); glVertex3f(x+r,y-r,z-r);
		glVertex3f(x+r,y-r,z+r); glVertex3f(x-r,y-r,z+r);
		glEnd();
	}

	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glDepthMask(GL_TRUE);
	glEnable(GL_TEXTURE_2D);

	// Releve une fois par seconde : qui sont les projectiles vivants,
	// ou sont-ils, et leur position change-t-elle ?
	{
		static float	h = 0.0f;
		static int	dit = 0;

		h += gFrameTime_msec;

		// Le releve ne consomme son quota que lorsqu'un projectile
		// existe reellement : sinon les vingt premieres secondes de
		// jeu l'epuisent avant le moindre tir, ce qui est arrive.
		if(h > 500.0f && dit < 200)
		{
			int	vus = 0;

			h = 0.0f;

			for(Ent = gEntitiesList; Ent; Ent = Ent->Next)
			{
				if(Ent->entity_id != BOMBE && Ent->entity_id != FLECHE
					&& Ent->entity_id != SMOKE)
					continue;

				vus++;
				dit++;

				fprintf(stderr, "projectile vivant: id %d parent %d "
					"tenu %d en (%.0f,%.0f,%.0f) vitesse (%.2f,%.2f,%.2f)\n",
					Ent->entity_id, Ent->parent_id,
					(int)Ent->player_holded,
					Ent->ent_anim.Pos.X, Ent->ent_anim.Pos.Y,
					Ent->ent_anim.Pos.Z,
					Ent->ent_anim.Pos_Vel.X, Ent->ent_anim.Pos_Vel.Y,
					Ent->ent_anim.Pos_Vel.Z);
			}

			(void)vus;
		}
	}
}

void blk_ProcessInput()
{
	static hBool	place_was_down = false;
	static hBool	remove_was_down = false;
	static hBool	cycle_was_down = false;
	static hBool	blockify_was_down = false;
	static hBool	only_was_down = false;

	hBool		blockify_down;
	hBool		only_down;
	hBool		pad_place = false;
	hBool		pad_remove = false;
	hBool		pad_cycle = false;
	hBool		pad_blockify = false;
	vect_t		dir;
	float		reach;
	int		hx, hy, hz;
	int		px, py, pz;
	hBool		place_down;
	hBool		remove_down;
	hBool		cycle_down;
	hBool		touched;

	// Avant toute chose : rattraper une chute hors de la map. Doit
	// tourner meme sans blocs poses.
	blk_CheckFall();

	// Le decor se recoud : les cavites creusees pendant la partie se
	// rebouchent au bout d'une vingtaine de secondes.
	blk_ReparationProcess();
	blk_EtatProcess();


	// Lave sous les pieds : elle brule. En mode cubise la lave est un
	// bloc, elle ne passe donc plus par la collision de faces BSP qui
	// infligeait les degats a l'origine.
	if(blk_ready && ProgramState == PS_GAME)
	{
		static float	burn_delay = 0.0f;
		int		fx, fy, fz;
		int		d;

		burn_delay -= gFrameTime_msec;

		{
			pEntity	PlayerEnt = o_FindEntity(PERSO);
			vect_t	pieds = gCamera.Pos;

			// Les pieds se prennent sur l'entite, pas sur la camera :
			// celle-ci est placee a Pos.Y + 0,8 x rayon, donc partir
			// d'elle et retirer un rayon tombait au niveau du ventre.
			// La sonde le montrait sans ambiguite — la cellule sous les
			// pieds etait rapportee vide alors qu'on marchait sur du
			// solide, et la lave ne brulait plus.
			if(PlayerEnt)
			{
				pieds = PlayerEnt->ent_anim.Pos;
				pieds.Y -= PlayerEnt->Radius.Y * 0.95f;
			}

			blk_WorldToBlock(pieds, &fx, &fy, &fz);

			// Sonde bornee : on veut voir ce qu'il y a reellement sous
			// les pieds, plutot que de supposer.
			{
				static float	h = 0.0f;
				static int	dit = 0;

				h += gFrameTime_msec;

				if(h > 1000.0f && dit < 8)
				{
					h = 0.0f; dit++;

					if(PlayerEnt)
						fprintf(stderr, "joueur: rayon Y %.1f (hauteur %.1f), "
							"bloc %.0f, soit %.2f blocs\n",
							PlayerEnt->Radius.Y, PlayerEnt->Radius.Y * 2.0f,
							blocksize.value,
							PlayerEnt->Radius.Y * 2.0f / blocksize.value);

					fprintf(stderr, "pieds: (%d,%d,%d) type %d, dessous %d, vie %d\n",
						fx, fy, fz, (int)blk_Get(fx, fy, fz),
						(int)blk_Get(fx, fy - 1, fz),
						PlayerEnt ? PlayerEnt->health : -1);
				}
			}

			// La cellule des pieds ET celle juste dessous. Une seule ne
			// suffit pas : quand on se tient SUR la nappe, le point des
			// pieds tombe dans l'air juste au dessus, et la lave ne
			// brulait plus. Deux cellules restent assez etroit pour ne
			// pas rattraper la nappe voisine d'une passerelle, qui
			// etait le defaut d'origine.
			if((blk_Get(fx, fy, fz) == BLK_LAVA
				|| blk_Get(fx, fy - 1, fz) == BLK_LAVA)
				&& burn_delay <= 0.0f)
			{
				burn_delay = 400.0f;

				if(PlayerEnt)
				{
					static int	dit = 0;

					PlayerHurt(PlayerEnt, 8);

					if(dit < 10)
					{
						dit++;
						fprintf(stderr, "lave: brulure en (%d,%d,%d), "
							"vie %d\n", fx, fy, fz, PlayerEnt->health);
					}
				}
			}

			(void)d;
		}
	}

	// Bloc de sortie sous les pieds : on change de map. Le chargement
	// est differe a la fin de la fonction, pour ne pas liberer la map
	// au milieu du traitement des entrees.
	if(blk_ready && blk_pending_map < 0)
	{
		int	fx, fy, fz;

		blk_WorldToBlock(gCamera.Pos, &fx, &fy, &fz);

		// La camera est a hauteur des yeux, soit environ trois blocs
		// au dessus des pieds : tester la seule cellule du dessous ne
		// voyait jamais le sol.
		{
			int	d;

			for(d = 0; d <= 5; d++)
			{
				if(blk_Get(fx, fy - d, fz) != BLK_SORTIE)
					continue;

				blk_pending_map = (game_MapID + 1) % 9;
				m_ConsPrint((char *)"block: sortie, passage a la map %d",
					blk_pending_map);
				break;
			}
		}
	}

	if(blk_pending_map >= 0)
	{
		int	target = blk_pending_map;

		blk_pending_map = -1;
		game_GotoMap(target);
		return;
	}

	if(blk_ready == false)
		return;

	// Ne pas construire pendant qu'on tape dans la console.
	if(IsConsoleActive)
		return;

	// Rotation au clavier. Le moteur ne l'offrait que par la souris ou
	// le stick droit : sans souris on ne pouvait plus s'orienter du
	// tout, ce qui rend le jeu injouable au seul clavier et empeche
	// tout pilotage automatise. Actif dans les deux modes.
#ifdef H_LINUX
	{
		pEntity	Player = o_FindEntity(PERSO);
		// Environ 90 degres par seconde. La valeur precedente en
		// donnait 448 : une pression d'une seconde faisait plus d'un
		// tour complet, ce qui rend toute orientation impossible.
		float	pas = gFrameTime_msec * 0.09f;

		if(IN_IsPressed(SDL_SCANCODE_J))	r_TourneY(&gCamera, -pas, Player);
		if(IN_IsPressed(SDL_SCANCODE_L))	r_TourneY(&gCamera,  pas, Player);
		if(IN_IsPressed(SDL_SCANCODE_I))	r_TourneX(&gCamera, -pas * 0.6f, Player);
		if(IN_IsPressed(SDL_SCANCODE_K))	r_TourneX(&gCamera,  pas * 0.6f, Player);

		// Saut. gk_jump vaut 257, c'est-a-dire K_MAXKEYS+1 : le BOUTON
		// DROIT DE LA SOURIS. Aucune touche du clavier ne pouvait donc
		// sauter, ce qui explique qu'on avancait sans jamais franchir
		// une marche. H saute, en front montant comme le fait l'entree
		// d'origine (JumpPossible).
		if(IN_IsPressed(SDL_SCANCODE_H))
		{
			if(Player && blk_saut_arme)
			{
				JumpCreature(PERSO);
				Player->JumpPossible = false;
				blk_saut_arme = false;
				blk_saut_y0 = Player->ent_anim.Pos.Y;
				blk_saut_hmax = 0.0f;
				blk_saut_encours = true;
			}
		}
		else
		{
			blk_saut_arme = true;
			if(Player)
				Player->JumpPossible = true;
		}

		// Mesure de la hauteur de saut. La cartographie doit savoir
		// combien de blocs le joueur franchit reellement, sinon elle
		// declare infranchissable une marche qu'il monte sans peine.
		if(blk_saut_encours && Player)
		{
			float	h = Player->ent_anim.Pos.Y - blk_saut_y0;

			if(h > blk_saut_hmax)
				blk_saut_hmax = h;

			if(Player->JumpPossible && h <= 0.5f && blk_saut_hmax > 0.5f)
			{
				fprintf(stderr, "saut: %.1f unites, soit %.2f blocs\n",
					blk_saut_hmax, blk_saut_hmax / blocksize.value);
				blk_saut_encours = false;
			}
		}

		// Inventaire des entites, une fois par map. Sans lui on ne sait
		// pas si un objectif manque parce qu'il est injoignable ou
		// parce qu'il n'a jamais ete cree.
		// Deux inventaires : au premier affichage, puis dix secondes
		// plus tard. Les objets a ramasser ne naissent pas au
		// chargement mais apres un delai de reapparition — un seul
		// releve, pris trop tot, les compte a zero a tort.
		// Le recensement se refait a CHAQUE map.
		//
		// Il ne s'armait que deux fois en tout, si bien qu'apres un
		// « map h1m1 » aucun chiffre ne sortait — et la question posee
		// (« ou sont les morbaks de h1m1 ») restait sans reponse.
		if(strcmp(blk_inventaire_map, mapfile.string) != 0)
		{
			strncpy(blk_inventaire_map, mapfile.string,
				sizeof(blk_inventaire_map) - 1);
			blk_inventaire_map[sizeof(blk_inventaire_map) - 1] = '\0';
			blk_inventaire_fait = 0;
			blk_inventaire_horloge = 0.0f;
		}

		blk_inventaire_horloge += gFrameTime_msec;

		if((blk_inventaire_fait == 0 && gEntitiesList)
			|| (blk_inventaire_fait == 1 && blk_inventaire_horloge > 10000.0f))
		{
			int	compte[64];
			int	k;
			pEntity	Cur;

			blk_inventaire_fait++;

			for(k = 0; k < 64; k++) compte[k] = 0;

			for(Cur = gEntitiesList; Cur; Cur = Cur->Next)
				if(Cur->entity_id >= 0 && Cur->entity_id < 64)
					compte[Cur->entity_id]++;

			fprintf(stderr, "entites:");
			for(k = 0; k < 64; k++)
				if(compte[k]) fprintf(stderr, " id%d x%d", k, compte[k]);
			fprintf(stderr, "\n");
			// La table de reapparition dit ce que la map contient
			// vraiment, avant tout delai : c'est elle qui tranche si
			// une lettre manque au fichier ou n'est pas encore sortie.
			{
				int	r[64], sec[64];

				for(k = 0; k < 64; k++) { r[k] = 0; sec[k] = 0; }

				for(k = 0; k < gNb_Respawn; k++)
					if(RespawnTab[k].entity_id >= 0
						&& RespawnTab[k].entity_id < 64)
					{
						r[RespawnTab[k].entity_id]++;
						if(RespawnTab[k].pickedup)
							sec[RespawnTab[k].entity_id] =
								(int)RespawnTab[k].Timer;
					}

				fprintf(stderr, "respawn: %d entrees :", gNb_Respawn);
				for(k = 0; k < 64; k++)
					if(r[k]) fprintf(stderr, " id%d x%d(delai %d)",
						k, r[k], sec[k]);
				fprintf(stderr, "\n");
			}

			fprintf(stderr, "entites: lettres H A L O W E N = %d %d %d %d %d %d %d\n",
				compte[H], compte[A], compte[L], compte[O],
				compte[W], compte[E], compte[N]);

			// Ou sont reellement les morbaks, et sous quel regime de
			// collision. Le recensement dit qu'ils existent ; s'ils ne
			// se voient pas, c'est qu'ils sont ailleurs — au fond du
			// vide, par exemple, quand blockonly reste arme sur une map
			// sans le moindre bloc. Le releve est fait deux fois, au
			// chargement puis dix secondes plus tard : c'est l'ecart
			// entre les deux qui dit s'ils tombent.
			fprintf(stderr, "morbak: blockonly %.0f manoir %.0f :",
				blockonly.value, manoir.value);
			{
				int	vus = 0;

				for(Cur = gEntitiesList; Cur && vus < 6; Cur = Cur->Next)
					if(Cur->entity_id == MORBAK)
					{
						fprintf(stderr, " (%.0f,%.0f,%.0f)",
							Cur->ent_anim.Pos.X,
							Cur->ent_anim.Pos.Y,
							Cur->ent_anim.Pos.Z);
						vus++;
					}
			}
			fprintf(stderr, "\n");
		}

		// Compteur de charge : combien de collisions de blocs par
		// seconde, et combien de cellules testees. Un freeze devant une
		// porte doit se voir ici, pas se deviner.
		{
			static float	horloge = 0.0f;

			horloge += gFrameTime_msec;

			if(horloge > 1000.0f)
			{
				int	n = 0;
				pEntity	E;

				for(E = gEntitiesList; E; E = E->Next) n++;

				horloge = 0.0f;

				if(blk_solid_cellules > 2000000)
					fprintf(stderr, "charge: %d entites, %ld collisions, "
						"%ld cellules testees en 1 s\n",
						n, blk_clip_appels, blk_solid_cellules);

				blk_clip_appels = 0;
				blk_solid_cellules = 0;
			}
		}

		// Enregistrement de la partie jouee. Julien : « tu vas me
		// regarder jouer une map et tu vas partir de cette
		// cartographie la ». Sa trajectoire est un bien meilleur point
		// de depart que mes tatonnements : elle passe par ou il faut,
		// dans l'ordre, et elle prouve que le passage existe.
		{
			int	jx, jy, jz;
			vect_t	pieds = gCamera.Pos;

			if(Player)
				pieds.Y -= Player->Radius.Y;

			blk_WorldToBlock(pieds, &jx, &jy, &jz);

			if(jx != blk_trace_x || jy != blk_trace_y || jz != blk_trace_z)
			{
				blk_trace_x = jx; blk_trace_y = jy; blk_trace_z = jz;

				if(blk_trace_f == NULL)
				{
					char	tc[512];

					snprintf(tc, sizeof(tc), "%s/.halloween/joue-map%d.txt",
						blk_DossierUtilisateur(),
						(int)startmap.value);
					blk_trace_f = fopen(tc, "a");
				}

				if(blk_trace_f)
				{
					fprintf(blk_trace_f, "%d %d %d %.0f\n",
						jx, jy, jz, Player ? Player->ent_anim.Rot.Y : 0.0f);
					fflush(blk_trace_f);
				}
			}
		}

		// U : pilote automatique.
		if(IN_IsPressed(SDL_SCANCODE_U))
		{
			if(blk_auto_arme)
			{
				blk_auto_arme = false;
				blk_auto_on = !blk_auto_on;
				blk_auto_nb = 0;

				if(blk_auto_on && blk_auto_journal == NULL)
				{
					char	jc[512];

					snprintf(jc, sizeof(jc), "%s/.halloween/route-map%d.txt",
						blk_DossierUtilisateur(),
						(int)startmap.value);
					blk_auto_journal = fopen(jc, "w");
				}

				fprintf(stderr, "pilote: %s\n",
					blk_auto_on ? "en route" : "arrete");

				if(blk_auto_on == false && blk_auto_journal)
				{
					fflush(blk_auto_journal);
				}
			}
		}
		else
			blk_auto_arme = true;

		if(blk_auto_on)
			blk_AutoPilote();

		// Y : cartographie de navigation dans la grille.
		if(IN_IsPressed(SDL_SCANCODE_Y))
		{
			if(blk_carto_arme)
			{
				blk_carto_arme = false;
				blk_Cartographie();
			}
		}
		else
			blk_carto_arme = true;
	}
#endif

	// Le menu passe avant tout : quand il est ouvert, il consomme les
	// entrees et rien d'autre ne doit reagir.
	if(blk_MenuInput())
		return;

	// En mode jeu, on ne construit pas.
	if(editmode.value == 0.0f)
		return;

#ifdef H_LINUX
	// Manette Xbox : les croix, A/B/X/Y, gachettes et gachettes hautes
	// sont deja prises par le jeu. Restent les clics de sticks et
	// Back/Start, qu'on utilise pour la construction.
	{
		extern hBool	gControllerButtons[];

		pad_place = gControllerButtons[SDL_CONTROLLER_BUTTON_RIGHTSTICK];
		pad_remove = gControllerButtons[SDL_CONTROLLER_BUTTON_LEFTSTICK];
		pad_cycle = gControllerButtons[SDL_CONTROLLER_BUTTON_BACK];
		pad_blockify = gControllerButtons[SDL_CONTROLLER_BUTTON_START];
	}

	place_down = IN_IsPressed(SDL_SCANCODE_G) || pad_place;
	remove_down = IN_IsPressed(SDL_SCANCODE_B) || pad_remove;
	cycle_down = IN_IsPressed(SDL_SCANCODE_T) || pad_cycle;
	blockify_down = IN_IsPressed(SDL_SCANCODE_Y) || pad_blockify;
	only_down = IN_IsPressed(SDL_SCANCODE_U);

	// F1 : bascule jouer / editer.
	{
		static hBool	toggle_was_down = false;
		hBool		toggle_down = IN_IsPressed(SDL_SCANCODE_F1);

		if(toggle_down && toggle_was_down == false)
		{
			editmode.value = 0.0f;
			m_ConsPrint((char *)"mode JEU");
		}

		toggle_was_down = toggle_down;
	}
#else
	place_down = false;
	remove_down = false;
	cycle_down = false;
	blockify_down = false;
	only_down = false;
#endif

	// Y : cubise la geometrie BSP autour du joueur.
	if(blockify_down && blockify_was_down == false)
		blk_Blockify(gCamera.Pos, 16);
	blockify_was_down = blockify_down;

	// U : bascule la collision BSP, sans quoi un tunnel creuse dans les
	// cubes reste infranchissable.
	if(only_down && only_was_down == false)
	{
		blockonly.value = (blockonly.value != 0.0f) ? 0.0f : 1.0f;
		m_ConsPrint((char *)"block: collision BSP %s",
			blockonly.value ? "IGNOREE (on peut creuser)" : "active");
	}
	only_was_down = only_down;

	if(cycle_down && cycle_was_down == false)
	{
		// La selection parcourt toute la palette — types integres puis
		// textures recuperees de la map — et se prolonge sur les
		// entites.
		blk_current_type++;

		if(blk_current_type >= blk_type_count + BLK_ENTITY_COUNT)
			blk_current_type = BLK_PIERRE;

		m_ConsPrint((char *)"block: %s", blk_SelectionName());
	}
	cycle_was_down = cycle_down;

	if((place_down && place_was_down == false) ||
	   (remove_down && remove_was_down == false))
	{
		dir = blk_ViewDir();
		reach = blocksize.value * 8.0f;

		touched = blk_RayCast(gCamera.Pos, dir, reach, &hx, &hy, &hz, &px, &py, &pz);

		if(remove_down)
		{
			if(touched)
				blk_Edit(hx, hy, hz, BLK_AIR);
		}
		else
		{
			if(touched)
			{
				// Pose sur la face visee.
				if(blk_CellFreeForPlayer(px, py, pz))
				{
					if(blk_current_type >= blk_type_count)
						blk_SpawnEntity(blk_current_type - blk_type_count, px, py, pz);
					else
						blk_Edit(px, py, pz, (byte)blk_current_type);
				}
			}
			else
			{
				int	tx, ty, tz;

				// Rien droit devant : on tente d'abord de
				// s'accrocher a une surface rencontree le long
				// de la visee — c'est ce qui permet de
				// prolonger un sol au dessus du vide.
				if(blk_RayAttach(gCamera.Pos, dir, reach, &tx, &ty, &tz) == false)
				{
					// Vraiment rien : pose a portee fixe,
					// sinon impossible de demarrer dans un
					// monde vide.
					vect_t	target;
					float	dist = blocksize.value * 3.0f;

					target.X = gCamera.Pos.X + dir.X * dist;
					target.Y = gCamera.Pos.Y + dir.Y * dist;
					target.Z = gCamera.Pos.Z + dir.Z * dist;

					blk_WorldToBlock(target, &tx, &ty, &tz);
				}

				if(blk_CellFreeForPlayer(tx, ty, tz))
				{
					if(blk_current_type >= blk_type_count)
						blk_SpawnEntity(blk_current_type - blk_type_count, tx, ty, tz);
					else
						blk_Edit(tx, ty, tz, (byte)blk_current_type);
				}
			}
		}
	}

	place_was_down = place_down;
	remove_was_down = remove_down;
}



//======================================================================
//	Journal d'editions
//
//	On ne sauvegarde pas les chunks mais la suite des modifications
//	volontaires. La cubisation etant deterministe, base + journal
//	redonne exactement le monde, pour quelques octets par edition au
//	lieu de plusieurs megaoctets. C'est aussi la forme exacte dont le
//	serveur aura besoin pour synchroniser : une edition est un
//	evenement, pas un etat. Voir ROADMAP.md.
//======================================================================

#define BLK_JOURNAL_MAGIC	"# halloween world journal v2"

static FILE	*blk_journal = NULL;
static char	blk_journal_map[256] = { 0 };


// Repertoire des mondes. Il ne peut PAS etre dans le bundle : l'app est
// signee avec com.apple.security.app-sandbox, et un programme sandboxe
// n'a pas le droit d'ecrire chez lui. Sous sandbox, HOME pointe deja sur
// le conteneur de l'application, donc ce chemin y atterrit tout seul.
// Repertoire de donnees de l'utilisateur.
//
// HOME n'existe pas sous Windows : les quatre endroits qui s'en servaient
// y retombaient sur ".", c'est-a-dire le repertoire d'installation, que
// Steam peut rendre inaccessible en ecriture. On prend donc APPDATA sous
// Windows, HOME ailleurs.
const char *blk_DossierUtilisateur()
{
	const char	*d;

#ifdef _WIN32
	d = getenv("APPDATA");
	if(!d || !*d)
		d = getenv("USERPROFILE");
#else
	d = getenv("HOME");
#endif

	if(!d || !*d)
		d = ".";

	return d;
}


static void blk_JournalDir(char *out, int size)
{
	const char	*home = blk_DossierUtilisateur();

	if(home && *home && strcmp(home, ".") != 0)
		snprintf(out, size, "%s/.halloween", home);
	else
		snprintf(out, size, "%s%s", SYSDIR, SVGDIR);

#ifdef _WIN32
	_mkdir(out);
#else
	mkdir(out, 0755);
#endif
}


// <repertoire des mondes>/<nom de map>.journal
static void blk_JournalPath(char *out, int size)
{
	char	dir[400];
	char	base[256];
	char	*dot;

	strncpy(base, mapfile.string, sizeof(base) - 1);
	base[sizeof(base) - 1] = '\0';

	dot = strrchr(base, '.');
	if(dot)
		*dot = '\0';

	blk_JournalDir(dir, sizeof(dir));

	snprintf(out, size, "%s/%s.journal", dir, base);
}


static void blk_JournalClose()
{
	if(blk_journal)
	{
		fclose(blk_journal);
		blk_journal = NULL;
	}

	blk_journal_map[0] = '\0';
}


static hBool blk_JournalOpen()
{
	char	path[512];
	hBool	fresh;

	// Changement de map : le journal precedent ne s'applique plus.
	if(blk_journal && strcmp(blk_journal_map, mapfile.string) != 0)
		blk_JournalClose();

	if(blk_journal)
		return true;

	blk_JournalPath(path, sizeof(path));

	{
		FILE	*probe = fopen(path, "r");

		fresh = (probe == NULL) ? true : false;
		if(probe)
			fclose(probe);
	}

	blk_journal = fopen(path, "a");
	if(blk_journal == NULL)
	{
		m_ConsPrint((char *)"block: journal non ouvrable (%s)", path);
		return false;
	}

	if(fresh)
		fprintf(blk_journal, "%s\n", BLK_JOURNAL_MAGIC);

	m_ConsPrint((char *)"block: journal %s", path);

	strncpy(blk_journal_map, mapfile.string, sizeof(blk_journal_map) - 1);

	return true;
}


// Ecrit l'etat courant d'une cellule dans le journal.
static void blk_Journalise(int x, int y, int z)
{
	// Plus rien n'est ecrit ICI.
	//
	// Une ligne par changement faisait 2,4 Mo pour 44 655 cases, et le
	// fichier ne cessait de croitre. On note seulement qu'il y a de quoi
	// ecrire ; blk_EtatProcess s'en charge de loin en loin.
	(void)x; (void)y; (void)z;

	blk_etat_sale = true;
}


/************************************************************************
 *	Reparation du decor						*
 *									*
 *	Les explosions et les coups de massue creusent la grille pour de	*
 *	bon. Au bout de quelques minutes la map centrale finissait en	*
 *	gruyere, et rien ne la remettait d'aplomb sinon un rechargement.	*
 *	Chaque bloc detruit EN JEU est donc note avec sa matiere et sa	*
 *	forme, puis remis en place au bout d'un moment.			*
 *									*
 *	Rien n'est note en mode edition : la, casser un bloc est une	*
 *	decision, pas un degat, et le voir repousser serait insupportable.	*
 ************************************************************************/

#define BLK_MAX_REPARE		8192
#define BLK_DELAI_REPARE	22000.0f

typedef struct
{
	int	x, y, z;
	byte	type;
	byte	shape;
	float	delai;
	hBool	used;

} blkrepare_t;

static blkrepare_t	blk_repare[BLK_MAX_REPARE];
static int		blk_repare_curseur = 0;
static int		blk_repare_nb = 0;


// Note un bloc sur le point d'etre detruit. A appeler AVANT de l'effacer,
// puisqu'on releve la matiere qu'il portait.
static void blk_NoteDegat(int x, int y, int z)
{
	byte	ancien;
	blkrepare_t	*e;

	ancien = blk_Get(x, y, z);

	// Rien a reparer, et surtout : une cellule deja vide est soit du vide
	// d'origine, soit un degat DEJA note — on ne peut pas le noter deux
	// fois, ce qui evite d'avoir a chercher les doublons.
	if(ancien == BLK_AIR)
		return;

	e = &blk_repare[blk_repare_curseur];

	// Table pleine : la plus ancienne entree est rebouchee tout de suite
	// pour laisser la place. On perd l'etalement, pas le decor.
	if(e->used)
	{
		if(blk_Get(e->x, e->y, e->z) == BLK_AIR)
		{
			blk_SetShaped(e->x, e->y, e->z, e->type, e->shape);
			blk_Journalise(e->x, e->y, e->z);
		}
		blk_repare_nb--;
	}

	e->x = x;
	e->y = y;
	e->z = z;
	e->type = ancien;
	e->shape = blk_GetShape(x, y, z);
	e->used = true;

	// Un peu d'etalement, tire de la position : un cratere entier qui se
	// referme d'un coup fait un a-coup visuel et un a-coup de maillage.
	// Etale, le decor se recoud.
	e->delai = BLK_DELAI_REPARE + blk_Hasard(x, z, 4391 + y) * 6000.0f;

	blk_repare_nb++;
	blk_repare_curseur = (blk_repare_curseur + 1) % BLK_MAX_REPARE;
}


// Une cellule est-elle occupee par quelqu'un ? On ne rebouche pas sous
// les pieds du joueur ni dans une creature : ce serait l'emmurer.
static hBool blk_CelluleOccupee(int x, int y, int z)
{
	float	s = blocksize.value;
	pEntity	Ent;
	float	bx, by, bz;

	if(s <= 0.0f)
		return false;

	bx = ((float)x + 0.5f) * s;
	by = ((float)y + 0.5f) * s;
	bz = ((float)z + 0.5f) * s;

	for(Ent = gEntitiesList; Ent; Ent = Ent->Next)
	{
		if(Ent->entity_id != PERSO && Ent->entity_id != DEPLA
			&& Ent->entity_id != MORBAK && Ent->entity_id != ZEBAT
			&& Ent->entity_id != SUBZERAT && Ent->entity_id != ZEMUMMY)
			continue;

		if((float)fabs(Ent->ent_anim.Pos.X - bx) > Ent->Radius.X + s * 0.5f)
			continue;
		if((float)fabs(Ent->ent_anim.Pos.Z - bz) > Ent->Radius.Z + s * 0.5f)
			continue;
		if((float)fabs(Ent->ent_anim.Pos.Y - by) > Ent->Radius.Y + s * 0.5f)
			continue;

		return true;
	}

	return false;
}


void blk_ReparationProcess()
{
	int	i;

	if(blk_repare_nb == 0 || blk_ready == false)
		return;

	// La repousse aussi appartient a l'hote.
	//
	// C'est le CHEMIN JUMEAU de blk_Edit, et il ne passe pas par elle :
	// poser la regle sur l'une sans l'autre aurait laisse les invites
	// faire repousser leurs blocs quand bon leur semble, ce qui divergait
	// tout autant que de les casser.
	if(net_udp_Actif() && net_udp_EstHote() == false)
		return;

	if(ProgramState != PS_GAME)
		return;

	for(i = 0; i < BLK_MAX_REPARE; i++)
	{
		blkrepare_t	*e = &blk_repare[i];

		if(e->used == false)
			continue;

		e->delai -= gFrameTime_msec;

		if(e->delai > 0.0f)
			continue;

		// La place a ete reprise entre temps — par une construction du
		// joueur, ou par un cratere plus recent qui l'a deja notee.
		if(blk_Get(e->x, e->y, e->z) != BLK_AIR)
		{
			e->used = false;
			blk_repare_nb--;
			continue;
		}

		// Quelqu'un est dedans : on repasse plus tard.
		if(blk_CelluleOccupee(e->x, e->y, e->z))
		{
			e->delai = 1500.0f;
			continue;
		}

		blk_SetShaped(e->x, e->y, e->z, e->type, e->shape);
		blk_Journalise(e->x, e->y, e->z);

		net_udp_NoteBloc(e->x, e->y, e->z, e->type, e->shape);

		e->used = false;
		blk_repare_nb--;
	}
}


// Oublie tous les degats en attente. A appeler au chargement d'une map :
// les coordonnees notees n'ont aucun sens dans une autre grille.
void blk_ReparationReset()
{
	memset(blk_repare, 0, sizeof(blk_repare));
	blk_repare_curseur = 0;
	blk_repare_nb = 0;
}


// Vrai le temps d'appliquer un changement venu de l'hote.
//
// Sans ce drapeau, la garde qui interdit aux invites de toucher la
// grille refuserait aussi les changements qu'on leur envoie — ils
// n'auraient jamais de carte a jour.
static hBool	blk_reseau_applique = false;


// Un invite a-t-il le droit de modifier la grille de lui meme ?
//
// Non. Chaque machine simulait sa propre copie des projectiles, et deux
// trajectoires a un cheveu pres creusaient deux crateres differents. Une
// seule grille fait foi, celle de l'hote ; les autres la suivent.
static hBool blk_ModifInterdite()
{
	if(blk_reseau_applique)
		return false;
	if(net_udp_Actif() == false)
		return false;

	return (hBool)(net_udp_EstHote() == false);
}


void blk_AppliqueReseau(int x, int y, int z, int type, int shape)
{
	blk_reseau_applique = true;

	blk_SetShaped(x, y, z, (byte)type, (byte)shape);
	blk_Journalise(x, y, z);

	blk_reseau_applique = false;
}


void blk_Edit(int x, int y, int z, byte type)
{
	if(blk_ModifInterdite())
		return;

	// Un bloc casse pendant une partie repousse ; un bloc casse dans
	// l'editeur reste casse.
	if(type == BLK_AIR && editmode.value == 0.0f)
		blk_NoteDegat(x, y, z);

	blk_Set(x, y, z, type);

	blk_Journalise(x, y, z);

	// L'hote dit aux autres ce qu'il vient de faire.
	net_udp_NoteBloc(x, y, z, type, blk_GetShape(x, y, z));
}


void blk_JournalReplay()
{
	char	path[512];
	char	line[256];
	FILE	*file;
	int	applied = 0;

	blk_JournalPath(path, sizeof(path));

	file = fopen(path, "r");
	if(file == NULL)
		return;

	while(fgets(line, sizeof(line), file))
	{
		int	x, y, z, type;
		int	shape = BLK_FORME_CUBE;
		int	champs;

		if(line[0] == '#' || line[0] == '\n')
			continue;

		// v2 porte la forme en cinquieme champ ; les journaux v1 n'en
		// ont que quatre et restent lisibles, forme = cube.
		champs = sscanf(line, "%d %d %d %d %d", &x, &y, &z, &type, &shape);

		if(champs < 4)
			continue;

		if(champs < 5)
			shape = BLK_FORME_CUBE;

		if(type < 0 || type >= BLK_MAX_TYPES)
			continue;

		if(shape < 0 || shape >= BLK_FORME_COUNT)
			shape = BLK_FORME_CUBE;

		blk_SetShaped(x, y, z, (byte)type, (byte)shape);
		applied++;
	}

	fclose(file);

	if(applied)
		m_ConsPrint((char *)"block: %d editions rejouees", applied);
}


//======================================================================
//	L'ETAT DU MONDE, VIDE D'UN BLOC
//======================================================================
//
// Le journal ecrivait une ligne de texte a CHAQUE changement et ne
// reecrivait jamais. Sur la map centrale il pesait 2,4 Mo pour 44 655
// cases reellement differentes : presque quatre ecritures par case, la
// meme case revenant a chaque fois qu'elle est cassee puis repoussee.
// Et il grossissait sans fin, la repousse automatique en produisant en
// continu.
//
// On ecrit desormais l'ETAT, pas son histoire. Le fichier ne depend plus
// du nombre de coups portes mais de la taille du monde, et le
// chargement lit d'un bloc au lieu de rejouer cent soixante-dix mille
// lignes.
//
// Compression par PLAGES : un monde est fait de longues suites
// identiques — de l'air, de la pierre. Un octet de compte pour un octet
// de valeur suffit a les reduire, sans dependre d'une bibliotheque.

#define BLK_ETAT_MAGIC		0x324B4C42	// « BLK2 »



static void blk_EtatPath(char *out, int size)
{
	char	dir[400];
	char	base[256];
	char	*dot;

	strncpy(base, mapfile.string, sizeof(base) - 1);
	base[sizeof(base) - 1] = '\0';

	dot = strrchr(base, '.');
	if(dot)
		*dot = '\0';

	blk_JournalDir(dir, sizeof(dir));

	snprintf(out, size, "%s/%s.blocks", dir, base);
}


// Une suite d'octets, reduite a des couples (compte, valeur).
static void blk_EtatEcritPlages(FILE *f, const byte *src, int n)
{
	int	i = 0;

	while(i < n)
	{
		byte	v = src[i];
		int	k = 1;

		// 255 au plus : le compte tient sur un octet, et depasser
		// couterait plus cher a coder qu'a couper la plage en deux.
		while(i + k < n && src[i + k] == v && k < 255)
			k++;

		fputc(k, f);
		fputc((int)v, f);

		i += k;
	}
}


static hBool blk_EtatLitPlages(FILE *f, byte *dst, int n)
{
	int	i = 0;

	while(i < n)
	{
		int	k = fgetc(f);
		int	v = fgetc(f);

		if(k == EOF || v == EOF || k <= 0 || i + k > n)
			return false;

		memset(dst + i, v, k);
		i += k;
	}

	return true;
}


void blk_EtatSauve()
{
	char	path[512];
	FILE	*f;
	int	i;
	int	nb = 0;
	int	magic = BLK_ETAT_MAGIC;

	if(blk_chunks == NULL || blk_ready == false)
		return;

	blk_EtatPath(path, sizeof(path));

	f = fopen(path, "wb");
	if(f == NULL)
	{
		m_ConsPrint((char *)"block: etat non ecrivable (%s)", path);
		return;
	}

	for(i = 0; i < blk_chunk_count; i++)
		if(blk_chunks[i].used)
			nb++;

	{
		int	version = BLK_GEN_VERSION;

		fwrite(&magic, sizeof(magic), 1, f);
		fwrite(&version, sizeof(version), 1, f);
	}

	fwrite(&nb, sizeof(nb), 1, f);

	for(i = 0; i < blk_chunk_count; i++)
	{
		blkchunk_t	*c = &blk_chunks[i];

		if(c->used == false)
			continue;

		fwrite(&c->cx, sizeof(int), 1, f);
		fwrite(&c->cy, sizeof(int), 1, f);
		fwrite(&c->cz, sizeof(int), 1, f);

		// La LUEUR n'est pas ecrite : elle se recalcule de la lave a
		// chaque chargement. L'ecrire triplerait presque le fichier pour
		// une valeur derivee.
		blk_EtatEcritPlages(f, c->blocks, BLK_CHUNK_BLOCKS);
		blk_EtatEcritPlages(f, c->shape, BLK_CHUNK_BLOCKS);
	}

	fclose(f);

	blk_etat_sale = false;

	m_ConsPrint((char *)"block: etat ecrit, %d chunks (%s)", nb, path);
}


hBool blk_EtatCharge()
{
	char	path[512];
	FILE	*f;
	int	magic = 0;
	int	nb = 0;
	int	i;

	blk_EtatPath(path, sizeof(path));

	f = fopen(path, "rb");
	if(f == NULL)
		return false;

	if(fread(&magic, sizeof(magic), 1, f) != 1 || magic != BLK_ETAT_MAGIC)
	{
		fclose(f);
		m_ConsPrint((char *)"block: etat illisible, ignore (%s)", path);
		return false;
	}

	// LA VERSION DU GENERATEUR.
	//
	// Ce fichier ne decrit pas un monde entier : il s'applique PAR
	// DESSUS la cubisation, recalculee a chaque chargement. Le jour ou
	// celle-ci change, toutes les cartes ecrites avant se retrouvent
	// decalees — des murs dans le vide, des trous dans la pierre.
	//
	// On refuse alors proprement, et le monde reste celui que le
	// generateur vient de produire. Appliquer quand meme donnerait un
	// resultat faux sans rien dire, ce qui est bien pire que de perdre
	// des editions.
	{
		int	version = 0;

		if(fread(&version, sizeof(version), 1, f) != 1)
		{
			fclose(f);
			return false;
		}

		if(version != BLK_GEN_VERSION)
		{
			fclose(f);
			m_ConsPrint((char *)"block: etat ecrit pour le generateur %d, "
				"le notre est le %d — ignore",
				version, BLK_GEN_VERSION);
			return false;
		}
	}

	if(fread(&nb, sizeof(nb), 1, f) != 1)
	{
		fclose(f);
		return false;
	}

	for(i = 0; i < nb; i++)
	{
		int		cx, cy, cz;
		blkchunk_t	*c;

		if(fread(&cx, sizeof(int), 1, f) != 1
		|| fread(&cy, sizeof(int), 1, f) != 1
		|| fread(&cz, sizeof(int), 1, f) != 1)
			break;

		c = blk_FindChunk(cx, cy, cz);

		if(c == NULL)
			c = blk_CreateChunk(cx, cy, cz);

		if(c == NULL)
			break;

		if(blk_EtatLitPlages(f, c->blocks, BLK_CHUNK_BLOCKS) == false)
			break;
		if(blk_EtatLitPlages(f, c->shape, BLK_CHUNK_BLOCKS) == false)
			break;

		c->dirty = true;
	}

	fclose(f);

	m_ConsPrint((char *)"block: etat lu, %d chunks", i);

	blk_etat_sale = false;

	return true;
}


// A appeler a chaque image. Ecrit de loin en loin, et seulement si
// quelque chose a change.
//
// Le journal ecrivait a chaque coup pour survivre a une fermeture
// brutale. Un vidage complet coute trop cher pour cela ; on echange donc
// une garantie parfaite contre quelques secondes de perte possible, ce
// qui est le bon marche pour des cratieres.
void blk_EtatProcess()
{
	if(blk_etat_sale == false)
		return;

	if(disp_GetClock() < blk_etat_prochain)
		return;

	blk_etat_prochain = disp_GetClock() + 20000.0f;

	blk_EtatSauve();
}


void blk_JournalReset()
{
	char	path[512];

	blk_JournalClose();
	blk_JournalPath(path, sizeof(path));

	if(remove(path) == 0)
		m_ConsPrint((char *)"block: journal efface (%s)", path);
	else
		m_ConsPrint((char *)"block: aucun journal a effacer");
}


//======================================================================
//	Menu jouer / editer
//
//	Panneau dessine par le chemin moderne — des quads pleins, donc nets
//	a toute resolution, contrairement aux planches de pixels du menu
//	d'origine. Les libelles reprennent la police des menus du jeu.
//======================================================================

static GLuint	blk_ui_prog = 0;
static GLuint	blk_ui_vbo = 0;
static hBool	blk_menu_open = false;
static int	blk_menu_sel = 0;

#define BLK_MENU_COUNT	3

static const char *blk_menu_label[BLK_MENU_COUNT] =
{
	"JOUER", "EDITER", "REPRENDRE"
};

static const char *blk_ui_vs =
	"#version 120\n"
	"attribute vec2 a_pos;\n"
	"void main()\n"
	"{\n"
	"	gl_Position = vec4(a_pos, 0.0, 1.0);\n"
	"}\n";

static const char *blk_ui_fs =
	"#version 120\n"
	"uniform vec4 u_color;\n"
	"void main()\n"
	"{\n"
	"	gl_FragColor = u_color;\n"
	"}\n";


// Conversion de l'espace de la police vers l'espace ecran normalise.
// Les deux reperes ne coincident pas : le rapport est mesure sur le
// rendu reel plutot que suppose, c'est ce qui garantit que le bandeau
// de surbrillance tombe pile sur son libelle.
static float blk_FontY(float yf)
{
	return yf * 0.003891f - 0.9454f;
}


static void blk_DrawPanel(float x0, float y0, float x1, float y1,
	float r, float g, float b, float a)
{
	float	verts[12];
	GLint	a_pos, u_color;
	int	n = 0;

	if(blk_ui_prog == 0)
	{
		blk_ui_prog = gfx_BuildProgram(blk_ui_vs, blk_ui_fs);

		if(blk_ui_prog == 0)
			return;
	}

	verts[n++] = x0; verts[n++] = y0;
	verts[n++] = x1; verts[n++] = y0;
	verts[n++] = x1; verts[n++] = y1;
	verts[n++] = x0; verts[n++] = y0;
	verts[n++] = x1; verts[n++] = y1;
	verts[n++] = x0; verts[n++] = y1;

	if(blk_ui_vbo == 0)
		GFX_GenBuffers(1, &blk_ui_vbo);

	GFX_BindBuffer(GL_ARRAY_BUFFER, blk_ui_vbo);
	GFX_BufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_DYNAMIC_DRAW);

	GFX_UseProgram(blk_ui_prog);

	u_color = GFX_GetUniformLocation(blk_ui_prog, "u_color");
	if(u_color >= 0)
	{
		float	col[4];

		col[0] = r; col[1] = g; col[2] = b; col[3] = a;
		GFX_Uniform4fv(u_color, 1, col);
	}

	a_pos = GFX_GetAttribLocation(blk_ui_prog, "a_pos");
	if(a_pos >= 0)
	{
		GFX_EnableVertexAttribArray(a_pos);
		GFX_VertexAttribPointer(a_pos, 2, GL_FLOAT, GL_FALSE,
			2 * sizeof(float), (void *)0);
	}

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glDrawArrays(GL_TRIANGLES, 0, 6);

	glDisable(GL_BLEND);

	if(a_pos >= 0)
		GFX_DisableVertexAttribArray(a_pos);
}


hBool blk_MenuIsOpen()
{
	return blk_menu_open;
}


// Panneaux : chemin moderne. Doit etre appele dans gfx_BeginModern.
static void blk_DrawMenuPanels()
{
	int	i;

	if(blk_menu_open == false)
		return;

	float	top = blk_FontY(430.0f);
	float	bottom = blk_FontY(70.0f);

	// Voile sombre sur toute la scene, pour que le menu se detache.
	blk_DrawPanel(-1.0f, -1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.62f);

	// Panneau, cale sur le titre et la ligne d'aide.
	blk_DrawPanel(-0.46f, bottom, 0.46f, top, 0.06f, 0.05f, 0.07f, 0.93f);

	// Filets orange en haut et en bas.
	blk_DrawPanel(-0.46f, top - 0.014f, 0.46f, top, 0.95f, 0.45f, 0.10f, 1.0f);
	blk_DrawPanel(-0.46f, bottom, 0.46f, bottom + 0.010f, 0.95f, 0.45f, 0.10f, 0.7f);

	for(i = 0; i < BLK_MENU_COUNT; i++)
	{
		float	y;

		if(i != blk_menu_sel)
			continue;

		y = blk_FontY(300.0f - (float)i * 46.0f);

		// Le libelle n'est pas centre sur sa coordonnee : mesure faite
		// sur le rendu, il faut remonter le bandeau d'environ un tiers
		// d'interligne pour qu'il l'encadre.
		blk_DrawPanel(-0.40f, y + 0.031f, 0.40f, y + 0.119f,
			0.95f, 0.45f, 0.10f, 0.32f);
	}
}


// Libelles : police du jeu, donc hors du chemin moderne.
static void blk_DrawMenuText()
{
	int	i;

	if(blk_menu_open == false)
		return;

	text_Disp(34, (char *)"HALLOWEEN", 0, 392, 250, 130, 40, true);

	for(i = 0; i < BLK_MENU_COUNT; i++)
	{
		int	y = 300 - i * 46;
		int	c = (i == blk_menu_sel) ? 255 : 150;

		text_Disp(30, (char *)blk_menu_label[i], 2, y - 2, 0, 0, 0, true);
		text_Disp(30, (char *)blk_menu_label[i], 0, y, c, c, c, true);
	}

	text_Disp(16, (char *)"I ou K pour choisir - E ou espace pour valider - M ferme",
		0, 100, 140, 140, 140, true);
}


// Entrees du menu. Renvoie true si le menu a consomme les entrees.
static hBool blk_MenuInput()
{
	static hBool	open_was = false;
	static hBool	up_was = false;
	static hBool	down_was = false;
	static hBool	ok_was = false;

	hBool	open_down = false;
	hBool	up_down = false;
	hBool	down_down = false;
	hBool	ok_down = false;

#ifdef H_LINUX
	{
		extern hBool	gControllerButtons[];
		extern int	gControllerAxes[];

		int	stick = gControllerAxes[SDL_CONTROLLER_AXIS_LEFTY];

		open_down = IN_IsPressed(SDL_SCANCODE_M) ||
			gControllerButtons[SDL_CONTROLLER_BUTTON_START];

		// Plusieurs bindings volontairement : les touches speciales ne
		// sont pas toutes suivies par le moteur, alors que les lettres
		// le sont. Le stick gauche sert aussi, c'est le plus naturel a
		// la manette.
		up_down = IN_IsPressed(SDL_SCANCODE_UP) ||
			IN_IsPressed(SDL_SCANCODE_I) ||
			IN_IsPressed(SDL_SCANCODE_KP_8) ||
			gControllerButtons[SDL_CONTROLLER_BUTTON_DPAD_UP] ||
			(stick < -16000);

		down_down = IN_IsPressed(SDL_SCANCODE_DOWN) ||
			IN_IsPressed(SDL_SCANCODE_K) ||
			IN_IsPressed(SDL_SCANCODE_KP_2) ||
			gControllerButtons[SDL_CONTROLLER_BUTTON_DPAD_DOWN] ||
			(stick > 16000);

		ok_down = IN_IsPressed(SDL_SCANCODE_RETURN) ||
			IN_IsPressed(SDL_SCANCODE_KP_ENTER) ||
			IN_IsPressed(SDL_SCANCODE_SPACE) ||
			IN_IsPressed(SDL_SCANCODE_E) ||
			gControllerButtons[SDL_CONTROLLER_BUTTON_A];
	}
#endif

	if(open_down && open_was == false)
	{
		blk_menu_open = !blk_menu_open;
		blk_menu_sel = editmode.value ? 1 : 0;
	}
	open_was = open_down;

	if(blk_menu_open == false)
		return false;

	if(up_down && up_was == false)
	{
		blk_menu_sel--;
		if(blk_menu_sel < 0)
			blk_menu_sel = BLK_MENU_COUNT - 1;
	}
	up_was = up_down;

	if(down_down && down_was == false)
	{
		blk_menu_sel++;
		if(blk_menu_sel >= BLK_MENU_COUNT)
			blk_menu_sel = 0;
	}
	down_was = down_down;

	if(ok_down && ok_was == false)
	{
		if(blk_menu_sel == 0)
		{
			editmode.value = 0.0f;
			blk_menu_open = false;
		}
		else if(blk_menu_sel == 1)
		{
			editmode.value = 1.0f;
			blk_menu_open = false;
		}
		else
		{
			blk_menu_open = false;
		}
	}
	ok_was = ok_down;

	return true;
}

//======================================================================
//	Collision
//
//	Resolution axe par axe contre la grille : on tente le deplacement
//	sur X, puis Y, puis Z, en annulant l'axe qui ferait chevaucher un
//	bloc plein. C'est ce qui donne le glissement le long des murs.
//======================================================================


// Une valeur exploitable : ni NaN, ni infini, ni assez grande pour que
// sa conversion en entier soit indefinie.
static hBool blk_Fini(float v)
{
	if(v != v)			return false;	// NaN
	if(v > 1.0e9f || v < -1.0e9f)	return false;
	return true;
}

// Conversion en indice de cellule, bornee. Sans borne, (int)floor d'une
// valeur enorme est un comportement indefini et donne n'importe quoi.
static int blk_BorneCellule(float v)
{
	double	d = floor((double)v);

	if(d >  1.0e7) d =  1.0e7;
	if(d < -1.0e7) d = -1.0e7;

	return (int)d;
}

static hBool blk_SolidAt(vect_t pos, vect_t radius)
{
	float	s = blocksize.value;
	int	x0, x1, y0, y1, z0, z1;
	int	x, y, z;

	if(s <= 0.0f)
		s = 32.0f;

	// Une position ou un rayon non numerique se propage jusqu'ici. Le
	// garde-fou d'origine comparait x1 - x0 en int : avec des bornes
	// extremes la soustraction deborde, devient negative, et la triple
	// boucle part sur des milliards d'iterations. Le jeu paraissait
	// alors fige — c'est exactement le freeze observe pres des portes,
	// pile d'execution a l'appui, tout le temps passe dans cette
	// boucle. On refuse donc l'entree invalide avant de calculer.
	if(blk_Fini(pos.X) == false || blk_Fini(pos.Y) == false
		|| blk_Fini(pos.Z) == false
		|| blk_Fini(radius.X) == false || blk_Fini(radius.Y) == false
		|| blk_Fini(radius.Z) == false)
	{
		static int	dit = 0;

		if(dit < 5)
		{
			dit++;
			fprintf(stderr, "collision: entree invalide pos(%g,%g,%g) "
				"rayon(%g,%g,%g) — ignoree\n",
				pos.X, pos.Y, pos.Z, radius.X, radius.Y, radius.Z);
		}

		return false;
	}

	x0 = blk_BorneCellule((pos.X - radius.X) / s);
	x1 = blk_BorneCellule((pos.X + radius.X) / s);
	y0 = blk_BorneCellule((pos.Y - radius.Y) / s);
	y1 = blk_BorneCellule((pos.Y + radius.Y) / s);
	z0 = blk_BorneCellule((pos.Z - radius.Z) / s);
	z1 = blk_BorneCellule((pos.Z + radius.Z) / s);

	// Aucun gabarit legitime ne depasse quelques blocs. La comparaison
	// se fait en long pour qu'elle ne puisse pas deborder.
	if((long)x1 - (long)x0 > 8)	x1 = x0 + 8;
	if((long)y1 - (long)y0 > 8)	y1 = y0 + 8;
	if((long)z1 - (long)z0 > 8)	z1 = z0 + 8;

	if(x1 < x0 || y1 < y0 || z1 < z0)
		return false;

	blk_solid_cellules += (long)(x1 - x0 + 1) * (y1 - y0 + 1) * (z1 - z0 + 1);

	for(z = z0; z <= z1; z++)
	for(y = y0; y <= y1; y++)
	for(x = x0; x <= x1; x++)
	{
		byte	forme;

		if(blk_Get(x, y, z) == BLK_AIR)
			continue;

		forme = blk_GetShape(x, y, z);

		if(forme == BLK_FORME_CUBE || forme >= BLK_FORME_COUNT)
			return true;

		// Biseau : il n'obstrue que ce qui passe sous sa rampe. Sans ce
		// test on marcherait sur un cube invisible et la pente ne
		// servirait a rien.
		{
			const float	*h = blk_slope_h[forme - BLK_FORME_PENTE_X_PLUS];
			float		cx0 = (float)x * s;
			float		cz0 = (float)z * s;
			float		u0, u1, w0, w1;
			float		haut;

			// Emprise horizontale de la boite ramenee dans la
			// cellule, en fraction de bloc.
			u0 = (pos.X - radius.X - cx0) / s;
			u1 = (pos.X + radius.X - cx0) / s;
			w0 = (pos.Z - radius.Z - cz0) / s;
			w1 = (pos.Z + radius.Z - cz0) / s;

			if(u0 < 0.0f) u0 = 0.0f;
			if(u1 > 1.0f) u1 = 1.0f;
			if(w0 < 0.0f) w0 = 0.0f;
			if(w1 > 1.0f) w1 = 1.0f;

			// La rampe est plane : son maximum sur l'emprise est
			// atteint a l'un des quatre coins de celle ci.
			{
				float	c00 = h[0] + (h[1] - h[0]) * u0 + (h[3] - h[0]) * w0;
				float	c10 = h[0] + (h[1] - h[0]) * u1 + (h[3] - h[0]) * w0;
				float	c01 = h[0] + (h[1] - h[0]) * u0 + (h[3] - h[0]) * w1;
				float	c11 = h[0] + (h[1] - h[0]) * u1 + (h[3] - h[0]) * w1;

				haut = c00;
				if(c10 > haut) haut = c10;
				if(c01 > haut) haut = c01;
				if(c11 > haut) haut = c11;
			}

			if(pos.Y - radius.Y < ((float)y + haut) * s)
				return true;
		}
	}

	return false;
}


// Deplacement d'un axe sur un sous-pas. Renvoie true si l'axe est
// bloque, auquel cas la position n'avance pas sur cet axe.
static hBool blk_TryAxis(vect_t *cur, vect_t radius, int axis, float delta)
{
	vect_t	probe = *cur;

	if(delta == 0.0f)
		return false;

	if(axis == 0)		probe.X += delta;
	else if(axis == 1)	probe.Y += delta;
	else			probe.Z += delta;

	if(blk_SolidAt(probe, radius))
		return true;

	*cur = probe;
	return false;
}


hBool blk_ClipMoveTrace(vect_t start, vect_t *end, vect_t radius, CTRACE *trace)
{
	vect_t	cur;
	vect_t	box;
	vect_t	delta;
	vect_t	normal;
	float	s = blocksize.value;
	float	longest;
	float	step_height;
	int	steps, i, axis;
	hBool	blocked = false;

	normal.X = normal.Y = normal.Z = 0.0f;

	if(blk_ready == false || blk_chunk_count == 0)
		return false;

	// Les projectiles traversent librement.
	//
	// Fleches et bombes sont exclues du deplacement generique des
	// entites (objet.cpp) : elles sont pilotees par leurs propres
	// fonctions, qui calculent une destination puis la font valider
	// ici. Traiter un objet fin et rapide comme un personnage — avec
	// gabarit, montee de marche et degagement d'interpenetration — le
	// refusait a chaque image. La mesure etait sans appel : vitesse
	// correcte, position figee a l'image pres.
	//
	// On se contente donc de chercher le premier point solide le long
	// de la course, et de s'y arreter. Pas de boite, pas de marche, pas
	// de sauvetage.
	if(blk_move_projectile)
	{
		vect_t	d;
		float	lng;
		int	n, k;

		blk_move_projectile = false;

		d.X = end->X - start.X;
		d.Y = end->Y - start.Y;
		d.Z = end->Z - start.Z;

		lng = (float)sqrt(d.X * d.X + d.Y * d.Y + d.Z * d.Z);
		n = (int)(lng / (s * 0.25f)) + 1;
		if(n > 64) n = 64;

		for(k = 1; k <= n; k++)
		{
			vect_t	p;
			int	bx, by, bz;
			float	t = (float)k / (float)n;

			p.X = start.X + d.X * t;
			p.Y = start.Y + d.Y * t;
			p.Z = start.Z + d.Z * t;

			blk_WorldToBlock(p, &bx, &by, &bz);

			if(blk_Get(bx, by, bz) == BLK_AIR)
				continue;

			// Impact : on s'arrete juste avant.
			t = (float)(k - 1) / (float)n;
			end->X = start.X + d.X * t;
			end->Y = start.Y + d.Y * t;
			end->Z = start.Z + d.Z * t;

			if(trace)
			{
				vect_t	n;
				int	px, py, pz;

				// Normale du bloc touche : on regarde par quelle face
				// on y est entre, en comparant la cellule d'arrivee a
				// celle d'ou l'on venait. Sans elle, pas de rebond
				// possible.
				blk_WorldToBlock(*end, &px, &py, &pz);

				n.X = (float)(px - bx);
				n.Y = (float)(py - by);
				n.Z = (float)(pz - bz);

				if(n.X == 0.0f && n.Y == 0.0f && n.Z == 0.0f)
					n.Y = 1.0f;		// contact rasant : on suppose le sol

				trace->col = true;
				trace->impact = *end;
				trace->IsPlan = true;
				trace->Plan.VecteurNormal = n;
				trace->Plan.PointOnPlane = *end;
				trace->type = (blk_Get(bx, by, bz) == BLK_LAVA)
					? LAVA : 0;
			}

			return true;
		}

		return false;
	}

	if(s <= 0.0f)
		s = 32.0f;

	blk_clip_appels++;

	// Le moteur raisonne en ellipsoide, la grille en boite. Prendre le
	// rayon tel quel donne une boite circonscrite, donc un gabarit plus
	// large que la realite : les monstres, dont le rayon vient de la
	// boite englobante du modele, se coincaient dans les couloirs
	// cubises. On rentre le gabarit pour approcher l'ellipsoide.
	box.X = radius.X * 0.72f;
	box.Y = radius.Y * 0.92f;	// la hauteur, elle, doit rester juste
	box.Z = radius.Z * 0.72f;

	// Depart en interpenetration : cela arrive des qu'une entite est
	// posee au ras d'un bloc, son gabarit mordant le sol. Laisser
	// passer sans rien faire la rendrait insensible a toute collision
	// et elle traverserait le decor. On tente donc de la degager vers
	// le haut avant de resoudre normalement.
	if(blk_SolidAt(start, box))
	{
		vect_t	freed = start;
		int	lift;
		hBool	rescued = false;

		for(lift = 1; lift <= 24; lift++)
		{
			freed.Y = start.Y + (float)lift * s * 0.1f;

			if(blk_SolidAt(freed, box) == false)
			{
				rescued = true;
				break;
			}
		}

		// Vraiment enfermee : on laisse passer, sinon elle resterait
		// prisonniere pour de bon.
		if(rescued == false)
			return false;

		start = freed;
	}

	delta.X = end->X - start.X;
	delta.Y = end->Y - start.Y;
	delta.Z = end->Z - start.Z;

	// Sous-decoupage : un test de destination seul laisse traverser un
	// bloc des que le pas depasse sa taille. On borne chaque sous-pas a
	// un tiers de bloc.
	longest = (float)fabs(delta.X);
	if((float)fabs(delta.Y) > longest)	longest = (float)fabs(delta.Y);
	if((float)fabs(delta.Z) > longest)	longest = (float)fabs(delta.Z);

	steps = (int)(longest / (s * 0.33f)) + 1;
	if(steps > 64)
		steps = 64;

	delta.X /= (float)steps;
	delta.Y /= (float)steps;
	delta.Z /= (float)steps;

	// Hauteur de marche : ce qui permet de gravir un bloc sans sauter.
	//
	// Elle valait un demi-bloc, par crainte de voir escalader les murs.
	// Mais en monde cubise le relief est fait de blocs entiers : un
	// simple bloc pose au sol arretait le joueur net, alors qu'il doit
	// se monter comme une marche d'escalier. On passe donc juste au
	// dessus d'un bloc. Deux blocs restent infranchissables sans
	// sauter, donc les murs tiennent toujours.
	step_height = s * 1.05f;

	cur = start;

	for(i = 0; i < steps; i++)
	{
		for(axis = 0; axis < 3; axis++)
		{
			float	d = (axis == 0) ? delta.X : (axis == 1) ? delta.Y : delta.Z;

			if(blk_TryAxis(&cur, box, axis, d) == false)
				continue;

			// Axe bloque. Sur un axe horizontal, on tente une
			// montee de marche avant d'abandonner.
			if(axis != 1 && d != 0.0f)
			{
				vect_t	lifted = cur;

				if(blk_TryAxis(&lifted, box, 1, step_height) == false &&
				   blk_TryAxis(&lifted, box, axis, d) == false)
				{
					// La marche est franchissable : on
					// redescend au contact.
					vect_t	settled = lifted;

					blk_TryAxis(&settled, box, 1, -step_height);
					cur = settled;
					continue;
				}
			}

			blocked = true;

			if(axis == 0)		normal.X = (d > 0.0f) ? -1.0f : 1.0f;
			else if(axis == 1)	normal.Y = (d > 0.0f) ? -1.0f : 1.0f;
			else			normal.Z = (d > 0.0f) ? -1.0f : 1.0f;

			// Inutile de continuer a pousser sur cet axe.
			if(axis == 0)		delta.X = 0.0f;
			else if(axis == 1)	delta.Y = 0.0f;
			else			delta.Z = 0.0f;
		}
	}

	*end = cur;

	// La physique ne se contente pas de la position : elle lit col,
	// impact et la normale du plan pour decider du sol, du glissement
	// et du comportement des monstres. Sans ca, le joueur flotte.
	if(trace && blocked)
	{
		trace->col = true;
		trace->impact = cur;
		trace->IsPlan = true;
		trace->Plan.VecteurNormal = normal;
		trace->Plan.PointOnPlane = cur;
		trace->type = 0;
	}

	return blocked;
}


hBool blk_ClipMove(vect_t start, vect_t *end, vect_t radius)
{
	return blk_ClipMoveTrace(start, end, radius, NULL);
}


//======================================================================
//	Cubisation de la geometrie BSP
//
//	bsp_FindCamera renvoie -1 hors de toute feuille, c'est a dire dans
//	la matiere. Le moteur sait donc deja repondre a « ce point est-il
//	dans un mur » : il suffit d'echantillonner la grille.
//======================================================================

// Boite englobante de la map = union de celles de ses feuilles BSP.
static hBool blk_MapBounds(vect_t *out_min, vect_t *out_max)
{
	vect_t	bmin, bmax;
	hBool	got = false;
	int	i;

	if(LeafArray == NULL || gNb_Leafs <= 0)
		return false;

	bmin.X = bmin.Y = bmin.Z = 0.0f;
	bmax.X = bmax.Y = bmax.Z = 0.0f;

	for(i = 0; i < gNb_Leafs; i++)
	{
		vect_t	lmin = LeafArray[i].bbox.BoxMin;
		vect_t	lmax = LeafArray[i].bbox.BoxMax;

		if(got == false)
		{
			bmin = lmin;
			bmax = lmax;
			got = true;
			continue;
		}

		if(lmin.X < bmin.X) bmin.X = lmin.X;
		if(lmin.Y < bmin.Y) bmin.Y = lmin.Y;
		if(lmin.Z < bmin.Z) bmin.Z = lmin.Z;
		if(lmax.X > bmax.X) bmax.X = lmax.X;
		if(lmax.Y > bmax.Y) bmax.Y = lmax.Y;
		if(lmax.Z > bmax.Z) bmax.Z = lmax.Z;
	}

	if(got == false)
		return false;

	*out_min = bmin;
	*out_max = bmax;

	return true;
}


// Retour au point de depart quand on tombe sous la map. En mode cubise
// le sol peut comporter un trou, et rien n'arrete plus la chute.
void blk_CheckFall()
{
	static hBool	limit_ready = false;
	static float	fall_limit = 0.0f;
	pEntity		PlayerEnt;

	if(ProgramState != PS_GAME)
		return;

	if(limit_ready == false)
	{
		vect_t	bmin, bmax;
		float	s = blocksize.value;

		if(s <= 0.0f)
			s = 32.0f;

		if(blk_MapBounds(&bmin, &bmax) == false)
			return;

		// Sous le plancher de la map, avec une bonne marge : on ne
		// veut pas teleporter quelqu'un qui saute dans une fosse.
		fall_limit = bmin.Y - s * 10.0f;
		limit_ready = true;
	}

	if(gCamera.Pos.Y > fall_limit)
		return;

	bsp_InitStartPosition(gStart, gAngleView_player);

	// bsp_InitStartPosition repose la position mais pas la vitesse :
	// sans ca on repart en chute libre depuis le spawn.
	PlayerEnt = o_FindEntity(PERSO);
	if(PlayerEnt)
	{
		PlayerEnt->ent_anim.Pos_Vel.X = 0.0f;
		PlayerEnt->ent_anim.Pos_Vel.Y = 0.0f;
		PlayerEnt->ent_anim.Pos_Vel.Z = 0.0f;
		PlayerEnt->ent_anim.Pos_Acc.X = 0.0f;
		PlayerEnt->ent_anim.Pos_Acc.Y = 0.0f;
		PlayerEnt->ent_anim.Pos_Acc.Z = 0.0f;
	}

	m_ConsPrint((char *)"block: chute hors de la map, retour au depart");
}


// Une cloison plus fine qu'un bloc ne contient aucun centre de cellule :
// echantillonner le seul centre fait disparaitre des pans entiers de mur.
// On teste donc aussi les 8 coins, et on declare la cellule pleine des
// que le centre l'est ou qu'une majorite de coins l'est. Le seuil evite
// de dilater la geometrie au point de sceller les passages etroits.

// Une cellule appartient-elle au volume d'une brosse scriptee ?
//
// Les ponts qui apparaissent, les portes et les plateformes sont des
// brosses pilotees par un script : elles se dessinent a part et
// obeissent a leur script. Si la cubisation les solidifie, elles
// deviennent du decor permanent — le pont cense n'apparaitre qu'avec la
// fiole restait visible tout le temps.
static hBool blk_DansBrosseScriptee(vect_t p)
{
	int	i;

	for(i = 0; i < gNb_ActionBrush; i++)
	{
		pFace	f = ActionBrushTab[i].FaceList;
		float	x0 = 1e30f, x1 = -1e30f;
		float	y0 = 1e30f, y1 = -1e30f;
		float	z0 = 1e30f, z1 = -1e30f;
		int	got = 0;

		while(f)
		{
			int	k;

			for(k = 0; k < f->NumberOfVertices; k++)
			{
				float	vx = f->Vertice[k].X;
				float	vy = f->Vertice[k].Y;
				float	vz = f->Vertice[k].Z;

				if(vx < x0) x0 = vx;	if(vx > x1) x1 = vx;
				if(vy < y0) y0 = vy;	if(vy > y1) y1 = vy;
				if(vz < z0) z0 = vz;	if(vz > z1) z1 = vz;
				got = 1;
			}
			f = f->Next;
		}

		if(got == 0)
			continue;

		// La brosse est decrite a sa position d'origine ; son script la
		// deplace ensuite. On prend donc sa boite telle qu'elle est
		// definie, plus la position de depart du script.
		x0 += ActionBrushTab[i].script.FirstPos.X;
		x1 += ActionBrushTab[i].script.FirstPos.X;
		y0 += ActionBrushTab[i].script.FirstPos.Y;
		y1 += ActionBrushTab[i].script.FirstPos.Y;
		z0 += ActionBrushTab[i].script.FirstPos.Z;
		z1 += ActionBrushTab[i].script.FirstPos.Z;

		if(p.X >= x0 && p.X <= x1
			&& p.Y >= y0 && p.Y <= y1
			&& p.Z >= z0 && p.Z <= z1)
			return true;
	}

	return false;
}

static hBool blk_CellIsSolid(vect_t p, float s)
{
	float	o = s * 0.34f;
	int	i, j, k;
	int	solid = 0;

	if(bsp_FindCamera(p) < 0)
		return true;

	for(i = -1; i <= 1; i += 2)
	for(j = -1; j <= 1; j += 2)
	for(k = -1; k <= 1; k += 2)
	{
		vect_t	q;

		q.X = p.X + (float)i * o;
		q.Y = p.Y + (float)j * o;
		q.Z = p.Z + (float)k * o;

		if(bsp_FindCamera(q) < 0)
			solid++;
	}

	return (solid >= 5) ? true : false;
}


void blk_Blockify(vect_t center, int radius_blocks)
{
	float	s = blocksize.value;
	int	cx, cy, cz;
	int	x, y, z;
	int	solid = 0;
	int	tested = 0;

	if(blk_Init() == false)
		return;

	if(s <= 0.0f)
		s = 32.0f;

	if(radius_blocks < 1)
		radius_blocks = 1;

	if(radius_blocks > 40)
		radius_blocks = 40;	// garde-fou memoire

	blk_WorldToBlock(center, &cx, &cy, &cz);

	for(z = cz - radius_blocks; z <= cz + radius_blocks; z++)
	for(y = cy - radius_blocks; y <= cy + radius_blocks; y++)
	for(x = cx - radius_blocks; x <= cx + radius_blocks; x++)
	{
		vect_t	p;

		// Centre de la cellule.
		p.X = ((float)x + 0.5f) * s;
		p.Y = ((float)y + 0.5f) * s;
		p.Z = ((float)z + 0.5f) * s;

		tested++;

		if(blk_CellIsSolid(p, s))
		{
			blk_Set(x, y, z, BLK_PIERRE);
			solid++;
		}
	}

	m_ConsPrint((char *)"block: %d cellules testees, %d pleines", tested, solid);
	m_ConsPrint((char *)"block: 'blockonly 1' pour ignorer la collision BSP et pouvoir creuser");
}



// Repeint la coque des blocs avec les textures des faces d'origine :
// sans ca, toute la map serait de la meme pierre et les niveaux
// deviendraient meconnaissables. On echantillonne chaque face et on
// teinte la cellule situee juste derriere elle, du cote matiere.
static void blk_PaintFromFaces(float s)
{
	int	leaf;
	int	painted = 0;
	int	filled = 0;
	int	slopes = 0;

	if(LeafArray == NULL || gNb_Leafs <= 0)
		return;

	for(leaf = 0; leaf < gNb_Leafs; leaf++)
	{
		Face_t	*face = LeafArray[leaf].faceliste;

		while(face)
		{
			// Les faces de lave donnent un type dedie, rendu par le
			// shader anime au lieu du programme des blocs.
			int	type;
			int	saut_ab = 0;
			int	slope_type;
			int	slope_dir;
			int	v;

			// Les brosses scriptees — ponts qui apparaissent, portes,
			// plateformes — sont dessinees a part par ab_Draw et
			// obeissent a leur script. Les peindre dans la grille les
			// fige en decor permanent : le pont cense n'apparaitre
			// qu'avec la fiole restait visible tout le temps.
			if(face->Type == ACTIONBRUSH)
			{
				blk_ab_vues++;
				saut_ab = 1;
			}

			if(saut_ab)
			{
				face = face->Next;
				continue;
			}

			if(face->Type == LAVA)
			{
				type = BLK_LAVA;

				if(blk_tex[BLK_LAVA] == 0)
					blk_tex[BLK_LAVA] = face->TextureID;
			}
			// Note : les faces INVISIBLE et MOREINVISIBLE ne sont PAS
			// le secret revele par la fiole. Ce sont les faces non
			// rendues de la geometrie ordinaire, les dos de brosses,
			// et elles sont partout. Les avoir prises pour un secret
			// et cachees a troue la map — a ne pas refaire.
			else
			{
				type = blk_TypeForTexture(face->TextureID);
			}

			// Face inclinee vers le haut : c'est une rampe. La forme
			// est deduite de la normale, la matiere de la texture —
			// les deux sont independantes.
			slope_type = BLK_FORME_CUBE;
			slope_dir = 0;
			{
				float	ny = face->Plan.VecteurNormal.Y;
				float	nx = face->Plan.VecteurNormal.X;
				float	nz = face->Plan.VecteurNormal.Z;

				// Ni horizontale ni verticale : entre les deux.
				if(ny > 0.12f && ny < 0.96f)
				{
					if((float)fabs(nx) >= (float)fabs(nz))
						slope_dir = (nx < 0.0f) ? 1 : 2;
					else
						slope_dir = (nz < 0.0f) ? 3 : 4;

					slope_type = BLK_FORME_PENTE_X_PLUS + slope_dir - 1;
				}
			}

			// Eventail de triangles depuis le premier sommet.
			for(v = 1; v + 1 < face->NumberOfVertices; v++)
			{
				vect_t	a, b, c;
				float	len;
				int	steps, i, j;

				a.X = face->Vertice[0].X;
				a.Y = face->Vertice[0].Y;
				a.Z = face->Vertice[0].Z;
				b.X = face->Vertice[v].X;
				b.Y = face->Vertice[v].Y;
				b.Z = face->Vertice[v].Z;
				c.X = face->Vertice[v + 1].X;
				c.Y = face->Vertice[v + 1].Y;
				c.Z = face->Vertice[v + 1].Z;

				// Pas d'echantillonnage : environ un demi bloc,
				// pour ne laisser aucune cellule de bord sans
				// texture.
				len = (float)fabs(b.X - a.X) + (float)fabs(b.Y - a.Y) + (float)fabs(b.Z - a.Z);
				{
					float len2 = (float)fabs(c.X - a.X) + (float)fabs(c.Y - a.Y) + (float)fabs(c.Z - a.Z);
					if(len2 > len)
						len = len2;
				}

				steps = (int)(len / (s * 0.5f)) + 1;
				if(steps > 48)
					steps = 48;

				for(i = 0; i <= steps; i++)
				for(j = 0; i + j <= steps; j++)
				{
					float	w1 = (float)i / (float)steps;
					float	w2 = (float)j / (float)steps;
					float	w0 = 1.0f - w1 - w2;
					vect_t	p;
					int	bx, by, bz;
					int	k;

					p.X = a.X * w0 + b.X * w1 + c.X * w2;
					p.Y = a.Y * w0 + b.Y * w1 + c.Y * w2;
					p.Z = a.Z * w0 + b.Z * w1 + c.Z * w2;

					// La normale pointe vers la salle : on
					// vise la cellule situee derriere. On
					// tente les deux sens, certaines faces
					// ayant une orientation inversee.
					{
						hBool	found = false;

						for(k = 0; k < 2; k++)
						{
							vect_t	q;
							float	dir = (k == 0) ? -0.5f : 0.5f;

							q.X = p.X + face->Plan.VecteurNormal.X * dir * s;
							q.Y = p.Y + face->Plan.VecteurNormal.Y * dir * s;
							q.Z = p.Z + face->Plan.VecteurNormal.Z * dir * s;

							blk_WorldToBlock(q, &bx, &by, &bz);

							if(blk_Get(bx, by, bz) == BLK_AIR)
								continue;

							// Une pente ne s'applique qu'au bloc de
							// surface : si le bloc au dessus est plein,
							// on est dans la masse, un cube convient.
							if(slope_type != BLK_FORME_CUBE &&
							   blk_Get(bx, by + 1, bz) == BLK_AIR)
							{
								// Hauteur du plan d'origine au centre de
								// la cellule, ramenee en fraction de
								// bloc : elle dit quel profil convient.
								float	ny2 = face->Plan.VecteurNormal.Y;
								float	locale = 0.5f;

								if(ny2 > 0.001f)
								{
									vect_t	po = face->Plan.PointOnPlane;
									float	cxw = ((float)bx + 0.5f) * s;
									float	czw = ((float)bz + 0.5f) * s;
									float	yp;

									yp = po.Y -
										(face->Plan.VecteurNormal.X * (cxw - po.X) +
										 face->Plan.VecteurNormal.Z * (czw - po.Z)) / ny2;

									locale = (yp - (float)by * s) / s;
								}

								if(locale < 0.34f)
									slope_type = BLK_FORME_PENTE_X_PLUS_BAS + slope_dir - 1;
								else if(locale > 0.68f)
									slope_type = BLK_FORME_PENTE_X_PLUS_HAUT + slope_dir - 1;

								blk_SetShaped(bx, by, bz, (byte)type, (byte)slope_type);
								slopes++;
							}
							else if(blk_GetShape(bx, by, bz) == BLK_FORME_CUBE)
							{
								// Ne pas ecraser un biseau deja pose :
								// une meme cellule est touchee par
								// plusieurs faces d'origine, et les
								// faces laterales verticales arrivent
								// apres la rampe. Sans cette garde, le
								// cube reprenait systematiquement le
								// dessus et aucune pente ne survivait.
								blk_Set(bx, by, bz, (byte)type);
							}

							painted++;
							found = true;
							break;
						}

						// Aucun bloc derriere cette surface : la
						// cubisation a laisse un trou. On le
						// bouche du cote matiere — jamais du cote
						// salle, pour ne pas obstruer un passage.
						if(found == false)
						{
							vect_t	q;

							q.X = p.X - face->Plan.VecteurNormal.X * 0.5f * s;
							q.Y = p.Y - face->Plan.VecteurNormal.Y * 0.5f * s;
							q.Z = p.Z - face->Plan.VecteurNormal.Z * 0.5f * s;

							blk_WorldToBlock(q, &bx, &by, &bz);
							blk_Set(bx, by, bz, (byte)type);
							filled++;
						}
					}
				}
			}

			face = face->Next;
		}
	}

	m_ConsPrint((char *)"block: %d faces texturees, %d types",
		painted, blk_type_count - BLK_TYPE_COUNT);
	fprintf(stderr, "block: %d faces de brosses scriptees ignorees\n", blk_ab_vues);
	m_ConsPrint((char *)"block: %d trous combles (%.2f%% des surfaces)",
		filled, (painted + filled) ? (100.0 * filled / (painted + filled)) : 0.0);
	m_ConsPrint((char *)"block: %d pentes posees", slopes);
}

void blk_BlockifyMap()
{
	float		s = blocksize.value;
	vect_t		bmin, bmax;
	hBool		got = false;
	int		i;
	int		x0, y0, z0, x1, y1, z1;
	int		x, y, z;
	double		cells;
	int	ignores;
	int		solid = 0;

	if(blk_Init() == false)
		return;

	if(LeafArray == NULL || gNb_Leafs <= 0)
	{
		m_ConsPrint((char *)"block: aucune map BSP chargee");
		return;
	}

	if(s <= 0.0f)
		s = 32.0f;

	// Boite englobante de la map = union des boites de ses feuilles.
	bmin.X = bmin.Y = bmin.Z = 0.0f;
	bmax.X = bmax.Y = bmax.Z = 0.0f;

	for(i = 0; i < gNb_Leafs; i++)
	{
		vect_t	lmin = LeafArray[i].bbox.BoxMin;
		vect_t	lmax = LeafArray[i].bbox.BoxMax;

		if(got == false)
		{
			bmin = lmin;
			bmax = lmax;
			got = true;
			continue;
		}

		if(lmin.X < bmin.X) bmin.X = lmin.X;
		if(lmin.Y < bmin.Y) bmin.Y = lmin.Y;
		if(lmin.Z < bmin.Z) bmin.Z = lmin.Z;
		if(lmax.X > bmax.X) bmax.X = lmax.X;
		if(lmax.Y > bmax.Y) bmax.Y = lmax.Y;
		if(lmax.Z > bmax.Z) bmax.Z = lmax.Z;
	}

	if(got == false)
	{
		m_ConsPrint((char *)"block: boite englobante introuvable");
		return;
	}

	// Marge de 2 blocs : sans elle, les murs exterieurs n'auraient
	// aucune epaisseur et on deboucherait dans le vide en creusant.
	x0 = (int)floor(bmin.X / s) - 2;	x1 = (int)floor(bmax.X / s) + 2;
	y0 = (int)floor(bmin.Y / s) - 2;	y1 = (int)floor(bmax.Y / s) + 2;
	z0 = (int)floor(bmin.Z / s) - 2;	z1 = (int)floor(bmax.Z / s) + 2;

	cells = (double)(x1 - x0 + 1) * (double)(y1 - y0 + 1) * (double)(z1 - z0 + 1);

	// Bornes gardees pour la cartographie de navigation, qui raisonne
	// dans la grille plutot que sur des captures d'ecran.
	blk_bnd_x0 = x0; blk_bnd_x1 = x1;
	blk_bnd_y0 = y0; blk_bnd_y1 = y1;
	blk_bnd_z0 = z0; blk_bnd_z1 = z1;

	m_ConsPrint((char *)"block: map %d x %d x %d blocs (%.0f cellules)",
		x1 - x0 + 1, y1 - y0 + 1, z1 - z0 + 1, cells);

	if(cells > 12000000.0)
	{
		m_ConsPrint((char *)"block: trop volumineux, augmente blocksize ou utilise blockify N");
		return;
	}

	ignores = 0;

	for(z = z0; z <= z1; z++)
	for(y = y0; y <= y1; y++)
	for(x = x0; x <= x1; x++)
	{
		vect_t	p;

		p.X = ((float)x + 0.5f) * s;
		p.Y = ((float)y + 0.5f) * s;
		p.Z = ((float)z + 0.5f) * s;

		// Une brosse scriptee n'est pas du decor : elle obeit a son
		// script et se dessine a part. La solidifier la figerait.
		if(blk_DansBrosseScriptee(p))
		{
			ignores++;
			continue;
		}

		if(blk_CellIsSolid(p, s))
		{
			blk_Set(x, y, z, BLK_PIERRE);
			solid++;
		}
	}

	m_ConsPrint((char *)"block: %d blocs pleins, %d chunks", solid, blk_chunk_count);
	fprintf(stderr, "block: %d cellules laissees aux brosses scriptees\n", ignores);

	// Deuxieme passe : rendre aux blocs les textures du niveau.
	blk_PaintFromFaces(s);
}


//======================================================================
//	Affichage
//======================================================================

// Libelle de la selection courante, blocs et entites confondus.
const char *blk_SelectionName()
{
	static char	buffer[64];

	if(blk_current_type >= blk_type_count)
	{
		int	kind = blk_current_type - blk_type_count;

		if(kind >= 0 && kind < BLK_ENTITY_COUNT)
			return blk_entity[kind].name;

		return "?";
	}

	if(blk_current_type < BLK_TYPE_COUNT)
		return blk_type_name[blk_current_type];

	// Types crees a la cubisation : ils n'ont pas de nom, on affiche
	// leur rang dans la palette.
	snprintf(buffer, sizeof(buffer), "texture map %d",
		blk_current_type - BLK_TYPE_COUNT + 1);

	return buffer;
}


void blk_DispHUD()
{
	if(blk_ready == false)
		return;

	// En jeu, RIEN.
	//
	// Cette ligne rappelait la touche du menu, en haut et en grand, a
	// chaque image d'une partie. On ne l'oublie qu'une fois, et elle
	// mangeait la largeur de l'ecran par dessus le reste. L'edition la
	// garde : la on a vraiment besoin de la liste des touches.
	if(editmode.value == 0.0f)
		return;

	g_DispString(14, (char *)"EDITION - %s   (G poser / B retirer / T changer / M menu)",
		blk_SelectionName());
	g_DispString(14, (char *)"Y cubiser la map   U collision BSP: %s",
		blockonly.value ? "ignoree" : "active");
}


//======================================================================
//	Commandes console
//======================================================================

static void blk_BuildTestStructure()
{
	int	px, py, pz;
	int	x, y, z;
	int	placed = 0;

	if(blk_Init() == false)
	{
		m_ConsPrint((char *)"block: socle indisponible");
		return;
	}

	// Devant le joueur, pas sous ses pieds : une structure noyee dans le
	// sol BSP ne sert a rien pour juger l'echelle.
	{
		vect_t	dir = blk_ViewDir();
		vect_t	target;
		float	dist = blocksize.value * 5.0f;

		target.X = gCamera.Pos.X + dir.X * dist;
		target.Y = gCamera.Pos.Y + dir.Y * dist;
		target.Z = gCamera.Pos.Z + dir.Z * dist;

		blk_WorldToBlock(target, &px, &py, &pz);
	}

	// Un mur de reference : 5 de large, 3 de haut, avec une rangee de
	// citrouilles en haut pour reperer l'orientation.
	for(x = -2; x <= 2; x++)
	for(y = 0; y < 3; y++)
	{
		blk_Set(px + x, py + y, pz,
			(y == 2) ? BLK_CITROUILLE : ((y == 0) ? BLK_PIERRE : BLK_BOIS));
		placed++;
	}

	// Un bloc isole a cote, pour juger la taille d'un cube seul.
	blk_Set(px + 4, py, pz, BLK_TERRE);
	placed++;

	(void)z;

	m_ConsPrint((char *)"block: %d blocs poses en (%d %d %d)", placed, px, py, pz);
}


static void blk_ClearWorld()
{
	int	i;

	if(blk_chunks == NULL)
		return;

	for(i = 0; i < blk_chunk_count; i++)
	{
		if(blk_chunks[i].vbo)
			GFX_DeleteBuffers(1, &blk_chunks[i].vbo);
	}

	memset(blk_chunks, 0, sizeof(blkchunk_t) * BLK_MAX_CHUNKS);

	for(i = 0; i < BLK_HASH_SIZE; i++)
		blk_hash_head[i] = -1;

	blk_chunk_count = 0;
	blk_type_count = BLK_TYPE_COUNT;
}


static void blk_cons_Clear()
{
	int	i;

	if(blk_chunks == NULL)
		return;

	for(i = 0; i < blk_chunk_count; i++)
	{
		if(blk_chunks[i].vbo)
			GFX_DeleteBuffers(1, &blk_chunks[i].vbo);
	}

	memset(blk_chunks, 0, sizeof(blkchunk_t) * BLK_MAX_CHUNKS);

	for(i = 0; i < BLK_HASH_SIZE; i++)
		blk_hash_head[i] = -1;

	blk_chunk_count = 0;

	m_ConsPrint((char *)"block: monde vide");
}


static void blk_cons_Blockify()
{
	int	radius = 16;

	if(CmdLineArg != NULL)
	{
		int	value = atoi(CmdLineArg);

		if(value > 0)
			radius = value;
	}

	blk_Blockify(gCamera.Pos, radius);
}


// Enregistrement precoce : appele AVANT m_InitConsole, sans quoi ces
// variables ne seraient pas connues au moment ou la config est lue et
// startmap resterait sans effet.
/* ---------------------------------------------------------------------
   Mode developpeur : la galerie des creatures.

   Affiche une creature et une animation, l'original a gauche et la
   version repassee par Blender a droite, jouees en meme temps. C'est le
   seul moyen honnete de juger une conversion : les chiffres disent que
   l'ecart est de 0,04 unite sur 65, l'oeil dit si c'est vrai.

   Commande console : creatures. Fleches pour changer de bete et
   d'animation, Echap pour sortir.
   --------------------------------------------------------------------- */

#define BLK_VUE_NB	6

// Le fantome n'a PAS de .ms3d : il est ne dans Blender, pas dans
// MilkShape. La colonne « origine » de la galerie restera donc vide pour
// lui, et c'est normal — c'est la premiere creature du jeu qui n'a pas
// d'ancetre a comparer.
static const char *blk_vue_noms[BLK_VUE_NB] =
{
	"depla", "morbak", "zebat", "subzerat", "zemummy", "fantome"
};

// Les memes, vues du moteur. La galerie travaille par NOM de modele, le
// jeu par identifiant d'entite : sans cette correspondance, la hauteur
// reglee ici ne pouvait pas etre celle appliquee la bas.
static const int blk_vue_ids[BLK_VUE_NB] =
{
	DEPLA, MORBAK, ZEBAT, SUBZERAT, ZEMUMMY, FANTOME
};

static const char *blk_vue_anims[4] =
{
	"attente", "course", "attaque", "mort"
};

static Model	blk_vue_origine[BLK_VUE_NB];
static Model	blk_vue_blender[BLK_VUE_NB];

// Variante moins anguleuse, chargee depuis model/hd/. Elle sert a juger
// ce que la subdivision apporte, et ce qu'elle coute.
static Model	blk_vue_hd[BLK_VUE_NB];
static hBool	blk_vue_hd_ok[BLK_VUE_NB];
static hBool	blk_vue_hd_actif = false;
static hBool	blk_vue_prete[BLK_VUE_NB];
static hBool	blk_vue_a_blender[BLK_VUE_NB];
static int	blk_vue_creature = 0;
static int	blk_vue_anim = 0;
static float	blk_vue_cap = 0.0f;
static hBool	blk_vue_tourne = true;
static ENTITY	blk_vue_ent;
static int	blk_vue_touche = 0;

// Arme montree dans la galerie. En jeu elle est tiree au sort a la
// naissance ; ici on veut pouvoir comparer les deux a volonte.
static int	blk_vue_arme = GUN3;

// Le coup tire dans la galerie. Origine et direction sont FIGEES a
// l'instant du tir : un projectile part une fois et poursuit sa route,
// il ne suit pas le bras qui recule.
static float	blk_vue_tir = -1.0f;
static float	blk_vue_tir_pos[3];
static float	blk_vue_tir_dir[3];


// Charge une creature a la demande : les deux jeux de fichiers d'un coup
// tiendraient en memoire sans probleme, mais l'attente au demarrage se
// verrait.
static void blk_VueCharge(int i)
{
	char	nom[64];

	if(i < 0 || i >= BLK_VUE_NB || blk_vue_prete[i])
		return;

	blk_vue_prete[i] = true;

	strncpy(nom, blk_vue_noms[i], sizeof(nom) - 1);
	nom[sizeof(nom) - 1] = '\0';

	// A gauche, la creature de 2001 : ses .ms3d d'origine, en ignorant
	// le .h3d. Cette reference ne bouge jamais — c'est ce qui permet de
	// juger chaque amelioration, aujourd'hui et dans six mois.
	msk_LoadMS3D(&blk_vue_origine[i], nom);

	// A droite, ce que produit la chaine aujourd'hui : le .h3d s'il
	// existe, les .ms3d sinon.
	blk_vue_a_blender[i] = msk_LoadData(&blk_vue_blender[i], nom);

	// La variante affinee, si elle a ete construite. On verifie qu'elle
	// porte VRAIMENT une animation : un chargement partiellement
	// reussi laisserait un modele vide, et le dessiner planterait.
	blk_vue_hd_ok[i] = msk_LoadDataFrom(&blk_vue_hd[i], nom, "hd/");

	if(blk_vue_hd_ok[i])
	{
		if(blk_vue_hd[i].BoneAnim[0][0] == NULL
			|| blk_vue_hd[i].m_numMeshes == 0
			|| blk_vue_hd[i].m_pVertices == NULL)
		{
			blk_vue_hd_ok[i] = false;
			m_ConsPrint((char *)"creatures: variante affinee de %s inutilisable",
				nom);
		}
	}
}


// La munition tiree dans la galerie : un trait lumineux qui part de la
// gueule de l'arme et file devant. Il ne remplace pas le projectile du
// jeu — il montre d'ou celui-ci partirait, ce qui est precisement le
// reglage difficile a juger autrement.
// La munition tiree dans la galerie : un trait lumineux lance depuis la
// gueule de l'arme. Son origine et sa direction ont ete relevees au
// moment du tir et ne bougent plus — c'est ce qui la distingue d'un
// decor accroche a l'arme.
static void blk_VueTraceur()
{
	float	pos[3], avance;
	int	munition;

	if(blk_vue_tir < 0.0f || blk_vue_tir > 0.9f)
		return;

	// La munition de CHAQUE arme, celle du jeu.
	//
	// Deux seulement etaient prevues, du temps ou le depla n'avait le
	// choix qu'entre son tromblon et une arbalete. Un joueur en reseau
	// peut porter n'importe laquelle des cinq : il faut voir partir la
	// bombe du lance bombes et la roquette du lance roquettes, sans
	// quoi on ne sait pas ce qu'on regle.
	//
	// La massue ne tire rien : c'est le geste qui compte, et l'animation
	// d'attaque s'en charge deja.
	switch(blk_vue_arme)
	{
		case GUN1:	munition = FLECHE; break;
		case GUN2:	munition = BOMBE; break;
		case GUN4:	munition = ROQUETTE; break;
		case SABRE:	munition = -1; break;
		default:	munition = SPINE; break;
	}

	if(munition < 0)
		return;

	// La munition part de la gueule, pas de la main.
	avance = 26.0f + blk_vue_tir * 420.0f;

	// La lueur du depart, brieve, A LA GUEULE — pas a la main. La gueule
	// se trouve a (longueur - marge) x echelle devant elle, soit 26
	// unites pour l'une comme pour l'autre arme, l'echelle etant
	// normalisee sur la longueur.
	if(blk_vue_tir < 0.12f && blk_vue_arme != GUN1 && blk_vue_arme != SABRE)
	{
		float	r = 3.0f + blk_vue_tir * 90.0f;
		float	a = 1.0f - blk_vue_tir / 0.12f;
		float	g[3];
		int	k;

		g[0] = blk_vue_tir_pos[0] + blk_vue_tir_dir[0] * 26.0f;
		g[1] = blk_vue_tir_pos[1] + blk_vue_tir_dir[1] * 26.0f;
		g[2] = blk_vue_tir_pos[2] + blk_vue_tir_dir[2] * 26.0f;

		glDisable(GL_TEXTURE_2D);
		glDepthMask(GL_FALSE);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		glColor4f(1.0f, 0.85f, 0.35f, a);

		glBegin(GL_TRIANGLES);
		for(k = 0; k < 10; k++)
		{
			float	c = (float)cos(k * 0.6283f), s2 = (float)sin(k * 0.6283f);

			glVertex3f(g[0], g[1], g[2]);
			glVertex3f(g[0] + c * r, g[1] + s2 * r, g[2] + c * r * 0.4f);
			glVertex3f(g[0] + c * r * 0.6f, g[1] + s2 * r * 1.4f,
				g[2] - s2 * r * 0.4f);
		}
		glEnd();

		glDisable(GL_BLEND);
		glDepthMask(GL_TRUE);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glEnable(GL_TEXTURE_2D);
	}

	pos[0] = blk_vue_tir_pos[0] + blk_vue_tir_dir[0] * avance;
	pos[1] = blk_vue_tir_pos[1] + blk_vue_tir_dir[1] * avance;
	pos[2] = blk_vue_tir_pos[2] + blk_vue_tir_dir[2] * avance;

	if(munition == FLECHE)
	{
		// La pointe de la fleche est du cote oppose a son axe de
		// modele : sans ce retournement elle vole a reculons.
		float	sens[3];

		sens[0] = -blk_vue_tir_dir[0];
		sens[1] = -blk_vue_tir_dir[1];
		sens[2] = -blk_vue_tir_dir[2];

		gl_ModeleOriente(munition, pos, sens, 1.6f);
		return;
	}

	// Tout ce qui n'est pas un plomb part en UN SEUL exemplaire.
	//
	// La gerbe ci-dessous etait appliquee a tout ce qui n'etait pas une
	// fleche : la bombe et la roquette sortaient donc en grappe de neuf,
	// avec l'allure des plombs du tromblon. On ne voyait pas ce qu'on
	// avait choisi.
	if(munition != SPINE)
	{
		gl_ModeleOriente(munition, pos, blk_vue_tir_dir, 1.6f);
		return;
	}

	// Le tromblon crache une GERBE. Un plomb unique ne se voyait pas et
	// ne disait rien de l'arme ; on en montre plusieurs, ecartes autour
	// de l'axe du tir, comme Launch le fait en jeu.
	{
		// Neuf plombs, ecartes davantage : une gerbe se reconnait a
		// son ouverture, pas au nombre de grains.
		static const float	ecart[9][2] =
		{
			{  0.000f,  0.000f },
			{  0.085f,  0.045f }, { -0.070f,  0.080f },
			{  0.050f, -0.090f }, { -0.090f, -0.035f },
			{  0.130f, -0.020f }, { -0.020f,  0.135f },
			{ -0.125f, -0.075f }, {  0.060f,  0.115f }
		};
		float	lat[3], vert[3], n;
		int	k;

		// Deux directions perpendiculaires au tir, pour ecarter les
		// plombs autour de lui.
		lat[0] = -blk_vue_tir_dir[2]; lat[1] = 0.0f; lat[2] = blk_vue_tir_dir[0];
		n = (float)sqrt(lat[0]*lat[0] + lat[2]*lat[2]);
		if(n < 0.001f) { lat[0] = 1.0f; lat[2] = 0.0f; n = 1.0f; }
		lat[0] /= n; lat[2] /= n;

		vert[0] = lat[1]*blk_vue_tir_dir[2] - lat[2]*blk_vue_tir_dir[1];
		vert[1] = lat[2]*blk_vue_tir_dir[0] - lat[0]*blk_vue_tir_dir[2];
		vert[2] = lat[0]*blk_vue_tir_dir[1] - lat[1]*blk_vue_tir_dir[0];

		for(k = 0; k < 9; k++)
		{
			float	p[3], d[3];
			int	c;

			for(c = 0; c < 3; c++)
			{
				d[c] = blk_vue_tir_dir[c]
					+ lat[c] * ecart[k][0] + vert[c] * ecart[k][1];
				p[c] = blk_vue_tir_pos[c] + d[c] * avance;
			}

			gl_ModeleOriente(munition, p, d, 2.0f);
		}
	}
}


// Le fantome se dessine en spectre : c'est la creature, pas le modele,
// qui decide du rendu.
// Le fantome de la galerie est-il efface ? Touche V.
static hBool	blk_vue_voile = false;


static hBool blk_VueEstSpectre()
{
	return (hBool)(strcmp(blk_vue_noms[blk_vue_creature], "fantome") == 0);
}


static void blk_VueDessineModele(Model *m, float x, float taille, hBool arme)
{
	// Garde-fou : l'animation courante doit exister. Sans elle,
	// Model_advanceAnimation dereference un pointeur nul.
	if(m->m_numMeshes == 0 || m->m_pVertices == NULL)
		return;

	if(m->BoneAnim[0][m->m_indexBoneAnim[0]] == NULL)
		return;

	// Le modele est en espace local : c'est a l'appelant de le poser,
	// exactement comme le fait gl_DrawEntity pour une entite du jeu.
	glPushMatrix();
	glTranslatef(x, 0.0f, 0.0f);
	glRotatef(blk_vue_cap, 0.0f, 1.0f, 0.0f);
	glScalef(taille, taille, taille);

	Model_advanceAnimation(&blk_vue_ent, m);
	// Dans la galerie, l'effacement est commande a la main : le calcul
	// automatique s'appuie sur le cycle jour nuit, qui n'existe pas
	// ici — il y voyait un plein jour permanent et rendait le spectre
	// invisible.
	if(blk_VueEstSpectre())
		msk_spectre_voile_force = blk_vue_voile ? 1.0f : 0.0f;
	else
		msk_spectre_voile_force = -1.0f;

	msk_spectre = blk_VueEstSpectre();
	msk_draw(m, &blk_vue_ent, 1000.0f, 1.0f, 1.0f, 1.0f);
	msk_spectre = false;

	// L'arme aussi : c'est en la voyant jouer les quatre animations,
	// cote a cote avec l'original, qu'on regle sa tenue.
	if(arme)
	{
		gl_ArmeSurOs(m, &blk_vue_ent, "handR", blk_vue_arme, NULL,
			1.0f, 1.0f, 1.0f);

		blk_VueTraceur();
	}
	else
	{
		// Les creatures sans main la portent AU DESSUS DE LA TETE.
		//
		// Une morbak pilotee par un joueur doit montrer son arme comme
		// les autres : c'est ce qui dit a quoi l'on a affaire avant de
		// s'en approcher. Faute de main ou l'accrocher, on la pose au
		// dessus, ou elle se lit comme un attribut.
		// LA MEME routine que le jeu, pas une copie qui lui ressemble.
		//
		// Cette galerie sert a regler ce qu'on verra en partie : le jour
		// ou les deux dessins divergent, elle ment. Ils partagent donc le
		// code, et le reglage vaut par construction.
		float	pique = 0.0f;
		float	baisse = 0.0f;

		// Le BALANCEMENT du coup.
		//
		// Une creature sans main ne peut pas armer son bras : son arme
		// restait donc parfaitement immobile pendant l'attaque, ce qui
		// se voit surtout avec la massue, dont le coup EST le geste.
		if(blk_vue_tir >= 0.0f && blk_vue_tir < 0.5f)
		{
			float	k = (float)sin(blk_vue_tir / 0.5f * 3.14159f);

			// En DEGRES, comme le tangage du regard : c'est la meme
			// entree, elle doit avoir la meme unite des deux cotes.
			pique = -k * 58.0f;
			baisse = k * 6.0f;
		}

		blk_vue_ent.entity_id = blk_vue_ids[blk_vue_creature];
		gl_ArmeSurTete(&blk_vue_ent, blk_vue_arme, pique, baisse);

		// Le tir vaut pour elles aussi : c'est ce qui permet de juger
		// une munition sur une creature qui n'a pas de main.
		blk_VueTraceur();
	}

	glPopMatrix();
}


// Un appui, une action. Sans ca une pression de deux dixiemes de seconde
// ferait defiler toute la menagerie.
static hBool blk_VueAppui(int scancode, int memoire)
{
	if(IN_IsPressed(scancode) == false)
	{
		if(blk_vue_touche == memoire)
			blk_vue_touche = 0;
		return false;
	}

	if(blk_vue_touche == memoire)
		return false;

	blk_vue_touche = memoire;
	return true;
}


static void blk_VueEntrees()
{
	int	avant_creature = blk_vue_creature;
	int	avant_anim = blk_vue_anim;

	if(blk_VueAppui(SDL_SCANCODE_RIGHT, 1))
		blk_vue_creature = (blk_vue_creature + 1) % BLK_VUE_NB;
	if(blk_VueAppui(SDL_SCANCODE_LEFT, 2))
		blk_vue_creature = (blk_vue_creature + BLK_VUE_NB - 1) % BLK_VUE_NB;
	if(blk_VueAppui(SDL_SCANCODE_UP, 3))
		blk_vue_anim = (blk_vue_anim + 1) % 4;
	if(blk_VueAppui(SDL_SCANCODE_DOWN, 4))
		blk_vue_anim = (blk_vue_anim + 3) % 4;
	if(blk_VueAppui(SDL_SCANCODE_SPACE, 5))
		blk_vue_tourne = !blk_vue_tourne;

	// V : le fantome s'efface ou reapparait.
	//
	// En jeu, cet effacement suit un cycle ; ici il se commande, sinon
	// on ne pourrait juger ni l'un ni l'autre des deux etats.
	if(blk_VueAppui(SDL_SCANCODE_V, 9))
		blk_vue_voile = blk_vue_voile ? false : true;

	// H : bascule la variante affinee, pour juger ce que la subdivision
	// apporte — et ce qu'elle coute.
	if(blk_VueAppui(SDL_SCANCODE_H, 8))
	{
		blk_vue_hd_actif = !blk_vue_hd_actif;

		// La variante affinee n'a jamais recu les changements
		// d'animation : on la met au diapason en la prenant en main.
		if(blk_vue_hd_actif && blk_vue_hd_ok[blk_vue_creature])
			msk_ChangeAnim(&blk_vue_ent,
				&blk_vue_hd[blk_vue_creature], blk_vue_anim);
	}

	// A : parcourt les CINQ armes du jeu.
	//
	// Deux ne suffisaient plus : depuis que les joueurs en reseau
	// portent celle qu'ils ont ramassee, il faut pouvoir juger chacune
	// sur chaque creature. C'est ici qu'on regle une tenue, pas en
	// relancant deux parties.
	if(blk_VueAppui(SDL_SCANCODE_A, 6))
	{
		static const int	armes[5] = { SABRE, GUN1, GUN2, GUN3, GUN4 };
		int			k;

		for(k = 0; k < 5; k++)
		if(armes[k] == blk_vue_arme)
		{
			blk_vue_arme = armes[(k + 1) % 5];
			break;
		}

		if(k >= 5)
			blk_vue_arme = armes[0];
	}

	// R : fait tourner l'arme posee d'un quart de tour.
	//
	// Je devinais cette valeur d'un essai a l'autre, et je me trompais
	// a chaque fois : coucher le grand axe d'un objet ne dit rien de la
	// face qui doit regarder le ciel, et cela depend de chaque modele.
	// Sous une touche, la bonne valeur se trouve en deux secondes au
	// lieu d'un aller-retour.
	if(blk_VueAppui(SDL_SCANCODE_R, 10))
	{
		armeteteroll.value += 90.0f;

		if(armeteteroll.value >= 360.0f)
			armeteteroll.value = 0.0f;
	}

	// F : retourne l'arme posee bout pour bout.
	//
	// Le roulis et le sens sont deux choses differentes, et je les ai
	// confondues : l'une decide quelle face regarde le ciel, l'autre de
	// quel cote pointe la gueule. Toutes deux sous une touche, on les
	// regle en quelques appuis au lieu de plusieurs allers-retours.
	if(blk_VueAppui(SDL_SCANCODE_F, 11))
		armetetesens.value = -armetetesens.value;

	// G / B : monte et descend l'arme posee.
	//
	// La bonne hauteur n'est pas la meme pour une araignee au ras du sol
	// et pour une mommie dressee : la regler a l'oeil, creature par
	// creature, vaut mieux que de chercher une valeur unique qui ne
	// conviendrait a aucune.
	if(blk_VueAppui(SDL_SCANCODE_G, 12))
		armetete.value += 2.0f;
	if(blk_VueAppui(SDL_SCANCODE_B, 13))
		armetete.value -= 2.0f;

	// T : declenche le tir. On repart du debut meme si l'attaque joue
	// deja — c'est tout l'interet, pouvoir la rejouer a volonte.
	if(blk_VueAppui(SDL_SCANCODE_T, 7))
	{
		int	k;

		blk_vue_anim = MSK_ATTACK;
		blk_VueCharge(blk_vue_creature);
		blk_vue_tir = 0.0f;

		// Releve unique : la ou se trouve la main, et vers ou pointe
		// le bras, a cet instant precis.
		{
			Model	*mv = blk_vue_a_blender[blk_vue_creature]
				? &blk_vue_blender[blk_vue_creature]
				: &blk_vue_origine[blk_vue_creature];
			int	ib = msk_TrouveOs(mv, 0, "armR");
			float	n;

			// Sans main, on tire d'au dessus de la tete.
			//
			// Le tir etait purement et simplement annule pour toute
			// creature depourvue d'os � handR � : la morbak, la
			// chauve-souris, la mommie. Or ce sont justement celles
			// qui portent leur arme au dessus d'elles, et dont il faut
			// pouvoir juger le depart du coup.
			if(msk_PositionOs(mv, 0, "handR", blk_vue_tir_pos) == false
				|| ib < 0)
			{
				blk_vue_tir_pos[0] = 0.0f;
				blk_vue_tir_pos[1] = o_HauteurArmeTete(blk_vue_ids[blk_vue_creature]);
				blk_vue_tir_pos[2] = 0.0f;

				// Le projectile part a l'OPPOSE de l'axe couche.
				//
				// L'arme paraissait bien orientee et son tir partait a
				// l'envers : c'est que la gueule du modele se trouve du
				// cote oppose a celui vers lequel on couche son grand
				// axe. Meme constat que pour la fleche de l'arbalete,
				// qui volait a reculons pour la meme raison.
				blk_vue_tir_dir[0] = 0.0f;
				blk_vue_tir_dir[1] = 0.0f;
				blk_vue_tir_dir[2] = -armetetesens.value;
			}
			else
			{
				const float	*coude = mv->BoneAnim[0][mv->m_indexBoneAnim[0]]
						->m_pJoints[ib].m_final.m_matrix;

				blk_vue_tir_dir[0] = blk_vue_tir_pos[0] - coude[12];
				blk_vue_tir_dir[1] = blk_vue_tir_pos[1] - coude[13];
				blk_vue_tir_dir[2] = blk_vue_tir_pos[2] - coude[14];

				n = (float)sqrt(blk_vue_tir_dir[0] * blk_vue_tir_dir[0]
					+ blk_vue_tir_dir[1] * blk_vue_tir_dir[1]
					+ blk_vue_tir_dir[2] * blk_vue_tir_dir[2]);

				if(n < 0.001f)
					blk_vue_tir = -1.0f;
				else
				{
					blk_vue_tir_dir[0] /= n;
					blk_vue_tir_dir[1] /= n;
					blk_vue_tir_dir[2] /= n;
				}
			}
		}

		for(k = 0; k < 2; k++)
		{
			Model	*m = k ? &blk_vue_blender[blk_vue_creature]
					: &blk_vue_origine[blk_vue_creature];

			if(k && blk_vue_a_blender[blk_vue_creature] == false)
				continue;

			msk_ChangeAnim(&blk_vue_ent, m, MSK_ATTACK);
			Model_restart(&blk_vue_ent, m);

			// Un tir se joue UNE fois. En boucle, on ne verrait plus
			// ni le depart du coup ni le retour de l'arme.
			if(m->BoneAnim[0][MSK_ATTACK])
				m->BoneAnim[0][MSK_ATTACK]->m_looping = false;
		}
	}

	if(blk_vue_creature != avant_creature || blk_vue_anim != avant_anim)
	{
		// Relancer les deux animations ensemble : decalees, on
		// comparerait deux instants differents et tout semblerait faux.
		blk_VueCharge(blk_vue_creature);
		msk_ChangeAnim(&blk_vue_ent, &blk_vue_origine[blk_vue_creature],
			blk_vue_anim);
		if(blk_vue_a_blender[blk_vue_creature])
			msk_ChangeAnim(&blk_vue_ent, &blk_vue_blender[blk_vue_creature],
				blk_vue_anim);
		if(blk_vue_hd_ok[blk_vue_creature])
			msk_ChangeAnim(&blk_vue_ent, &blk_vue_hd[blk_vue_creature],
				blk_vue_anim);
	}

	if(IN_IsPressed(SDL_SCANCODE_ESCAPE) || IN_IsPressed(DIK_ESCAPE))
		ProgramState = PS_PRES;
}


void blk_VueCreatures()
{
	Camera_t	sauve;
	int		i;

	gl_ClearScreen();

	// Les entrees d'abord : sans cet appel, que j'avais oublie, la
	// galerie s'affichait mais ne repondait a rien.
	blk_VueEntrees();

	i = blk_vue_creature;
	blk_VueCharge(i);
	blk_vue_ent.parent_id = 0;
	blk_vue_ent.mst_arme = blk_vue_arme;

	if(blk_vue_tourne)
		blk_vue_cap += gFrameTime_msec * 0.04f;

	if(blk_vue_tir >= 0.0f)
		blk_vue_tir += gFrameTime_msec * 0.0012f;

	// Camera propre au visualiseur, posee devant les deux modeles. On
	// restaure celle du jeu en sortant : la partie continue derriere.
	sauve = gCamera;

	// Les modeles sont deja debout : leur axe vertical est Y, celui du
	// jeu, et gl_DrawEntity ne leur applique aucune rotation d'assiette.
	// Je leur en ajoutais une, qui les couchait sur le dos.
	gCamera.Pos.X = 0.0f;
	gCamera.Pos.Y = 38.0f;
	gCamera.Pos.Z = 155.0f;
	gCamera.Rot.X = 0.0f;
	gCamera.Rot.Y = 0.0f;
	gCamera.Rot.Z = 0.0f;

	gl_CameraView();

	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);

	// UNE seule creature, au centre.
	//
	// La galerie montrait le modele de 2001 a cote de sa conversion,
	// pour juger la seconde a l'aune du premier. Cette comparaison a
	// fait son office ; ce qu'on regle ici desormais, ce sont les armes
	// et les tirs, et deux exemplaires cote a cote n'y aident plus.
	if(blk_vue_hd_actif && blk_vue_hd_ok[i])
		blk_VueDessineModele(&blk_vue_hd[i], 0.0f, 1.6f,
			gunhand.value != 0.0f && i == 0);
	else if(blk_vue_a_blender[i])
		blk_VueDessineModele(&blk_vue_blender[i], 0.0f, 1.6f,
			gunhand.value != 0.0f && i == 0);
	else
		blk_VueDessineModele(&blk_vue_origine[i], 0.0f, 1.6f,
			gunhand.value != 0.0f && i == 0);

	gCamera = sauve;

	g_DispString(16, (char *)"%s  -  %s", blk_vue_noms[i],
		blk_vue_anims[blk_vue_anim]);
	g_DispString(13, (char *)"modele : %s",
		blk_vue_a_blender[i] ? "chaine Blender" : "original 2001");
	g_DispString(13, (char *)"fleches G/D: creature   H/B: animation");
	g_DispString(13, (char *)"espace: rotation        echap: sortir");
	{
		const char	*nom = "?";

		switch(blk_vue_arme)
		{
			case SABRE:	nom = "massue"; break;
			case GUN1:	nom = "arbalete"; break;
			case GUN2:	nom = "lance bombes"; break;
			case GUN3:	nom = "tromblon"; break;
			case GUN4:	nom = "lance roquettes"; break;
		}

		g_DispString(13, (char *)"A: arme -> %s        T: tirer", nom);
		g_DispString(13, (char *)"R: roulis %d   F: sens %s   G/B: hauteur %d",
			(int)armeteteroll.value,
			armetetesens.value < 0.0f ? "avant" : "arriere",
			(int)o_HauteurArmeTete(blk_vue_ids[blk_vue_creature]));
	}
	if(blk_VueEstSpectre())
		g_DispString(13, (char *)"V: spectre -> %s",
			blk_vue_voile ? "efface" : "visible");

	g_DispString(13, (char *)"H: maillage -> %s",
		blk_vue_hd_actif
			? (blk_vue_hd_ok[i] ? "affine" : "affine ABSENT")
			: "normal");
}


// ---------------------------------------------------------------------
//	La galerie des armes
// ---------------------------------------------------------------------
//
// Meme intention que celle des creatures, mais les armes ne sont pas des
// modeles a squelette : ce sont des maillages d'entite, charges depuis
// les .ent. On les dessine donc par gl_ModeleOriente, ecrit a l'origine
// pour accrocher le tromblon a la main du Deplat — il place un modele
// selon une direction, ce qui est exactement ce qu'il faut ici.
//
// L'arme tourne sur elle meme : c'est le seul moyen de juger un modele
// qu'on ne voit d'ordinaire que sous un angle, tenu devant la camera.

#define BLK_ARME_NB	5

static const int	blk_arme_id[BLK_ARME_NB] =
{
	SABRE, GUN1, GUN2, GUN3, GUN4
};

static const char *blk_arme_nom[BLK_ARME_NB] =
{
	"massue", "arbalete", "lance bombes", "tromblon", "lance roquettes"
};

static int	blk_arme_vue = 0;
static float	blk_arme_cap = 0.0f;
static hBool	blk_arme_tourne = true;
static float	blk_arme_zoom = 1.0f;


static void blk_VueArmesEntrees()
{
	static hBool	pret = true;

	if(IN_IsPressed(SDL_SCANCODE_ESCAPE))
	{
		ProgramState = PS_GAME;
		return;
	}

	if(IN_IsPressed(SDL_SCANCODE_RIGHT))
	{
		if(pret)
		{
			pret = false;
			blk_arme_vue = (blk_arme_vue + 1) % BLK_ARME_NB;
		}
	}
	else if(IN_IsPressed(SDL_SCANCODE_LEFT))
	{
		if(pret)
		{
			pret = false;
			blk_arme_vue = (blk_arme_vue + BLK_ARME_NB - 1) % BLK_ARME_NB;
		}
	}
	else if(IN_IsPressed(SDL_SCANCODE_SPACE))
	{
		if(pret)
		{
			pret = false;
			blk_arme_tourne = blk_arme_tourne ? false : true;
		}
	}
	else
		pret = true;

	// Zoom continu : on maintient la touche.
	if(IN_IsPressed(SDL_SCANCODE_UP))
		blk_arme_zoom += gFrameTime_msec * 0.0016f;
	if(IN_IsPressed(SDL_SCANCODE_DOWN))
		blk_arme_zoom -= gFrameTime_msec * 0.0016f;

	if(blk_arme_zoom < 0.25f)
		blk_arme_zoom = 0.25f;
	if(blk_arme_zoom > 4.0f)
		blk_arme_zoom = 4.0f;
}


void blk_VueArmes()
{
	Camera_t	sauve;
	float		pos[3] = { 0.0f, 0.0f, 0.0f };
	float		dir[3];
	int		id;

	gl_ClearScreen();

	blk_VueArmesEntrees();

	if(ProgramState != PS_ARMES)
		return;

	if(blk_arme_tourne)
		blk_arme_cap += gFrameTime_msec * 0.05f;

	sauve = gCamera;

	// Meme reglage que la galerie des creatures.
	//
	// J'avais place la camera en Z NEGATIF et appele gl_ProjectView :
	// on regardait du mauvais cote, sans texture active, et rien ne
	// s'affichait. Celle des creatures fonctionne — on la copie plutot
	// que de la reinventer.
	gCamera.Pos.X = 0.0f;
	gCamera.Pos.Y = 8.0f;
	gCamera.Pos.Z = 62.0f;
	gCamera.Rot.X = 0.0f;
	gCamera.Rot.Y = 0.0f;
	gCamera.Rot.Z = 0.0f;

	gl_CameraView();

	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);

	// La direction tourne dans le plan horizontal : l'arme pivote donc
	// autour de son axe vertical, comme sur un presentoir.
	dir[0] = (float)cos((double)(blk_arme_cap * PIOVER180));
	dir[1] = 0.0f;
	dir[2] = (float)sin((double)(blk_arme_cap * PIOVER180));

	id = blk_arme_id[blk_arme_vue];

	gl_ModeleOriente(id, pos, dir, blk_arme_zoom * 1.6f);

	gCamera = sauve;

	// Le nom et les commandes, en clair : une galerie muette oblige a
	// relire le code pour savoir quoi presser.
	g_DispString(16, (char *)"ARME %d/%d : %s",
		blk_arme_vue + 1, BLK_ARME_NB, blk_arme_nom[blk_arme_vue]);
	g_DispString(13, (char *)"fleches G/D: arme    espace: rotation");
	g_DispString(13, (char *)"fleches H/B: zoom    echap: sortir");
}


// Entre dans la galerie des armes. Commande console : weapons.
static void blk_cons_Armes()
{
	ProgramState = PS_ARMES;
}


// Entre dans la galerie des creatures. Commande console : creatures.
static void blk_cons_Creatures()
{
	ProgramState = PS_CREATURES;
}


/* ---------------------------------------------------------------------
   La map centrale, cubisee : un manoir hante sur des collines.

   Le hub n'est pas un BSP. blk_BlockifyMap s'appuie sur les feuilles et
   sur la notion d'espace plein, que ce format n'a pas : on ne peut donc
   pas le cubiser en le convertissant. On le REBATIT.

   Ce qui est bati ici tient en trois idees. Un terrain vallonne, obtenu
   par un bruit de valeur a plusieurs octaves — le sol plat du hub est ce
   qui trahissait le plus sa vieille geometrie. Un manoir dont la
   silhouette reprend celle des maisons hantees de parc : facade
   symetrique, portique a colonnes, toit mansarde, deux tourelles en
   pointe. Et autour, ce qui fait le lieu plutot que le batiment — une
   allee, une grille, des pierres tombales, des arbres morts.

   Rien n'est importe : un maillage triangule ne se convertit pas en
   cubes sans perdre ce qui en fait un modele. Tout est pose bloc par
   bloc, ce qui a l'avantage d'etre modifiable en jeu comme le reste du
   monde.
   --------------------------------------------------------------------- */

static char	man_map[64] = "";


// Bruit de valeur : meme case, meme relief, a jamais. On interpole en
// douceur entre les points d'une grille lache, ce qui donne des collines
// plutot que du grain.
static float man_Bruit(int x, int z, int graine)
{
	int	n = x * 1619 + z * 31337 + graine * 6971;

	n = (n << 13) ^ n;
	n = n * (n * n * 15731 + 789221) + 1376312589;

	return (float)(n & 0x7fffffff) / 1073741823.5f - 1.0f;
}


static float man_Lisse(float a, float b, float t)
{
	t = t * t * (3.0f - 2.0f * t);
	return a + (b - a) * t;
}


static float man_Octave(float x, float z, float taille, int graine)
{
	float	fx = x / taille, fz = z / taille;
	int	ix = (int)floor(fx), iz = (int)floor(fz);
	float	tx = fx - (float)ix, tz = fz - (float)iz;

	float	a = man_Bruit(ix, iz, graine);
	float	b = man_Bruit(ix + 1, iz, graine);
	float	c = man_Bruit(ix, iz + 1, graine);
	float	d = man_Bruit(ix + 1, iz + 1, graine);

	return man_Lisse(man_Lisse(a, b, tx), man_Lisse(c, d, tx), tz);
}


// Altitude du terrain a une case donnee, en blocs.
static int man_Relief(int x, int z)
{
	float	h;
	float	dx = (float)x, dz = (float)z;
	float	d;

	h = man_Octave(dx, dz, 38.0f, 1) * 7.0f;
	h += man_Octave(dx, dz, 17.0f, 2) * 3.0f;
	h += man_Octave(dx, dz, 7.0f, 3) * 1.2f;

	// Le manoir a besoin d'une assise plate. On aplanit le terrain sous
	// son emprise, avec un raccord progressif pour eviter la falaise.
	d = (float)sqrt((double)(x * x + z * z));

	if(d < 46.0f)
	{
		float	f = d / 46.0f;

		f = f * f;
		h *= f;
	}

	return (int)h;
}


// Pose un bloc si la case est libre ou moins prioritaire.
static void man_Pose(int x, int y, int z, byte type)
{
	if(y < -40 || y > 80)
		return;

	blk_Set(x, y, z, type);
}


static void man_Boite(int x0, int y0, int z0, int x1, int y1, int z1,
	byte type)
{
	int	x, y, z;

	for(y = y0; y <= y1; y++)
	for(z = z0; z <= z1; z++)
	for(x = x0; x <= x1; x++)
		man_Pose(x, y, z, type);
}


// Une paroi creuse : les quatre murs, sans plancher ni plafond.
static void man_Murs(int x0, int y0, int z0, int x1, int y1, int z1,
	byte type)
{
	int	x, y, z;

	for(y = y0; y <= y1; y++)
	for(z = z0; z <= z1; z++)
	for(x = x0; x <= x1; x++)
	{
		if(x == x0 || x == x1 || z == z0 || z == z1)
			man_Pose(x, y, z, type);
	}
}


// Toit mansarde : des assises qui se retrecissent, la pente forte en bas
// et douce en haut. C'est ce profil casse qui donne son air a ces
// batiments.
static void man_Toit(int x0, int z0, int x1, int z1, int y, byte type,
	int hauteur)
{
	int	i;

	for(i = 0; i < hauteur; i++)
	{
		int	retrait = (i < hauteur / 2) ? i : hauteur / 2 + (i - hauteur / 2) * 2;

		if(x0 + retrait > x1 - retrait || z0 + retrait > z1 - retrait)
			break;

		man_Boite(x0 + retrait, y + i, z0 + retrait,
			x1 - retrait, y + i, z1 - retrait, type);
	}
}


// Une tourelle ronde, coiffee d'un cone.
static void man_Tourelle(int cx, int cz, int sol, int hauteur, int rayon)
{
	int	x, z, y, i;

	for(y = sol; y < sol + hauteur; y++)
	for(z = -rayon; z <= rayon; z++)
	for(x = -rayon; x <= rayon; x++)
	{
		int	d2 = x * x + z * z;

		if(d2 > rayon * rayon)
			continue;

		// Creuse : seule la couronne exterieure est batie.
		if(d2 < (rayon - 1) * (rayon - 1) && y > sol)
			continue;

		// Meurtrieres.
		if(y > sol + 3 && ((y - sol) % 5) == 0 && (x == 0 || z == 0))
			continue;

		man_Pose(cx + x, y, cz + z, man_pierre);
	}

	// Le cone.
	for(i = 0; i <= rayon + 2; i++)
	{
		int	r = rayon - i + 1;

		if(r < 0)
			break;

		for(z = -r; z <= r; z++)
		for(x = -r; x <= r; x++)
		{
			if(x * x + z * z > r * r)
				continue;
			man_Pose(cx + x, sol + hauteur + i, cz + z, man_tuile);
		}
	}
}


static void man_ArbreMort(int cx, int cz, int sol, int graine)
{
	int	h = 7 + (int)(fabs(man_Bruit(cx, cz, graine)) * 6.0f);
	int	y, b;

	for(y = 0; y < h; y++)
		man_Pose(cx, sol + y, cz, man_bois);

	// Quelques branches nues, jetees de part et d'autre.
	for(b = 0; b < 5; b++)
	{
		int	yy = sol + h - 2 - b;
		int	dir = (int)(man_Bruit(cx + b, cz, graine + 7) * 3.9f);
		int	l = 2 + (b % 3);
		int	i;

		for(i = 1; i <= l; i++)
		{
			int	dx = (dir % 2) ? ((dir < 2) ? i : -i) : 0;
			int	dz = (dir % 2) ? 0 : ((dir < 2) ? i : -i);

			man_Pose(cx + dx, yy + i / 2, cz + dz, man_bois);
		}
	}
}


static void man_Tombe(int cx, int cz, int sol)
{
	man_Pose(cx, sol, cz, man_pave);
	man_Pose(cx, sol + 1, cz, man_pierre);
	man_Pose(cx, sol + 2, cz, man_pierre);
	man_Pose(cx - 1, sol + 2, cz, man_pierre);
	man_Pose(cx + 1, sol + 2, cz, man_pierre);
	man_Pose(cx, sol + 3, cz, man_pierre);
}


// Un rempart tout autour du domaine.
//
// Sans lui, le terrain s'arrete net et l'on tombe dans le vide. Il suit
// le relief plutot que de le trancher, et monte assez haut pour qu'on ne
// puisse pas le franchir d'un saut.
static void man_Enceinte(int sol)
{
	const int	b = MAN_RAYON - 1;
	int		i, y, h;

	for(i = -b; i <= b; i++)
	{
		int	cotes[4][2];
		int	c;

		cotes[0][0] = i;  cotes[0][1] = -b;
		cotes[1][0] = i;  cotes[1][1] = b;
		cotes[2][0] = -b; cotes[2][1] = i;
		cotes[3][0] = b;  cotes[3][1] = i;

		for(c = 0; c < 4; c++)
		{
			int	x = cotes[c][0], z = cotes[c][1];

			h = man_Relief(x, z);

			// Deux epaisseurs : un mur d'un bloc se voit a travers
			// des qu'on le longe.
			for(y = -8; y < 14; y++)
			{
				man_Pose(x, sol + h + y, z, man_pierre);
				man_Pose(x - (x > 0) + (x < 0), sol + h + y, z,
					man_pierre);
			}

			// Un creneau sur deux, pour la silhouette.
			if((i & 1) == 0)
			{
				man_Pose(x, sol + h + 14, z, man_pierre);
				man_Pose(x, sol + h + 15, z, man_pierre);
			}
		}
	}
}


// Le manoir : facade symetrique, portique, toit mansarde, tourelles.
#define MAN_ETAGE	9

// La cage d'escalier, en blocs. Elle traverse tout le batiment.
#define MAN_CAGE_X0	(-11)
#define MAN_CAGE_X1	11
#define MAN_CAGE_Z0	(-8)
#define MAN_CAGE_Z1	(-2)


// Quatre etages.
//
// La hauteur se deduisait de la lettre la plus haute du fichier de map.
// Maintenant que les lettres sont DISPOSEES sur le batiment, l'ordre est
// inverse : c'est la geometrie qui commande, et une hauteur fixe evite
// la dependance circulaire.
#define MAN_ETAGES	4


// Une volee droite, d'un plancher au suivant.
//
// Une volee par etage, alternee : on monte vers l'est, on repart vers
// l'ouest. La tremie est percee AU DESSUS de la volee et de rien
// d'autre, si bien qu'on arrive toujours sur du plancher plein — le
// trou precedent, taille sur les seules marches, laissait le joueur
// buter dans le plafond des la troisieme marche.
static void man_EscalierEtage(int y0, int etage, int pair, byte type)
{
	int	xa = pair ? MAN_CAGE_X0 + 1 : MAN_CAGE_X1 - 1;
	int	sens = pair ? 1 : -1;
	int	x = xa;
	int	y, z, k;

	// La tremie du plancher d'arrivee, sur toute la course de la volee
	// et toute la largeur de la cage.
	for(k = 0; k <= etage + 1; k++)
	for(z = MAN_CAGE_Z0; z <= MAN_CAGE_Z1; z++)
	{
		int	xx = xa + sens * k;

		if(xx < MAN_CAGE_X0 || xx > MAN_CAGE_X1)
			continue;

		blk_Set(xx, y0 + etage, z, BLK_AIR);
	}

	for(y = y0 + 1; y <= y0 + etage; y++)
	{
		for(z = MAN_CAGE_Z0 + 2; z <= MAN_CAGE_Z0 + 4; z++)
		{
			man_Pose(x, y, z, type);

			// Cinq blocs vides au dessus de la marche : de quoi passer
			// debout, quoi qu'il y ait eu la.
			for(k = 1; k <= 5; k++)
				blk_Set(x, y + k, z, BLK_AIR);
		}

		x += sens;

		if(x < MAN_CAGE_X0 || x > MAN_CAGE_X1)
			break;
	}
}


static void man_Manoir(int sol, int etages)
{
	const int	demi_x = 22, demi_z = 15;
	int		x, z, y, e;
	int		sommet = sol + etages * MAN_ETAGE;

	// Assise et perron.
	man_Boite(-demi_x - 3, sol - 1, -demi_z - 3,
		demi_x + 3, sol - 1, demi_z + 3, man_pave);

	for(e = 0; e < etages; e++)
	{
		int	y0 = sol + e * MAN_ETAGE;

		man_Murs(-demi_x, y0, -demi_z, demi_x, y0 + MAN_ETAGE - 1, demi_z,
			man_pierre);
		man_Boite(-demi_x + 1, y0, -demi_z + 1, demi_x - 1, y0, demi_z - 1,
			man_bois);

		// Fenetres hautes et etroites, regulierement espacees. La
		// symetrie de la facade tient a ce rythme.
		for(x = -demi_x + 5; x <= demi_x - 5; x += 6)
		for(y = y0 + 3; y < y0 + 7; y++)
		{
			blk_Set(x, y, -demi_z, BLK_AIR);
			blk_Set(x, y, demi_z, BLK_AIR);
		}
		for(z = -demi_z + 5; z <= demi_z - 5; z += 6)
		for(y = y0 + 3; y < y0 + 7; y++)
		{
			blk_Set(-demi_x, y, z, BLK_AIR);
			blk_Set(demi_x, y, z, BLK_AIR);
		}
	}

	// La grande porte, au milieu de la facade. Cinq blocs sur neuf :
	// c'est la taille mesuree des portes du fichier de map, qu'on vient
	// loger ici — taillee sur sept, l'embrasure en enterrait le haut.
	for(x = -2; x <= 2; x++)
	for(y = sol; y < sol + 9; y++)
		blk_Set(x, y, demi_z, BLK_AIR);

	// Le portique : quatre colonnes et leur fronton.
	for(x = -10; x <= 10; x += 5)
	for(y = sol; y < sol + 8; y++)
	{
		man_Pose(x, y, demi_z + 6, man_pierre);
		man_Pose(x + 1, y, demi_z + 6, man_pierre);
	}

	man_Boite(-11, sol + 8, demi_z, 12, sol + 9, demi_z + 7, man_pierre);
	man_Toit(-11, demi_z, 12, demi_z + 7, sol + 10, man_tuile, 4);

	// La terrasse du sommet, plate et praticable : c'est le toit qu'on
	// vient chercher en montant.
	man_Boite(-demi_x + 1, sommet, -demi_z + 1, demi_x - 1, sommet, demi_z - 1,
		man_bois);

	// Un parapet crenele tout autour.
	for(y = sommet + 1; y <= sommet + 2; y++)
	for(z = -demi_z; z <= demi_z; z++)
	for(x = -demi_x; x <= demi_x; x++)
	{
		if(x != -demi_x && x != demi_x && z != -demi_z && z != demi_z)
			continue;
		if(y == sommet + 2 && ((x + z) & 1) != 0)
			continue;

		man_Pose(x, y, z, man_pierre);
	}

	// Les escaliers, un par etage.
	for(e = 0; e < etages; e++)
		man_EscalierEtage(sol + e * MAN_ETAGE, MAN_ETAGE, (e & 1) == 0,
			man_bois);

	// Les portes du sommet : deux ouvertures dans le parapet, face a
	// l'allee et sur l'arriere, par lesquelles on debouche sur le toit.
	for(x = -1; x <= 1; x++)
	for(y = sommet + 1; y <= sommet + 2; y++)
	{
		blk_Set(x, y, demi_z, BLK_AIR);
		blk_Set(x, y, -demi_z, BLK_AIR);
	}

	// Les deux tourelles de facade, montees a hauteur du batiment.
	man_Tourelle(-demi_x - 1, demi_z - 1, sol, sommet - sol + 4, 5);
	man_Tourelle(demi_x + 1, demi_z - 1, sol, sommet - sol + 4, 5);
	man_Tourelle(-demi_x - 1, -demi_z + 1, sol, sommet - sol, 4);
	man_Tourelle(demi_x + 1, -demi_z + 1, sol, sommet - sol, 4);
}


static void man_Abords(int sol)
{
	int	x, z, i;

	// L'allee, du portail au perron.
	for(z = 18; z < 96; z++)
	for(x = -4; x <= 4; x++)
	{
		int	h = man_Relief(x, z);

		man_Pose(x, sol + h, z, man_pave);
		man_Pose(x, sol + h + 1, z, BLK_AIR);
	}

	// La grille : des barreaux reguliers, avec ses piliers.
	for(x = -60; x <= 60; x += 3)
	{
		int	h = man_Relief(x, 96);

		if(x >= -6 && x <= 6)
			continue;			// le portail

		for(i = 0; i < 5; i++)
			man_Pose(x, sol + h + i, 96, man_fer);
	}

	for(i = 0; i < 9; i++)
	{
		man_Pose(-7, sol + man_Relief(-7, 96) + i, 96, man_pierre);
		man_Pose(7, sol + man_Relief(7, 96) + i, 96, man_pierre);
	}

	// Le cimetiere, a gauche du manoir.
	for(i = 0; i < 26; i++)
	{
		int	tx = -78 + (i % 6) * 9;
		int	tz = 20 + (i / 6) * 11;

		man_Tombe(tx, tz, sol + man_Relief(tx, tz));
	}

	// Les arbres morts, semes autour.
	for(i = 0; i < 22; i++)
	{
		int	ax = (int)(man_Bruit(i, 11, 5) * 100.0f);
		int	az = (int)(man_Bruit(i, 23, 6) * 100.0f);

		// Ni sur le manoir, ni au milieu de l'allee.
		if(abs(ax) < 30 && abs(az) < 26)
			continue;
		if(abs(ax) < 6 && az > 16)
			continue;

		man_ArbreMort(ax, az, sol + man_Relief(ax, az), i);
	}
}


// Pose le joueur devant le manoir.
//
// A part, et rejouee a CHAQUE chargement : le monde, lui, n'est bati
// qu'une fois, et le garde-fou qui evitait de le rebatir sautait aussi
// le placement. Au retour du menu, le joueur reprenait le point de
// depart du hub d'origine — a 95 blocs, hors du terrain — et tombait
// dans le vide.
// Un escalier a volees droites, en aller-retour dans une cage.
//
// Le colimacon precedent butait dans les planchers : une helice ne
// degage bien sa tete nulle part, et on la parcourt mal. Des volees
// droites se montent sans y penser, et surtout on peut vider la cage
// AU DESSUS de chaque marche — c'est ce degagement, pas la forme des
// marches, qui faisait defaut.
static void man_EscalierVolees(int cx, int cz, int demi_x, int demi_z,
	int y0, int y1, byte type)
{
	const int	voie = 3;	// largeur d'une volee
	int		x = cx - demi_x;
	int		z = cz - demi_z;
	int		sens = 1;
	int		y;

	if(y1 <= y0 || demi_x < 2 || demi_z < 1)
		return;

	for(y = y0; y <= y1; y++)
	{
		int	w, k;

		for(w = 0; w < voie; w++)
		{
			man_Pose(x, y, z + w, type);

			// La tete : quatre blocs vides au dessus de la marche.
			// C'est ici que les planchers d'etage sont perces.
			for(k = 1; k <= 4; k++)
				blk_Set(x, y + k, z + w, BLK_AIR);
		}

		x += sens;

		// Bout de la cage : palier, demi-tour, on decale d'une voie.
		if(x < cx - demi_x || x > cx + demi_x)
		{
			int	xp;

			x -= sens;
			sens = -sens;

			for(w = 0; w < voie * 2; w++)
			for(xp = -1; xp <= 1; xp++)
			{
				man_Pose(x + xp, y, z + w, type);
				for(k = 1; k <= 4; k++)
					blk_Set(x + xp, y + k, z + w, BLK_AIR);
			}

			z += voie;

			// Cage pleine : on repart de son bord.
			if(z + voie - 1 > cz + demi_z)
				z = cz - demi_z;
		}
	}
}


// Creneaux : un bloc sur deux, tout autour d'une couronne.
static void man_Creneaux(int cx, int cz, int rayon, int y, byte type)
{
	int	x, z;

	for(z = -rayon; z <= rayon; z++)
	for(x = -rayon; x <= rayon; x++)
	{
		int	d2 = x * x + z * z;

		if(d2 > rayon * rayon || d2 < (rayon - 1) * (rayon - 1))
			continue;
		if(((x + z) & 1) != 0)
			continue;

		man_Pose(cx + x, y, cz + z, type);
	}
}


// La tour d'un jeu bonus : creuse, un colimacon a l'interieur, une porte
// au sud et une terrasse crenelee. La citrouille se pose sur son seuil.
static void man_TourBonus(int cx, int cz, int sol, int hauteur, int rayon,
	byte mur)
{
	int	x, z, y, e;

	for(y = sol - 2; y <= sol + hauteur; y++)
	for(z = -rayon; z <= rayon; z++)
	for(x = -rayon; x <= rayon; x++)
	{
		int	d2 = x * x + z * z;

		if(d2 > rayon * rayon)
			continue;

		// Seule la couronne est batie : le fut reste creux.
		if(d2 < (rayon - 1) * (rayon - 1) && y > sol - 1)
			continue;

		man_Pose(cx + x, y, cz + z, (y < sol) ? man_pierre : mur);
	}

	// Le colimacon, du sol a la terrasse.
	man_EscalierVolees(cx, cz, rayon - 3, rayon - 4,
		sol, sol + hauteur - 1, man_bois);

	// Fenetres, une par quart de tour.
	for(e = 0; e < 4; e++)
	for(y = sol + 5; y < sol + hauteur - 2; y += 6)
	{
		int	dx = (e == 0) ? rayon : ((e == 2) ? -rayon : 0);
		int	dz = (e == 1) ? rayon : ((e == 3) ? -rayon : 0);
		int	k;

		for(k = 0; k < 3; k++)
			blk_Set(cx + dx, y + k, cz + dz, BLK_AIR);
	}

	// La porte, au sud — c'est par la qu'on arrive du perron. Meme
	// gabarit que celle du manoir, 5 x 9, pour accueillir la porte du
	// fichier de map.
	for(x = -2; x <= 2; x++)
	for(y = sol; y < sol + 9; y++)
	for(z = rayon - 2; z <= rayon; z++)
		blk_Set(cx + x, y, cz + z, BLK_AIR);

	// La terrasse et ses creneaux.
	for(z = -rayon; z <= rayon; z++)
	for(x = -rayon; x <= rayon; x++)
	{
		if(x * x + z * z > (rayon - 1) * (rayon - 1))
			continue;
		man_Pose(cx + x, sol + hauteur, cz + z, man_bois);
	}
	man_Creneaux(cx, cz, rayon, sol + hauteur + 1, man_pierre);
	man_Creneaux(cx, cz, rayon, sol + hauteur + 2, man_pierre);

	// La tremie, percee LA OU L'ESCALIER ARRIVE.
	//
	// Elle etait a une position fixe, alors que les volees alternees
	// peuvent finir n'importe ou dans la cage : selon la hauteur de la
	// tour, l'escalier debouchait sous un plafond plein. On ouvre donc
	// la terrasse au dessus de chaque marche du dernier niveau, ce qui
	// s'adapte tout seul a la course reelle.
	for(z = -rayon; z <= rayon; z++)
	for(x = -rayon; x <= rayon; x++)
	{
		int	k;

		// Une marche juste dessous, dans les trois derniers blocs de
		// montee ?
		for(k = 1; k <= 3; k++)
		if(blk_Get(cx + x, sol + hauteur - k, cz + z) == man_bois)
		{
			int	dx2, dz2;

			// On degage aussi le pourtour immediat : on ne debouche
			// pas par un trou d'un bloc.
			for(dz2 = -1; dz2 <= 1; dz2++)
			for(dx2 = -1; dx2 <= 1; dx2++)
				blk_Set(cx + x + dx2, sol + hauteur,
					cz + z + dz2, BLK_AIR);

			break;
		}
	}
}


// Deplace une citrouille sur le seuil de sa tour.
//
// Les deux citrouilles viennent du fichier de map, aux coordonnees de
// l'ancien batiment : laissees la, elles se retrouvaient murees dans le
// terrain neuf. On les remet devant leur porte, dans l'ordre ou le jeu
// les lit — c'est cet ordre qui decide quel jeu bonus s'ouvre.
static int man_PoseCitrouilles(int sol, const int coin[2][2], int rayon)
{
	int	i, n = 0;
	int	vus_L = 0, vus_E = 0;

	for(i = 0; i < gNb_Respawn && n < 2; i++)
	{
		vect_t	p;
		int	cx, cz;

		if(RespawnTab[i].entity_id != PUMPKIN)
			continue;

		cx = coin[n][0];
		cz = coin[n][1] + rayon + 3;

		p.X = (float)cx * blocksize.value;
		p.Z = (float)cz * blocksize.value;
		p.Y = (float)(sol + man_Relief(cx, cz) + 2) * blocksize.value;

		RespawnTab[i].entity_pos = p;

		// On les fait apparaitre tout de suite.
		//
		// Le chargeur les eteint tant que les maps ne sont pas finies
		// (bspfile.cpp, « mapintro hack ») : il pose pickedup a faux, et
		// le respawn ne ressuscite QUE les entrees marquees pickedup.
		// Les deux citrouilles n'apparaissaient donc jamais, et avec
		// elles les entrees des jeux bonus. Sur le manoir, les tours qui
		// les abritent sont batiments a part entiere : leur porte doit
		// se voir.
		RespawnTab[i].used = true;
		RespawnTab[i].pickedup = true;
		RespawnTab[i].Timer = 0.0f;
		n++;
	}

	return n;
}


// Etages et tours supplementaires, jusqu'aux lettres les plus hautes.
//
// Les lettres de HALLOWEEN sont posees par le fichier de map, parfois
// bien au dessus du toit : sans rien sous elles, elles restaient hors
// d'atteinte. On fait donc monter le batiment jusqu'a la plus haute, et
// on glisse un balcon sous chacune de celles qui depassent.
// Dispose les neuf lettres, de la plus simple a la plus retorse.
//
// Elles viennent du fichier de map, aux coordonnees de l'ancien
// batiment. Plutot que de batir sous chacune, on les repartit sur le
// manoir en une progression : l'allee, le perron, puis un etage apres
// l'autre, les deux tours, et pour finir une plateforme detachee qu'il
// faut atteindre d'un saut depuis le toit.
//
// Comme les citrouilles, une lettre ne vit que par sa fiche de
// reapparition : deplacer entity_pos suffit.
// Repose sur le terrain tout ce qui se ramasse.
//
// Fioles, munitions, armes et coeurs viennent du fichier de map, aux
// coordonnees de l'ancien batiment. Les citrouilles et les lettres ont
// deja ete replacees une a une ; ceux la restaient en l'air, parfois
// tres haut, hors d'atteinte — une fiole flottait en plein ciel.
//
// On ne choisit pas de nouvel emplacement : on garde leur x et leur z, et
// on les DESCEND simplement sur le sol qui existe maintenant. Leur
// repartition d'origine est ainsi preservee.
// Seme le lance roquettes et ses munitions sur le terrain.
//
// L'arme est UNIQUE et placee loin du depart : au sommet de la tour est,
// qu'il faut gravir. Les munitions, elles, sont dispersees — sans quoi
// la trouver ne servirait a rien.
//
// Les entites sont ajoutees a la table de reapparition comme celles du
// fichier de map : elles reviennent donc apres avoir ete ramassees, et
// suivent exactement les memes regles que le reste.
static void man_PoseRoquettes(int sol)
{
	// x, z en blocs, puis 0 pour l'arme et 1 pour des munitions.
	// Deux exemplaires : un au sommet de la tour est, un dans le
	// manoir. Le premier recompense l'exploration des tours, le second
	// la montee des etages — il serait rageant de gravir tout le
	// batiment pour n'y rien trouver.
	static const int	pose[10][3] =
	{
		{  46,  30, 0 },	// l'arme, terrasse de la tour est
		{ -14,   4, 2 },	// l'arme, dernier etage du manoir
		{   5,  40, 3 },	// l'arme, sur l'allee a cote du H
		{   9,  40, 1 },	// et ses munitions, juste a cote
		{  12,  43, 1 },
		{ -46,  30, 1 },	// puis les munitions, dispersees
		{  58, -34, 1 },
		{ -62,  12, 1 },
		{   0, -40, 1 },
		{ -30,  58, 1 }
	};
	float	s = blocksize.value;
	int	k, n = 0;

	for(k = 0; k < 10 && gNb_Respawn < MAX_RESPAWN_OBJ; k++)
	{
		int	bx = pose[k][0];
		int	bz = pose[k][1];
		int	i = gNb_Respawn;
		int	by;

		if(pose[k][2] == 0)
			by = sol + man_Relief(bx, bz) + 23;	// la terrasse
		else if(pose[k][2] == 2)
			// Le dernier etage du manoir : quatre niveaux de neuf
			// blocs, plus deux pour la poser sur le plancher.
			by = sol + MAN_ETAGES * MAN_ETAGE - MAN_ETAGE + 2;
		else
			// Au sol, y compris le troisieme exemplaire pose sur
			// l'allee a cote de la lettre H : le relief y monte, et
			// une hauteur fixe l'aurait enterre.
			by = sol + man_Relief(bx, bz) + 2;

		RespawnTab[i].entity_id = (pose[k][2] == 1) ? AMO4 : GUN4;
		RespawnTab[i].used = true;
		RespawnTab[i].pickedup = true;
		RespawnTab[i].Timer = 0.0f;
		RespawnTab[i].RotY = 0;
		RespawnTab[i].entity_pos.X = (float)bx * s;
		RespawnTab[i].entity_pos.Y = (float)by * s;
		RespawnTab[i].entity_pos.Z = (float)bz * s;
		RespawnTab[i].list_id = RespawnTab[i].entity_pos.X
			+ 8.0f * RespawnTab[i].entity_pos.Y
			+ 70.0f * RespawnTab[i].entity_pos.Z;

		gNb_Respawn++;
		n++;
	}

	m_ConsPrint((char *)"manoir: %d lance roquettes + %d munitions\n",
		3, n - 3);
}


// Pose la massue sur l'allee, en vue du point de depart.
//
// C'est la premiere arme du jeu et la seule qui ne demande aucun
// deblocage. Elle etait mise en main d'office a l'arrivee : on se
// retrouvait arme sans avoir rien vu, et le premier ramassage du jeu ne
// s'apprenait nulle part. Posee a six blocs devant, face au manoir, elle
// est dans l'axe du regard des l'apparition.
static void man_PoseMassue(int sol)
{
	float	s = blocksize.value;
	int	bx = 0;
	int	bz = 50;
	int	i = gNb_Respawn;

	if(gNb_Respawn >= MAX_RESPAWN_OBJ)
		return;

	RespawnTab[i].entity_id = SABRE;
	RespawnTab[i].used = true;
	RespawnTab[i].pickedup = true;
	RespawnTab[i].Timer = 0.0f;
	RespawnTab[i].RotY = 0;
	RespawnTab[i].entity_pos.X = (float)bx * s;
	RespawnTab[i].entity_pos.Y = (float)(sol + man_Relief(bx, bz) + 2) * s;
	RespawnTab[i].entity_pos.Z = (float)bz * s;
	RespawnTab[i].list_id = RespawnTab[i].entity_pos.X
		+ 8.0f * RespawnTab[i].entity_pos.Y
		+ 70.0f * RespawnTab[i].entity_pos.Z;

	gNb_Respawn++;

	m_ConsPrint((char *)"manoir: massue posee en (%d,%d)\n", bx, bz);
}


static void man_PoseObjets(int sol)
{
	float	s = blocksize.value;
	int	i, n = 0;

	for(i = 0; i < gNb_Respawn; i++)
	{
		int	id = RespawnTab[i].entity_id;
		int	bx, bz;

		// Ni monstres, ni citrouilles, ni lettres : eux ont leur
		// propre placement.
		if(id == DEPLA || id == MORBAK || id == ZEBAT
			|| id == SUBZERAT || id == ZEMUMMY || id == FANTOME)
			continue;
		if(id == PUMPKIN)
			continue;
		if(id >= H && id <= N)
			continue;

		bx = (int)(RespawnTab[i].entity_pos.X / s);
		bz = (int)(RespawnTab[i].entity_pos.Z / s);

		// Hors du terrain : on les ramene dans l'enceinte, sinon ils
		// tomberaient dans le vide au lieu de flotter.
		if(bx < -(MAN_RAYON - 6)) bx = -(MAN_RAYON - 6);
		if(bx >  (MAN_RAYON - 6)) bx =  (MAN_RAYON - 6);
		if(bz < -(MAN_RAYON - 6)) bz = -(MAN_RAYON - 6);
		if(bz >  (MAN_RAYON - 6)) bz =  (MAN_RAYON - 6);

		RespawnTab[i].entity_pos.X = (float)bx * s;
		RespawnTab[i].entity_pos.Z = (float)bz * s;
		RespawnTab[i].entity_pos.Y =
			(float)(sol + man_Relief(bx, bz) + 2) * s;
		n++;
	}

	m_ConsPrint((char *)"manoir: %d objets reposes au sol\n", n);
}


static void man_PoseLettres(int sol)
{
	float	s = blocksize.value;
	int	t1 = sol + man_Relief(-46, 30);
	int	t2 = sol + man_Relief(46, 30);

	// x, y, z en blocs. L'ordre EST la difficulte.
	const int	place[9][3] =
	{
		// Les deux premieres sont DEHORS : leur hauteur suit le
		// relief. Le terrain n'est aplani qu'au centre, et « sol + 2 »
		// les enterrait des qu'on s'en eloignait.
		// Plus haut qu'un simple « +2 » : le relief est calcule en
		// blocs entiers et arrondit vers le bas, si bien qu'une lettre
		// posee au ras du sol pouvait se retrouver enfoncee de
		// plusieurs unites dans une bosse. Trois blocs la degagent sans
		// la faire flotter.
		{   0, sol + man_Relief(0, 40) + 3,  40 },	// 1. l'allee
		// Sur le PERRON, devant les colonnes du portique : posee a
		// z = 19 elle etait dessous, dans son ombre.
		{  -8, sol + 3,                      26 },	// 2. le perron
		{  16, sol + 2, -10 },		// 3. le hall
		{ -16, sol + 11,   6 },		// 4. premier etage
		{  16, sol + 20,  -6 },		// 5. deuxieme
		{ -16, sol + 29,   6 },		// 6. troisieme
		{ -46, t1 + 27,  30 },		// 7. terrasse de la tour ouest
		{  46, t2 + 23,  30 },		// 8. terrasse de la tour est
		{   0, sol + MAN_ETAGES * MAN_ETAGE + 4, 27 }	// 9. le saut
	};
	int	i, n = 0;
	int	vus_L = 0, vus_E = 0;

	// La plateforme du saut : detachee de la facade, quatre blocs au
	// dessus de la terrasse. On ne l'atteint qu'en s'elancant du parapet.
	{
		int	x, z;

		for(z = 26; z <= 28; z++)
		for(x = -1; x <= 1; x++)
			man_Pose(x, sol + MAN_ETAGES * MAN_ETAGE + 3, z, man_bois);
	}

	// Chaque lettre a SON emplacement, et non le rang ou on la
	// rencontre : le jeu ne les delivre qu'au fil des maps terminees, si
	// bien qu'un placement sequentiel aurait deplace H le jour ou A
	// apparait. L'ordre de deblocage epouse ici l'ordre de difficulte.
	for(i = 0; i < gNb_Respawn; i++)
	{
		int	id = RespawnTab[i].entity_id;
		int	k;

		if(id < H || id > N)
			continue;

		if(id == L)
			k = (vus_L++ == 0) ? 2 : 3;
		else if(id == E)
			k = (vus_E++ == 0) ? 6 : 7;
		else if(id == H)	k = 0;
		else if(id == A)	k = 1;
		else if(id == O)	k = 4;
		else if(id == W)	k = 5;
		else			k = 8;

		RespawnTab[i].entity_pos.X = (float)place[k][0] * s;
		RespawnTab[i].entity_pos.Y = (float)place[k][1] * s;
		RespawnTab[i].entity_pos.Z = (float)place[k][2] * s;
		RespawnTab[i].used = true;
		RespawnTab[i].pickedup = true;
		RespawnTab[i].Timer = 0.0f;
		n++;
	}

	// On trace ou chaque lettre atterrit : « je ne la vois pas » ne dit
	// pas si elle est enterree, dans un mur, ou simplement ailleurs.
	for(i = 0; i < gNb_Respawn; i++)
	{
		if(RespawnTab[i].entity_id < H || RespawnTab[i].entity_id > N)
			continue;

		m_ConsPrint((char *)"lettre id%d en %d %d %d (blocs)\n",
			RespawnTab[i].entity_id,
			(int)(RespawnTab[i].entity_pos.X / s),
			(int)(RespawnTab[i].entity_pos.Y / s),
			(int)(RespawnTab[i].entity_pos.Z / s));
	}

	m_ConsPrint((char *)"manoir: %d lettres disposees\n", n);
}


static void man_PoseJoueur(int sol)
{
	{
		int	px = (int)(gStart.X / blocksize.value);
		int	pz = (int)(gStart.Z / blocksize.value);
		pEntity	Joueur;

		// On apparait DEVANT le manoir, sur l'allee, face au perron.
		// L'ancien point de depart du hub tombe a 95 blocs de
		// l'origine, au dela du terrain : s'y fier faisait apparaitre
		// le joueur dans le vide.
		(void)px; (void)pz;

		gStart.X = 0.0f;
		gStart.Z = 58.0f * blocksize.value;
		gStart.Y = (float)(sol + man_Relief(0, 58) + 3) * blocksize.value;

		// Face au manoir, qui est a l'origine : on regarde vers les Z
		// decroissants.
		gAngleView_player = 180;

		Joueur = o_FindEntity(PERSO);
		if(Joueur)
		{
			Joueur->ent_anim.Pos = gStart;
			Joueur->ent_anim.Pos_Vel.X = 0.0f;
			Joueur->ent_anim.Pos_Vel.Y = 0.0f;
			Joueur->ent_anim.Pos_Vel.Z = 0.0f;
		}
		gCamera.Pos = gStart;

		// La massue n'est plus donnee d'office : elle est POSEE sur
		// l'allee, quelques pas devant le depart (voir man_PoseMassue).
		// La glisser en main sans rien montrer laissait le joueur armer
		// une arme qu'il n'avait jamais vue ; la ramasser lui apprend
		// au passage a quoi ressemble un ramassage.
	}
}


// Batit la map centrale en blocs. Appelee une fois par chargement.
// Cratere d'explosion : une bombe creuse la grille.
//
// Le rayon n'est pas net. Une sphere exacte laisse une bille parfaite,
// qui trahit la grille au lieu de la faire oublier ; on module donc le
// rayon par un bruit sur la direction, ce qui donne un bord dechiquete.
//
// Le fond est plus large que le haut : une charge posee au sol creuse en
// cloche, pas en boule. Et la lisiere est grignotee, ce qui achieve
// d'effacer la coupe geometrique.
//
// blk_Edit et non blk_Set : le cratere est une modification VOLONTAIRE
// du monde, elle doit donc etre journalisee et se retrouver au retour
// sur la map.
// Un coup de massue sur la grille.
//
// Un bloc ne cede pas au premier choc : il encaisse, et c'est le
// MEME bloc qu'il faut frapper. Changer de cible remet le compteur a
// zero — sans quoi on abattrait un mur en tapant au hasard.
//
// Le compteur ne vit que le temps de la sequence : rien n'est stocke
// dans le monde, ce qui evite d'inventer un etat de degat par bloc pour
// une mecanique qui tient en trois variables.
void blk_MassueCoup()
{
	static int	cx = 0, cy = 0, cz = 0;
	static int	coups = 0;
	int		hx, hy, hz, px, py, pz;
	vect_t		dir;

	if(blk_ready == false)
		return;

	if(blockonly.value == 0.0f && manoir.value == 0.0f)
		return;

	dir = blk_ViewDir();

	if(blk_RayCast(gCamera.Pos, dir, blocksize.value * 3.0f,
		&hx, &hy, &hz, &px, &py, &pz) == false)
	{
		coups = 0;
		return;
	}

	if(hx != cx || hy != cy || hz != cz)
	{
		cx = hx; cy = hy; cz = hz;
		coups = 0;
	}

	coups++;

	// Un peu de gravats a chaque coup : on doit VOIR que le bloc
	// encaisse, sinon les trois premiers chocs semblent sans effet.
	{
		vect_t	p;

		p.X = ((float)hx + 0.5f) * blocksize.value;
		p.Y = ((float)hy + 0.5f) * blocksize.value;
		p.Z = ((float)hz + 0.5f) * blocksize.value;

		fx_Particule(p, 4 + coups * 3, GLYELLOW);
	}

	if(coups >= (int)massuecoups.value)
	{
		blk_Edit(hx, hy, hz, BLK_AIR);
		coups = 0;
		ds_PlaySound3D(14, gCamera.Pos, gCamera.Pos);
	}
}


/************************************************************************
 *	Cerclage de la creature visee					*
 *									*
 *	Le viseur est un point fixe au centre de l'ecran : il ne dit	*
 *	pas si l'on tient quelque chose. Sur une creature sombre, de	*
 *	nuit, dans l'herbe, on tire sans savoir si l'on pointe dessus.	*
 *	Quatre equerres autour d'elle repondent a la question sans	*
 *	rien masquer de la creature, la ou un aplat la cacherait.	*
 ************************************************************************/

// La creature visee, ou NULL. On garde la plus PROCHE parmi celles que
// le rayon traverse : viser une silhouette lointaine a travers une
// bestiole toute proche n'aurait aucun sens.
static pEntity blk_CibleVisee()
{
	pEntity	Ent, meilleure = NULL;
	vect_t	dir;
	float	meilleur_t = 0.0f;

	if(ProgramState != PS_GAME)
		return NULL;

	dir = blk_ViewDir();

	for(Ent = gEntitiesList; Ent; Ent = Ent->Next)
	{
		vect_t	v, perp;
		float	t, d, rayon;

		if(Ent->entity_id != DEPLA && Ent->entity_id != MORBAK
			&& Ent->entity_id != ZEBAT && Ent->entity_id != SUBZERAT
			&& Ent->entity_id != ZEMUMMY && Ent->entity_id != FANTOME)
			continue;

		if(Ent->Monster_Life <= 0.0f)
			continue;

		v.X = Ent->ent_anim.Pos.X - gCamera.Pos.X;
		v.Y = Ent->ent_anim.Pos.Y - gCamera.Pos.Y;
		v.Z = Ent->ent_anim.Pos.Z - gCamera.Pos.Z;

		// Distance le long de l'axe de visee. Negative : c'est derriere.
		t = v.X * dir.X + v.Y * dir.Y + v.Z * dir.Z;

		if(t <= 1.0f || t > 1400.0f)
			continue;

		perp.X = v.X - dir.X * t;
		perp.Y = v.Y - dir.Y * t;
		perp.Z = v.Z - dir.Z * t;

		d = (float)sqrt(perp.X * perp.X + perp.Y * perp.Y
				+ perp.Z * perp.Z);

		rayon = Ent->Radius.X;
		if(Ent->Radius.Z > rayon) rayon = Ent->Radius.Z;

		// Un peu de marge, et un plancher angulaire : au loin la
		// silhouette ne fait plus que quelques pixels, et exiger le
		// centre exact rendrait le reperage inutilisable.
		if(d > rayon * 1.15f + t * 0.02f)
			continue;

		// A travers un mur, cela reviendrait a donner un radar.
		if(blockonly.value != 0.0f && blk_ready)
		if(blk_LineOfSight(gCamera.Pos, Ent->ent_anim.Pos) == false)
			continue;

		if(meilleure == NULL || t < meilleur_t)
		{
			meilleure = Ent;
			meilleur_t = t;
		}
	}

	return meilleure;
}


// Quatre equerres face a la camera.
//
// Construites en 3D plutot qu'en 2D : le cadre suit ainsi la creature
// sans un seul calcul de projection, et sa taille apparente decroit
// toute seule avec la distance, comme celle de sa cible.
void blk_DrawCible()
{
	pEntity	Ent;
	vect_t	dir, droite, haut;
	float	r, b, t;
	int	i;

	if(viseurcible.value == 0.0f)
		return;

	Ent = blk_CibleVisee();

	if(!Ent)
		return;

	dir = blk_ViewDir();

	// Repere de la camera. Le vecteur droite est horizontal par
	// construction : le cadre ne roule donc pas quand on leve les yeux.
	droite.X =  dir.Z;
	droite.Y =  0.0f;
	droite.Z = -dir.X;

	{
		float	n = (float)sqrt(droite.X * droite.X
					+ droite.Z * droite.Z);

		if(n < 0.0001f)
		{
			droite.X = 1.0f;
			droite.Z = 0.0f;
		}
		else
		{
			droite.X /= n;
			droite.Z /= n;
		}
	}

	haut.X = droite.Y * dir.Z - droite.Z * dir.Y;
	haut.Y = droite.Z * dir.X - droite.X * dir.Z;
	haut.Z = droite.X * dir.Y - droite.Y * dir.X;

	// Demi cote du cadre : l'envergure de la creature, un peu au large
	// pour que les equerres ne mordent pas sur elle.
	r = Ent->Radius.X;
	if(Ent->Radius.Y > r) r = Ent->Radius.Y;
	if(Ent->Radius.Z > r) r = Ent->Radius.Z;
	r *= 1.35f;

	// Longueur des equerres, en fraction du cote.
	b = r * 0.42f;

	// Battement lent : un cadre fixe se confond avec le decor, un cadre
	// qui respire se lit comme un etat du jeu.
	t = (float)disp_GetClock() * 0.001f;

	glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT
		| GL_DEPTH_BUFFER_BIT);

	glDisable(GL_TEXTURE_2D);
	glDisable(GL_LIGHTING);
	// Sans test de profondeur : le cadre reste lisible quand la creature
	// passe derriere un buisson ou l'angle d'un mur, ce qui est
	// justement le moment ou l'on a besoin de lui.
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glLineWidth(2.0f);

	glColor4f(1.0f, 0.62f, 0.18f,
		0.72f + 0.28f * (float)sin(t * 4.0f));

	glBegin(GL_LINES);

	for(i = 0; i < 4; i++)
	{
		// Signe du coin : (-,+), (+,+), (+,-), (-,-)
		float	sx = (i == 1 || i == 2) ? 1.0f : -1.0f;
		float	sy = (i == 0 || i == 1) ? 1.0f : -1.0f;
		vect_t	c;

		c.X = Ent->ent_anim.Pos.X + droite.X * r * sx + haut.X * r * sy;
		c.Y = Ent->ent_anim.Pos.Y + droite.Y * r * sx + haut.Y * r * sy;
		c.Z = Ent->ent_anim.Pos.Z + droite.Z * r * sx + haut.Z * r * sy;

		// Branche horizontale, vers l'interieur.
		glVertex3f(c.X, c.Y, c.Z);
		glVertex3f(c.X - droite.X * b * sx,
			c.Y - droite.Y * b * sx,
			c.Z - droite.Z * b * sx);

		// Branche verticale.
		glVertex3f(c.X, c.Y, c.Z);
		glVertex3f(c.X - haut.X * b * sy,
			c.Y - haut.Y * b * sy,
			c.Z - haut.Z * b * sy);
	}

	glEnd();

	glDepthMask(GL_TRUE);
	glPopAttrib();
}


void blk_Cratere(vect_t centre, float rayon)
{
	int	cx, cy, cz;
	int	x, y, z, r;
	float	s = blocksize.value;

	if(blk_ready == false || s <= 0.0f)
		return;

	if(blockonly.value == 0.0f && manoir.value == 0.0f)
		return;

	blk_WorldToBlock(centre, &cx, &cy, &cz);

	r = (int)(rayon / s + 0.5f);

	if(r < 1)
		r = 1;
	if(r > 12)
		r = 12;

	for(y = -r; y <= r; y++)
	for(z = -r; z <= r; z++)
	for(x = -r; x <= r; x++)
	{
		float	fx = (float)x, fy = (float)y, fz = (float)z;
		float	d, seuil, n;

		// En cloche : plus large en bas qu'en haut.
		if(y > 0)
			fy *= 1.45f;

		d = (float)sqrt((double)(fx * fx + fy * fy + fz * fz));

		if(d > (float)r + 1.5f)
			continue;

		// Bord dechiquete : le rayon depend de la direction.
		n = blk_Hasard(cx + x, cz + z, 7717 + cy + y);
		seuil = (float)r * (0.74f + 0.34f * n);

		if(d > seuil)
			continue;

		if(blk_Get(cx + x, cy + y, cz + z) == BLK_AIR)
			continue;

		blk_Edit(cx + x, cy + y, cz + z, BLK_AIR);
	}
}


void blk_ManoirHante()
{
	static hBool	force = false;
	int		x, z, y, h;
	int		sol;

	// Le manoir force blockonly a 1 : sa grille remplace le decor, et
	// c'est elle qui doit arreter le joueur. Mais ce reglage survivait au
	// changement de map. Sur h1m1, un BSP sans le moindre bloc, les
	// collisions etaient donc demandees a une grille VIDE : on traversait
	// les murs, et les monstres tombaient hors du monde — d'ou des
	// morbaks pourtant bien charges (le compteur en annonce cinq) que
	// l'on ne croisait jamais.
	//
	// On ne remet a zero que ce que l'on a soi-meme impose : le joueur
	// reste libre d'activer blockonly sur une map cubisee.
	if(manoir.value == 0.0f || MapDataFormat != MAP_POLYGONS)
	{
		// On ne desarme que pour une map SANS grille.
		//
		// Un BSP est cubise automatiquement et reclame blockonly a 1 :
		// le desarmer y rendait le decor d'origine, non cubise, par
		// dessus lequel les blocs se superposaient — et les araignees
		// n'avaient plus de grille ou grimper. Seule une map de
		// polygones qui n'est pas le manoir doit retrouver 0.
		if(force && MapDataFormat != MAP_BSP)
		{
			blockonly.value = 0.0f;
			force = false;
		}

		if(MapDataFormat == MAP_BSP)
			force = false;

		return;
	}

	force = true;

	if(strcmp(man_map, mapfile.string) == 0 && man_bati)
	{
		// Deja bati : le monde de blocs est conserve, mais TOUT ce qui
		// touche aux entites doit etre rejoue.
		//
		// LoadMap reconstruit la table de reapparition a chaque
		// chargement, et la map centrale est chargee deux fois au
		// demarrage. Le second passage effacait donc les citrouilles
		// replacees, les lettres, les objets redescendus au sol et les
		// lance roquettes — ils etaient poses puis perdus, sans que
		// rien ne le signale.
		{
			static const int	coin[2][2] = { { -46, 30 }, { 46, 30 } };
			int			sol2 = (int)(-330.0f / blocksize.value);

			blockonly.value = 1.0f;

			man_PoseLettres(sol2);
			man_PoseObjets(sol2);
			man_PoseRoquettes(sol2);
			man_PoseMassue(sol2);
			man_PoseCitrouilles(sol2, coin, 8);
			man_PoseJoueur(sol2);
		}

		return;
	}

	if(blk_Init() == false)
		return;

	strncpy(man_map, mapfile.string, sizeof(man_map) - 1);
	man_map[sizeof(man_map) - 1] = '\0';
	man_bati = true;

	blk_ClearWorld();

	// Les matieres, prises sur les textures de la map elle-meme : le
	// manoir appartient ainsi au meme monde que le reste du jeu.
	man_herbe = (byte)blk_TypeForTexture(im_Load((char *)"gazon.tga", -1,
		(int)picmip.value, false));
	man_terre = (byte)blk_TypeForTexture(im_Load((char *)"Asphalt2.tga", -1,
		(int)picmip.value, false));
	man_pierre = (byte)blk_TypeForTexture(im_Load((char *)"murfinal_gris_bb.tga",
		-1, (int)picmip.value, false));
	man_pave = (byte)blk_TypeForTexture(im_Load((char *)"pav1tofinal_gris.tga",
		-1, (int)picmip.value, false));
	man_bois = (byte)blk_TypeForTexture(im_Load((char *)"bois2new.tga", -1,
		(int)picmip.value, false));
	man_tuile = (byte)blk_TypeForTexture(im_Load((char *)"murh.tga", -1,
		(int)picmip.value, false));
	man_fer = (byte)blk_TypeForTexture(im_Load((char *)"rouille2.tga", -1,
		(int)picmip.value, false));

	// Le sol du hub est a peu pres a -330 unites monde.
	sol = (int)(-330.0f / blocksize.value);

	// Le terrain. Trois octaves de bruit, aplanies sous le manoir.
	for(z = -MAN_RAYON; z <= MAN_RAYON; z++)
	for(x = -MAN_RAYON; x <= MAN_RAYON; x++)
	{
		h = man_Relief(x, z);

		// De la terre en profondeur, de l'herbe en surface : c'est
		// cette bande mince qui fait lire le relief.
		for(y = -6; y < 0; y++)
			man_Pose(x, sol + h + y, z, man_terre);

		man_Pose(x, sol + h, z, man_herbe);
	}

	man_Enceinte(sol);

	man_Manoir(sol, MAN_ETAGES);
	man_Abords(sol);

	// Les deux tours des jeux bonus, de part et d'autre de l'allee, et
	// les citrouilles qui en commandent l'entree.
	{
		static const int	coin[2][2] = { { -46, 30 }, { 46, 30 } };
		int			n;

		man_TourBonus(coin[0][0], coin[0][1],
			sol + man_Relief(coin[0][0], coin[0][1]), 26, 8, man_pierre);
		man_TourBonus(coin[1][0], coin[1][1],
			sol + man_Relief(coin[1][0], coin[1][1]), 22, 8, man_bois);

		man_PoseLettres(sol);
		man_PoseObjets(sol);
		man_PoseRoquettes(sol);
		man_PoseMassue(sol);

		n = man_PoseCitrouilles(sol, coin, 8);
		m_ConsPrint((char *)"manoir: %d citrouille(s) posee(s)\n", n);
	}





	man_PoseJoueur(sol);

	blk_ComputeLavaGlow();

	// Les projecteurs, APRES le calcul general.
	//
	// blk_ComputeLavaGlow commence par remettre TOUTE la lueur a zero.
	// Depose avant lui, l'eclairage des murs etait donc efface aussitot,
	// et l'on ne voyait rien.
	blk_ProjecteursManoir(sol);

	// Le decor d'origine n'a plus lieu d'etre, et seule la grille doit
	// arreter le joueur.
	blockonly.value = 1.0f;

	// L'herbe doit etre resemee : elle l'a deja ete, sur un monde vide.
	//
	// Des frames sont dessinees PENDANT le chargement, et le semis, qui
	// ne se fait qu'une fois, partait donc avant que la grille existe —
	// zero colonne, zero brin. Le manoir n'avait d'herbe qu'au second
	// chargement, quand le monde du premier trainait encore.
	blk_herbe_tente = 0;

	m_ConsPrint((char *)"manoir: terrain %d x %d, sol a %d\n",
		MAN_RAYON * 2 + 1, MAN_RAYON * 2 + 1, sol);
}


void dev_RegisterVars()
{
	Cvar_RegisterVariable(&blocksize);
	Cvar_RegisterVariable(&blockdemo);
	Cvar_RegisterVariable(&blockifyauto);
	Cvar_RegisterVariable(&blocktexsize);
	Cvar_RegisterVariable(&editmode);
	Cvar_RegisterVariable(&blockrelief);
	Cvar_RegisterVariable(&blocktoon);
	Cvar_RegisterVariable(&skyshader);
	Cvar_RegisterVariable(&grassshader);
	Cvar_RegisterVariable(&grassdensity);
	Cvar_RegisterVariable(&doorhaunt);
	Cvar_RegisterVariable(&gunhand);
	Cvar_RegisterVariable(&gunhandx);
	Cvar_RegisterVariable(&gunhandy);
	Cvar_RegisterVariable(&gunhandz);
	Cvar_RegisterVariable(&gunhandrot);
	Cvar_RegisterVariable(&gunhandsize);
	Cvar_RegisterVariable(&gunhandflip);
	Cvar_RegisterVariable(&gunhandaxe);
	Cvar_RegisterVariable(&monsterspeed);
	Cvar_RegisterVariable(&manoir);
	Cvar_RegisterVariable(&blk_colle);
	Cvar_RegisterVariable(&monstercadence);
	Cvar_RegisterVariable(&spectreoeil);
	Cvar_RegisterVariable(&cycledureee);
	Cvar_RegisterVariable(&massuecoups);
	Cvar_RegisterVariable(&brume);
	Cvar_RegisterVariable(&roquette);
	Cvar_RegisterVariable(&viseurcible);
	Cvar_RegisterVariable(&blockonly);
	Cvar_RegisterVariable(&mousegrab);
	Cvar_RegisterVariable(&mouselook);
	Cvar_RegisterVariable(&startmap);
	Cvar_RegisterVariable(&bootmap);
	Cvar_RegisterVariable(&gfx_smoke);

	Cmd_AddCommand((char *)GFXINFO, gfx_Info);
	Cmd_AddCommand((char *)BLOCKTEST, blk_BuildTestStructure);
	Cmd_AddCommand((char *)BLOCKCLEAR, blk_cons_Clear);
	Cmd_AddCommand((char *)BLOCKIFY, blk_cons_Blockify);
	Cmd_AddCommand((char *)WORLDRESET, blk_JournalReset);
	Cmd_AddCommand((char *)CREATURES, blk_cons_Creatures);
	Cmd_AddCommand((char *)WEAPONS, blk_cons_Armes);
}


// Viseur et vignette de selection. Doit etre appele en toute fin de
// frame : la vignette efface le tampon de profondeur pour se dessiner
// correctement, ce qui ecraserait la profondeur de la scene si quoi que
// ce soit etait rendu apres — plateformes, portes ou entites se
// retrouvaient alors devant les murs.
void blk_DrawOverlay()
{
	vect_t	dir;
	int	hx, hy, hz, px, py, pz;
	hBool	on_target;

	if(blk_ready == false)
		return;

	if(ProgramState != PS_GAME)
		return;

	// Le viseur sert aussi en jeu : le jeu n'en avait aucun, et viser
	// une arme sans reticule tient de la devinette. La vignette de pose
	// et le menu, eux, restent propres a l'edition.
	dir = blk_ViewDir();
	on_target = blk_RayCast(gCamera.Pos, dir, blocksize.value * 8.0f,
		&hx, &hy, &hz, &px, &py, &pz);

	gfx_BeginModern();

	if(blk_menu_open == false)
	{
		blk_DrawCrosshair(on_target);

		if(editmode.value != 0.0f)
			blk_DrawPreview();
	}

	if(editmode.value != 0.0f || blk_menu_open)
		blk_DrawMenuPanels();

	gfx_EndModern();

	// La police du jeu passe par le chemin fixed-function : hors garde.
	if(editmode.value != 0.0f || blk_menu_open)
		blk_DrawMenuText();
}
