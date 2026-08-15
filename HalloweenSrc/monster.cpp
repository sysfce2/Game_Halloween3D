
#include "alloween.cpp"
// Le Deplat tire avec son arme au lieu de jeter un pieu.
//
// Trois choses le distinguent d'un jet. Le coup part de la GUEULE de
// l'arme, pas du nombril de la creature. Le projectile est celui du
// joueur — fleche pour l'arbalete, gerbe de plombs pour le tromblon.
// Et le tir VISE : Launch deduit la vitesse du lacet et du tangage de
// la creature, or les monstres ne reglent que leur lacet ; leur tangage
// restant nul, ils tiraient toujours a l'horizontale et manquaient des
// qu'on etait plus haut ou plus bas.
void monster_TireTromblon(pEntity Ent)
{
	pEntity	Cible;
	float	os[3];
	float	sin_y, cos_y, n;
	float	sauve_x, sauve_y;
	vect_t	bout, vers;
	int	arme, munition;
	float	vitesse;

	if(!Ent)
		return;

	arme = o_ArmeDeCreature(Ent);
	munition = (arme == GUN1) ? FLECHE : SPINE;
	vitesse = (arme == GUN1) ? 1.0f : 2.0f;

	if(msk_PositionOs(&gModel_depla, Ent->parent_id, "handR", os))
	{
		// La gueule se trouve a 26 unites devant la main, LE LONG DU
		// BRAS — c'est l'arme qui la porte, pas l'axe du modele. On
		// prend donc la direction coude vers main.
		{
			float	coude[3], d[3], dn;

			if(msk_PositionOs(&gModel_depla, Ent->parent_id, "armR",
				coude))
			{
				d[0] = os[0] - coude[0];
				d[1] = os[1] - coude[1];
				d[2] = os[2] - coude[2];
				dn = (float)sqrt(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
			}
			else
			{
				d[0] = 0.0f; d[1] = 0.0f; d[2] = 1.0f; dn = 1.0f;
			}

			if(dn < 0.001f)
				dn = 1.0f;

			bout.X = (os[0] + d[0] / dn * 26.0f) * Ent->ent_anim.Siz.X;
			bout.Y = (os[1] + d[1] / dn * 26.0f) * Ent->ent_anim.Siz.Y;
			bout.Z = (os[2] + d[2] / dn * 26.0f) * Ent->ent_anim.Siz.Z;
		}

		sin_y = Sin(Ent->ent_anim.Rot.Y);
		cos_y = Cos(Ent->ent_anim.Rot.Y);

		phy_TirOrigine.X = Ent->ent_anim.Pos.X
			+ bout.X * cos_y + bout.Z * sin_y;
		phy_TirOrigine.Y = Ent->ent_anim.Pos.Y + bout.Y;
		phy_TirOrigine.Z = Ent->ent_anim.Pos.Z
			- bout.X * sin_y + bout.Z * cos_y;
		phy_TirOrigineValide = true;
	}
	else
	{
		// Os introuvable : on tire depuis la creature, faute de mieux.
		phy_TirOrigine = Ent->ent_anim.Pos;
		phy_TirOrigineValide = true;
	}

	// On incline la creature vers sa cible le temps du tir, puis on lui
	// rend son assiette : sans quoi elle resterait penchee a l'ecran.
	sauve_x = Ent->ent_anim.Rot.X;
	sauve_y = Ent->ent_anim.Rot.Y;

	Cible = o_FindEntity(PERSO);

	if(Cible)
	{
		vers.X = Cible->ent_anim.Pos.X - phy_TirOrigine.X;
		vers.Y = Cible->ent_anim.Pos.Y - phy_TirOrigine.Y;
		vers.Z = Cible->ent_anim.Pos.Z - phy_TirOrigine.Z;

		n = (float)sqrt(vers.X * vers.X + vers.Y * vers.Y
			+ vers.Z * vers.Z);

		if(n > 0.001f)
		{
			vers.X /= n; vers.Y /= n; vers.Z /= n;

			Ent->ent_anim.Rot.Y = (float)(atan2((double)vers.X,
				(double)vers.Z) * INVPIOVER180);
			Ent->ent_anim.Rot.X = (float)(asin((double)vers.Y)
				* INVPIOVER180);
		}
	}

	Launch(Ent, munition, vitesse);

	Ent->ent_anim.Rot.X = sauve_x;
	Ent->ent_anim.Rot.Y = sauve_y;

	// Le depart du coup. Un tromblon a poudre noire crache etincelles et
	// fumee ; une arbalete, rien.
	if(arme != GUN1)
	{
		fx_Particule(phy_TirOrigine, 34, GLYELLOW);
		fx_Particule(phy_TirOrigine, 18, GLRED);
	}

	// Le son de l'arme, celui du joueur : la detente de l'arbalete ou
	// le coup de tromblon.
	ds_PlaySound3D(arme == GUN1 ? 2 : 29,
		phy_TirOrigine, phy_TirOrigine);
}


// Coupe l'elan d'une creature qui passe a l'arret.
//
// Le moteur cessait de la POUSSER sans couper sa VITESSE : elle
// continuait sur sa lancee en jouant l'animation immobile, et donnait
// l'impression de glisser sur le sol. On l'amortit donc franchement,
// en se calant sur la duree de l'image pour ne pas dependre du nombre
// d'images par seconde.
//
// La composante verticale est laissee intacte : c'est la gravite, et la
// figer ferait leviter les creatures.
void monster_Freine(pEntity Ent)
{
	float	garde;

	if(!Ent)
		return;

	garde = 1.0f - gFrameTime_msec * 0.012f;

	if(garde < 0.0f)
		garde = 0.0f;

	Ent->ent_anim.Pos_Vel.X *= garde;
	Ent->ent_anim.Pos_Vel.Z *= garde;
	Ent->ent_anim.Pos_Acc.X = 0.0f;
	Ent->ent_anim.Pos_Acc.Z = 0.0f;
}



int		gNumberOfMonsters=0;
int		gKilledDeplas=0;
int		gKilledMorbaks=0;
int		gKilledZeubat=0;
int		gKilledSubzerat=0;
int		gKilledZemummy=0;

enum
{
	MONSTER_FORWARD,
	MONSTER_TURNLEFT,
	MONSTER_TURNRIGHT,
	MONSTER_JUMP
};


pEntity monster_Die(pEntity MonsterEnt, Model *model, hBool OkGoreF)
{
	ANIMENTITY	anim;

	if(!MonsterEnt)
		return NULL;

	// HACK
	/*
	if(gIsMultiplayer && gIsServer && gConnectedPlayer > 1)
	{
		if(!gMultiPodium && MonsterEnt->entity_id == DEPLA)
		{
			gCL_score++;
		}
		else if(!gMultiPodium && MonsterEnt->entity_id == MORBAK)
		{
			gSV_score++;
		}
		//net_SendServerScores();
	}

	// HACK
	if(gIsMultiplayer && gIsServer && MonsterEnt->entity_id == MORBAK)
	{
		PlayerResetStartPos(MORBAK);
		MonsterEnt->health = 100;
		MonsterEnt->Monster_Life = 100;
		//MonsterEnt->IsChanged_Animation = true;
		return MonsterEnt;
	}
	*/

	if(gAllGoalCleared)
	{
		gScore++;
		game_clock += 5;
		if(game_clock > 999)
			game_clock = 999;
	}

	monster_UpdateCounter(MonsterEnt);
	fx_Particule(MonsterEnt->ent_anim.Pos,20,GLRED);	//
	msk_ChangeAnim(MonsterEnt, model,MSK_DIE);
	MonsterEnt->Timing = true;
	MonsterEnt->Time_msec = 8000.0f;
/*
	// ajoute des munitions
	o_ClearAnimFields(&anim);
	anim.Pos = MonsterEnt->ent_anim.Pos;
	anim.Pos_Vel.X = 0.01f * (float)randInt(-20,20);
	anim.Pos_Vel.Y = 0.25f;
	anim.Pos_Vel.Z = 0.01f * (float)randInt(-20,20);
	switch(rand()%3)
	{
		case 0:
		o_AddEntityToList(AMO1,-1,anim,true);
		break;

		case 1:
		o_AddEntityToList(AMO2,-1,anim,true);
		break;

		case 2:
		o_AddEntityToList(AMO3,-1,anim,true);
		break;
	}
*/
	// gore frag
	if(OkGoreF)
	if(MonsterEnt->Monster_Life < -10 || randInt(0,2)==0 )
	{
		switch(MonsterEnt->entity_id)
		{
			case DEPLA:
			ds_PlaySound3D(53,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			MonsterEnt->Time_msec = 0;

			o_ClearAnimFields(&anim);
			anim.Pos = MonsterEnt->ent_anim.Pos;
			anim.Pos.Y += 10.0f;
			anim.Pos_Vel.X = 0.01f * (float)randInt(-20,20);
			anim.Pos_Vel.Z = 0.01f * (float)randInt(-20,20);
			anim.Pos_Vel.Y = 0.25f;
			o_AddEntityToList(DEPLAHEAD,-1,anim,false);




			o_ClearAnimFields(&anim);
			anim.Pos = MonsterEnt->ent_anim.Pos;
			anim.Pos.Y += 5.0f;
			anim.Pos_Vel.X = 0.005f * (float)randInt(-20,20);
			anim.Pos_Vel.Z = 0.005f * (float)randInt(-20,20);
			anim.Pos_Vel.Y = 0.20f;
			o_AddEntityToList(DEPLAHEAD,-1,anim,false);

			o_ClearAnimFields(&anim);
			anim.Pos = MonsterEnt->ent_anim.Pos;
			anim.Pos.Y += 7.0f;
			anim.Pos_Vel.X = 0.002f * (float)randInt(-20,20);
			anim.Pos_Vel.Z = 0.002f * (float)randInt(-20,20);
			anim.Pos_Vel.Y = 0.15f;
			o_AddEntityToList(DEPLAHEAD,-1,anim,false);





			o_ClearAnimFields(&anim);
			anim.Pos = MonsterEnt->ent_anim.Pos;
			anim.Siz_Vel.X = 0.08f; //0.04f;
			anim.Siz_Vel.Y = 0.08f; //0.04f;
			anim.Siz_Vel.Z = 0.08f; //0.04f;
			o_AddEntityToList(BLOOD,-1,anim,false);

			break;

			case MORBAK:
			ds_PlaySound3D(53,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			MonsterEnt->Time_msec = 0;

			o_ClearAnimFields(&anim);
			anim.Pos = MonsterEnt->ent_anim.Pos;
			anim.Pos_Vel.X = 0.01f * (float)randInt(-15,15);
			anim.Pos_Vel.Z = 0.01f * (float)randInt(-15,15);
			anim.Pos_Vel.Y = 0.20f;
			o_AddEntityToList(MORBAKBODY,-1,anim,false);

			o_ClearAnimFields(&anim);
			anim.Pos = MonsterEnt->ent_anim.Pos;
			anim.Siz_Vel.X = 0.04f;
			anim.Siz_Vel.Y = 0.04f;
			anim.Siz_Vel.Z = 0.04f;
			o_AddEntityToList(BLOOD,-1,anim,false);

			break;

			case SUBZERAT:
			ds_PlaySound3D(53,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			MonsterEnt->Time_msec = 0;

			o_ClearAnimFields(&anim);
			anim.Pos = MonsterEnt->ent_anim.Pos;
			anim.Siz_Vel.X = 0.03f;
			anim.Siz_Vel.Y = 0.03f;
			anim.Siz_Vel.Z = 0.03f;
			o_AddEntityToList(BLOOD,-1,anim,false);

			break;

			case ZEMUMMY:
			ds_PlaySound3D(53,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			MonsterEnt->Time_msec = 0;

			o_ClearAnimFields(&anim);
			anim.Pos = MonsterEnt->ent_anim.Pos;
			anim.Siz_Vel.X = 0.03f;
			anim.Siz_Vel.Y = 0.03f;
			anim.Siz_Vel.Z = 0.03f;
			o_AddEntityToList(BLOOD,-1,anim,false);

			break;

			case ZEBAT:
			ds_PlaySound3D(53,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
		//	MonsterEnt->Time_msec = 0;

			o_ClearAnimFields(&anim);
			anim.Pos = MonsterEnt->ent_anim.Pos;
			anim.Siz_Vel.X = 0.02f;
			anim.Siz_Vel.Y = 0.02f;
			anim.Siz_Vel.Z = 0.02f;
			o_AddEntityToList(BLOOD,-1,anim,false);

			break;
		}
	}

	return MonsterEnt;
}

void monster_UpdateCounter(pEntity MonsterEnt)
{
	int		value;
//	int		mask;
	int		diff;
	int		Max_DeplaToKill;
	int		Max_MorbakToKill;
	int		Max_ZeBatToKill;
	int		Max_SubZeratToKill;
	int		Max_ZeMummyToKill;
	float	zoom = 3.0f; // 1.6f

	if(gIsMultiplayer)
		return;

	if(gAllGoalCleared)
		return;

	diff = (int)difficulty.value;

	Max_DeplaToKill = MapGoals[1][diff][game_MapID];
	Max_MorbakToKill = MapGoals[2][diff][game_MapID];
	Max_ZeBatToKill = MapGoals[3][diff][game_MapID];
	Max_SubZeratToKill = MapGoals[4][diff][game_MapID];
	Max_ZeMummyToKill = MapGoals[5][diff][game_MapID];

	if(MonsterEnt->entity_id == DEPLA)
	{
		gDeplaHudSize = zoom;
		game_catchedinit(11);
		gKilledDeplas++;
		if(gKilledDeplas == Max_DeplaToKill)
		{
			ds_PlaySound(43);		 
			KillDepla_Time = 2500;
			value = (int)kill_depla.value;
			game_SetBit(&value, game_MapID);
			kill_depla.value = (float)value;
			game_CheckMapCompleted();
		}
		else
			monster_DieSound(MonsterEnt);
	}
	else if(MonsterEnt->entity_id == MORBAK)
	{
		gMorbakHudSize = zoom;
		game_catchedinit(12);
		gKilledMorbaks++;
		if(gKilledMorbaks == Max_MorbakToKill)
		{
			ds_PlaySound(44);
			KillMorbak_Time = 2500;
			value = (int)kill_morbak.value;
			game_SetBit(&value, game_MapID);
			kill_morbak.value = (float)value;
			game_CheckMapCompleted();
		}
		else
			monster_DieSound(MonsterEnt);
	}
	else if(MonsterEnt->entity_id == ZEBAT)
	{
		gZebatHudSize = zoom;
		game_catchedinit(13);
		gKilledZeubat++;
		if(gKilledZeubat == Max_ZeBatToKill)
		{
			ds_PlaySound(50);
			KillZebat_Time = 2500;
			value = (int)kill_zeubat.value;
			game_SetBit(&value, game_MapID);
			kill_zeubat.value = (float)value;
			game_CheckMapCompleted();
		}
		else
			monster_DieSound(MonsterEnt);
	}
	else if(MonsterEnt->entity_id == SUBZERAT)
	{
		gZeratHudSize = zoom;
		game_catchedinit(14);
		gKilledSubzerat++;
		if(gKilledSubzerat == Max_SubZeratToKill)
		{
			ds_PlaySound(38);
			KillSubzerat_Time = 2500;
			value = (int)kill_subzerat.value;
			game_SetBit(&value, game_MapID);
			kill_subzerat.value = (float)value;
			game_CheckMapCompleted();
		}
		else
			monster_DieSound(MonsterEnt);
	}
	else if(MonsterEnt->entity_id == ZEMUMMY)
	{
		gMummyHudSize = zoom;
		game_catchedinit(15);
		gKilledZemummy++;
		if(gKilledZemummy == Max_ZeMummyToKill)
		{
			ds_PlaySound(52);
			KillZemummy_Time = 2500;
			value = (int)kill_zemummy.value;
			game_SetBit(&value, game_MapID);
			kill_zemummy.value = (float)value;
			game_CheckMapCompleted();
		}
		else
			monster_DieSound(MonsterEnt);
	}
}

void monster_DieSound(pEntity MonsterEnt)
{
	switch(MonsterEnt->entity_id)
	{
		case DEPLA:
		switch(randInt(0,5))
		{
			case 4:
			ds_PlaySound3D(49,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			default:
			ds_PlaySound3D(48,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos_Vel);
			break;
		}
		break;

		case MORBAK:
		ds_PlaySound3D(67,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
		break;

		case ZEBAT:
		break;

		case SUBZERAT:
		break;

		case ZEMUMMY:
		ds_PlaySound3D(57,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
		break;
	}
}

void monster_AttackSound(pEntity MonsterEnt)
{
//	return;

	switch(MonsterEnt->entity_id)
	{
		case DEPLA:
		switch(randInt(0,12))
		{
			case 3:
			ds_PlaySound3D(46,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 5:
			ds_PlaySound3D(47,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;

		case MORBAK:
		switch(randInt(0,12))
		{
			case 3:
			ds_PlaySound3D(65,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 5:
			ds_PlaySound3D(66,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;

		case ZEBAT:
		switch(randInt(0,12))
		{
			case 3:
			ds_PlaySound3D(51,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 5:
			ds_PlaySound3D(70,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;

		case SUBZERAT:
		switch(randInt(0,6))
		{
			case 2:
			ds_PlaySound3D(73,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;

		case ZEMUMMY:
		switch(randInt(0,12)) // 128
		{
			case 3:
			ds_PlaySound3D(55,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 5:
			ds_PlaySound3D(56,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;
	}
}

void monster_NormalSound(pEntity MonsterEnt)
{
//	return;

	switch(MonsterEnt->entity_id)
	{
		case DEPLA:
		switch(randInt(0,8))
		{
			case 3:
			ds_PlaySound3D(49,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 4:
			ds_PlaySound3D(63,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 5:
			ds_PlaySound3D(64,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;

		case MORBAK:
		switch(randInt(0,8))
		{
			case 3:
			ds_PlaySound3D(68,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 4:
			ds_PlaySound3D(69,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;

		case ZEBAT:
		switch(randInt(0,8))
		{
			case 3:
			ds_PlaySound3D(71,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 4:
			ds_PlaySound3D(72,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;

		case SUBZERAT:
		switch(randInt(0,8))
		{
			case 3:
			ds_PlaySound3D(74,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 4:
			ds_PlaySound3D(75,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;

		case ZEMUMMY:
		switch(randInt(0,8))
		{
			case 3:
			ds_PlaySound3D(58,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 4:
			ds_PlaySound3D(59,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;

			case 5:
			ds_PlaySound3D(60,MonsterEnt->ent_anim.Pos,MonsterEnt->ent_anim.Pos);
			break;
		}
		break;
	}
}

pEntity MonsterDamage(pEntity MonsterEnt, Model *model)
{
	pEntity	pTemp;
	pEntity	pCurr;
	int		diff;

	if(!MonsterEnt)
		return NULL;

	diff = (int)difficulty.value;


	for(pCurr=gEntitiesList ; pCurr ; )
	{
		pTemp = pCurr;
		pCurr = pCurr->Next;

		if(pTemp->entity_id == FLECHE && pTemp->parent_id == PERSO && !pTemp->Timing )
		if(CollideEntity(MonsterEnt,pTemp,0.5f))
		{
			ds_PlaySound(8);

			MonsterEnt->ent_anim.Pos_Vel.X += pTemp->ent_anim.Pos_Vel.X * 10.0f;
			//MonsterEnt->ent_anim.Pos_Vel.Y += pTemp->ent_anim.Pos_Vel.Y * 10.0f;
			MonsterEnt->ent_anim.Pos_Vel.Z += pTemp->ent_anim.Pos_Vel.Z * 10.0f;

			// ajout de sang enorme
			{
				ANIMENTITY anim;

				o_ClearAnimFields(&anim);
				anim.Pos = MonsterEnt->ent_anim.Pos;
				anim.Siz_Vel.X = 0.010f;
				anim.Siz_Vel.Y = 0.010f;
				anim.Siz_Vel.Z = 0.010f;
				o_AddEntityToList(BLOOD,-1,anim,false);
			}


			o_RemoveEntityFromList(pTemp);
			fx_Particule(MonsterEnt->ent_anim.Pos,10,GLRED);

			MonsterEnt->Monster_Life -= WeaponDammage[1][diff];
			if(MonsterEnt->Monster_Life <= 0)
				return monster_Die(MonsterEnt, model, false);
		}

		if(pTemp->entity_id == SPINE/*SPIKE*/ && pTemp->parent_id == PERSO && !pTemp->Timing)
		if(CollideEntity(MonsterEnt,pTemp,0.5f))
		{
			ds_PlaySound(8);

			MonsterEnt->ent_anim.Pos_Vel.X += pTemp->ent_anim.Pos_Vel.X * 10.0f;
			//MonsterEnt->ent_anim.Pos_Vel.Y += pTemp->ent_anim.Pos_Vel.Y * 10.0f;
			MonsterEnt->ent_anim.Pos_Vel.Z += pTemp->ent_anim.Pos_Vel.Z * 10.0f;
		
			// ajout de sang enorme
			{
				ANIMENTITY anim;

				o_ClearAnimFields(&anim);
				anim.Pos = MonsterEnt->ent_anim.Pos;
				anim.Siz_Vel.X = 0.02f;
				anim.Siz_Vel.Y = 0.02f;
				anim.Siz_Vel.Z = 0.02f;
				o_AddEntityToList(BLOOD,-1,anim,false);
			}

			o_RemoveEntityFromList(pTemp);
			fx_Particule(MonsterEnt->ent_anim.Pos,20,GLRED);

			MonsterEnt->Monster_Life -= WeaponDammage[3][diff];
			if(MonsterEnt->Monster_Life <= 0)
				return monster_Die(MonsterEnt, model, true);
		}

		if(pTemp->entity_id == EXPLOSION)
		if(pTemp->parent_id == PERSO)
		if(CollideEntity(MonsterEnt,pTemp,0.5f))
		{
			ds_PlaySound(8);

			MonsterEnt->Monster_Life -= WeaponDammage[2][diff];
			if(MonsterEnt->Monster_Life <= 0)
				return monster_Die(MonsterEnt, model, true);
		}

		if(pTemp->entity_id == BOMBE)
		if(pTemp->parent_id == PERSO)
		if(CollideEntity(MonsterEnt,pTemp,0.5f))
		{
			ds_PlaySound(8);

			MonsterEnt->ent_anim.Pos_Vel.X += pTemp->ent_anim.Pos_Vel.X * 10.0f;
		//	MonsterEnt->ent_anim.Pos_Vel.Y += pTemp->ent_anim.Pos_Vel.Y * 10.0f;
			MonsterEnt->ent_anim.Pos_Vel.Z += pTemp->ent_anim.Pos_Vel.Z * 10.0f;

			pTemp->Time_msec=0;
		}
	}
	return MonsterEnt;
}

pEntity UpdateMonster(pEntity PlayerEnt, pEntity MonsterEnt)
{
	pEntity	pTemp;
	float	Player_Monster_Distance;
	float	eDistance;
	vect_t	dir;
	vect_t	Dest;
	Model	*model = NULL;
	int		index;
	CTRACE	ClipTrace;
	int		diff;
	float	m_dist;
	int		monster_leaf;

	if(PlayerEnt == NULL || MonsterEnt == NULL)
		return NULL;


	// pas d'IA sur les monstres pendant une partie en reseau
	if(gIsMultiplayer)
	{
		if(gIsServer && MonsterEnt->entity_id == PERSO)
		{
			return MonsterEnt;
		}
		else if(gIsServer && MonsterEnt->entity_id == MORBAK)
		{
			model = &gModel_morbak;

			if(MonsterEnt->IsChanged_Animation)
			{
				MonsterEnt->IsChanged_Animation = false;
			//	msk_ChangeAnim(MonsterEnt, model, MSK_RUN);//MonsterEnt->Animation_ID);
				msk_ChangeAnim(MonsterEnt, model, MonsterEnt->Animation_ID);
			}
			Model_advanceAnimation(MonsterEnt, model);
			MonsterEnt = MonsterDamage(MonsterEnt, model);
		}
		else if(!gIsServer && MonsterEnt->entity_id == DEPLA)
		{
			model = &gModel_depla;

			if(MonsterEnt->IsChanged_Animation)
			{
				MonsterEnt->IsChanged_Animation = false;
				msk_ChangeAnim(MonsterEnt, model, MonsterEnt->Animation_ID);
			}
			Model_advanceAnimation(MonsterEnt, model);
		}

		if(	MonsterEnt->entity_id != PERSO		&&
			MonsterEnt->entity_id != DEPLA		&&
			MonsterEnt->entity_id != MORBAK		&&
			MonsterEnt->entity_id != ZEBAT		&&
			MonsterEnt->entity_id != FANTOME	&&
			MonsterEnt->entity_id != SUBZERAT	&&
			MonsterEnt->entity_id != ZEMUMMY)
			return MonsterEnt;

		MonsterEnt = phy_UpdateMoves(MonsterEnt);
		return MonsterEnt;
	}


	// Cette liste commande TOUT : poursuite, visee, attaque. Le fantome
	// n'y figurait pas, si bien qu'il sortait ici sans rien faire — il
	// derivait sur place, ne regardait personne et n'attaquait jamais.
	if(	MonsterEnt->entity_id != DEPLA		&&
		MonsterEnt->entity_id != MORBAK		&&
		MonsterEnt->entity_id != ZEBAT		&&
		MonsterEnt->entity_id != FANTOME	&&
		MonsterEnt->entity_id != SUBZERAT	&&
		MonsterEnt->entity_id != ZEMUMMY)
		return MonsterEnt;

	diff = (int)difficulty.value;

	// Un fantome traverse la matiere.
	//
	// Le moteur retire toute creature qui se retrouve dans du solide,
	// pour rattraper les monstres coinces dans un mur. Un spectre y
	// passe sa vie : ce filet le faisait disparaitre des la premiere
	// paroi franchie.
	if(MonsterEnt->SolidSpace && MonsterEnt->entity_id == FANTOME)
		MonsterEnt->SolidSpace = false;

	if(MonsterEnt->SolidSpace)
	{
		index = o_FindRespawnTabIndex(MonsterEnt);
		if(index >= 0)
		{
			RespawnTab[index].pickedup = true;
			RespawnTab[index].Timer = 5000.0f;
		}

		o_RemoveEntityFromList(MonsterEnt);
		gNumberOfMonsters--;
		return NULL;
	}

	if(MonsterEnt->entity_id == DEPLA)
		model = &gModel_depla;
	else if(MonsterEnt->entity_id == MORBAK)
		model = &gModel_morbak;
	else if(MonsterEnt->entity_id == ZEBAT)
		model = &gModel_zebat;
	else if(MonsterEnt->entity_id == SUBZERAT)
		model = &gModel_subzerat;
	else if(MonsterEnt->entity_id == ZEMUMMY)
		model = &gModel_zemummy;
	else if(MonsterEnt->entity_id == FANTOME)
		model = &gModel_fantome;
	else
		return MonsterEnt;

	Player_Monster_Distance = m_Distance(MonsterEnt->ent_anim.Pos, PlayerEnt->ent_anim.Pos);
	eDistance = PlayerEnt->Radius.X + MonsterEnt->Radius.X;

	// Comportements de surface, quand le monde est cubise : la grille
	// donne les plafonds et les parois exactes.
	if(blockonly.value != 0.0f && ProgramState != PS_GAMEOVER)
	{
		if(MonsterEnt->entity_id == ZEBAT)
			blk_ZebatSurface(MonsterEnt);
		else if(MonsterEnt->entity_id == MORBAK)
			blk_MorbakSurface(MonsterEnt);
	}

	// Le fantome fond sur le joueur, en trois dimensions.
	//
	// Les monstres du jeu ne dirigent que leur lacet : ils suivent le
	// joueur au sol et la gravite fait le reste. Un spectre n'a pas de
	// sol, donc rien ne le faisait monter ni descendre — il derivait a
	// hauteur constante. On lui donne ici sa composante verticale.
	//
	// La montee est LISSEE : on ne le place pas a la hauteur voulue, on
	// l'y amene. Une correction seche donnerait un ascenseur, pas un
	// vol.
	// Le jour, tout s'endort.
	//
	// blk_nuit vaut 0 sous le ciel orange et 1 au coeur de la nuit. On
	// s'en sert comme d'un REGIME et non d'un interrupteur : les
	// creatures ne s'arretent pas net au lever du jour, elles
	// ralentissent a mesure que le ciel s'eclaircit, puis se figent.
	//
	// C'est la meme valeur qui commande le ciel, l'herbe et les
	// projecteurs : le monde entier respire donc au meme rythme.
	{
		float	veille = blk_nuit;

		// Une creature abattue sort du regime calme.
		//
		// Le sommeil force MSK_DIE a chaque image ; monster_Die, qui
		// pose la meme animation, n'avait donc plus rien a changer et
		// la mise a mort ne se declenchait pas. Un monstre endormi
		// doit rester tuable — c'est meme le bon moment pour le
		// surprendre.
		if(MonsterEnt->Monster_Life <= 0.0f)
			veille = 1.0f;

		// « manoir » est un REGLAGE, pas un lieu.
		//
		// Il reste a 1 sur toutes les maps une fois active : tester sa
		// seule valeur faisait donc dormir les monstres de h1m1 en
		// plein niveau. Ce qu'il faut demander, c'est si CETTE map est
		// la map centrale — une map de polygones, la seule que le
		// manoir rebatisse.
		if(manoir.value == 0.0f || MapDataFormat != MAP_POLYGONS)
			veille = 1.0f;		// ailleurs, rien ne change

		// La chauve-souris est une exception : elle VOLE, calme ou
		// non. La figer en plein ciel n'aurait aucun sens — elle
		// tomberait, ou resterait plantee en l'air. De jour elle plane
		// simplement plus lentement, et se pose comme a son habitude.
		if(veille < 0.42f && MonsterEnt->entity_id == ZEBAT)
		{
			float	k = 0.30f + 0.70f * veille / 0.42f;

			MonsterEnt->ent_anim.Pos_Vel.X *= k;
			MonsterEnt->ent_anim.Pos_Vel.Z *= k;
		}
		else if(veille < 0.42f && MonsterEnt->entity_id != FANTOME
			&& MonsterEnt->entity_id != ZEMUMMY)
		{
			// Elles se couchent.
			//
			// L'animation de MORT sert d'animation de repos : elle
			// se termine sur la creature affalee et ne boucle pas,
			// donc elle se fige d'elle meme dans cette pose. Le
			// Deplat s'allonge au sol, le Morbak replie ses pattes.
			// Reutiliser cette animation evite d'en dessiner une
			// que le format ne prevoit pas.
			if(MonsterEnt->entity_id == DEPLA
				|| MonsterEnt->entity_id == MORBAK
				|| MonsterEnt->entity_id == SUBZERAT)
				msk_ChangeAnim(MonsterEnt, model, MSK_DIE);

			// Engourdies : elles derivent a peine au lieu de
			// s'immobiliser franchement, ce qui serait plus etrange
			// qu'endormi.
			{
			float	k = veille / 0.42f;

			MonsterEnt->ent_anim.Pos_Vel.X *= k * 0.25f;
			MonsterEnt->ent_anim.Pos_Vel.Z *= k * 0.25f;

			// Les degats, AVANT de rendre la main.
			//
			// MonsterDamage est appele bien plus bas dans la
			// fonction : mon retour anticipe le sautait, et une
			// creature endormie devenait invulnerable — bombes,
			// fleches et plombs la traversaient. Un monstre calme
			// doit rester la cible la plus facile, pas la plus dure.
			MonsterEnt = MonsterDamage(MonsterEnt, model);

			if(!MonsterEnt)
				return NULL;

			MonsterEnt = phy_UpdateMoves(MonsterEnt);
			return MonsterEnt;
			}
		}
		else if(veille >= 0.42f
			&& (MonsterEnt->entity_id == DEPLA
				|| MonsterEnt->entity_id == MORBAK
				|| MonsterEnt->entity_id == SUBZERAT))
		{
			// La nuit les releve — mais UNE SEULE FOIS.
			//
			// Forcer MSK_THINK a chaque image ecrasait les animations
			// de course et d'attaque des qu'elles etaient posees : la
			// creature paraissait figee alors qu'elle se deplacait.
			// On ne relance donc que celles restees dans la pose de
			// mort, c'est a dire celles qui dormaient encore.
			if(MonsterEnt->Monster_Life > 0.0f
				&& model->m_indexBoneAnim[MonsterEnt->parent_id]
					== MSK_DIE)
				msk_ChangeAnim(MonsterEnt, model, MSK_THINK);
		}
	}

	// La momie guette sous terre.
	//
	// Quatre etats, et c'est le PASSAGE de l'un a l'autre qui fait
	// l'effet, pas chacun pris isolement :
	//
	//   0 enterree — invisible, elle attend. Elle sort si l'on approche,
	//       ou d'elle meme au bout d'un moment : une creature qui ne
	//       sort JAMAIS sans nous n'existe pas pour le joueur.
	//   1 elle emerge — elle monte, deja tournee vers nous. Faire face
	//       pendant la sortie compte autant que la sortie elle meme.
	//   2 elle erre — le comportement ordinaire des monstres reprend.
	//   3 elle s'enfouit — puis elle recommence.
	//
	// Sa cote de surface est retenue a sa premiere image : le terrain
	// n'est pas plat, et la replonger a une hauteur fixe l'aurait fait
	// depasser sur les bosses.
	if(MonsterEnt->entity_id == ZEMUMMY && ProgramState != PS_GAMEOVER
		&& MonsterEnt->Monster_Life > 0.0f)
	{
		float	s = blocksize.value;
		// Plus profond, et le mouvement plus vif : elle jaillit au
		// lieu de monter. C'est la brievete qui fait le sursaut — a
		// 1700 ms elle semblait pousser comme une plante.
		float	fond = s * 7.5f;
		const float	duree = 700.0f;
		float	dx = PlayerEnt->ent_anim.Pos.X - MonsterEnt->ent_anim.Pos.X;
		float	dz = PlayerEnt->ent_anim.Pos.Z - MonsterEnt->ent_anim.Pos.Z;
		float	dj = (float)sqrt((double)(dx * dx + dz * dz));
		float	t;

		// Sa cote de surface n'est relevee qu'une fois POSEE.
		//
		// Prise a sa premiere image, elle valait sa hauteur d'apparition
		// — souvent en l'air, la creature n'ayant pas encore chute — et
		// la momie ressortait ensuite a cette hauteur la, flottant au
		// dessus du sol. On attend donc qu'elle ait touche terre.
		if(MonsterEnt->mst_sol == 0.0f)
		{
			// Posee = elle ne tombe plus.
			//
			// Je testais JumpPossible, qui n'est mis a vrai que pour
			// le JOUEUR : la momie ne s'initialisait donc jamais et
			// restait bloquee ici, immobile a vie. La vitesse
			// verticale, elle, dit vraiment si la chute est finie.
			if(MonsterEnt->ent_anim.Pos_Vel.Y < -0.0005f
				|| MonsterEnt->ent_anim.Pos_Vel.Y > 0.0005f)
				return MonsterEnt;

			MonsterEnt->mst_sol = MonsterEnt->ent_anim.Pos.Y;
			MonsterEnt->mst_etat = 0;
			MonsterEnt->mst_timer = 4000.0f
				+ (float)randInt(0, 9000);
		}

		MonsterEnt->mst_timer -= gFrameTime_msec;

		// Tournee vers nous des l'instant ou elle perce le sol.
		if(MonsterEnt->mst_etat <= 1 && (dx * dx + dz * dz) > 0.01f)
			MonsterEnt->ent_anim.Rot.Y = cam_RotationCycle(
				(float)(atan2((double)dx, (double)dz)
					* INVPIOVER180) + 180.0f);

		switch(MonsterEnt->mst_etat)
		{
			case 0:
			MonsterEnt->ent_anim.Pos.Y = MonsterEnt->mst_sol - fond;
			MonsterEnt->ent_anim.Pos_Vel.X = 0.0f;
			MonsterEnt->ent_anim.Pos_Vel.Y = 0.0f;
			MonsterEnt->ent_anim.Pos_Vel.Z = 0.0f;

			// De jour elle reste terree, quoi qu'il arrive : c'est
			// la nuit qui la reveille, pas notre presence.
			if(manoir.value != 0.0f && MapDataFormat == MAP_POLYGONS
			&& blk_nuit < 0.42f)
				return MonsterEnt;

			if(dj < 260.0f || MonsterEnt->mst_timer <= 0.0f)
			{
				MonsterEnt->mst_etat = 1;
				MonsterEnt->mst_timer = duree;
				ds_PlaySound3D(53, MonsterEnt->ent_anim.Pos,
					MonsterEnt->ent_anim.Pos);
			}
			return MonsterEnt;

			case 1:
			t = 1.0f - MonsterEnt->mst_timer / duree;

			if(t < 0.0f) t = 0.0f;
			if(t > 1.0f) t = 1.0f;

			MonsterEnt->ent_anim.Pos.Y = MonsterEnt->mst_sol
				- fond * (1.0f - t);
			MonsterEnt->ent_anim.Pos_Vel.X = 0.0f;
			MonsterEnt->ent_anim.Pos_Vel.Y = 0.0f;
			MonsterEnt->ent_anim.Pos_Vel.Z = 0.0f;

			if(MonsterEnt->mst_timer <= 0.0f)
			{
				MonsterEnt->mst_etat = 2;
				MonsterEnt->mst_timer = 11000.0f
					+ (float)randInt(0, 9000);
			}
			return MonsterEnt;

			case 2:
			if(MonsterEnt->mst_timer <= 0.0f)
			{
				MonsterEnt->mst_etat = 3;
				MonsterEnt->mst_timer = duree;
				// Elle retient la cote du sol OU ELLE EST : elle a
				// marche depuis, et le terrain a change de hauteur.
				MonsterEnt->mst_sol = MonsterEnt->ent_anim.Pos.Y;
			}
			break;

			default:
			t = 1.0f - MonsterEnt->mst_timer / duree;

			if(t < 0.0f) t = 0.0f;
			if(t > 1.0f) t = 1.0f;

			MonsterEnt->ent_anim.Pos.Y = MonsterEnt->mst_sol - fond * t;
			MonsterEnt->ent_anim.Pos_Vel.X = 0.0f;
			MonsterEnt->ent_anim.Pos_Vel.Y = 0.0f;
			MonsterEnt->ent_anim.Pos_Vel.Z = 0.0f;

			if(MonsterEnt->mst_timer <= 0.0f)
			{
				MonsterEnt->mst_etat = 0;
				MonsterEnt->mst_timer = 6000.0f
					+ (float)randInt(0, 12000);
			}
			return MonsterEnt;
		}
	}

	// Un fantome mort ne bouge plus.
	//
	// Son vol est calcule ICI, hors du systeme de vitesses du moteur :
	// rien ne l'arretait donc a sa mort, et le cadavre poursuivait le
	// joueur pendant toute son agonie.
	if(MonsterEnt->entity_id == FANTOME
		&& MonsterEnt->Monster_Life <= 0.0f)
	{
		MonsterEnt->ent_anim.Pos_Vel.X = 0.0f;
		MonsterEnt->ent_anim.Pos_Vel.Y = 0.0f;
		MonsterEnt->ent_anim.Pos_Vel.Z = 0.0f;

		// Il s'enfonce lentement au lieu de s'evanouir net.
		MonsterEnt->ent_anim.Pos.Y -= gFrameTime_msec * 0.012f;
	}
	else if(MonsterEnt->entity_id == FANTOME && ProgramState != PS_GAMEOVER)
	{
		float	t = (float)disp_GetClock() * 0.001f;
		float	graine = (float)MonsterEnt->parent_id * 2.399f;
		float	ang, rayon_orbite, cible_x, cible_z;
		float	dx, dz, dist, dist_joueur = 0.0f;
		float	haut_libre = 0.0f;
		float	portee = 0.0f;
		float	lacet_avant;
		float	vise, ecart, pas, v;
		// Rayon du terrain du manoir, en unites monde.
		float	bord = 76.0f * blocksize.value * 0.92f;
		float	r;

		// Il file d'un bout a l'autre de la carte.
		//
		// La destination change toutes les cinq secondes et se DEDUIT
		// du temps : aucun etat a stocker dans l'entite, et deux
		// spectres n'ont jamais la meme, puisque leur graine entre dans
		// le tirage.
		//
		// Une fois sur trois il vient droit sur le joueur — sans quoi
		// on ne le croiserait jamais, la carte etant vaste.
		{
			// Chaque spectre a son propre rythme ET son propre
			// tirage.
			//
			// Un decalage additif sur l'epoque ne suffit pas : deux
			// graines voisines passees dans le meme generateur
			// congruentiel donnent des suites correlees, et les deux
			// fantomes finissaient par se suivre. On brasse donc la
			// graine avant de tirer, et leurs periodes different.
			int	tour = (int)(t / (4.0f + 2.3f
					* (float)MonsterEnt->parent_id));
			int	g = MonsterEnt->parent_id * 0x9E3779B1;
			int	epoque = tour * 0x85EBCA6B + g;
			float	h1, h2, h3;

			epoque ^= (epoque >> 13);
			epoque *= 0xC2B2AE35;
			epoque ^= (epoque >> 16);

			h1 = (float)((epoque >> 4) & 0xFFFF) / 65535.0f;
			h2 = (float)((epoque >> 9) & 0xFFFF) / 65535.0f;
			h3 = (float)((epoque >> 15) & 0xFFFF) / 65535.0f;

			// La troisieme dimension : chaque destination a sa
			// propre altitude, du ras du sol au dessus des toits.
			haut_libre = PlayerEnt->ent_anim.Pos.Y
				+ 20.0f + h2 * 420.0f;

			ang = h1 * 6.2831853f;
			rayon_orbite = h2 * bord;

			// Une fois pres de sa proie, il ne repart plus au
			// hasard : il vient sur elle. Sans cette bascule, un
			// spectre arrive sur nous puis file aussitot vers le
			// point suivant, et le face a face n'a jamais lieu.
			{
				float	px = PlayerEnt->ent_anim.Pos.X
						- MonsterEnt->ent_anim.Pos.X;
				float	pz = PlayerEnt->ent_anim.Pos.Z
						- MonsterEnt->ent_anim.Pos.Z;

				dist_joueur = (float)sqrt((double)(px * px + pz * pz));
			}

			// Il ne nous repere que d'assez pres.
			//
			// Une clause l'envoyait sur nous une fois sur trois QUELLE
			// QUE SOIT la distance : les cinq spectres de la carte
			// fondaient donc ensemble depuis les quatre coins, et
			// arrivaient en meme temps. Seule la proximite compte
			// maintenant, et chacun a sa propre portee — sans quoi ils
			// nous repereraient tous au meme instant, ce qui revient au
			// meme defaut.
			portee = 150.0f + h3 * 130.0f;

			// De jour il ne nous voit pas.
			//
			// Le figer ne suffisait pas : sa destination restait le
			// joueur, il gardait son altitude et lui faisait face —
			// un spectre immobile mais braque sur nous, ce qui est
			// tout sauf calme. Portee nulle, il nous ignore.
			if(manoir.value != 0.0f && MapDataFormat == MAP_POLYGONS
				&& blk_nuit < 0.42f)
				portee = 0.0f;

			// Sous « god » non plus il ne nous voit pas. Le rendre
			// seulement inoffensif laisserait cinq spectres nous fondre
			// dessus sans effet, ce qui est plus etrange qu'une attaque.
			if(god.value)
				portee = 0.0f;

			if(dist_joueur < portee)
			{
				cible_x = PlayerEnt->ent_anim.Pos.X;
				cible_z = PlayerEnt->ent_anim.Pos.Z;
			}
			else
			{
				cible_x = (float)cos((double)ang) * rayon_orbite;
				cible_z = (float)sin((double)ang) * rayon_orbite;
			}
		}

		dx = cible_x - MonsterEnt->ent_anim.Pos.X;
		dz = cible_z - MonsterEnt->ent_anim.Pos.Z;
		dist = (float)sqrt((double)(dx * dx + dz * dz));

		// Vitesse selon la distance.
		//
		// Un spectre qui fond a pleine vitesse jusqu'au contact
		// traverse le joueur et repart : il faut qu'il RALENTISSE en
		// arrivant. Au dela, il fond ; tout pres, il rode.
		if(dist_joueur < portee * 0.55f)
			v = 0.010f;			// face a face : il approche lentement
		else if(dist < 60.0f)
			v = 0.020f;			// il arrive, il ralentit
		else if(dist < 200.0f)
			v = 0.020f + (dist - 60.0f) * 0.00064f;
		else
			v = 0.110f;			// il file

		// De jour il ne fait que planer sur place, efface.
		if(manoir.value != 0.0f && MapDataFormat == MAP_POLYGONS
			&& blk_nuit < 0.42f)
			v = 0.0f;

		// Il s'efface, puis revient.
		//
		// Un cycle lent ou il devient invisible — seuls ses yeux
		// restent — et s'immobilise. La MEME formule est reprise par
		// le shader (blk_SpectreBind) : c'est ainsi que le rendu et le
		// comportement restent d'accord sans qu'on ajoute un champ a
		// l'entite pour les relier.
		{
			float	phase = t * 0.55f + graine * 2.7f;
			float	c = (float)sin((double)phase);

			if(c > 0.68f)
				v = 0.0f;

			// Et pendant qu'il est invisible, il se DEPLACE.
			//
			// Reapparaitre exactement ou l'on a disparu ne surprend
			// personne. Le saut est court — deux a six blocs — pour
			// qu'on le retrouve du coin de l'oeil plutot que de le
			// perdre : un spectre qui traverse la carte d'un bond
			// cesse d'etre une menace, il devient un evenement.
			//
			// Une fois par cycle, et pas a chaque image : on retient le
			// numero du cycle dans mst_timer, inutilise pour cette
			// creature.
			if(c > 0.90f)
			{
				int	cycle = (int)(phase / 6.2831853f);

				if(MonsterEnt->mst_timer != (float)cycle)
				{
					int	m = cycle * 0x9E3779B1
						+ MonsterEnt->parent_id * 0x85EBCA6B;
					float	a1, dd;

					MonsterEnt->mst_timer = (float)cycle;

					m ^= (m >> 13);
					m *= 0xC2B2AE35;
					m ^= (m >> 16);

					a1 = (float)((m >> 4) & 0xFFFF) / 65535.0f
						* 6.2831853f;
					dd = 24.0f + (float)((m >> 11) & 0xFFFF)
						/ 65535.0f * 48.0f;
					dd *= blocksize.value / 12.0f;

					MonsterEnt->ent_anim.Pos.X +=
						(float)cos((double)a1) * dd;
					MonsterEnt->ent_anim.Pos.Z +=
						(float)sin((double)a1) * dd;
					MonsterEnt->ent_anim.Pos.Y +=
						((float)((m >> 19) & 0xFF) / 255.0f - 0.5f)
						* dd;
				}
			}
		}

		// Il marque des arrets.
		//
		// Un vol continu, meme rapide, devient monotone : c'est la
		// rupture qui inquiete. Un cinquieme du temps, il se fige en
		// plein ciel avant de repartir.
		{
			float	c = (float)sin((double)(t * 0.9f + graine * 3.1f));

			if(c > 0.62f)
				v *= 0.06f;
		}

		lacet_avant = MonsterEnt->ent_anim.Rot.Y;

		if(dist > 12.0f)
		{
			float	p = gFrameTime_msec * v;

			MonsterEnt->ent_anim.Pos.X += dx / dist * p;
			MonsterEnt->ent_anim.Pos.Z += dz / dist * p;
		}

		// Il vole : la hauteur du joueur, plus une ondulation propre a
		// chaque spectre. On l'y AMENE, on ne l'y place pas — une
		// correction seche donnerait un ascenseur, pas un vol.
		// Au loin il a SA hauteur ; pres de nous il prend la notre.
		//
		// Sans cela il restait scotche a l'altitude du joueur et ne
		// volait qu'en deux dimensions, ce qui n'a rien d'un spectre.
		// De jour il garde SA hauteur, quelle que soit la notre.
		if(portee <= 0.0f || dist_joueur > 200.0f)
			vise = MonsterEnt->ent_anim.Pos.Y
				+ (haut_libre - MonsterEnt->ent_anim.Pos.Y);
		else
		vise = PlayerEnt->ent_anim.Pos.Y + 14.0f
			+ 9.0f * (float)sin((double)(disp_GetClock() * 0.0013f)
				+ (double)MonsterEnt->parent_id);
		ecart = vise - MonsterEnt->ent_anim.Pos.Y;
		pas = gFrameTime_msec * 0.004f;

		if(pas > 1.0f)
			pas = 1.0f;

		MonsterEnt->ent_anim.Pos.Y += ecart * pas;

		MonsterEnt->ent_anim.Pos_Vel.X = 0.0f;
		MonsterEnt->ent_anim.Pos_Vel.Y = 0.0f;
		MonsterEnt->ent_anim.Pos_Vel.Z = 0.0f;

		// Il nous fait FACE, ou qu'il soit.
		//
		// Recopier le lacet du joueur ne vaut que si l'on est au meme
		// endroit : c'est une orientation, pas une visee. De loin, le
		// spectre regardait donc dans la meme direction que nous — de
		// trois quarts, de dos — et tournoyait des qu'on pivotait.
		//
		// On vise sa POSITION. Et son avant etant en Z positif, la
		// formule est atan2(dx, dz) sans le demi tour que recoivent les
		// modeles MilkShape.
		if(portee > 0.0f)
		{
			float	vx = PlayerEnt->ent_anim.Pos.X
					- MonsterEnt->ent_anim.Pos.X;
			float	vz = PlayerEnt->ent_anim.Pos.Z
					- MonsterEnt->ent_anim.Pos.Z;

			if(vx * vx + vz * vz > 0.01f)
				MonsterEnt->ent_anim.Rot.Y = cam_RotationCycle(
					(float)(atan2((double)vx, (double)vz)
						* INVPIOVER180));
		}

		// Il se met a l'horizontale pour voler.
		//
		// Debout, un spectre a l'air de glisser sur un rail ; incline,
		// il plane. L'assiette suit la VITESSE, pas un etat : il se
		// redresse tout seul en s'arretant, et bascule d'autant plus
		// qu'il fond sur sa proie. Le passage d'une assiette a l'autre
		// est lisse, sinon il basculerait d'un bloc.
		{
			// L'assiette suit la DISTANCE au joueur, non la vitesse.
			//
			// Reglee sur la vitesse, elle laissait le spectre incline
			// a une trentaine de degres meme au contact : ni couche ni
			// debout. Ce qu'on veut lire est plus simple — il plane
			// quand il traverse la carte, il se DRESSE devant nous.
			float	cible = -78.0f * (dist_joueur - 120.0f) / 260.0f;
			float	ecart_r;

			if(cible < -78.0f)
				cible = -78.0f;
			if(cible > 0.0f)
				cible = 0.0f;

			ecart_r = cible - MonsterEnt->ent_anim.Rot.X;
			MonsterEnt->ent_anim.Rot.X += ecart_r
				* gFrameTime_msec * 0.003f;
		}

		// Il s'incline dans ses virages.
		//
		// Le roulis suit la VITESSE DE LACET : un corps qui tourne sans
		// pencher glisse, il ne vole pas. On mesure donc l'ecart de cap
		// depuis l'image precedente.
		{
			float	dlacet = MonsterEnt->ent_anim.Rot.Y - lacet_avant;
			float	cible_z;

			while(dlacet > 180.0f)  dlacet -= 360.0f;
			while(dlacet < -180.0f) dlacet += 360.0f;

			// A plat quand il nous fait face.
			//
			// Le roulis suit la vitesse de lacet : pres du joueur, le
			// spectre pivote sans cesse pour rester face a lui, donc
			// l'inclinaison ne retombait jamais et il restait penche
			// a une quarantaine de degres. On l'annule des qu'il est
			// en approche lente.
			cible_z = -dlacet * 5.5f;

			if(dist_joueur < portee * 0.75f)
				cible_z = 0.0f;

			if(cible_z > 52.0f)  cible_z = 52.0f;
			if(cible_z < -52.0f) cible_z = -52.0f;

			MonsterEnt->ent_anim.Rot.Z += (cible_z
				- MonsterEnt->ent_anim.Rot.Z)
				* gFrameTime_msec * 0.004f;
		}

		// Ils ne se superposent pas.
		//
		// Deux orbites de phases voisines amenent les spectres au meme
		// endroit, et ils y restent : rien ne les separe, puisqu'aucun
		// des deux n'a de collision. Un simple ecartement mutuel suffit
		// et vaut pour n'importe quel nombre de fantomes, la ou
		// rejouer sur les phases ne reglerait que le cas de deux.
		{
			pEntity	Autre;

			for(Autre = gEntitiesList; Autre; Autre = Autre->Next)
			{
				float	ax, az, ad;

				if(Autre == MonsterEnt)
					continue;
				if(Autre->entity_id != FANTOME)
					continue;

				ax = MonsterEnt->ent_anim.Pos.X - Autre->ent_anim.Pos.X;
				az = MonsterEnt->ent_anim.Pos.Z - Autre->ent_anim.Pos.Z;
				ad = (float)sqrt((double)(ax * ax + az * az));

				if(ad > 64.0f)
					continue;

				// Colles au point d'etre confondus : on les separe
				// dans une direction arbitraire mais stable.
				if(ad < 0.5f)
				{
					ax = (float)cos((double)graine);
					az = (float)sin((double)graine);
					ad = 1.0f;
				}

				MonsterEnt->ent_anim.Pos.X += ax / ad
					* (64.0f - ad) * gFrameTime_msec * 0.004f;
				MonsterEnt->ent_anim.Pos.Z += az / ad
					* (64.0f - ad) * gFrameTime_msec * 0.004f;
			}
		}

		// Il ne quitte pas le domaine.
		//
		// Rien ne l'arretait : sans sol ni collision, la moindre derive
		// l'emmenait hors du terrain pour ne plus revenir. On le ramene
		// a l'interieur du cercle du manoir.
		r = (float)sqrt((double)(MonsterEnt->ent_anim.Pos.X
					* MonsterEnt->ent_anim.Pos.X
				+ MonsterEnt->ent_anim.Pos.Z
					* MonsterEnt->ent_anim.Pos.Z));

		if(manoir.value != 0.0f && r > bord && r > 0.001f)
		{
			MonsterEnt->ent_anim.Pos.X *= bord / r;
			MonsterEnt->ent_anim.Pos.Z *= bord / r;
		}
	}

	// Le balancement d'origine ne doit pas contrarier une
	// chauve-souris en train de se poser ou deja suspendue.
	if(MonsterEnt->Timing == false && MonsterEnt->entity_id == ZEBAT
		&& blk_ZebatOccupee(MonsterEnt) == false)
	{
		if(ProgramState != PS_GAMEOVER)
		{
			switch(randInt(0,6))
			{
				case 1:
				MonsterEnt->ent_anim.Pos.Y += gFrameTime_msec * 0.1f;
				break;

				case 3:
				MonsterEnt->ent_anim.Pos.Y -= gFrameTime_msec * 0.1f;
				break;
			}
		}
	}

	if(ProgramState != PS_GAMEOVER)
	{
		// En mode cubise le test de visibilite BSP ne veut plus rien
		// dire : un monstre pose sur un bloc se retrouve en espace
		// solide, bsp_FindCamera renvoie -1, et le saut ci-dessous
		// passe aussi par dessus l'animation. Les chauves-souris et les
		// morbaks restaient donc immobiles ET figees.
		//
		// Ce filtre etait une optimisation de 2003 : ne pas animer ce
		// que le joueur ne peut pas voir. Avec une poignee de monstres
		// et le materiel d'aujourd'hui, il ne rapporte plus rien.
		if(MapDataFormat == MAP_BSP && blockonly.value == 0.0f)
		{
			// HACK : les monstres qui sont pas visibles dans le PVS ne se deplacent pas. (speed hack)
			monster_leaf = bsp_FindCamera(MonsterEnt->ent_anim.Pos);
			if(monster_leaf < 0 || gLeafLocation < 0)
				goto nomove_hack;
			if(PVSData[(gLeafLocation*gNb_Leafs)+monster_leaf] != '1')
				goto nomove_hack;
		}
		else if(MapDataFormat == MAP_POLYGONS)
		{
		}

		if(game_MatrixMode)
			goto matrix_mode;
	
		MonsterEnt = phy_UpdateMoves(MonsterEnt);
		if(!MonsterEnt)
		{
			return NULL;
		}
	}

//BUG_ENORME:

	Model_advanceAnimation(MonsterEnt, model);

nomove_hack:	
matrix_mode:

	if(MonsterEnt->Timing)
	{
		MonsterEnt->ent_anim.Pos_Vel.X *= 0.8f;
		//MonsterEnt->ent_anim.Pos_Vel.Y *= 0.8f;
		MonsterEnt->ent_anim.Pos_Vel.Z *= 0.8f;
		return MonsterEnt;
	}

	//	On ne doit pas traverser le monstre
	if(Player_Monster_Distance < eDistance)
	{
		dir.X = MonsterEnt->ent_anim.Pos.X - PlayerEnt->ent_anim.Pos.X;
		dir.Y = MonsterEnt->ent_anim.Pos.Y - PlayerEnt->ent_anim.Pos.Y;
		dir.Z = MonsterEnt->ent_anim.Pos.Z - PlayerEnt->ent_anim.Pos.Z;
		Normalize(&dir);
		m_Vector_Scale(&dir,(eDistance-Player_Monster_Distance)*4.0f); // * 1.0f

		ClipTrace.Response = true;
		ClipTrace.NoRadius = false;
		ClipTrace.DontUnstuck = false;

		Dest = m_Vector_Add(MonsterEnt->ent_anim.Pos,dir);
		ClipTrace.ellipsoid = MonsterEnt->Radius;
		ClipTrace.Ent = MonsterEnt; //
		col_Handle(&MonsterEnt->ent_anim.Pos,Dest,&ClipTrace);
		MonsterEnt->SolidSpace = ClipTrace.solidspace;

		m_Vector_Scale(&dir,-1);
		Dest = m_Vector_Add(PlayerEnt->ent_anim.Pos,dir);
		ClipTrace.ellipsoid = PlayerEnt->Radius;
		ClipTrace.Ent = PlayerEnt; //
		col_Handle(&PlayerEnt->ent_anim.Pos,Dest,&ClipTrace);
		PlayerEnt->SolidSpace = ClipTrace.solidspace;
	}

	// Heavy stealth Hit Monster?
	if(gPlayerHasGun==1 && MassueCanHurt)
	{
		pTemp = o_FindHoldedEntity(SABRE);
		if(pTemp)
		{
			if(pTemp->Timing)
			if(pTemp->Time_msec < 300.0f)
			if(Player_Monster_Distance < (eDistance*1.2f))
			{
				//ds_PlaySound(8);
				fx_Particule(MonsterEnt->ent_anim.Pos,20,GLRED);

				// ajout de sang enorme
				{
					ANIMENTITY anim;

					o_ClearAnimFields(&anim);
					anim.Pos = MonsterEnt->ent_anim.Pos;
					anim.Siz_Vel.X = 0.02f;
					anim.Siz_Vel.Y = 0.02f;
					anim.Siz_Vel.Z = 0.02f;
					o_AddEntityToList(BLOOD,-1,anim,false);
				}


				ds_PlaySound(26+randInt(0,2));
				MonsterEnt->Monster_Life -= WeaponDammage[0][diff];

				MassueCanHurt = false;

				if(MonsterEnt->Monster_Life <= 0)
					return monster_Die(MonsterEnt, model, false);
			}
		}
	}
	

	MonsterEnt = MonsterDamage(MonsterEnt, model);
	if(!MonsterEnt)
		return NULL;
	if(MonsterEnt->Monster_Life <= 0)
	{
		return MonsterEnt;
	}

	
	MonsterEnt->Time_msec -= gFrameTime_msec;
	if(MonsterEnt->Time_msec<=0)
	{
		MonsterEnt->Time_msec = 1000.0f;
		MonsterEnt->Monster_MoveState = randInt(0,8);
	}

	/*
	if(ProgramState == PS_GAMEOVER)
	{
		if(rand()%32 == 8)
		{
			Launch(MonsterEnt,TOILE,0.2f);
		}
	}
	*/

	if(ProgramState != PS_GAMEOVER)
	if(!game_MatrixMode)
	{
		if(game_InjuryMode)
			m_dist = 600.0f;
		else
			m_dist = 200.0f;

		// « god » : elles nous ignorent, elles ne se contentent pas
		// de rater. Ce bloc porte a la fois le fait de se tourner vers
		// le joueur et celui de lui tirer dessus — les deux tombent
		// ensemble, et les creatures continuent leur ronde.
		//
		// La distance elle meme n'a pas ete touchee : elle sert AUSSI a
		// la solidite du monstre et aux coups de massue du joueur. La
		// gonfler nous aurait fait traverser les monstres et desarmes.
		if(god.value == 0.0f && Player_Monster_Distance < m_dist)
		{
			dir.X = MonsterEnt->ent_anim.Pos.X - PlayerEnt->ent_anim.Pos.X;
			dir.Y = MonsterEnt->ent_anim.Pos.Y - PlayerEnt->ent_anim.Pos.Y;
			dir.Z = MonsterEnt->ent_anim.Pos.Z - PlayerEnt->ent_anim.Pos.Z;
			Normalize(&dir);
			MonsterEnt->ent_anim.Rot.Y = cam_RotationCycle( (float)acos(dir.Z) * INVPIOVER180 );
			MonsterEnt->ent_anim.Rot.Y = cam_RotationCycle( PlayerEnt->ent_anim.Rot.Y + 180.0f );
				

			// Aucune attaque sous le ciel orange : les creatures
			// sont calmes, pas seulement lentes.
			if(manoir.value != 0.0f && MapDataFormat == MAP_POLYGONS
			&& blk_nuit < 0.42f)
			{
			}
			else if(MonsterEnt->entity_id == MORBAK)
			{
				Launch(MonsterEnt,TOILE,0.2f);
				if(rand()%10 == 2)
				{
					MonsterEnt->JumpPossible = true;
					JumpEntity(MonsterEnt);
					if(A_absf(dir.X) > A_absf(dir.Z))
						MonsterEnt->ent_anim.Pos_Vel.X *= 10.0f;
					else
						MonsterEnt->ent_anim.Pos_Vel.Z *= 10.0f;
				}
			}
			else if(MonsterEnt->entity_id == DEPLA)
			{
				// Une cadence de tir.
				//
				// L'attaque se declenche a chaque cycle d'animation, ce
				// qui convenait a un pieu lance mais donne une rafale
				// continue avec une arme a feu. On impose un delai entre
				// deux coups ; le geste d'attaque, lui, continue de se
				// jouer, seul le depart du coup est retenu.
				// On date le coup plutot que de decompter un
				// delai : rien ne decremente par frame le compteur
				// d'une creature, et s'appuyer sur ReloadTime — que
				// Launch met a jour pour son propre compte — aurait
				// mele deux mecanismes.
				float	maintenant = (float)disp_GetClock();

				if(maintenant - MonsterEnt->mst_tir
					>= monstercadence.value)
				{
					monster_TireTromblon(MonsterEnt);
					MonsterEnt->mst_tir = maintenant;
				}
			}
			else if(MonsterEnt->entity_id == FANTOME)
			{
				// Le spectre n'a pas d'arme : il blesse au CONTACT.
				//
				// Il traverse la matiere et n'a donc aucune collision
				// qui pourrait porter le coup ; on mesure la distance
				// nous memes, au moment ou le geste part.
				float	fx = PlayerEnt->ent_anim.Pos.X
						- MonsterEnt->ent_anim.Pos.X;
				float	fy = PlayerEnt->ent_anim.Pos.Y
						- MonsterEnt->ent_anim.Pos.Y;
				float	fz = PlayerEnt->ent_anim.Pos.Z
						- MonsterEnt->ent_anim.Pos.Z;
				float	fd = (float)sqrt((double)(fx * fx + fy * fy
						+ fz * fz));

				// Il touche moins fort, et de moins loin.
				//
				// A pleine dose et sur 78 unites, il tuait en trois
				// passages : un spectre doit inquieter, pas expedier.
				if(fd < 52.0f)
				{
					if(!gIsMultiplayer || gIsServer)
					if(ProgramState != PS_DIE && ProgramState != PS_WIN)
						fx_ColorScreen(100, 0.5f, 0.35f, 1.0f, 0.45f,
							false);

					{
						int	mal = (int)MonsterDammage[2]
							[(int)difficulty.value] / 14;

						if(mal < 1)
							mal = 1;

						PlayerHurt(PlayerEnt, mal);
					}
				}
			}
			else
			{
				Launch(MonsterEnt,SPIKE,0.7f);
			}
			monster_AttackSound(MonsterEnt);
		}
		else
		{
			monster_NormalSound(MonsterEnt);
		}
	}

	switch(MonsterEnt->Monster_MoveState)
	{
		case 0:
		msk_ChangeAnim(MonsterEnt,model,MSK_THINK);
		monster_Freine(MonsterEnt);
		break;

		case 1:
		msk_ChangeAnim(MonsterEnt,model,MSK_RUN);
		MoveEntity_Forward(MonsterEnt);
		TurnLeft_Monster(MonsterEnt);
		break;

		case 2:
		msk_ChangeAnim(MonsterEnt,model,MSK_ATTACK);
		MoveEntity_Forward(MonsterEnt);
		TurnRight_Monster(MonsterEnt);
		break;

		case 3:
		msk_ChangeAnim(MonsterEnt,model,MSK_RUN);
		MoveEntity_Forward(MonsterEnt);
		break;

		case 4:
		msk_ChangeAnim(MonsterEnt,model,MSK_THINK);
		monster_Freine(MonsterEnt);
		break;

		case 5:
		msk_ChangeAnim(MonsterEnt,model,MSK_RUN);
		MoveEntity_Forward(MonsterEnt);
		break;

		default:
		msk_ChangeAnim(MonsterEnt,model,MSK_ATTACK);
		MoveEntity_Forward(MonsterEnt);
		break;
	}
	return MonsterEnt;
}

void TurnLeft_Monster(pEntity MonsterEnt)
{
	if(!MonsterEnt)
		return;
	if(game_MatrixMode)
		return;
	MonsterEnt->ent_anim.Rot.Y += (0.3f * player_rvel.value * gFrameTime_msec);
}

void TurnRight_Monster(pEntity MonsterEnt)
{
	if(!MonsterEnt)
		return;
	if(game_MatrixMode)
		return;
	MonsterEnt->ent_anim.Rot.Y -= (0.3f * player_rvel.value * gFrameTime_msec);
}
