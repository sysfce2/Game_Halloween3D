
#ifndef GAME___
#define GAME___

#include "alloween.h"

#define	MULTI_TIMELIMIT		600

//struct
//{
//	char	name[FILENAME_MAX];
//	int		format;
//	int		txid;
//	int		txid_sel;
//	int		txid_grey;
//
//} maps [MAX_MAPFILE];


enum
{
	PS_DEBUG,
	PS_LOADING,
	PS_INTRO,
	PS_LOGO,
	PS_INTROMAP,
	PS_LAUNCHMAPINTRO,
	PS_OUTRO,
	PS_CREDIT,
	PS_PRES,
	PS_SELECTMAP,
	PS_STARTMAP,
	PS_HELP,
	PS_ORDER,
	PS_CONFIG,
	PS_CONFIG_INPUT,
	PS_CONFIG_VIDEO,
	PS_CONFIG_SOUND,
	PS_CONFIG_GAMEOPTION,
	PS_GAME,
	PS_CONNECTING,
	PS_LOADENT,
	PS_LOADCLIENT,
	PS_BEGINGAME,
	PS_YESNO,
	PS_SETSLOTGAME,
	PS_DIE,
	PS_WIN,
	PS_PAUSEDGAME,
	PS_GAMEOVER,
	PS_GREETINGS,
	PS_SHOWSHINFO,
	PS_ENDSCORE,
	PS_QUIT,

	// Demarrage direct sur la map centrale, sans presentation.
	PS_BOOTMAP,

	// Choix du mode : solo, multijoueur, edition.
	PS_MODEJEU,

	// Galerie des creatures, mode developpeur.
	PS_CREATURES,

	// Galerie des armes, mode developpeur.
	PS_ARMES
};

//int		ProgramState;
//int		saved_ProgramState;

// Le menu est-il pose sur la map centrale, en transparence ?
hBool	game_MenuSurMap();
void	game_FondMenu();

// Ecran de choix du mode. Voir menu_mode.cpp.
void	mode_Init();
void	mode_Process();
void	mode_Clic();

/*
 *	Les sons des menus.
 *
 *	Trois gestes, trois sons, les memes partout. Les numeros sont ceux
 *	de la table de ds_LoadSounds : les nommer evite de relire cette
 *	table a chaque fois qu'on se demande ce que joue un menu.
 */
#define MC_SON_SURVOL	12	// bombbounce.wav : on change d'entree
#define MC_SON_VALIDE	8	// hit.wav        : on valide
#define MC_SON_RETOUR	6	// change.wav     : on revient en arriere

/*
 *	Les menus dessines en code. Voir menu_pres.cpp.
 *
 *	Le kit (mc_*) porte le style commun : panneau, filets, bandeau de
 *	selection, libelles ombres, survol a la souris, navigation. Tout
 *	ecran de menu passe par lui — c'est ce qui les fait se ressembler.
 */
void	mc_Panneau(int x, int y, int w, int h);
void	mc_Bande(int x, int w, int ligne, int police);
void	mc_Libelle(int police, int ligne, hBool choisi, const char *texte);
void	mc_Titre(int x, int w, int ligne, const char *texte);
void	mc_Aide(int ligne, const char *texte);
void	mc_Texte(int police, int x, int ligne, int r, int v, int b,
		const char *texte);
int	mc_Survol(int nb, int ligne0, int pas, int police, int x, int w);
void	mc_Reveille();
void	mc_SourisChoisit(int *choix, int nb, int ligne0, int pas, int police,
		int x, int w);
hBool	mc_Navigue(int *choix, int nb, hBool saisie);
void	mc_Repose(float ms);
hBool	mc_EnRepos();
void	mc_TexteCentre(int police, int ligne, int r, int v, int b,
		const char *texte);

// Menu principal.
void	pres_Init();
void	pres_Process();
void	pres_Clic();

// Options.
void	opt_Init();
void	opt_Process();
void	opt_Clic();

// Aide.
void	help_Init();
void	help_Process();
void	help_Clic();

/*
 *	Les quatre reglages. Ils gardent leurs boutons + et -, donc leurs
 *	emplacements ; CFG_BX / CFG_BY posent un bouton a une position
 *	d'ECRAN (640x480, origine en bas) alors qu'un emplacement se compte
 *	en 800x600. Sans elles, chaque bouton demandait une multiplication
 *	par 1,25 faite de tete, et personne ne pouvait plus les deplacer.
 */
#define CFG_BX(gx)	((int)((gx) * 1.25f))
#define CFG_BY(gy)	((int)(((gy) - 3) * 1.25f))

// La geometrie de l'ecran des commandes est partagee : menu_init.cpp y
// pose les zones cliquables, menu_pres.cpp y dessine les lignes.
#define CFG_T_X		80
#define CFG_T_W		480

void	cfg_DrawSON();
void	cfg_DrawJEU();
void	cfg_DrawTOUCHES();
void	cfg_DrawVIDEO();
hBool	cfg_ClicRetour();

/*
 *	Les ecrans a plaques : emplacements de sauvegarde, difficulte,
 *	confirmation, fin de partie. Ils gardent leurs EMPLACEMENTS, parce
 *	que tout leur code de clic raisonne en numeros d'emplacement ; seuls
 *	la geometrie et le dessin changent.
 */
void	mc_ZoneSlot(int slot, int police, int ligne, int x, int w);
void	mc_LigneSlot(int slot, int police, int ligne, int x, int w,
		const char *texte);

void	slot_Init();
void	slot_Process();
void	diff_Init();
void	diff_Process();
void	sur_Init();
void	sur_Process();
void	win_Init();
void	win_Process();
void	paus_Init();
void	paus_Process();

// La barre du bas des ecrans d'objectifs : RETOUR a gauche, JOUER a droite.
void	mc_LigneSlotBoite(int slot, int police, int ligne, int x, int w,
		const char *texte);
// Le prechargeur. chg_Etape rend la main a l'ecran entre deux etapes du
// chargement, qui sans elle se fait en une seule image.
void	chg_Ouvre();
void	chg_Etape(float part, const char *quoi);
void	chg_Ferme();

void	mc_BarreInit(int slot_g, int slot_d);
void	mc_BarreDraw(int slot_g, int slot_d, const char *droite);

int		game_Load2D(char *name);
void	game_Load2D_game_icons();
void	game_Load2Dicons();
void	game_LoadEntities();
void	game_EngineProcess();
void	game_QuitMessage(char *message);
void	game_PlayWeirdSound();
void	game_PlayThunderSound();
void	game_InitYouWin();
void	game_InitYouLose();
hBool	game_Load2Dstuff();
hBool	game_Load3Dstuff();
hBool	game_LoadFileMap();
hBool	game_LoadModels();
void	game_UnloadModels();
hBool	game_Load();
void	game_CameraViewInit();
void	game_Init();
void	game_catchedinit2(char *Text);
void	game_catchedinit(int text_id);
void	game_catchedprocess();
hBool	GameProcess();
void	game_AddHLetter(char letter);
void	game_CheckMapCompleted();
char *	game_GetMusicString(int id);
hBool	game_UseFiole();
void	game_DieProcess();
void	game_WinProcess();
void	game_UpdateSlot_all();
void	game_UpdateSlot(FILE *file, int diff, int a, int b, int c, int d, int e, int f, int g);
void	game_LoadSlot(FILE *file);
void	game_DeleteAllSlots();
int		game_GetSlotDifficulty(FILE *file);
void	game_InitMapGoals();
void	game_DrawTarget();
void	game_LoadMap(int map_id);
void	game_InitStatutBar();
hBool	game_IsMapOpened(int map_id);
void	game_InitCameraShow_letter();
void	game_InitCameraShow(float timing, float posX, float posY, float posZ, float rotX, float rotY, float rotZ);
void	game_StopCameraShow();
hBool	game_IsCameraShow();
void	game_CameraShowProcess();
void	game_LaunchMapIntro();
void	game_LaunchMapMusic();
void	game_LaunchPresMusic();
void	game_LaunchBonusMapMusic();
hBool	game_ReadBit(int value, int idbit);
void	game_SetBit(int *value, int idbit);
void	game_DrawAuthorNames();
void	game_InitGoalCounters();
void	game_GameEnded();



void	DrawGameStatutBar();
void	DrawGreetings();
void	DispText(char *txt, int txid);
void	QuitGame();
void	g_LoadMultiMap();


void	game_GotoMap(int map_id);

#endif // GAME___
