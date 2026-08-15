/************************************************************************
 *	Halloween - choix du mode de jeu				*
 *									*
 *	Solo, multijoueur, edition. Trois portes la ou il n'y en avait	*
 *	qu'une.								*
 *									*
 *	Pourquoi un ecran plutot qu'une commande console			*
 *									*
 *	Ouvrir une partie en reseau depuis la console revenait a armer	*
 *	gIsMultiplayer et gIsServer au milieu de n'importe quel etat du	*
 *	jeu : le moteur entrait alors dans une machine a etats		*
 *	multijoueur restee inachevee, et s'arretait a l'image suivante.	*
 *	Un etat de programme a lui, traverse dans l'ordre, retire le	*
 *	probleme au lieu de le contourner.				*
 *									*
 *	Pourquoi du texte et pas des images				*
 *									*
 *	Le menu d'origine est fait de textures : une par bouton, dans	*
 *	deux etats. Ajouter trois entrees demanderait six images, et	*
 *	les traduire autant. Le texte se lit tout de suite, se traduit	*
 *	en une ligne, et se navigue au clavier comme a la manette.	*
 ************************************************************************/

#include "alloween.cpp"
#include "net_udp.h"
#include "net_rdv.h"


static int	mode_choix = 0;

#define MODE_NB		6

#define MODE_SOLO	0
#define MODE_NOM	1
#define MODE_HEBERGE	2
#define MODE_REJOINT	3
#define MODE_EDIT	4
#define MODE_RETOUR	5


static const char	*mode_titre[MODE_NB] =
{
	"PARTIE SOLO",
	"NOM DU JOUEUR",
	"HEBERGER UNE PARTIE",
	"REJOINDRE UNE PARTIE",
	"MODE EDITION",
	"RETOUR"
};

static const char	*mode_note[MODE_NB] =
{
	"Le manoir, ses creatures et les neuf lettres a rassembler",
	"Ce que les autres liront au dessus de votre creature",
	"Donne un code a partager, jusqu'a 4 joueurs",
	"Entree sans code pour prendre une place ou il en reste",
	"Poser et retirer des blocs, construire ses propres decors",
	""
};


// Saisie du code, quand on rejoint.
static hBool	mode_saisie = false;
static hBool	mode_saisie_nom = false;
static char	mode_nom[NET_NOM_MAX] = { 0 };


// Frappe d'un nom : lettres et chiffres, plus l'espace.
//
// L'alphabet des codes ne conviendrait pas : il ecarte O, I, 0 et 1 pour
// qu'un code se dicte sans confusion, ce qui n'a aucun sens dans un
// prenom.
static void mode_FrappeNom()
{
	int	n = (int)strlen(mode_nom);
	int	i;

	if(IN_IsPressed(SDL_SCANCODE_BACKSPACE) && n > 0)
	{
		mode_nom[n - 1] = 0;
		mc_Repose(150.0f);
		return;
	}

	if(n >= NET_NOM_MAX - 1)
		return;

	// Pas d'espace dans un nom, et ce n'est pas un caprice : le fichier
	// de reglages separe ses champs par des espaces, et un nom en deux
	// mots ne se relisait donc qu'a moitie au lancement suivant.

	for(i = 0; i < 26; i++)
	if(IN_IsPressed((unsigned short)(SDL_SCANCODE_A + i)))
	{
		mode_nom[n] = (char)('A' + i);
		mode_nom[n + 1] = 0;
		mc_Repose(150.0f);
		return;
	}

	for(i = 0; i < 9; i++)
	if(IN_IsPressed((unsigned short)(SDL_SCANCODE_1 + i)))
	{
		mode_nom[n] = (char)('1' + i);
		mode_nom[n + 1] = 0;
		mc_Repose(150.0f);
		return;
	}
}


// Le nom vaut pour les DEUX roles : on ne sait pas encore si l'on
// hebergera ou si l'on rejoindra, et se rebaptiser en cours de route
// n'aurait aucun sens.
static void mode_PoseNom()
{
	char	chemin[400];

	if(mode_nom[0] == 0)
		return;

	strncpy(net_clname.string, mode_nom, sizeof(net_clname.string) - 1);
	strncpy(net_svname.string, mode_nom, sizeof(net_svname.string) - 1);

	// Ecrit TOUT DE SUITE, pas a la fermeture du jeu.
	//
	// Les reglages n'etaient enregistres que par sys_end : un jeu ferme
	// autrement qu'en passant par le menu perdait le nom qu'on venait de
	// choisir, sans rien dire.
	sprintf(chemin, "%s%s", SYSDIR, CONFIG);
	cons_SaveConfig(chemin);
}
static char	mode_code[RDV_CODE_LEN + 2] = { 0 };


// Lit une frappe dans l'alphabet des codes. Le meme que celui du
// serveur : ni O ni 0, ni I ni 1, pour qu'un code se dicte sans
// confusion.
static void mode_Frappe()
{
	static const char	*alpha = RDV_ALPHABET;
	int			n = (int)strlen(mode_code);
	int			i;

	if(IN_IsPressed(SDL_SCANCODE_BACKSPACE) && n > 0)
	{
		mode_code[n - 1] = 0;
		mc_Repose(160.0f);
		return;
	}

	if(n >= RDV_CODE_LEN)
		return;

	for(i = 0; alpha[i]; i++)
	{
		int	code;

		if(alpha[i] >= 'A' && alpha[i] <= 'Z')
			code = SDL_SCANCODE_A + (alpha[i] - 'A');
		else
			code = SDL_SCANCODE_1 + (alpha[i] - '1');

		if(IN_IsPressed((unsigned short)code))
		{
			mode_code[n] = alpha[i];
			mode_code[n + 1] = 0;
			mc_Repose(160.0f);
			ds_PlaySound(MC_SON_SURVOL);
			return;
		}
	}
}


void mode_Init()
{
	mode_choix = 0;
	mc_Reveille();
	mode_saisie = false;
	mode_saisie_nom = false;
	mode_code[0] = 0;
}


static void mode_Lance(int quoi)
{
	ds_PlaySound((quoi == MODE_RETOUR) ? MC_SON_RETOUR : MC_SON_VALIDE);

	switch(quoi)
	{
		case MODE_SOLO:
		// Exactement ce que faisait Â« START GAME Â» : le choix de
		// l'emplacement de sauvegarde, puis la partie.
		editmode.value = 0.0f;
		menu_InitConfig_SETSLOTGAME();
		ProgramState = PS_SETSLOTGAME;
		break;

		case MODE_NOM:
		if(mode_saisie_nom == false)
		{
			mode_saisie_nom = true;
			strncpy(mode_nom, net_clname.string, NET_NOM_MAX - 1);
			mode_nom[NET_NOM_MAX - 1] = 0;
			break;
		}

		mode_saisie_nom = false;
		mode_PoseNom();
		break;

		case MODE_HEBERGE:
		// On ouvre, on annonce, et l'on entre AUSSITOT dans le manoir.
		// Le code apparait dans la partie, en haut de l'ecran : rester
		// devant un menu a l'attendre n'apporte rien, et les invites
		// arrivent en cours de route.
		editmode.value = 0.0f;
		net_udp_HotePublic();
		(void)net_EntreEnPartie();
		break;

		case MODE_REJOINT:
		// Deuxieme validation : la premiere ouvre la saisie du code,
		// la seconde envoie la demande.
		if(mode_saisie == false)
		{
			mode_saisie = true;
			mode_code[0] = 0;
			break;
		}

		// Code complet : cette partie la. Code vide : n'importe
		// laquelle ou il reste de la place. Un code entame a moitie
		// n'est ni l'un ni l'autre, on attend la suite.
		if(mode_code[0] && strlen(mode_code) < RDV_CODE_LEN)
			break;

		editmode.value = 0.0f;
		mode_saisie = false;
		net_udp_RejointCode(mode_code);
		break;

		case MODE_EDIT:
		editmode.value = 1.0f;
		menu_InitConfig_SETSLOTGAME();
		ProgramState = PS_SETSLOTGAME;
		break;

		case MODE_RETOUR:
		net_udp_Ferme();
		menu_InitPresentation();
		ProgramState = PS_PRES;
		break;
	}
}


/*
 *	Cet ecran passe par le kit des menus (mc_*, dans menu_pres.cpp) :
 *	meme panneau, meme filet, meme bandeau de selection, meme fonte que
 *	le menu principal, les options et l'aide.
 *
 *	Avant, il ecrivait sa liste en texte brut de console, au milieu de
 *	l'ecran, sans fond. Ce n'etait pas seulement moins joli : pose sur
 *	le manoir, un texte blanc sans voile derriere lui devient illisible
 *	des que le ciel passe au clair.
 *
 *	Tout est place en PIXELS et non en numeros de ligne. Les lignes du
 *	moteur de texte comptent en hauteur de police : la ligne 8 en corps
 *	17 et la ligne 8 en corps 14 ne tombent pas au meme endroit, ce qui
 *	a deja fait se chevaucher cette liste deux fois.
 */
#define MODE_POLICE	20
#define MODE_PAS	32
#define MODE_LIGNE0	292

#define MODE_X		100
#define MODE_Y		110
#define MODE_W		440
#define MODE_H		250

#define MODE_BANDE_X	108
#define MODE_BANDE_W	424

#define MODE_L_NOTE	90		// sous le panneau
#define MODE_L_ETAT	68		// saisie, ou etat du reseau


void mode_Process()
{
	int	i;
	int	l;
	hBool	saisie = (mode_saisie || mode_saisie_nom);

	// --- fond, panneau, titre ---

	game_FondMenu();

	mc_Panneau(MODE_X, MODE_Y, MODE_W, MODE_H);
	mc_Titre(MODE_X, MODE_W, 328, (char *)"CHOISIR UN MODE");

	// --- la liste ---

	mc_Bande(MODE_BANDE_X, MODE_BANDE_W,
		MODE_LIGNE0 - mode_choix * MODE_PAS, MODE_POLICE);

	for(i = 0; i < MODE_NB; i++)
	{
		char	titre[96];

		// L'entree du nom porte le nom courant : sans lui, il faut
		// ouvrir la saisie pour savoir comment on s'appelle.
		if(i == MODE_NOM)
			snprintf(titre, sizeof(titre), "%s - %s", mode_titre[i],
				net_clname.string);
		else
			snprintf(titre, sizeof(titre), "%s", mode_titre[i]);

		mc_Libelle(MODE_POLICE, MODE_LIGNE0 - i * MODE_PAS,
			i == mode_choix, titre);
	}

	// La note du choix courant, SOUS le panneau. Imprimee juste sous son
	// titre, elle chevauchait l'entree suivante.
	if(mode_note[mode_choix][0])
		mc_TexteCentre(13, MODE_L_NOTE, 150, 140, 132,
			mode_note[mode_choix]);

	// --- saisies ---

	l = MODE_L_ETAT;

	if(mode_saisie_nom)
	{
		char	tampon[64];

		snprintf(tampon, sizeof(tampon), "NOM : %s_", mode_nom);
		mc_TexteCentre(14, l, 255, 200, 110, tampon);
		l -= 18;
		mc_TexteCentre(13, l, 150, 140, 132,
			"lettres et chiffres, puis Entree");
		l -= 18;
	}

	if(mode_saisie)
	{
		char	tampon[64];

		snprintf(tampon, sizeof(tampon), "CODE : %s_", mode_code);
		mc_TexteCentre(14, l, 255, 200, 110, tampon);
		l -= 18;
		mc_TexteCentre(13, l, 150, 140, 132,
			"les 6 caracteres puis Entree,");
		l -= 16;
		mc_TexteCentre(13, l, 150, 140, 132,
			"ou Entree seule pour une partie au hasard");
		l -= 18;
	}

	// --- des qu'on a une place, on quitte le menu pour le monde ---

	// C'est ICI que la sortie doit se decider, et pas ailleurs.
	//
	// Elle etait confiee au pompage reseau, appele depuis la boucle
	// d'images : il entrait bien en jeu, mais l'ecran de choix du mode
	// continuait sa propre logique et se reposait par dessus. L'invite
	// se voyait donc « 2 joueurs sur 4 » sans jamais quitter le menu.
	//
	// L'ecran qui doit disparaitre est le mieux place pour disparaitre.
	if(net_udp_Actif() && net_udp_MonSlot() >= 0)
	{
		if(net_EntreEnPartie())
			return;
	}

	// --- l'etat du reseau, quand il y en a un ---

	if(net_udp_Actif())
	{
		const char	*code = net_udp_Code();
		const char	*mot = net_udp_Message();

		// D'abord ce qui se passe, ensuite ce qu'il faut en faire.
		//
		// L'ecran ne montrait qu'un compteur de joueurs : un code
		// refuse, un serveur injoignable ou une partie complete se
		// traduisaient tous par la meme immobilite. Le joueur ne
		// pouvait pas savoir s'il devait attendre, retaper ou renoncer.
		if(mot && *mot)
		{
			mc_TexteCentre(14, l, 255, 200, 110, mot);
			l -= 20;
		}

		if(code && *code)
		{
			char	tampon[128];
			char	espace[32];
			int	k, n = 0;

			for(k = 0; code[k] && n < (int)sizeof(espace) - 3; k++)
			{
				espace[n++] = code[k];
				if(code[k + 1])
					espace[n++] = ' ';
			}
			espace[n] = 0;

			snprintf(tampon, sizeof(tampon), "[  %s  ]", espace);
			mc_TexteCentre(16, l, 255, 200, 110, tampon);
			l -= 22;
		}

		{
			char	tampon[64];

			snprintf(tampon, sizeof(tampon), "%d joueur(s) sur %d",
				net_udp_NbJoueurs(), NET_MAX_JOUEURS);
			mc_TexteCentre(13, l, 150, 140, 132, tampon);
		}
	}
	else if(saisie == false)
		mc_Aide(l, (char *)"FLECHES OU SOURIS - ENTREE POUR VALIDER");

	// --- navigation ---

	disp_DrawSprite(txid_CURSOR, (int)cursor_x - 16, (int)cursor_y - 16,
		32, 32, true);

	mc_SourisChoisit(&mode_choix, MODE_NB, MODE_LIGNE0, MODE_PAS,
		MODE_POLICE, MODE_BANDE_X, MODE_BANDE_W);

	// Pendant une saisie, les lettres vont au texte et non au menu. Le
	// repos se lit AVANT mc_Navigue, qui le decompte.
	if(mc_EnRepos() == false)
	{
		if(mode_saisie)
			mode_Frappe();
		else if(mode_saisie_nom)
			mode_FrappeNom();
	}

	if(mc_Navigue(&mode_choix, MODE_NB, saisie))
	{
		mode_Lance(mode_choix);
		return;
	}

	if(IN_IsPressed(SDL_SCANCODE_ESCAPE))
	{
		mc_Repose(400.0f);

		if(mode_saisie)
			mode_saisie = false;
		else if(mode_saisie_nom)
			mode_saisie_nom = false;
		else
			mode_Lance(MODE_RETOUR);
		return;
	}
}


// Clic gauche, depuis la gestion des entrees.
void mode_Clic()
{
	int	sous = mc_Survol(MODE_NB, MODE_LIGNE0, MODE_PAS, MODE_POLICE,
			MODE_BANDE_X, MODE_BANDE_W);

	if(sous < 0)
		return;

	mode_choix = sous;
	mode_Lance(sous);
}
