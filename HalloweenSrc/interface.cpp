
#include "alloween.cpp"





int int_GetButonId(int *anim_time, int modulo, float speed)
{
	int			anim;

	if(*anim_time == -1)
	{
		*anim_time = disp_GetClock();
		return 0;
	}
	anim = (int)((disp_GetClock() - *anim_time) * tflame.value);
	anim %= modulo;
	return anim;
}

void int_DrawTitle()
{
	int			id;
	static int	anim_time = -1;

	if(gMenu_InitFirstSel)
		return;

	// La signature, en bas de l'ecran de presentation.
	if(ProgramState == PS_PRES && txid_COPYRIGHT > 0)
		disp_DrawSprite_2(txid_COPYRIGHT,180,8,440,55,true);

	// Sur la map centrale, le titre est detoure et se pose en
	// transparence sur le monde. L'ancien titre anime etait peint sur
	// fond noir : il aurait masque la scene d'un grand rectangle.
	if(game_MenuSurMap())
	{
		if(txid_TITREMAP > 0)
			disp_DrawSprite_2(txid_TITREMAP,60,336,680,340,true);
		return;
	}

	id = int_GetButonId(&anim_time,30/*25*/,0);

	disp_DrawSprite_2(txid_NEWTITLE[id],48,460,728,128,false);

	if(	ProgramState != PS_GREETINGS	&&
		ProgramState != PS_ORDER		&&
		ProgramState != PS_STARTMAP)
	{
		disp_DrawSprite_2(txid_TNN[0],48,396,512,64,true);
		disp_DrawSprite_2(txid_TNN[1],560,396,512,64,true);
	}
}

void int_DrawBackground()
{
	if(gMenu_InitFirstSel)
		return;

	// Le fond d'ecran de la presentation n'a plus lieu d'etre quand le
	// menu est pose sur la map : c'est le monde qui sert de decor.
	if(game_MenuSurMap())
		return;

	/*
	if(ProgramState == PS_SELECTMAP)
	{
		Color_t	col = {1, 0.392f, 0, 1};
		gl_SetClearColor(col);

	//	disp_DrawSprite(txid_CONSOLE,0,0,640,480,false);
		return;
	}
	else
	{
		Color_t	col = {0, 0, 0, 1};
		gl_SetClearColor(col);
	}
	*/	

	if(ProgramState != PS_GREETINGS && ProgramState != PS_SELECTMAP)
		disp_DrawSprite_2(txid_BG1,0,-100,128,512,false);
	
	if(ProgramState == PS_PRES)
		disp_DrawSprite_2(txid_BG2,128,-100,512,512,false);
	else
		disp_DrawSprite_2(txid_BG2_G,128,-100,512,512,false);

	if(ProgramState == PS_SETSLOTGAME)
	{
		disp_DrawSprite_2(txid_SELECTGAMESLOT,312,374,512,32,true);
	}
}


