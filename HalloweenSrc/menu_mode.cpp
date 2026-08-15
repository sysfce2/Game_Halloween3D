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
static float	mode_repos = 0.0f;	// anti-repetition des touches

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
		mode_repos = 150.0f;
		return;
	}

	if(n >= NET_NOM_MAX - 1)
		return;

	if(IN_IsPressed(SDL_SCANCODE_SPACE) && n > 0)
	{
		mode_nom[n] = ' ';
		mode_nom[n + 1] = 0;
		mode_repos = 150.0f;
		return;
	}

	for(i = 0; i < 26; i++)
	if(IN_IsPressed((unsigned short)(SDL_SCANCODE_A + i)))
	{
		mode_nom[n] = (char)('A' + i);
		mode_nom[n + 1] = 0;
		mode_repos = 150.0f;
		return;
	}

	for(i = 0; i < 9; i++)
	if(IN_IsPressed((unsigned short)(SDL_SCANCODE_1 + i)))
	{
		mode_nom[n] = (char)('1' + i);
		mode_nom[n + 1] = 0;
		mode_repos = 150.0f;
		return;
	}
}


// Le nom vaut pour les DEUX roles : on ne sait pas encore si l'on
// hebergera ou si l'on rejoindra, et se rebaptiser en cours de route
// n'aurait aucun sens.
static void mode_PoseNom()
{
	if(mode_nom[0] == 0)
		return;

	strncpy(net_clname.string, mode_nom, sizeof(net_clname.string) - 1);
	strncpy(net_svname.string, mode_nom, sizeof(net_svname.string) - 1);
}
static hBool	mode_valide_tenue = false;	// attend le relachement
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
		mode_repos = 160.0f;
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
			mode_repos = 160.0f;
			ds_PlaySound(1);
			return;
		}
	}
}


void mode_Init()
{
	mode_choix = 0;
	mode_repos = 0.0f;
	mode_saisie = false;
	mode_saisie_nom = false;
	mode_code[0] = 0;
	mode_valide_tenue = false;
}


// Une touche tenue ne doit pas faire defiler la liste d'un bout a
// l'autre : on impose un repos entre deux prises en compte.
static hBool mode_Repos()
{
	if(mode_repos > 0.0f)
	{
		mode_repos -= gFrameTime_msec;
		return true;
	}

	return false;
}


static void mode_Lance(int quoi)
{
	ds_PlaySound(4);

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


// UNE SEULE police pour tout l'ecran, et ce n'est pas un gout.
//
// g_DispCenterString compte les lignes en HAUTEUR DE POLICE : un titre
// en 17 et des entrees en 14 ne parlent pas de la meme ligne 8. Melanger
// les deux a fait se chevaucher cette liste deux fois â€” le defaut se
// voit a l'ecran mais ne se lit pas dans le code, ou tout semble aligne.
//
// Les reperes sont nommes plutot que semes : deplacer le titre d'une
// ligne demandait sinon de retrouver les six autres a la main.
#define MODE_POLICE		14
#define MODE_L_TITRE		4
#define MODE_L_LISTE		8
#define MODE_L_NOTE		1	// sous la liste
#define MODE_L_SAISIE		3	// sous la liste


void mode_Process()
{
	int	i;
	int	ligne;

	// --- fond et titre ---

	game_FondMenu();

	g_DispCenterString(MODE_POLICE, MODE_L_TITRE, (char *)"CHOISIR UN MODE");

	// --- la liste ---

	ligne = MODE_L_LISTE;

	for(i = 0; i < MODE_NB; i++)
	{
		char	tampon[128];

		// Le choix courant est encadre : sans repere, une liste de
		// texte ne dit pas ou l'on se trouve.
		char	titre[96];

		// L'entree du nom porte le nom courant : sans lui, il faut
		// ouvrir la saisie pour savoir comment on s'appelle.
		if(i == MODE_NOM)
			snprintf(titre, sizeof(titre), "%s : %s", mode_titre[i],
				net_clname.string);
		else
			snprintf(titre, sizeof(titre), "%s", mode_titre[i]);

		if(i == mode_choix)
			snprintf(tampon, sizeof(tampon), "> %s <", titre);
		else
			snprintf(tampon, sizeof(tampon), "%s", titre);

		// LA MEME police pour toutes les entrees.
		//
		// g_DispCenterString compte les lignes en hauteur de POLICE :
		// la ligne 10 en police 17 ne tombe pas a la meme hauteur
		// qu'en police 14. Alterner les deux selon la selection
		// faisait donc se chevaucher deux entrees et en ecarter deux
		// autres, sans que rien ne bouge dans le code. La selection se
		// marque par les chevrons, pas par la fonte.
		g_DispCenterString(MODE_POLICE, ligne, (char *)tampon);

		ligne += 2;
	}

	// La note du choix courant, sous la liste : imprimee juste sous son
	// titre elle chevauchait l'entree suivante, les lignes du moteur de
	// texte n'ayant pas la hauteur que je leur supposais.
	if(mode_note[mode_choix][0])
		g_DispCenterString(MODE_POLICE, ligne + MODE_L_NOTE, (char *)mode_note[mode_choix]);

	// La saisie du nom.
	if(mode_saisie_nom)
	{
		char	tampon[64];

		snprintf(tampon, sizeof(tampon), "NOM : %s_", mode_nom);
		g_DispCenterString(MODE_POLICE, ligne + MODE_L_SAISIE, (char *)tampon);
		g_DispCenterString(MODE_POLICE, ligne + MODE_L_SAISIE + 1,
			(char *)"lettres, chiffres et espace, puis Entree");
	}

	// La saisie du code.
	if(mode_saisie)
	{
		char	tampon[64];

		snprintf(tampon, sizeof(tampon), "CODE : %s_", mode_code);
		g_DispCenterString(MODE_POLICE, ligne + MODE_L_SAISIE, (char *)tampon);
		g_DispCenterString(MODE_POLICE, ligne + MODE_L_SAISIE + 1,
			(char *)"les 6 caracteres puis Entree,");
		g_DispCenterString(MODE_POLICE, ligne + MODE_L_SAISIE + 2,
			(char *)"ou Entree seule pour une partie au hasard");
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
		int		l = 22;

		// D'abord ce qui se passe, ensuite ce qu'il faut en faire.
		//
		// L'ecran ne montrait qu'un compteur de joueurs : un code
		// refuse, un serveur injoignable ou une partie complete se
		// traduisaient tous par la meme immobilite. Le joueur ne
		// pouvait pas savoir s'il devait attendre, retaper ou
		// renoncer.
		if(mot && *mot)
			g_DispCenterString(MODE_POLICE, l++, (char *)mot);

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
			g_DispCenterString(MODE_POLICE, l++, (char *)tampon);
		}

		{
			char	tampon[64];

			snprintf(tampon, sizeof(tampon), "%d joueur(s) sur %d",
				net_udp_NbJoueurs(), NET_MAX_JOUEURS);
			g_DispCenterString(MODE_POLICE, l++, (char *)tampon);
		}
	}
	// --- navigation ---

	if(mode_Repos() == false)
	{
		int	avant = mode_choix;

		// Pendant une saisie, les lettres vont au texte et non au menu.
		if(mode_saisie)
			mode_Frappe();
		else if(mode_saisie_nom)
			mode_FrappeNom();

		if(di_IsKeyActivated(gGameIdKeys[0], MouseInput)
			|| IN_IsPressed(SDL_SCANCODE_UP))
			mode_choix--;

		if(di_IsKeyActivated(gGameIdKeys[1], MouseInput)
			|| IN_IsPressed(SDL_SCANCODE_DOWN))
			mode_choix++;

		if(mode_choix < 0)
			mode_choix = MODE_NB - 1;
		if(mode_choix >= MODE_NB)
			mode_choix = 0;

		if(mode_choix != avant)
		{
			ds_PlaySound(1);
			mode_repos = 220.0f;
		}

		// Validation sur le RELACHEMENT, pas sur l'appui.
		//
		// Une touche tenue un peu longtemps rejouait la validation des
		// la fin du repos : on ouvrait une partie, puis une autre, et
		// le menu paraissait sauter. Exiger un relachement rend une
		// pression = une action, quelle qu'en soit la duree.
		{
			hBool	valide = IN_IsPressed(SDL_SCANCODE_RETURN)
					|| IN_IsPressed(SDL_SCANCODE_KP_ENTER)
					|| di_IsKeyActivated(gGameIdKeys[4], MouseInput);

			if(valide)
				mode_valide_tenue = true;
			else if(mode_valide_tenue)
			{
				mode_valide_tenue = false;
				mode_repos = 250.0f;
				mode_Lance(mode_choix);
				return;
			}
		}

		if(IN_IsPressed(SDL_SCANCODE_ESCAPE))
		{
			mode_repos = 400.0f;

			if(mode_saisie)
				mode_saisie = false;
			else if(mode_saisie_nom)
				mode_saisie_nom = false;
			else
				mode_Lance(MODE_RETOUR);
			return;
		}
	}
}
