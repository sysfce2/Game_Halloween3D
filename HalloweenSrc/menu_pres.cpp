/************************************************************************
 *	Halloween - les menus dessines en code				*
 *									*
 *	Ce fichier contient deux choses :					*
 *									*
 *	  - le KIT (mc_*) : panneau, filets, bandeau de selection,	*
 *	    libelles ombres, survol a la souris. Tout menu du jeu passe	*
 *	    par lui, et c'est ce qui fait qu'ils se ressemblent.	*
 *	  - trois ecrans qui s'en servent : le menu principal, les	*
 *	    OPTIONS et l'AIDE. L'ecran de choix du mode (menu_mode.cpp)	*
 *	    s'en sert aussi.						*
 *									*
 *	Pourquoi les plaques a flammes sont parties			*
 *									*
 *	Chaque entree du menu d'origine etait une image : une plaque de	*
 *	parchemin par bouton, plus une suite de vingt-quatre images pour	*
 *	la flamme qui la survolait. Cinq entrees, deux etats, cinq	*
 *	animations : pres de cent fichiers pour quatre mots.		*
 *									*
 *	Ce prix se payait a chaque changement. Renommer OPTION en	*
 *	OPTIONS demandait de rouvrir un .tga ; ajouter une entree en	*
 *	demandait vingt-cinq. Les plaques etaient d'ailleurs posees a	*
 *	des abscisses differentes — 142, 172, 136, 153 — parce qu'une	*
 *	image de parchemin n'a pas de bord franc : on ne pouvait pas les	*
 *	aligner, on les calait a l'oeil, et les quatre mots n'etaient	*
 *	pas sur la meme colonne.						*
 *									*
 *	Ecrit en code, un menu n'a plus de fichier a lui. Les entrees	*
 *	sont un tableau de chaines, l'alignement est un calcul, la	*
 *	selection est un rectangle. Ajouter une entree tient sur une	*
 *	ligne, et la traduire aussi.					*
 *									*
 *	Les titres et les icones, eux, restent des images : ce sont des	*
 *	dessins, pas des elements d'interface.				*
 ************************************************************************/

#include "alloween.cpp"


/*======================================================================*
 *	Le kit								*
 *======================================================================*/

/*
 *	Tout ici est dans le repere du texte : 640x480, l'origine EN BAS a
 *	gauche. C'est celui de disp_StringFont, de text_Disp, de
 *	disp_DrawSprite et de disp_DrawRect — donc un bandeau et le mot
 *	qu'il encadre se calculent avec les memes nombres.
 *
 *	Ce n'est pas celui des anciennes plaques, qui vivaient en 800x600 :
 *	c'est pour cela que le clic devait etre converti d'un repere a
 *	l'autre (le fameux cursor_x * 1.25). Plus rien a convertir.
 */

// Le bandeau de selection ne se cale pas sur le bas du libelle : les
// glyphes ne remplissent pas toute leur case. Mesure a l'ecran, il faut
// le descendre de deux pixels pour qu'il encadre le mot.
#define MC_BANDE_DY	(-2)


// Panneau sombre et ses deux filets. Le voile doit rester translucide :
// le menu se pose sur le manoir, et c'est lui le decor.
void mc_Panneau(int x, int y, int w, int h)
{
	disp_DrawRect(x, y, w, h, 0.06f, 0.05f, 0.07f, 0.82f);
	disp_DrawRect(x, y + h - 2, w, 2, 0.95f, 0.45f, 0.10f, 1.0f);
	disp_DrawRect(x, y, w, 2, 0.95f, 0.45f, 0.10f, 0.7f);
}


// Bandeau de l'entree choisie. A dessiner AVANT les libelles : apres, il
// les recouvrirait.
void mc_Bande(int x, int w, int ligne, int police)
{
	disp_DrawRect(x, ligne + MC_BANDE_DY, w, police + 2,
		0.95f, 0.45f, 0.10f, 0.30f);
}


// Libelle centre, avec son ombre portee.
//
// L'ombre n'est pas un ornement : le menu se pose sur le manoir, dont le
// ciel est clair par endroits, et un mot en gris s'y perdrait.
void mc_Libelle(int police, int ligne, hBool choisi, const char *texte)
{
	float	f = 1.0f - gFadingTime;
	int	r, v, b;

	if(choisi)
	{
		r = 255; v = 200; b = 110;
	}
	else
	{
		r = 165; v = 150; b = 140;
	}

	text_Disp(police, (char *)texte, 2, ligne - 2, 0, 0, 0, true);
	text_Disp(police, (char *)texte, 0, ligne,
		(int)(r * f), (int)(v * f), (int)(b * f), true);
}


// Titre de l'ecran, et le filet qui le separe de la liste.
void mc_Titre(int x, int w, int ligne, const char *texte)
{
	float	f = 1.0f - gFadingTime;

	text_Disp(22, (char *)texte, 2, ligne - 2, 0, 0, 0, true);
	text_Disp(22, (char *)texte, 0, ligne,
		(int)(242 * f), (int)(115 * f), (int)(26 * f), true);

	disp_DrawRect(x + 20, ligne - 8, w - 40, 1,
		0.95f, 0.45f, 0.10f, 0.45f);
}


// Ligne d'aide, en bas de l'ecran.
void mc_Aide(int ligne, const char *texte)
{
	float	f = 1.0f - gFadingTime;

	text_Disp(13, (char *)texte, 0, ligne,
		(int)(130 * f), (int)(122 * f), (int)(115 * f), true);
}


// Texte libre, cale a gauche, dans la police de la console.
//
// La belle fonte ne connait que les lettres, les chiffres et le tiret :
// tout le reste s'y imprime en blanc. Les lignes qui portent un nom de
// touche ou un nom de joueur passent donc par celle ci.
void mc_Texte(int police, int x, int ligne, int r, int v, int b,
	const char *texte)
{
	Color_t	color;
	float	f = 1.0f - gFadingTime;

	color.R = (r / 255.0f) * f;
	color.G = (v / 255.0f) * f;
	color.B = (b / 255.0f) * f;
	color.A = 1;

	gFontSize = police;
	disp_StringFont(color, x, ligne, 0, 0, (char *)texte);
}


// L'entree survolee par la souris, ou -1. Meme geometrie que mc_Bande :
// ce qui s'allume est exactement ce qui se clique.
int mc_Survol(int nb, int ligne0, int pas, int police, int x, int w)
{
	int	i;

	for(i = 0; i < nb; i++)
	{
		int	bas = ligne0 - i * pas + MC_BANDE_DY;

		if(cursor_x >= x && cursor_x < x + w
		&& cursor_y >= bas && cursor_y < bas + police + 2)
			return i;
	}

	return -1;
}


/*
 *	Navigation commune.
 *
 *	Trois ecrans repetaient le meme compte a rebours anti-repetition,
 *	le meme retour a la ligne, et la meme validation au relachement.
 *	Trois copies d'une regle, c'est trois occasions de n'en corriger
 *	que deux.
 */
static float	mc_repos = 0.0f;
static hBool	mc_valide_tenue = false;
static float	mc_souris_x = -1.0f;
static float	mc_souris_y = -1.0f;


void mc_Reveille()
{
	mc_repos = 0.0f;
	mc_valide_tenue = false;
	mc_souris_x = -1.0f;
	mc_souris_y = -1.0f;
}


// La souris ne prend la main que si elle a BOUGE.
//
// Lue a chaque image, elle ramenait la selection sous le curseur aussitot
// apres chaque fleche : le clavier ne servait a rien tant que le pointeur
// reposait sur une entree.
void mc_SourisChoisit(int *choix, int nb, int ligne0, int pas, int police,
	int x, int w)
{
	int	sous;

	if(cursor_x == mc_souris_x && cursor_y == mc_souris_y)
		return;

	mc_souris_x = cursor_x;
	mc_souris_y = cursor_y;

	sous = mc_Survol(nb, ligne0, pas, police, x, w);
	if(sous < 0 || sous == *choix)
		return;

	*choix = sous;
	ds_PlaySound(MC_SON_SURVOL);
}


// Deplace le choix, et dit si l'entree a ete validee.
//
// Validation sur le RELACHEMENT, pas sur l'appui : une touche tenue un peu
// longtemps rejouait sinon la validation des la fin du repos, et le menu
// paraissait sauter deux ecrans d'un coup.
hBool mc_Navigue(int *choix, int nb, hBool saisie)
{
	int	avant = *choix;
	hBool	valide;

	if(mc_repos > 0.0f)
	{
		mc_repos -= gFrameTime_msec;
		return false;
	}

	if(di_IsKeyActivated(gGameIdKeys[0], MouseInput)
		|| IN_IsPressed(SDL_SCANCODE_UP))
		(*choix)--;

	if(di_IsKeyActivated(gGameIdKeys[1], MouseInput)
		|| IN_IsPressed(SDL_SCANCODE_DOWN))
		(*choix)++;

	if(*choix < 0)
		*choix = nb - 1;
	if(*choix >= nb)
		*choix = 0;

	if(*choix != avant)
	{
		ds_PlaySound(MC_SON_SURVOL);
		mc_repos = 220.0f;
	}

	// Pendant une saisie de texte, l'espace est un caractere et non une
	// validation : sinon on ne pourrait pas ecrire un nom en deux mots.
	valide = IN_IsPressed(SDL_SCANCODE_RETURN)
		|| IN_IsPressed(SDL_SCANCODE_KP_ENTER)
		|| (saisie == false && IN_IsPressed(SDL_SCANCODE_SPACE));

	if(valide)
	{
		mc_valide_tenue = true;
		return false;
	}

	if(mc_valide_tenue == false)
		return false;

	mc_valide_tenue = false;
	mc_repos = 250.0f;
	return true;
}


void mc_Repose(float ms)
{
	mc_repos = ms;
}


hBool mc_EnRepos()
{
	return (mc_repos > 0.0f);
}


// Texte centre dans la police de la console.
//
// Meme calcul que g_DispCenterString, mais pose a une HAUTEUR en pixels
// plutot qu'a un numero de ligne. Les numeros de ligne comptent en
// hauteur de police : melanger deux tailles sur un meme ecran a deja fait
// se chevaucher deux listes, et le kit place tout au pixel.
void mc_TexteCentre(int police, int ligne, int r, int v, int b,
	const char *texte)
{
	int	taille = (int)(strlen(texte) * police);
	int	x = (int)((640.0f - taille) / 2.0f + taille * 0.25f);

	mc_Texte(police, x, ligne, r, v, b, texte);
}


/*======================================================================*
 *	Le menu principal						*
 *======================================================================*/

#define PRES_NB		4

#define PRES_GAME	0
#define PRES_HELP	1
#define PRES_OPTIONS	2
#define PRES_QUIT	3

static const char	*pres_label[PRES_NB] =
{
	"GAME",
	"HELP",
	"OPTIONS",
	"QUIT"
};

/*
 *	Le titre occupe le haut de l'ecran (il descend jusqu'a 268) et la
 *	signature le bas (jusqu'a 50). Le menu vit entre les deux, et ces
 *	deux bornes expliquent les nombres ci dessous.
 */
#define PRES_POLICE	26
#define PRES_LIGNE0	200
#define PRES_PAS	40

#define PRES_X		168
#define PRES_W		304
#define PRES_Y		74
#define PRES_H		168

#define PRES_BANDE_X	176
#define PRES_BANDE_W	288


static int	pres_choix = 0;


void pres_Init()
{
	pres_choix = 0;
	mc_Reveille();
}


static void pres_Lance(int quoi)
{
	ds_PlaySound(MC_SON_VALIDE);

	switch(quoi)
	{
		case PRES_GAME:
		// Le choix du mode, pas la partie : solo, reseau et edition
		// passent tous par la.
		mode_Init();
		ProgramState = PS_MODEJEU;
		break;

		case PRES_HELP:
		help_Init();
		ProgramState = PS_HELP;
		break;

		case PRES_OPTIONS:
		// Faux : on ne revient pas d'une partie en cours. Sans cela, le
		// RETOUR des options renverrait vers un menu de pause au lieu du
		// menu principal.
		ResumingAlloweed = false;
		opt_Init();
		ProgramState = PS_CONFIG;
		break;

		case PRES_QUIT:
		// PS_GREETINGS est l'ecran d'adieu ; c'est lui qui ferme le jeu
		// au clic suivant. On ne quitte donc pas ici.
		disp_SetFading2D_Out(PS_GREETINGS);
		game_PlayWeirdSound();
		break;
	}
}


void pres_Process()
{
	int	i;

	// Le titre et le fond se taisent tant que ce drapeau est leve : il
	// attend le premier passage d'un ecran de menu. Les plaques le
	// baissaient ; personne ne le fait plus a leur place.
	gMenu_InitFirstSel = false;

	int_DrawBackground();
	int_DrawTitle();

	mc_Panneau(PRES_X, PRES_Y, PRES_W, PRES_H);
	mc_Bande(PRES_BANDE_X, PRES_BANDE_W,
		PRES_LIGNE0 - pres_choix * PRES_PAS, PRES_POLICE);

	for(i = 0; i < PRES_NB; i++)
		mc_Libelle(PRES_POLICE, PRES_LIGNE0 - i * PRES_PAS,
			i == pres_choix, pres_label[i]);

	mc_Aide(54, (char *)"FLECHES OU SOURIS - ENTREE POUR VALIDER");

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);

	mc_SourisChoisit(&pres_choix, PRES_NB, PRES_LIGNE0, PRES_PAS,
		PRES_POLICE, PRES_BANDE_X, PRES_BANDE_W);

	if(mc_Navigue(&pres_choix, PRES_NB, false))
		pres_Lance(pres_choix);
}


void pres_Clic()
{
	int	sous = mc_Survol(PRES_NB, PRES_LIGNE0, PRES_PAS, PRES_POLICE,
			PRES_BANDE_X, PRES_BANDE_W);

	// Un clic a cote ne valide pas le choix courant : ce choix vient
	// peut etre du clavier, et le joueur viserait alors sans le savoir
	// une entree qu'il ne regarde pas.
	if(sous < 0)
		return;

	pres_choix = sous;
	pres_Lance(sous);
}


/*======================================================================*
 *	Les options							*
 *======================================================================*/

#define OPT_NB		5

#define OPT_SON		0
#define OPT_JEU		1
#define OPT_TOUCHES	2
#define OPT_VIDEO	3
#define OPT_RETOUR	4

static const char	*opt_label[OPT_NB] =
{
	"SOUND",
	"GAME OPTIONS",
	"CONTROLS",
	"VIDEO",
	"BACK"
};

#define OPT_POLICE	22
#define OPT_LIGNE0	196
#define OPT_PAS		36

#define OPT_X		140
#define OPT_W		360
#define OPT_Y		40
#define OPT_H		214

#define OPT_BANDE_X	148
#define OPT_BANDE_W	344

static int	opt_choix = 0;


void opt_Init()
{
	// Les quatre sous ecrans gardent leurs boutons + et - : ce sont des
	// reglages, pas des listes. Ils posent leurs propres emplacements au
	// moment ou on y entre, donc il n'y a rien a preparer ici.
	opt_choix = 0;
	mc_Reveille();
}


static void opt_Lance(int quoi)
{
	ds_PlaySound(MC_SON_VALIDE);

	switch(quoi)
	{
		case OPT_SON:
		menu_InitConfig_SOUND();
		ProgramState = PS_CONFIG_SOUND;
		break;

		case OPT_JEU:
		menu_InitConfig_GAMEOPTION();
		ProgramState = PS_CONFIG_GAMEOPTION;
		break;

		case OPT_TOUCHES:
		menu_InitConfig_INPUT();
		ProgramState = PS_CONFIG_INPUT;
		break;

		case OPT_VIDEO:
		menu_InitConfig_VIDEO();
		ProgramState = PS_CONFIG_VIDEO;
		break;

		case OPT_RETOUR:
		// On ne rentre pas toujours d'ou l'on croit : les options
		// s'ouvrent aussi depuis la pause, en pleine partie.
		ds_PlaySound(MC_SON_RETOUR);
		if(!ResumingAlloweed)
			game_Init();
		else
			menu_InitPaused();
		break;
	}
}


void opt_Process()
{
	int	i;

	gMenu_InitFirstSel = false;

	int_DrawBackground();
	int_DrawTitle();

	mc_Panneau(OPT_X, OPT_Y, OPT_W, OPT_H);
	mc_Titre(OPT_X, OPT_W, 222, (char *)"OPTIONS");
	mc_Bande(OPT_BANDE_X, OPT_BANDE_W,
		OPT_LIGNE0 - opt_choix * OPT_PAS, OPT_POLICE);

	for(i = 0; i < OPT_NB; i++)
		mc_Libelle(OPT_POLICE, OPT_LIGNE0 - i * OPT_PAS,
			i == opt_choix, opt_label[i]);

	mc_Aide(22, (char *)"FLECHES OU SOURIS - ENTREE POUR VALIDER - ECHAP POUR SORTIR");

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);

	mc_SourisChoisit(&opt_choix, OPT_NB, OPT_LIGNE0, OPT_PAS,
		OPT_POLICE, OPT_BANDE_X, OPT_BANDE_W);

	if(mc_Navigue(&opt_choix, OPT_NB, false))
		opt_Lance(opt_choix);
}


void opt_Clic()
{
	int	sous = mc_Survol(OPT_NB, OPT_LIGNE0, OPT_PAS, OPT_POLICE,
			OPT_BANDE_X, OPT_BANDE_W);

	if(sous < 0)
		return;

	opt_choix = sous;
	opt_Lance(sous);
}


/*======================================================================*
 *	L'aide								*
 *======================================================================*/

/*
 *	L'ancienne aide etait UNE image : sept icones et leurs legendes,
 *	peintes ensemble dans help.tga. Elle ne disait rien des commandes,
 *	et elle ne pouvait pas en dire quoi que ce soit — les touches se
 *	reconfigurent, une image non.
 *
 *	Ici les icones sont celles du jeu, prises une par une, et les
 *	touches sont LUES dans la configuration courante. Un joueur qui
 *	remappe ses commandes voit sa propre configuration.
 */

#define HELP_X		40
#define HELP_Y		44
#define HELP_W		560
#define HELP_H		224

#define HELP_RETOUR_L	52		// ligne du bouton RETOUR
#define HELP_RETOUR_P	16

static int	help_choix = 0;		// une seule entree : RETOUR


void help_Init()
{
	help_choix = 0;
	mc_Reveille();
}


// Le nom de la touche affectee a une commande, dans la configuration
// courante.
static const char *help_Touche(int id)
{
	const char	*nom;

	if(id < 0 || id >= MAX_GAMEKEY + 4)
		return "?";

	nom = SDL_GetKeyName((SDL_Keycode)KeysInput[gGameIdKeys[id]].keysym);
	if(nom == NULL || *nom == 0)
		return "?";

	return nom;
}


static void help_Commandes()
{
	char	tampon[128];
	int	l = 186;
	int	pas = 15;

	text_Disp(14, (char *)"CONTROLS", 56, 208, 242, 115, 26, false);

	snprintf(tampon, sizeof(tampon), "MOVE      %s %s %s %s",
		help_Touche(0), help_Touche(1), help_Touche(2), help_Touche(3));
	mc_Texte(13, 56, l, 200, 190, 180, tampon);
	l -= pas;

	mc_Texte(13, 56, l, 200, 190, 180, "LOOK      MOUSE");
	l -= pas;

	snprintf(tampon, sizeof(tampon), "RUN       %s", help_Touche(12));
	mc_Texte(13, 56, l, 200, 190, 180, tampon);
	l -= pas;

	snprintf(tampon, sizeof(tampon), "JUMP      %s", help_Touche(4));
	mc_Texte(13, 56, l, 200, 190, 180, tampon);
	l -= pas;

	snprintf(tampon, sizeof(tampon), "CROUCH    %s", help_Touche(5));
	mc_Texte(13, 56, l, 200, 190, 180, tampon);
	l -= pas;

	snprintf(tampon, sizeof(tampon), "ATTACK    %s", help_Touche(6));
	mc_Texte(13, 56, l, 200, 190, 180, tampon);
	l -= pas;

	snprintf(tampon, sizeof(tampon), "ACTION    %s", help_Touche(11));
	mc_Texte(13, 56, l, 200, 190, 180, tampon);
	l -= pas;

	snprintf(tampon, sizeof(tampon), "WEAPONS   %s %s %s %s",
		help_Touche(7), help_Touche(8), help_Touche(9), help_Touche(10));
	mc_Texte(13, 56, l, 200, 190, 180, tampon);
}


static void help_Objets()
{
	static const char	*nom[7] =
	{
		"POWER JUMP",
		"MATRIX MODE",
		"FALCON VIEW",
		"TIME REMAINING",
		"BOMBS",
		"ARROWS",
		"ROCKETS"
	};

	int	icone[7];
	int	i;
	int	l = 186;

	icone[0] = txid_FIOLE1_ICONE;
	icone[1] = txid_FIOLE2_ICONE;
	icone[2] = txid_FIOLE3_ICONE;
	icone[3] = txid_CLOCK;
	icone[4] = txid_BOMBE;
	icone[5] = txid_FLECHE;
	icone[6] = txid_ROQUETTE;

	text_Disp(14, (char *)"ITEMS", 336, 208, 242, 115, 26, false);

	for(i = 0; i < 7; i++)
	{
		if(icone[i] > 0)
			disp_DrawSprite(icone[i], 336, l - 4, 18, 18, true);

		mc_Texte(13, 362, l, 200, 190, 180, nom[i]);
		l -= 18;
	}
}


void help_Process()
{
	gMenu_InitFirstSel = false;

	int_DrawBackground();
	int_DrawTitle();

	mc_Panneau(HELP_X, HELP_Y, HELP_W, HELP_H);
	mc_Titre(HELP_X, HELP_W, 236, (char *)"HELP");

	help_Commandes();
	help_Objets();

	mc_Bande(HELP_X + 8, HELP_W - 16, HELP_RETOUR_L, HELP_RETOUR_P);
	mc_Libelle(HELP_RETOUR_P, HELP_RETOUR_L, true, "BACK");

	mc_Aide(24, (char *)"ENTREE OU ECHAP POUR REVENIR");

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);

	if(mc_Navigue(&help_choix, 1, false))
	{
		ds_PlaySound(MC_SON_RETOUR);
		game_Init();
	}
}


void help_Clic()
{
	if(mc_Survol(1, HELP_RETOUR_L, 1, HELP_RETOUR_P,
		HELP_X + 8, HELP_W - 16) < 0)
		return;

	ds_PlaySound(MC_SON_RETOUR);
	game_Init();
}


/*======================================================================*
 *	Les quatre reglages : son, jeu, commandes, video			*
 *======================================================================*/

/*
 *	Ces ecrans ne sont pas des listes : ce sont des valeurs qu'on
 *	augmente et qu'on diminue. Ils gardent donc leurs boutons + et -,
 *	qui sont de vrais boutons et qui vont bien, ainsi que le code de
 *	clic ecrit autour d'eux (menu_ClickedA_CONFIG_*).
 *
 *	Ce qui change : ils recoivent le panneau, le titre, la fonte et le
 *	RETOUR du kit. Avant, ils posaient leurs lignes en texte brut a
 *	meme le manoir, avec une plaque de parchemin « BACK » dans un coin
 *	— et rien ne disait qu'ils appartenaient au meme jeu que le menu
 *	principal.
 *
 *	Les boutons sont places par CFG_BX / CFG_BY, qui traduisent une
 *	position d'ecran en coordonnees d'emplacement. Les emplacements
 *	vivent en 800x600 : les poser a la main revenait a multiplier par
 *	1,25 de tete, ce qui explique les 605, 645 et autres 385 qu'on
 *	trouvait dans menu_init.cpp sans savoir d'ou ils sortaient.
 */

#define CFG_X		120
#define CFG_W		400
#define CFG_HAUT	370		// dessous du titre de l'ecran

#define CFG_LIB		150		// colonne des libelles
#define CFG_VAL		320		// colonne des valeurs

#define CFG_RETOUR_P	16

static int	cfg_retour_l = 0;
static int	cfg_retour_x = 0;
static int	cfg_retour_w = 0;
static int	cfg_aide_l = 0;


// Une ligne de reglage : son nom a gauche, sa valeur a droite.
static void cfg_Ligne(int x, int y, const char *libelle, const char *valeur)
{
	mc_Texte(14, x, y, 200, 190, 180, libelle);

	if(valeur)
		mc_Texte(14, x + (CFG_VAL - CFG_LIB), y, 255, 200, 110, valeur);
}


// L'ouverture commune : panneau, titre, et le RETOUR au bas du panneau.
static void cfg_Ouvre(int x, int y, int w, int h, const char *titre)
{
	gMenu_InitFirstSel = false;

	int_DrawBackground();
	int_DrawTitle();

	mc_Panneau(x, y, w, h);
	mc_Titre(x, w, y + h - 30, titre);

	cfg_retour_l = y + 12;
	cfg_retour_x = x + 8;
	cfg_retour_w = w - 16;
	cfg_aide_l = y - 20;
}


static void cfg_Ferme()
{
	mc_Bande(cfg_retour_x, cfg_retour_w, cfg_retour_l, CFG_RETOUR_P);
	mc_Libelle(CFG_RETOUR_P, cfg_retour_l, true, "BACK");

	// Sous le panneau, et non tout en bas : la ligne du bas est prise
	// par l'explication du bouton survole.
	mc_Aide(cfg_aide_l, (char *)"ECHAP OU CLIC DROIT POUR REVENIR");

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);
}


// Le clic a-t-il ete pris par le RETOUR ? Appele AVANT le gestionnaire
// d'origine, qui ne connait que les boutons + et -.
hBool cfg_ClicRetour()
{
	if(mc_Survol(1, cfg_retour_l, 1, CFG_RETOUR_P,
		cfg_retour_x, cfg_retour_w) < 0)
		return false;

	ds_PlaySound(MC_SON_RETOUR);
	menu_ClickedB_CONFIG();
	return true;
}


void cfg_DrawSON()
{
	int	i;
	char	tampon[64];

	cfg_Ouvre(CFG_X, 200, CFG_W, 170, (char *)"SOUND");

	snprintf(tampon, sizeof(tampon), "%d", (int)musicvol.value);
	cfg_Ligne(CFG_LIB, 296, "MUSIC VOLUME", tampon);

	snprintf(tampon, sizeof(tampon), "%d", (int)soundvol.value);
	cfg_Ligne(CFG_LIB, 264, "SOUND VOLUME", tampon);

	for(i = 0; i < 4; i++)
		menu_drawslot(i);

	cfg_Ferme();
}


void cfg_DrawJEU()
{
	int	i;

	cfg_Ouvre(CFG_X, 170, CFG_W, 200, (char *)"GAME OPTIONS");

	cfg_Ligne(CFG_LIB, 296, "AUTOSWITCH WEAPON",
		autoswitch.value ? "ON" : "OFF");
	cfg_Ligne(CFG_LIB, 264, "DRAW WEAPON",
		drawgun.value ? "ON" : "OFF");
	cfg_Ligne(CFG_LIB, 232, "DRAW FPS",
		draw_fps.value ? "ON" : "OFF");

	for(i = 0; i < 3; i++)
		menu_drawslot(i);

	cfg_Ferme();
}


void cfg_DrawVIDEO()
{
	int	i;
	char	tampon[64];

	cfg_Ouvre(CFG_X, 70, CFG_W, 300, (char *)"VIDEO");

	cfg_Ligne(CFG_LIB, 296, "FULL SCREEN", new_fullscreen ? "ON" : "OFF");

	snprintf(tampon, sizeof(tampon), "%dx%d",
		ScreenX[new_videomode], ScreenY[new_videomode]);
	cfg_Ligne(CFG_LIB, 264, "VIDEO MODE", tampon);

	snprintf(tampon, sizeof(tampon), "%d", new_colordepth);
	cfg_Ligne(CFG_LIB, 232, "COLOR DEPTH", tampon);

	cfg_Ligne(CFG_LIB, 200, "LIGHTING",
		lightmap.value ? "LIGHTMAP" : "VERTEX");

	snprintf(tampon, sizeof(tampon), "%d",
		100 - (((int)picmip.value - 1) * 20));
	cfg_Ligne(CFG_LIB, 168, "TEXTURE QUALITY", tampon);

	cfg_Ligne(CFG_LIB, 136, "BRIGHTNESS", NULL);

	// APPLY n'est pas un reglage de plus : c'est lui qui recree la
	// fenetre. Il a donc la meme forme que le RETOUR, une ligne pleine
	// largeur, et non un bouton rond perdu au milieu des autres.
	if(MenuType[15].Activated)
		mc_Bande(cfg_retour_x, cfg_retour_w, 104, 18);

	mc_Libelle(18, 104, MenuType[15].Activated, "APPLY NEW SETTINGS");

	// Les emplacements 9 et 15 ne sont pas dessines : le premier est le
	// bouton BACK de parchemin, envoye hors champ, le second est cette
	// ligne, dessinee en code juste au dessus.
	for(i = 0; i < 9; i++)
		menu_drawslot(i);

	cfg_Ferme();
}


/*
 *	Les commandes tiennent en DEUX colonnes.
 *
 *	Treize touches en une seule colonne demandaient un interligne de
 *	quatorze pixels ; le bouton qui sert a les reaffecter en fait
 *	seize. Les zones cliquables se chevauchaient donc, et l'on
 *	reaffectait la touche du dessus en visant celle du dessous.
 */
#define CFG_T_L0	250		// premiere ligne des touches
#define CFG_T_PAS	22
#define CFG_T_NB1	7		// touches de la colonne de gauche

#define CFG_T_RAZ	17		// emplacement du bouton de remise a neuf
#define CFG_T_RAZ_L	70

static const int	cfg_t_lib[2] = { 100, 320 };
static const int	cfg_t_val[2] = { 200, 420 };


/*
 *	Le nom d'une touche, tel qu'il est ECRIT DESSUS.
 *
 *	gGameIdKeys contient des scancodes, c'est a dire des positions sur le
 *	clavier. SDL_GetScancodeName en donnerait le nom QWERTY : sur un
 *	clavier francais, la touche marquee A s'appellerait Q. On passe donc
 *	par la disposition en cours.
 *
 *	L'ecran lisait auparavant KeysInput[scancode].keysym, une table qui
 *	n'est remplie que par les frappes : les touches jamais pressees s'y
 *	affichaient en point d'interrogation.
 */
static const char *cfg_NomTouche(int scancode)
{
	const char	*nom;

	if(scancode <= 0 || scancode >= 512)
		return "-";

	nom = SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)scancode));

	if(nom == NULL || *nom == 0)
		nom = SDL_GetScancodeName((SDL_Scancode)scancode);

	if(nom == NULL || *nom == 0)
		return "-";

	return nom;
}


void cfg_DrawTOUCHES()
{
	static const char	*nom[13] =
	{
		"WALK FORWARD",
		"WALK BACKWARD",
		"STEP LEFT",
		"STEP RIGHT",
		"JUMP",
		"CROUCH",
		"ATTACK",
		"AXE",
		"CROSSBOW",
		"BOMBGUN",
		"TROMBLON",
		"ACTION",
		"RUN"
	};

	int	i;
	char	tampon[64];

	cfg_Ouvre(CFG_T_X, 40, CFG_T_W, 330, (char *)"CONTROLS");

	cfg_Ligne(cfg_t_lib[0], 306, "INVERT MOUSE",
		invert_mouse.value ? "ON" : "OFF");

	snprintf(tampon, sizeof(tampon), "%d", (int)(player_rvel.value * 100));
	cfg_Ligne(cfg_t_lib[0], 284, "MOUSE SENSIBILITY", tampon);

	for(i = 0; i < 13; i++)
	{
		int	col = (i < CFG_T_NB1) ? 0 : 1;
		int	rang = (i < CFG_T_NB1) ? i : (i - CFG_T_NB1);
		int	y = CFG_T_L0 - rang * CFG_T_PAS;

		mc_Texte(12, cfg_t_lib[col], y, 200, 190, 180, nom[i]);
		mc_Texte(12, cfg_t_val[col], y, 255, 200, 110,
			cfg_NomTouche(gGameIdKeys[i]));
	}

	// La remise a neuf a la meme forme que le RETOUR : c'est une action,
	// pas un reglage de plus.
	if(MenuType[CFG_T_RAZ].Activated)
		mc_Bande(cfg_retour_x, cfg_retour_w, CFG_T_RAZ_L, 16);

	mc_Libelle(16, CFG_T_RAZ_L, MenuType[CFG_T_RAZ].Activated,
		"RESET TO DEFAULT KEYS");

	for(i = 0; i < 17; i++)
		menu_drawslot(i);

	cfg_Ferme();
}


/*======================================================================*
 *	Les ecrans a plaques : emplacements, difficulte, confirmation	*
 *======================================================================*/

/*
 *	Ces trois ecrans etaient des images cliquables : une plaque de
 *	parchemin EASY, une NORMAL, une HARD, une EMPTY, un YES, un NO.
 *	Les memes contraintes que le menu principal, et le meme remede :
 *	le libelle est ecrit, la zone cliquable est un rectangle.
 *
 *	Ils gardent leurs EMPLACEMENTS, parce que tout le code de clic
 *	(menu_ClickedA_SETSLOTGAME et ses voisins) raisonne en numeros
 *	d'emplacement. On ne change donc que la geometrie et le dessin :
 *	mc_ZoneSlot pose la zone, mc_LigneSlot pose la ligne.
 */

// Pose la zone cliquable d'une entree dessinee en code. Le rectangle est
// exactement celui de mc_Bande : ce qui s'allume est ce qui se clique.
void mc_ZoneSlot(int slot, int police, int ligne, int x, int w)
{
	int	bas = ligne - 2;
	int	h = police + 2;

	menu_InitSlot(slot, (int)(x * 1.25f), (int)(bas * 1.25f),
		(int)(w * 1.25f), (int)(h * 1.25f),
		(int)(w * 1.25f), (int)(h * 1.25f), txid_GRIS, 0);
}


// Dessine cette entree, allumee si le curseur est dessus.
void mc_LigneSlot(int slot, int police, int ligne, int x, int w,
	const char *texte)
{
	if(MenuType[slot].Activated)
		mc_Bande(x, w, ligne, police);

	mc_Libelle(police, ligne, MenuType[slot].Activated, texte);
}


#define SLOT_X		140
#define SLOT_W		360
#define SLOT_Y		90
#define SLOT_H		262

#define SLOT_POLICE	20
#define SLOT_L0		280
#define SLOT_PAS	36
#define SLOT_BANDE_X	148
#define SLOT_BANDE_W	282		// laisse la place au crane


void slot_Init()
{
	int	i;

	mc_Reveille();

	for(i = 0; i < 4; i++)
	{
		mc_ZoneSlot(i, SLOT_POLICE, SLOT_L0 - i * SLOT_PAS,
			SLOT_BANDE_X, SLOT_BANDE_W);

		// Le crane efface l'emplacement. Il reste une image : c'est un
		// dessin qui se comprend sans legende.
		menu_InitSlot(4 + i, CFG_BX(444), CFG_BY(SLOT_L0 - i * SLOT_PAS),
			24, 24, 24, 24, txid_TDM, 0);
	}

	mc_ZoneSlot(8, 16, SLOT_Y + 12, SLOT_X + 8, SLOT_W - 16);
}


// Le nom d'un emplacement : vide, ou la difficulte de la partie qui s'y
// trouve.
static const char *slot_Etat(int i)
{
	char		fullpath[400];
	FILE		*file;
	int		diff;

	sys_CheminSlot(fullpath, sizeof(fullpath), i + 1);
	file = fopen(fullpath, "r");

	if(!file)
		return "EMPTY";

	diff = game_GetSlotDifficulty(file);
	fclose(file);

	switch(diff)
	{
		case 0:		return "EASY";
		case 2:		return "HARD";
		default:	return "NORMAL";
	}
}


void slot_Process()
{
	int	i;

	gMenu_InitFirstSel = false;

	int_DrawBackground();
	int_DrawTitle();

	mc_Panneau(SLOT_X, SLOT_Y, SLOT_W, SLOT_H);
	mc_Titre(SLOT_X, SLOT_W, SLOT_Y + SLOT_H - 30, (char *)"CHOOSE A SLOT");

	for(i = 0; i < 4; i++)
	{
		char	tampon[64];

		snprintf(tampon, sizeof(tampon), "%d   %s", i + 1, slot_Etat(i));

		mc_LigneSlot(i, SLOT_POLICE, SLOT_L0 - i * SLOT_PAS,
			SLOT_BANDE_X, SLOT_BANDE_W, tampon);

		menu_drawslot(4 + i);
	}

	mc_LigneSlot(8, 16, SLOT_Y + 12, SLOT_X + 8, SLOT_W - 16, "BACK");

	mc_Aide(SLOT_Y - 20,
		(char *)"LE CRANE EFFACE - ECHAP OU CLIC DROIT POUR REVENIR");

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);
}


#define DIFF_X		140
#define DIFF_W		360
#define DIFF_Y		140
#define DIFF_H		200

#define DIFF_POLICE	22
#define DIFF_L0		270
#define DIFF_PAS	38


void diff_Init()
{
	int	i;

	mc_Reveille();

	for(i = 0; i < 3; i++)
		mc_ZoneSlot(i, DIFF_POLICE, DIFF_L0 - i * DIFF_PAS,
			DIFF_X + 8, DIFF_W - 16);

	mc_ZoneSlot(3, 16, DIFF_Y + 12, DIFF_X + 8, DIFF_W - 16);
}


void diff_Process()
{
	static const char	*nom[3] = { "EASY", "NORMAL", "HARD" };
	static const char	*note[3] =
	{
		"Rookies start here",
		"Now we are talking",
		"Experts only"
	};

	int	i;
	int	survole = -1;

	gMenu_InitFirstSel = false;

	int_DrawBackground();
	int_DrawTitle();

	mc_Panneau(DIFF_X, DIFF_Y, DIFF_W, DIFF_H);
	mc_Titre(DIFF_X, DIFF_W, DIFF_Y + DIFF_H - 30, (char *)"DIFFICULTY");

	for(i = 0; i < 3; i++)
	{
		mc_LigneSlot(i, DIFF_POLICE, DIFF_L0 - i * DIFF_PAS,
			DIFF_X + 8, DIFF_W - 16, nom[i]);

		if(MenuType[i].Activated)
			survole = i;
	}

	mc_LigneSlot(3, 16, DIFF_Y + 12, DIFF_X + 8, DIFF_W - 16, "BACK");

	if(survole >= 0)
		mc_Aide(DIFF_Y - 20, note[survole]);
	else
		mc_Aide(DIFF_Y - 20, (char *)"ECHAP OU CLIC DROIT POUR REVENIR");

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);
}


#define SUR_X		140
#define SUR_W		360
#define SUR_Y		170
#define SUR_H		170


void sur_Init()
{
	mc_Reveille();

	mc_ZoneSlot(0, 22, 262, SUR_X + 8, SUR_W - 16);
	mc_ZoneSlot(1, 22, 224, SUR_X + 8, SUR_W - 16);
	mc_ZoneSlot(2, 16, SUR_Y + 12, SUR_X + 8, SUR_W - 16);
}


void sur_Process()
{
	gMenu_InitFirstSel = false;

	int_DrawBackground();
	int_DrawTitle();

	mc_Panneau(SUR_X, SUR_Y, SUR_W, SUR_H);
	mc_Titre(SUR_X, SUR_W, SUR_Y + SUR_H - 30, (char *)"DELETE THIS SLOT");

	mc_LigneSlot(0, 22, 262, SUR_X + 8, SUR_W - 16, "YES");
	mc_LigneSlot(1, 22, 224, SUR_X + 8, SUR_W - 16, "NO");
	mc_LigneSlot(2, 16, SUR_Y + 12, SUR_X + 8, SUR_W - 16, "BACK");

	mc_Aide(SUR_Y - 20, (char *)"LA PARTIE ENREGISTREE SERA PERDUE");

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);
}


/*======================================================================*
 *	Fin de partie							*
 *======================================================================*/

#define WIN_X		160
#define WIN_W		320
#define WIN_Y		180
#define WIN_H		120


void win_Init()
{
	mc_Reveille();
	mc_ZoneSlot(0, 16, WIN_Y + 12, WIN_X + 8, WIN_W - 16);
}


void win_Process()
{
	gMenu_InitFirstSel = false;

	mc_Panneau(WIN_X, WIN_Y, WIN_W, WIN_H);
	mc_Titre(WIN_X, WIN_W, WIN_Y + WIN_H - 34,
		game_isover ? (char *)"YOU LOSE" : (char *)"YOU WIN");

	mc_LigneSlot(0, 16, WIN_Y + 12, WIN_X + 8, WIN_W - 16, "BACK");

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);
}


/*======================================================================*
 *	La pause							*
 *======================================================================*/

/*
 *	Quatre icones peintes : RESUME, un engrenage, une porte, une croix.
 *	Elles se posaient a meme le jeu, sans fond, et il fallait connaitre
 *	le jeu pour savoir laquelle quittait la partie et laquelle quittait
 *	le programme.
 */

#define PAUS_X		180
#define PAUS_W		280
#define PAUS_Y		140
#define PAUS_H		200

#define PAUS_POLICE	20
#define PAUS_L0		268
#define PAUS_PAS	34


void paus_Init()
{
	int	i;

	mc_Reveille();

	for(i = 0; i < 4; i++)
		mc_ZoneSlot(i, PAUS_POLICE, PAUS_L0 - i * PAUS_PAS,
			PAUS_X + 8, PAUS_W - 16);
}


void paus_Process()
{
	static const char	*nom[4] =
	{
		"RESUME",
		"OPTIONS",
		"LEAVE GAME",
		"QUIT"
	};

	int	i;

	gMenu_InitFirstSel = false;

	mc_Panneau(PAUS_X, PAUS_Y, PAUS_W, PAUS_H);
	mc_Titre(PAUS_X, PAUS_W, PAUS_Y + PAUS_H - 30, (char *)"PAUSE");

	for(i = 0; i < 4; i++)
		mc_LigneSlot(i, PAUS_POLICE, PAUS_L0 - i * PAUS_PAS,
			PAUS_X + 8, PAUS_W - 16, nom[i]);

	mc_Aide(PAUS_Y - 20, (char *)"ECHAP POUR REPRENDRE");

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);
}


/*======================================================================*
 *	La barre du bas : RETOUR a gauche, JOUER a droite			*
 *======================================================================*/

/*
 *	Les ecrans d'objectifs et de choix de carte gardent leur fond
 *	peint : c'est un tableau, pas un element d'interface. Seuls leurs
 *	deux boutons changent, qui etaient les dernieres plaques de
 *	parchemin du jeu.
 *
 *	Ils sont dans les coins, donc mc_Libelle ne convient pas : il centre
 *	sur l'ECRAN. mc_LigneSlotBoite centre dans la boite.
 */

#define MC_BAR_L	26		// hauteur des deux boutons
#define MC_BAR_P	18
#define MC_BAR_W	150
#define MC_BAR_XG	20		// a gauche
#define MC_BAR_XD	470		// a droite


// La largeur d'un texte dans la belle fonte, en pixels.
//
// Chaque lettre a sa propre avance : c'est une fonte proportionnelle, et
// sans cette mesure on ne peut pas la centrer ailleurs qu'au milieu de
// l'ecran.
static int mc_LargeurTexte(int police, const char *texte)
{
	float		echelle = (float)police / 32.0f;
	const char	*c;
	int		l = 0;

	for(c = texte; *c; c++)
		l += (int)(NiceFont.xdecal[disp_GetCarIndex(*c)] * echelle);

	return l;
}


// Comme mc_LigneSlot, mais centre dans SA boite.
//
// Le centrage de text_Disp ne sert a rien ici : il RABOTE a zero toute
// abscisse negative avant de centrer. Le bouton de gauche demandait un
// decalage negatif, se retrouvait a zero, et son libelle repartait au
// milieu de l'ecran pendant que son bandeau restait dans le coin. On
// mesure donc le texte et on le pose nous memes.
void mc_LigneSlotBoite(int slot, int police, int ligne, int x, int w,
	const char *texte)
{
	int	decal = x + (w - mc_LargeurTexte(police, texte)) / 2;
	float	f = 1.0f - gFadingTime;
	int	r, v, b;

	if(MenuType[slot].Activated)
	{
		mc_Bande(x, w, ligne, police);
		r = 255; v = 200; b = 110;
	}
	else
	{
		r = 165; v = 150; b = 140;
	}

	text_Disp(police, (char *)texte, decal + 2, ligne - 2, 0, 0, 0, false);
	text_Disp(police, (char *)texte, decal, ligne,
		(int)(r * f), (int)(v * f), (int)(b * f), false);
}


void mc_BarreInit(int slot_g, int slot_d)
{
	mc_Reveille();
	mc_ZoneSlot(slot_g, MC_BAR_P, MC_BAR_L, MC_BAR_XG, MC_BAR_W);
	mc_ZoneSlot(slot_d, MC_BAR_P, MC_BAR_L, MC_BAR_XD, MC_BAR_W);
}


void mc_BarreDraw(int slot_g, int slot_d, const char *droite)
{
	mc_LigneSlotBoite(slot_g, MC_BAR_P, MC_BAR_L, MC_BAR_XG, MC_BAR_W,
		"BACK");
	mc_LigneSlotBoite(slot_d, MC_BAR_P, MC_BAR_L, MC_BAR_XD, MC_BAR_W,
		droite);
}


/*======================================================================*
 *	Le chargement							*
 *======================================================================*/

/*
 *	Charger une carte fige tout, et l'ecran ne dit rien.
 *
 *	Ce n'est pas un defaut d'affichage : le chargement se fait bel et
 *	bien en une seule image. Lire la carte, batir les modeles, cubiser
 *	le monde, relire les blocs poses par le joueur, calculer la lueur
 *	de la lave et mailler trois cents morceaux de terrain se suivent
 *	sans que rien ne soit envoye a l'ecran entre temps. La derniere
 *	image affichee reste donc plantee la, plusieurs secondes, et l'on
 *	ne sait pas si le jeu travaille ou s'il est mort.
 *
 *	chg_Etape rend la main a l'ecran entre deux etapes. Ce n'est pas
 *	une barre qui avance toute seule au dessus d'un calcul : chaque
 *	appel est pose APRES un travail reellement termine, et son nom dit
 *	lequel. Une barre qui ment est pire que pas de barre.
 */

#define CHG_X		120
#define CHG_W		400
#define CHG_Y		150
#define CHG_H		92

static hBool	chg_actif = false;
static float	chg_part = 0.0f;


void chg_Ouvre()
{
	chg_actif = true;
	chg_part = 0.0f;
}


void chg_Ferme()
{
	chg_actif = false;
}


void chg_Etape(float part, const char *quoi)
{
	if(chg_actif == false)
		return;

	// La barre ne recule jamais. Les etapes ne se suivent pas toujours
	// dans l'ordre ou on les a ecrites : la cubisation est declenchee
	// par le dessin, donc apres des etapes plus tardives sur d'autres
	// cartes.
	if(part > chg_part)
		chg_part = part;

	if(chg_part > 1.0f)
		chg_part = 1.0f;

	gl_ClearScreen();

	// Le meme fond que l'ecran d'objectifs : on ne change pas de decor
	// entre le moment ou l'on clique sur JOUER et la partie.
	menu_DispLoadMapSplash();

	mc_Panneau(CHG_X, CHG_Y, CHG_W, CHG_H);
	mc_Titre(CHG_X, CHG_W, CHG_Y + CHG_H - 30, (char *)"LOADING");

	// Le fut de la barre, puis ce qui est fait.
	disp_DrawRect(CHG_X + 24, CHG_Y + 24, CHG_W - 48, 10,
		0.20f, 0.16f, 0.14f, 0.9f);

	disp_DrawRect(CHG_X + 24, CHG_Y + 24,
		(int)((float)(CHG_W - 48) * chg_part), 10,
		0.95f, 0.45f, 0.10f, 1.0f);

	if(quoi && *quoi)
		mc_TexteCentre(13, CHG_Y + 44, 200, 190, 180, quoi);

	gl_SwapBuffer();
}
