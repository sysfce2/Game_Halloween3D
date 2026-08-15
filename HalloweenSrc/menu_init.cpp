
#include "alloween.cpp"

hBool	gMenu_InitFirstSel;


void menu_InitSlot(int slot, int x1, int y1, int x2, int y2, int x3, int y3, int texid, float alpha)
{
	int		x4;
	int		y4;
	int		offset_y;

	if(slot<0)
		return;
	if(slot>=MAX_SLOT)
		return;

	gMenu_InitFirstSel = true;

	offset_y = y2 - y3;

	x4 = x1;
	y4 = y1 + offset_y;

	gAlphaFont = 0;

	MenuType[slot].alpha = alpha;
	MenuType[slot].TextureID = texid;
	MenuType[slot].Activated=false;
	MenuType[slot].corner_x = x1;
	MenuType[slot].corner_y = y1;
	MenuType[slot].corner_lx = x2;
	MenuType[slot].corner_ly = y2;
	MenuType[slot].menu_w = x3;
	MenuType[slot].menu_h = y3;
	MenuType[slot].menu_x = x4;
	MenuType[slot].menu_y = y4;
}

void menu_InitPaused()
{
	//saved_ProgramState = ProgramState;
	ProgramState = PS_PAUSEDGAME;

	paus_Init();
}

// Le menu principal n'a plus de plaques : il est dessine en code, dans
// menu_pres.cpp. Il ne reste ici que le nom, appele depuis une dizaine
// d'endroits qui reviennent au menu.
void menu_InitPresentation()
{
	pres_Init();
}

// La liste des options aussi.
void menu_InitConfig()
{
	opt_Init();
}

/*
 *	La colonne de plaques a flammes en -4000, -4000
 *
 *	Les cinq derniers emplacements de plusieurs ecrans ne sont pas des
 *	commandes : c'est le menu principal redessine en gris derriere
 *	l'ecran courant, pour decor. Ce sont les memes plaques que le menu
 *	principal, qui n'en veut plus ; elles n'ont donc plus lieu d'etre
 *	ici non plus.
 *
 *	Elles sont envoyees hors champ plutot que supprimees. Les numeros
 *	d'emplacement sont ecrits en dur dans les gestionnaires de clic, et
 *	retirer des lignes ici decalerait une numerotation dont ce fichier
 *	n'est pas le seul juge. Le -4000 est d'ailleurs la solution deja
 *	retenue autrefois pour le bouton ORDER.
 */

/*
 *	Les boutons + et - des quatre reglages
 *
 *	Un emplacement vit en 800x600 ; l'ecran, lui, se dessine en
 *	640x480. Poser un bouton demandait donc de multiplier sa position
 *	par 1,25 de tete : d'ou les 605, 645, 385 et 425 qu'on trouvait ici
 *	sans savoir d'ou ils sortaient, et qu'on ne pouvait plus bouger
 *	sans tout refaire.
 *
 *	CFG_BX et CFG_BY (game.h) font cette conversion. Les nombres ci
 *	dessous sont donc les MEMES que ceux des libelles qu'ils
 *	accompagnent, dans menu_pres.cpp : deplacer une ligne, c'est
 *	changer le meme nombre aux deux endroits.
 *
 *	Le bouton BACK de parchemin est parti avec les plaques : le RETOUR
 *	est dessine en code, au bas du panneau.
 */

void menu_InitConfig_SOUND()
{
	menu_InitSlot(0,CFG_BX(420),CFG_BY(296),20,20,20,20,txid_BUTTON_M,0);
	menu_InitSlot(1,CFG_BX(452),CFG_BY(296),20,20,20,20,txid_BUTTON_P,0);
	menu_InitSlot(2,CFG_BX(420),CFG_BY(264),20,20,20,20,txid_BUTTON_M,0);
	menu_InitSlot(3,CFG_BX(452),CFG_BY(264),20,20,20,20,txid_BUTTON_P,0);

	menu_InitSlot(4,-4000,-4000,120,60,120,60,txid_BUTTONBACK,0);
}

void menu_InitConfig_INPUT()
{
	int	i;

	menu_InitSlot(0,CFG_BX(452),CFG_BY(306),20,20,20,20,txid_BUTTON,0);
	menu_InitSlot(1,CFG_BX(420),CFG_BY(284),20,20,20,20,txid_BUTTON_M,0);
	menu_InitSlot(2,CFG_BX(452),CFG_BY(284),20,20,20,20,txid_BUTTON_P,0);

	menu_InitSlot(3,-4000,-4000,120,60,120,60,txid_BUTTONBACK,0);

	// Les treize touches, en deux colonnes. Meme decoupe que
	// cfg_DrawTOUCHES : sept a gauche, six a droite.
	//
	// En une seule colonne, l'interligne tombait sous la hauteur du
	// bouton : les zones cliquables se chevauchaient, et l'on
	// reaffectait la touche du dessus en visant celle du dessous.
	for(i = 0; i < 13; i++)
	{
		int	col = (i < 7) ? 0 : 1;
		int	rang = (i < 7) ? i : (i - 7);
		int	x = (col == 0) ? 275 : 495;
		int	y = 250 - rang * 22;

		menu_InitSlot(4 + i, CFG_BX(x), CFG_BY(y),
			20, 20, 20, 20, txid_BUTTON, 0);
	}
}

void menu_InitConfig_VIDEO()
{
	new_fullscreen = (int)fullscreen.value;
	new_videomode = (int)videomode.value;
	new_colordepth = (int)colordepth.value;

	menu_InitSlot(0,CFG_BX(452),CFG_BY(296),20,20,20,20,txid_BUTTON,0);
	menu_InitSlot(1,CFG_BX(420),CFG_BY(264),20,20,20,20,txid_BUTTON_M,0);
	menu_InitSlot(2,CFG_BX(452),CFG_BY(264),20,20,20,20,txid_BUTTON_P,0);
	menu_InitSlot(3,CFG_BX(452),CFG_BY(232),20,20,20,20,txid_BUTTON,0);
	menu_InitSlot(4,CFG_BX(452),CFG_BY(200),20,20,20,20,txid_BUTTON,0);
	menu_InitSlot(5,CFG_BX(420),CFG_BY(168),20,20,20,20,txid_BUTTON_M,0);
	menu_InitSlot(6,CFG_BX(452),CFG_BY(168),20,20,20,20,txid_BUTTON_P,0);
	menu_InitSlot(7,CFG_BX(420),CFG_BY(136),20,20,20,20,txid_BUTTON_M,0);
	menu_InitSlot(8,CFG_BX(452),CFG_BY(136),20,20,20,20,txid_BUTTON_P,0);

	// APPLY est dessine en code, comme le RETOUR : ligne pleine largeur.
	// Il ne reste ici que sa zone cliquable.
	menu_InitSlot(15,CFG_BX(128),CFG_BY(104),CFG_BX(384),27,CFG_BX(384),27,txid_BUTTON,0);

	menu_InitSlot(9,-4000,-4000,120,60,120,60,txid_BUTTONBACK,0);
}

void menu_InitConfig_GAMEOPTION()
{
	menu_InitSlot(0,CFG_BX(452),CFG_BY(296),20,20,20,20,txid_BUTTON,0);
	menu_InitSlot(1,CFG_BX(452),CFG_BY(264),20,20,20,20,txid_BUTTON,0);
	menu_InitSlot(2,CFG_BX(452),CFG_BY(232),20,20,20,20,txid_BUTTON,0);

	menu_InitSlot(3,-4000,-4000,120,60,120,60,txid_BUTTONBACK,0);
}

void menu_InitSelectMAP()
{
	menu_InitSlot(0,10,4,120,60,120,60,txid_BUTTONBACK,0);
	menu_InitSlot(1,670,4,120,60,120,60,txid_BUTTONGO,0);
}

void menu_InitYouWin()
{
	win_Init();
}

void menu_InitStartMAP()
{
	menu_InitSlot(0,10,4,120,60,120,60,txid_BUTTONBACK,0);
	menu_InitSlot(1,670,4,120,60,120,60,txid_BUTTONGO,0);
}

// L'aide aussi est dessinee en code.
void menu_InitHELP()
{
	help_Init();
}

void menu_InitORDER()
{
	menu_InitSlot(0,0,4,120,60,120,60,txid_BUTTONBACK,0);

	menu_InitSlot(1,-4000,-4000,256,128,140,60,txid_STARTGAME_G,1);
	menu_InitSlot(2,-4000,-4000,256,128,140,60,txid_HELPORDER_G,1);
	menu_InitSlot(3,-4000,-4000,256,128,140,60,txid_OPTION_G,1);
	menu_InitSlot(4,-4000,-4000,256,128,140,50,txid_ORDERGAME,1);
	menu_InitSlot(5,-4000,-4000,256,128,140,50,txid_QUITGAME_G,1);
}

// Difficulte, confirmation et emplacements : voir menu_pres.cpp. Ils
// posent eux memes leurs zones cliquables, a la meme geometrie que les
// lignes qu'ils dessinent.
void menu_InitConfig_BEGINGAME()
{
	diff_Init();
}

void menu_InitConfig_YESNO()
{
	sur_Init();
}

void menu_InitConfig_SETSLOTGAME()
{
	slot_Init();
}
