
#include "alloween.cpp"
#include "net_udp.h"


hBool phy_BoundPos(vect_t *Pos)
{
	hBool	IsBoundHit;

	IsBoundHit = false;

	if(Pos->X > MAX_CAMERA)
	{
		IsBoundHit = true;
		Pos->X = MAX_CAMERA;
	}
	else if(Pos->X < -MAX_CAMERA)
	{
		IsBoundHit = true;
		Pos->X = -MAX_CAMERA;
	}

	if(Pos->Y > MAX_CAMERA)
	{
		IsBoundHit = true;
		Pos->Y = MAX_CAMERA;
	}
	else if(Pos->Y < -MAX_CAMERA)
	{
		IsBoundHit = true;
		Pos->Y = -MAX_CAMERA;
	}

	if(Pos->Z > MAX_CAMERA)
	{
		IsBoundHit = true;
		Pos->Z = MAX_CAMERA;
	}
	else if(Pos->Z < -MAX_CAMERA)
	{
		IsBoundHit = true;
		Pos->Z = -MAX_CAMERA;
	}

	if(IsBoundHit)
	{
		return true;
	}
	return false;
}

pEntity Gravity(pEntity CreatureEnt, float factor)
{
	int		GroundType;
	int		index;

	if(!CreatureEnt)
		return NULL;

	GroundType = IsGround_UnderCreature(CreatureEnt, factor);
	CreatureEnt->Ground_Type = GroundType;


	if(developer.value && gIsMultiplayer && gIsServer && CreatureEnt->entity_id == MORBAK)
		g_DispString(14,"ground under client: %d",GroundType);


	if(!GroundType)
	{
		CreatureEnt->JumpPossible = false;
	}
	else
	{
		if(gIsMultiplayer && gIsServer && CreatureEnt->entity_id == MORBAK)
			CreatureEnt->JumpPossible = true;

		if(CreatureEnt->IsGravity)
		{
			CreatureEnt->IsGravity = false;
			if(	CreatureEnt->entity_id == GUN1 ||
				CreatureEnt->entity_id == GUN2 ||
				CreatureEnt->entity_id == GUN3)
			{
				CreatureEnt->ent_anim.Pos.Y += 10;
			}
		}

		if(GroundType == LAVA)
		{
			if(CreatureEnt->entity_id == PERSO)
			{
				if(!gIsMultiplayer || gIsServer)
				{
					if(ProgramState != PS_DIE)
					{
						if(CreatureEnt->Time_msec<=0)
						{
							if(ProgramState != PS_DIE && ProgramState != PS_WIN)
                                                        {
                                                            ds_PlaySound3D(10,CreatureEnt->ent_anim.Pos,CreatureEnt->ent_anim.Pos_Vel);
                                                            fx_ColorScreen(200,0.5f,1,0.2f,0.2f,false);
                                                        }
							PlayerHurt(CreatureEnt, (int)MonsterDammage[0][(int)difficulty.value]);
							CreatureEnt->Time_msec = 200.0f;
							// HACK
							if(!gMultiPodium && gIsMultiplayer && gIsServer && ProgramState == PS_DIE && gConnectedPlayer > 1)
							{
								// le serveur s'est suicid�, -1 au score
								//gSV_score--;
								//net_SendServerScores();
							}
						}
						else
							CreatureEnt->Time_msec -= gFrameTime_msec;
					}
				}
			}
			else if(CreatureEnt->entity_id == DEPLA		||
					CreatureEnt->entity_id == MORBAK	||
					CreatureEnt->entity_id == ZEBAT		||
					CreatureEnt->entity_id == SUBZERAT	||
					CreatureEnt->entity_id == ZEMUMMY)
			{
				// en mode multi les monstres sont pas dirig� par une IA donc pas de probleme de lave
				if(gIsMultiplayer)
				{
					if(gIsServer)
					{
						ds_PlaySound3D(10,CreatureEnt->ent_anim.Pos,CreatureEnt->ent_anim.Pos_Vel);
						if(CreatureEnt->Time_msec<=0)
						{
							PlayerHurt(CreatureEnt, (int)MonsterDammage[0][(int)difficulty.value]);
							CreatureEnt->Time_msec = 200.0f;
						}
						else
							CreatureEnt->Time_msec -= gFrameTime_msec;
					}
				}
				else
				{
					index = o_FindRespawnTabIndex(CreatureEnt);
					if(index >= 0)
					{
						fx_Particule(CreatureEnt->ent_anim.Pos,30,GLRED);
						RespawnTab[index].pickedup = true;
						RespawnTab[index].Timer = 5000.0f;
					}

					gNumberOfMonsters--;
					o_RemoveEntityFromList(CreatureEnt);
					return NULL;
				}
			}
		}
	}

	if(IsGround_UpCreature(CreatureEnt))
	{
		CreatureEnt->ent_anim.Pos_Vel.Y = 0;
	}
	return CreatureEnt;
}

hBool CollideEntity_Better(pEntity EntA, pEntity EntB)
{
	vect_t		pos, dst, cut;
	float		dist;
	Face_t		*curr;

	if(!EntA || !EntB)
		return false;

	pos = EntB->ent_anim.Pos;
	dst.X = pos.X + (EntB->ent_anim.Pos_Vel.X * gFrameTime_msec);
	dst.Y = pos.Y + (EntB->ent_anim.Pos_Vel.Y * gFrameTime_msec);
	dst.Z = pos.Z + (EntB->ent_anim.Pos_Vel.Z * gFrameTime_msec);

	pos.X -= EntA->ent_anim.Pos.X;
	pos.Y -= EntA->ent_anim.Pos.Y;
	pos.Z -= EntA->ent_anim.Pos.Z;

	dst.X -= EntA->ent_anim.Pos.X;
	dst.Y -= EntA->ent_anim.Pos.Y;
	dst.Z -= EntA->ent_anim.Pos.Z;

	for(curr=EntA->Boundaries ; curr ; curr=curr->Next)
	{
		if(Intersect_Poly(&pos,&dst,curr,&cut,&dist))
			return true;
	}
	return false;
}

hBool CollideEntity(pEntity EntA, pEntity EntB, float factor)
{
	vect_t	vD;
	vect_t	radius;
	float	D;
	float	A;
	float	B;

	if(!EntA || !EntB)
		return false;

	vD.X = EntA->ent_anim.Pos.X - EntB->ent_anim.Pos.X;
	vD.Y = EntA->ent_anim.Pos.Y - EntB->ent_anim.Pos.Y;
	vD.Z = EntA->ent_anim.Pos.Z - EntB->ent_anim.Pos.Z;
	D = (float)Norme(vD);

	radius.X = EntA->Radius.X * EntA->ent_anim.Siz.X;
	radius.Y = EntA->Radius.Y * EntA->ent_anim.Siz.Y;
	radius.Z = EntA->Radius.Z * EntA->ent_anim.Siz.Z;
	A = (float)Norme(radius) * factor;

	radius.X = EntB->Radius.X * EntB->ent_anim.Siz.X;
	radius.Y = EntB->Radius.Y * EntB->ent_anim.Siz.Y;
	radius.Z = EntB->Radius.Z * EntB->ent_anim.Siz.Z;
	B = (float)Norme(radius) * factor;

	if(D < A+B)
		return true;

	return false;
}

void phy_BoundVelocity(vect_t *Vel, float MaxVel)
{
	double	Speed;
	double	NewSpeed;
	vect_t	velocity;

	velocity.X = Vel->X;
	velocity.Y = 0;
	velocity.Z = Vel->Z;

	Speed = Norme(velocity);
	if(Speed < MaxVel)
		return;

	NewSpeed = MaxVel / Speed;

	Vel->X *= (float)NewSpeed;
//	Vel->Y *= (float)NewSpeed; //
	Vel->Z *= (float)NewSpeed;
}

/************************************************************************
 *	Calibration des deplacements					*
 *									*
 *	Le modele d'origine raisonnait PAR IMAGE : chaque image	retirait*
 *	une constante a la vitesse, et l'entree en ajoutait une autre.	*
 *	Deux defauts, qui se sentaient tous les deux a la manette.	*
 *									*
 *	- Tout dependait du nombre d'images par seconde. Le manoir	*
 *	  tourne autour de 40 im/s, une map legere a 60 : on y glissait	*
 *	  une fois et demie plus longtemps sans avoir rien change.	*
 *									*
 *	- Le frottement etait LINEAIRE : la meme quantite retiree qu'on	*
 *	  aille vite ou lentement. Une surface reelle mord d'autant plus	*
 *	  qu'on la frotte vite ; c'est ce mordant qui donne la sensation	*
 *	  d'appui, et son absence qui donne la patinoire.		*
 *									*
 *	Les cvars restent les reglages ; elles alimentent desormais un	*
 *	modele en temps reel, a deux termes, IDENTIQUE pour le joueur et	*
 *	pour les creatures. Les gains ci-dessous ne servent qu'a		*
 *	retrouver l'echelle des valeurs deja reglees a la main.		*
 ************************************************************************/

// Le premier reglage mordait trop : on s'arretait en 130 ms, ce qui
// donne un personnage qui colle au sol et se coupe net. On desserre les
// trois gains ensemble — freiner plus doucement sans relancer plus fort
// reviendrait a rendre la reprise molle. Environ 210 ms pour couper
// l'allure, 130 ms pour la lancer : il reste un peu d'inertie, assez
// pour sentir le poids du personnage, pas assez pour patiner.
#define PHY_IMAGE_REF	16.6667f	// image de reference : 60 Hz
#define PHY_ACC_GAIN	1.8f		// l'acceleration doit maintenant
					// vaincre un frottement proportionnel
#define PHY_FROT_GAIN	8.0f		// terme de frottement proportionnel
#define PHY_ARRET	0.022f		// terme d'extinction, en fraction de
					// la vitesse de pointe de l'entite


// Pas de temps, ramene a une image de 60 Hz. Borne des deux cotes : un
// hoquet de chargement ne doit pas se traduire par un bond.
float phy_Pas()
{
	float	pas;

	pas = gFrameTime_msec * (1.0f / PHY_IMAGE_REF);

	if(pas < 0.15f)
		pas = 0.15f;
	if(pas > 4.0f)
		pas = 4.0f;

	return pas;
}


// Pose-t-on reellement les pieds sur quelque chose ?
//
// Ground_Type est renseigne a chaque image par Gravity(), a partir d'un
// vrai sondage sous l'entite. JumpPossible, lui, ne dit pas ce que son
// nom laisse croire : il est remis a VRAI des que la touche de saut
// n'est pas enfoncee (input.cpp), et il n'est JAMAIS mis a vrai pour une
// creature. S'y fier donnait au joueur le frottement du sol en plein vol
// — et aux monstres AUCUN frottement du tout, jamais : ils glissaient
// indefiniment sur leur elan des que l'IA cessait de pousser. C'est la
// cause principale du decalage de sensation entre eux et nous.
hBool phy_AuSol(pEntity Ent)
{
	if(!Ent)
		return false;

	return (Ent->Ground_Type != 0);
}


void phy_SlowMove(vect_t *Vel, float factor, float pointe)
{
	float	Speed;
	float	NewSpeed;
	float	perte;
	vect_t	velocity;

	velocity.X = Vel->X;
	velocity.Y = 0;
	velocity.Z = Vel->Z;

	Speed = (float)Norme(velocity);
	if(Speed < 0.00001f)
	{
		Vel->X = 0;
		Vel->Z = 0;
		return;
	}

	// Frottement en deux termes.
	//
	// Le terme PROPORTIONNEL mord d'autant plus qu'on va vite : c'est
	// lui qui rend la main des qu'on lache la touche. Le terme
	// D'EXTINCTION eteint la fin de course, que le proportionnel seul
	// ferait trainer sans fin en s'approchant de zero sans l'atteindre.
	//
	// L'extinction est prise en fraction de la vitesse de pointe de
	// l'entite, et non en valeur absolue : sinon une creature lente,
	// dont la vitesse de croisiere est du meme ordre que ce terme, se
	// retrouve freinee bien plus fort que le joueur et rampe. C'est
	// ainsi que tout le monde met le meme temps a demarrer et a
	// s'arreter, chacun vers SA vitesse.
	perte = (Speed * factor * PHY_FROT_GAIN + pointe * PHY_ARRET * factor
			* (1.0f / 0.020f)) * phy_Pas();

	NewSpeed = Speed - perte;
	if(NewSpeed < 0.0f)
		NewSpeed = 0.0f;

	// Sous ce seuil on ne rampe pas : on s'arrete net. Une vitesse
	// residuelle imperceptible suffit a faire deriver le personnage
	// contre un mur pendant qu'on vise.
	if(NewSpeed < pointe * 0.01f)
		NewSpeed = 0.0f;

	NewSpeed /= Speed;

	Vel->X *= NewSpeed;
//	Vel->Y *= NewSpeed; //
	Vel->Z *= NewSpeed;
}

void phy_SlowMove_2(vect_t *Vel, float factor)
{
	float	Speed;
	float	NewSpeed;
	vect_t	velocity;

	velocity.X = Vel->X;
	velocity.Y = 0;
	velocity.Z = Vel->Z;

	Speed = (float)Norme(velocity);
	if(!Speed)
		return;

	NewSpeed = Speed - factor * 0.005f;
	if(NewSpeed<0)
		NewSpeed=0;
	NewSpeed /= Speed;

	Vel->X *= NewSpeed;
//	Vel->Y *= NewSpeed;
	Vel->Z *= NewSpeed;
}

vect_t phy_Friction(pEntity Ent, vect_t speedvel)
{
	float	factor;
	float	pointe;
	hBool	sol;

	if(!Ent)
		return speedvel;

	sol = phy_AuSol(Ent);

	if(sol)
		factor = groundslow.value;
	else
		factor = airslow.value;

	pointe = phy_GetEntityMaxSpeed(Ent->entity_id, sol);

	phy_SlowMove(&speedvel, factor, pointe);
	return speedvel;
}

float phy_GetEntityMaxSpeed(int entid, hBool JumpPossible)
{
	float	factor;

	factor = maxspeed.value;
	if(entid == PERSO && gPlayerRun)
	{
		factor *= 1.5f;
	}
	else if(entid == ZEBAT)
	{
		// Ralenties : on ne lisait ni leur approche ni leurs
		// atterrissages.
		factor *= 0.50f;
	}
	else if(entid == DEPLA)
	{
		// Ralenti : il porte une arme et doit se lire comme une menace
		// qui approche, pas comme un sprinteur.
		factor *= 0.58f;
	}
	else if(entid == ZEMUMMY)
	{
		factor *= 0.60f;
	}
	else if(entid == MORBAK)
	{
		// Ralenties elles aussi : une araignee qui grimpe une paroi ne
		// se voit que si elle prend le temps de le faire.
		factor *= 0.55f;

		if(!gIsMultiplayer)
		{
			if(JumpPossible == false)
				factor *= 1.2f; // 2.0
		}
	}

	// Ralentissement d'ensemble, reglable en jeu. Le joueur en est
	// exclu : c'est l'allure des creatures qu'on regle, pas la sienne.
	if(entid != PERSO)
		factor *= monsterspeed.value;

	return factor;
}

vect_t phy_AdjustVelocity(int entity_id, hBool JumpPossible, vect_t speedvel)
{
	float	factor;

	factor = phy_GetEntityMaxSpeed(entity_id, JumpPossible);
	phy_BoundVelocity(&speedvel, factor);
	return speedvel;
}

pEntity phy_AdjustGravity(pEntity Ent)
{
	float	factor;

	factor = gravity.value * 0.0001f;
	Ent = Gravity(Ent, factor);
	return Ent;
}

vect_t phy_MoveVelocity(pEntity Ent, vect_t SpeedVel)
{
	if(!Ent)
		return SpeedVel;

	SpeedVel = phy_Friction(Ent, SpeedVel);						// WORLD FRICTION
	SpeedVel = phy_AdjustVelocity(Ent->entity_id, phy_AuSol(Ent), SpeedVel);	// ADJUST VELOCITY
	return SpeedVel;
}

hBool phy_IsVelocity(int entid)
{
	pEntity	Ent;

	Ent = o_FindEntity(entid);
	if(!Ent)
		return false;

	if(!Ent->ent_anim.Pos_Acc.X && !Ent->ent_anim.Pos_Acc.Y && !Ent->ent_anim.Pos_Acc.Z)
		return false;
	return true;
}

void phy_ResetVelocity(int entid)
{
	pEntity	Ent;

	Ent = o_FindEntity(entid);
	if(!Ent)
		return;

	if(!Ent->ent_anim.Pos_Acc.X && !Ent->ent_anim.Pos_Acc.Y && !Ent->ent_anim.Pos_Acc.Z)
		return;

	Ent->ent_anim.Pos_Acc.X = 0;
	Ent->ent_anim.Pos_Acc.Y = 0;
	Ent->ent_anim.Pos_Acc.Z = 0;
	return;
}

void phy_UpdateVelocity(pEntity CreatureEnt)
{
	if(!CreatureEnt)
		return;

	CreatureEnt->ent_anim.Pos_Vel.X += CreatureEnt->ent_anim.Pos_Acc.X;
	//CreatureEnt->ent_anim.Pos_Vel.Y += CreatureEnt->ent_anim.Pos_Acc.Y;
	CreatureEnt->ent_anim.Pos_Vel.Z += CreatureEnt->ent_anim.Pos_Acc.Z;
}

pEntity phy_UpdateMoves(pEntity CreatureEnt)
{
	float	factor;
	float	anglefactor;
	float	bobfactor;

	if(!CreatureEnt)
		return NULL;

	if(gIsMultiplayer && !gIsServer)
	{
		if(CreatureEnt->entity_id == MORBAK)
			goto no_grav;
		goto no_physic;
	}

	if(CreatureEnt->Timing == false && CreatureEnt->entity_id == ZEBAT)
		goto no_grav;

	// Une creature accrochee a une surface est pilotee entierement par
	// le code de surface : ni gravite, ni velocite, ni deplacement.
	//
	// Sauter la seule gravite ne suffisait pas. La suite recalcule la
	// velocite depuis l'acceleration de l'IA, qui pousse vers le
	// joueur, puis deplace la creature : elle etait donc arrachee de la
	// paroi juste apres y avoir ete plaquee, et replaquee a l'image
	// suivante. Vu de la salle, une vibration tres rapide — ce que
	// Julien a decrit.
	if(blockonly.value != 0.0f
		&& ((CreatureEnt->entity_id == MORBAK
			&& blk_MorbakAccrochee(CreatureEnt))
		|| (CreatureEnt->entity_id == ZEBAT
			&& blk_ZebatOccupee(CreatureEnt))))
	{
		CreatureEnt->ent_anim.Pos_Vel.X = 0.0f;
		CreatureEnt->ent_anim.Pos_Vel.Y = 0.0f;
		CreatureEnt->ent_anim.Pos_Vel.Z = 0.0f;
		CreatureEnt->ent_anim.Pos_Acc.X = 0.0f;
		CreatureEnt->ent_anim.Pos_Acc.Y = 0.0f;
		CreatureEnt->ent_anim.Pos_Acc.Z = 0.0f;
		goto no_physic;
	}

	CreatureEnt = phy_AdjustGravity(CreatureEnt);
	if(!CreatureEnt)
		return NULL;

no_grav:

	phy_UpdateVelocity(CreatureEnt);
	CreatureEnt->ent_anim.Pos_Vel = phy_MoveVelocity(CreatureEnt, CreatureEnt->ent_anim.Pos_Vel);
	MoveCreature(CreatureEnt, CreatureEnt->ent_anim.Pos_Vel);

	// Les monstres ne doivent plus traverser le joueur. Sans contact
	// ils le transpercent, se retrouvent derriere lui et deviennent
	// tres difficiles a frapper. Au contact, le monstre est arrete et
	// le joueur bouscule — assez pour le sentir, pas assez pour etre
	// projete.
	if(CreatureEnt->entity_id == MORBAK || CreatureEnt->entity_id == ZEBAT
		|| CreatureEnt->entity_id == SUBZERAT
		|| CreatureEnt->entity_id == ZEMUMMY)
	{
		pEntity	Joueur = o_FindEntity(PERSO);

		if(Joueur && Joueur != CreatureEnt && ProgramState == PS_GAME)
		{
			float	dx = CreatureEnt->ent_anim.Pos.X - Joueur->ent_anim.Pos.X;
			float	dz = CreatureEnt->ent_anim.Pos.Z - Joueur->ent_anim.Pos.Z;
			float	dy = CreatureEnt->ent_anim.Pos.Y - Joueur->ent_anim.Pos.Y;
			float	d = (float)sqrt(dx * dx + dz * dz);
			float	ecart = (Joueur->Radius.X + CreatureEnt->Radius.X) * 0.8f;
			float	hauteur = Joueur->Radius.Y + CreatureEnt->Radius.Y;

			// On ne separe que s'ils se chevauchent aussi en hauteur :
			// une chauve-souris qui passe au dessus de la tete n'a
			// aucune raison de bousculer quoi que ce soit.
			if(d > 0.01f && d < ecart && (float)fabs(dy) < hauteur)
			{
				float	ux = dx / d;
				float	uz = dz / d;
				float	chevauchement = ecart - d;

				// Le monstre encaisse toute la separation. Deplacer le
				// joueur d'autorite le ferait entrer dans un mur ; on
				// se contente de lui donner une impulsion, qui passera
				// par la detection de collision normale.
				if(chevauchement > 4.0f)
					chevauchement = 4.0f;

				CreatureEnt->ent_anim.Pos.X += ux * chevauchement;
				CreatureEnt->ent_anim.Pos.Z += uz * chevauchement;

				// Il perd son elan vers le joueur, sinon il repousse en
				// continu et vibre contre lui.
				CreatureEnt->ent_anim.Pos_Vel.X *= 0.25f;
				CreatureEnt->ent_anim.Pos_Vel.Z *= 0.25f;

				Joueur->ent_anim.Pos_Vel.X -= ux * 0.012f;
				Joueur->ent_anim.Pos_Vel.Z -= uz * 0.012f;
			}
		}
	}

no_physic:

	// Mesure de l'allure reelle. Les reglages de deplacement ne se jugent
	// pas a l'oeil : on veut voir la vitesse atteinte, l'etat du sol et
	// la duree de l'image, puisque c'est elle qui faussait tout.
	if(developer.value && CreatureEnt->entity_id == PERSO)
	{
		static float	tic = 0.0f;

		tic += gFrameTime_msec;

		if(tic > 500.0f)
		{
			vect_t	h;

			tic = 0.0f;
			h.X = CreatureEnt->ent_anim.Pos_Vel.X;
			h.Y = 0.0f;
			h.Z = CreatureEnt->ent_anim.Pos_Vel.Z;

			m_ConsPrint((char *)"phy: image %.1f ms, sol %d, vitesse %.4f / %.4f\n",
				gFrameTime_msec, (int)phy_AuSol(CreatureEnt),
				(float)Norme(h),
				phy_GetEntityMaxSpeed(PERSO, phy_AuSol(CreatureEnt)));
		}
	}

	if(developer.value)
	{
		//if(CreatureEnt->entity_id == PERSO)
		//g_DispString(14,"%f %f %f",CreatureEnt->ent_anim.Pos_Vel.X, CreatureEnt->ent_anim.Pos_Vel.Y,CreatureEnt->ent_anim.Pos_Vel.Z);
		g_DispString(14,"(%f %f %f) - (%f %f %f)", gCamera.Pos.X, gCamera.Pos.Y, gCamera.Pos.Z, gCamera.Rot.X, gCamera.Rot.Y, gCamera.Rot.Z);
	}

	// Camera_t
	if(ProgramState != PS_DIE)
	{
		switch(CreatureEnt->entity_id)
		{
			case DEPLA:
				if(gIsMultiplayer && !gIsServer)
				{
					pEntity	ServerEnt;

					ServerEnt = o_FindEntity(PERSO);
					if(!ServerEnt)
						return CreatureEnt;
					CreatureEnt->ent_anim.Pos = ServerEnt->ent_anim.Pos;
					CreatureEnt->ent_anim.Pos_Vel = ServerEnt->ent_anim.Pos_Vel;
					CreatureEnt->ent_anim.Rot = ServerEnt->ent_anim.Rot;
				}
			break;

			case MORBAK:
				if(gIsMultiplayer && !gIsServer)
				{
					gCamera.Pos.X = CreatureEnt->ent_anim.Pos.X;
					gCamera.Pos.Y = CreatureEnt->ent_anim.Pos.Y + (0.8f * CreatureEnt->Radius.Y);
					gCamera.Pos.Z = CreatureEnt->ent_anim.Pos.Z;
				
					gCamera.Rot.X = CreatureEnt->ent_anim.Rot.X;
					gCamera.Rot.Y = CreatureEnt->ent_anim.Rot.Y + 180.0f;
					gCamera.Rot.Z = CreatureEnt->ent_anim.Rot.Z;

					if(gCamera.Rot.Y > ROTMAX)
						gCamera.Rot.Y -= ROTMAX;
					else if(gCamera.Rot.Y < 0)
						gCamera.Rot.Y += ROTMAX;
				}
			break;

			case ZEBAT:
			break;

			case SUBZERAT:
			break;

			case ZEMUMMY:
			break;

			case PERSO:
				if(gIsMultiplayer && !gIsServer)
				{
					break;
				}
				if(gCameraShowTime)
					break;
				if(player_view.value)
				{
					gCamera.Pos.X = CreatureEnt->ent_anim.Pos.X;
					gCamera.Pos.Y = CreatureEnt->ent_anim.Pos.Y + (0.8f * CreatureEnt->Radius.Y);
					gCamera.Pos.Z = CreatureEnt->ent_anim.Pos.Z;
					
					gCamera.Rot.X = CreatureEnt->ent_anim.Rot.X;
					gCamera.Rot.Y = CreatureEnt->ent_anim.Rot.Y + 180.0f;
					gCamera.Rot.Z = CreatureEnt->ent_anim.Rot.Z;

					if(gCamera.Rot.Y > ROTMAX)
						gCamera.Rot.Y -= ROTMAX;
					else if(gCamera.Rot.Y < 0)
						gCamera.Rot.Y += ROTMAX;

					if(!gPlayerRun)
					{
						factor = 500.0f;
						bobfactor = 0.75f; // 1.5
						anglefactor = 0.72f; // 360/500.0f
					}
					else
					{
						factor = 300.0f;
						bobfactor = 1.0f; // 2
						anglefactor = 1.20f; // 360/300.0f
					}

					if(CreatureEnt->JumpPossible == false)
						bobfactor = 0;

					if(gPlayerWalkTime >= factor)
						gPlayerWalkTime = 0;

					gPlayerBobWalkstep = bobfactor * Sin(gPlayerWalkTime * anglefactor);
					gCamera.Pos.Y += gPlayerBobWalkstep;
				}
			break;
		}
	}
	return CreatureEnt;
}

// Origine de tir imposee pour le prochain Launch. Sans elle un
// projectile part du centre de la creature ; avec elle, il peut partir
// de la gueule de son arme. Elle est consommee par le tir qui suit, pour
// qu'aucun autre n'en herite par megarde.
vect_t	phy_TirOrigine;
float	phy_TirAuteur = 0.0f;
hBool	phy_TirOrigineValide = false;


void Launch(pEntity CreatureEnt, int id, float Speed)
{
	ANIMENTITY	anim;
	ANIMENTITY	anim2;
	float		ReloadValue;
	vect_t		ProjectileStartPos;
	vect_t		ProjectileStartVel;
	float		tromb_prec = 0.004f;

	if(!CreatureEnt)
		return;

	// CHEAT MODE
	if(gCheatMode_monsterbomb)
	{
		if(	id == TOILE ||
			id == DEPLASPIKE ||
			id == SPIKE)
		{
			switch(rand()%3)
			{
				case 0:
				id = BOMBE;
				break;

				case 1:
			//	id = SPINE;
				break;

				case 2:
			//	id = FLECHE;
				break;
			}
		}
	}

	// on annule le tir quand on est en train d'afficher le resultat du duel
	if(gIsMultiplayer && gMultiPodium)
		return;

	if(!gIsMultiplayer)
	if(game_MatrixMode && CreatureEnt->entity_id != PERSO)
		return;

	if(CreatureEnt->ReloadTime>0)
	{
		return;
	}
	else
	{
		ReloadValue = WEAPON_RELOADTIME;
	}

	if(CreatureEnt->entity_id == PERSO)
	{
		if(game_ToutArme())
		{
			game_fleches = 100;
			game_bombes = 100;
			game_roquettes = 100;
			game_bullet = 100;
		}

		switch(gPlayerHasGun)
		{
			case 2:
			{
				ReloadValue = WEAPON_RELOADTIME;
				CreatureEnt->ReloadTime=ReloadValue;

				if(game_fleches==0)
				{
					ds_PlaySound(5);
					return;
				}
				else
				{
					gPlayerGunRecul = 2000.0f;
					ds_PlaySound(2);
					game_fleches--;
				}
			}
			break;

			case 3:
			{
				ReloadValue = WEAPON_RELOADTIME;
				CreatureEnt->ReloadTime=ReloadValue;

				if(game_bombes==0)
				{
					ds_PlaySound(5);
					return;
				}
				else
				{
					gPlayerGunRecul = 3600.0f;
					ds_PlaySound(13);
					game_bombes--;
				}
			}
			break;

			case 4:
			{
				ReloadValue = TROMBLON_RELOADTIME;
				CreatureEnt->ReloadTime = ReloadValue;

				if(game_bullet==0)
				{
					ds_PlaySound(5);
					return;
				}
				else
				{
					gPlayerGunRecul = 4000.0f; //2300.0f;
					ds_PlaySound(29);
					game_bullet--;
				}
			}
			break;

			// Le lance roquettes : recharge plus lente et recul plus
			// fort que le lance bombes, pour que sa puissance se paie.
			case 5:
			{
				ReloadValue = TROMBLON_RELOADTIME * 1.6f;
				CreatureEnt->ReloadTime = ReloadValue;

				if(game_roquettes==0)
				{
					ds_PlaySound(5);
					return;
				}
				else
				{
					gPlayerGunRecul = 5200.0f;
					ds_PlaySound(13);
					game_roquettes--;
				}
			}
			break;

			default:
			return;
		}
	}

	CreatureEnt->fxTime_msec = 0;

	// En reseau, le tir du joueur local doit partir aussi chez les
	// autres. On n'envoie pas le projectile : on incremente un compteur
	// que l'etat transporte, et chacun rejoue ce qui lui manque.
	if(CreatureEnt->entity_id == PERSO || CreatureEnt->entity_id == MORBAK)
		if(net_EstAvatarDistant(CreatureEnt) == false)
			net_udp_DeclareTir(gPlayerHasGun);

	CreatureEnt->ReloadTime=ReloadValue;
	o_ClearAnimFields(&anim);

	// L'AUTEUR du tir, marque une fois pour toutes.
	//
	// Le moteur ne retient de son tireur que le TYPE d'entite, ce qui
	// ne distingue pas deux invites : ils portent la meme morbak. Sans
	// marque, un tir mortel ne saurait a qui crediter le point.
	//
	// Pose ICI, apres l'effacement et avant le choix du projectile, elle
	// vaut pour les neuf sortes de munitions d'un coup — les marquer une
	// par une reviendrait a en oublier une.
	anim.id_list = phy_TirAuteur;
	phy_TirAuteur = 0.0f;

	if(CreatureEnt->entity_id != PERSO)
	{
		if(phy_TirOrigineValide)
			ProjectileStartPos = phy_TirOrigine;
		else
			ProjectileStartPos = CreatureEnt->ent_anim.Pos;
	}
	else
		ProjectileStartPos = gCamera.Pos;

	phy_TirOrigineValide = false;

	if(id == DEPLASPIKE)
	{
		ProjectileStartPos.Y += 10.0f;
		anim.Rot.Y = cam_RotationCycle(CreatureEnt->ent_anim.Rot.Y + 180.0f);
	}
	else if(id == TOILE)
	{
		anim.Rot.Y = cam_RotationCycle(CreatureEnt->ent_anim.Rot.Y + 180.0f);

		// Elle s'ouvre plus vite : une toile qui s'etale se voit
		// arriver, une toile qui grandit lentement passe inapercue.
		anim.Siz_Vel.X = 0.034f;
		anim.Siz_Vel.Y = 0.034f;
		anim.Siz_Vel.Z = 0.034f;
	}
	else
	{
		anim.Rot.X = cam_RotationCycle(-CreatureEnt->ent_anim.Rot.Z + (float)randInt(-2,3));
		anim.Rot.Y = cam_RotationCycle(CreatureEnt->ent_anim.Rot.Y + 90.0f);
		anim.Rot.Z = cam_RotationCycle(-CreatureEnt->ent_anim.Rot.X + (float)randInt(-2,3));
	}

	ProjectileStartVel.X = Sin(CreatureEnt->ent_anim.Rot.Y) * Cos(CreatureEnt->ent_anim.Rot.X) * Speed;
	ProjectileStartVel.Y = Sin(CreatureEnt->ent_anim.Rot.X) * Speed;
	ProjectileStartVel.Z = Cos(CreatureEnt->ent_anim.Rot.Y) * Cos(CreatureEnt->ent_anim.Rot.X) * Speed;

	switch(id)
	{
		case FLECHE:
		anim.Pos = ProjectileStartPos;
		anim.Pos.X += randInt(-5,5);
		anim.Pos.Z += randInt(-5,5);
		anim.Pos_Vel = ProjectileStartVel;

		if(gIsMultiplayer)
		{
			if(gIsServer)
			{
				//net_NetLaunchEnt(id, CreatureEnt->entity_id, anim.Pos, anim.Rot, ProjectileStartVel, true);
			}
			else
			{
				//net_NetLaunchEnt(id, CreatureEnt->entity_id, anim.Pos, anim.Rot, ProjectileStartVel, false);
				break;
			}
		}

		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);
		break;

		case SPINE:
			// HACK
		if(gIsMultiplayer)
			break;

		// recul du tromblon
	//	CreatureEnt->ent_anim.Pos_Acc.X -= ProjectileStartVel.X * 5.0f;
	//	CreatureEnt->ent_anim.Pos_Acc.Z -= ProjectileStartVel.Z * 5.0f;

		// fum�e de l'explosion du tromblon
		if(game_MatrixMode == false)
		{
			o_ClearAnimFields(&anim2);
			anim2.Pos.X = ProjectileStartPos.X + ProjectileStartVel.X * 13;
			anim2.Pos.Y = ProjectileStartPos.Y + ProjectileStartVel.Y * 13;
			anim2.Pos.Z = ProjectileStartPos.Z + ProjectileStartVel.Z * 13;
			anim2.Pos_Vel.Y = 0.0018f;
			anim2.Siz.X = 6;
			anim2.Siz.Y = 6;
			anim2.Siz.Z = 6;
			anim2.Siz_Vel.X = 0.0014f;
			anim2.Siz_Vel.Y = 0.0014f;
			anim2.Siz_Vel.Z = 0.0014f;
		//	anim2.Rot.X = cam_RotationCycle( -CreatureEnt->ent_anim.Rot.X );
		//	anim2.Rot.Y = CreatureEnt->ent_anim.Rot.Y;
		//	anim2.Rot.Z = 0;
			o_AddEntityToList(SMOKE,-1,anim2,false);
		}

		anim.Pos = ProjectileStartPos;

		ProjectileStartVel.X *= 0.75f;
		ProjectileStartVel.Y *= 0.75f;
		ProjectileStartVel.Z *= 0.75f;

		anim.Pos_Vel = ProjectileStartVel;
		anim.Pos_Vel.X += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Y += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Z += (float)randInt(-20,20) * tromb_prec;
		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);

		anim.Pos_Vel = ProjectileStartVel;
		anim.Pos_Vel.X += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Y += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Z += (float)randInt(-20,20) * tromb_prec;
		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);

		anim.Pos_Vel = ProjectileStartVel;
		anim.Pos_Vel.X += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Y += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Z += (float)randInt(-20,20) * tromb_prec;
		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);

		anim.Pos_Vel = ProjectileStartVel;
		anim.Pos_Vel.X += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Y += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Z += (float)randInt(-20,20) * tromb_prec;
		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);

		anim.Pos_Vel = ProjectileStartVel;
		anim.Pos_Vel.X += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Y += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Z += (float)randInt(-20,20) * tromb_prec;
		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);

		anim.Pos_Vel = ProjectileStartVel;
		anim.Pos_Vel.X += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Y += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Z += (float)randInt(-20,20) * tromb_prec;
		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);

		anim.Pos_Vel = ProjectileStartVel;
		anim.Pos_Vel.X += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Y += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Z += (float)randInt(-20,20) * tromb_prec;
		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);

		anim.Pos_Vel = ProjectileStartVel;
		anim.Pos_Vel.X += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Y += (float)randInt(-20,20) * tromb_prec;
		anim.Pos_Vel.Z += (float)randInt(-20,20) * tromb_prec;
		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);
		break;

		default:
		anim.Pos = ProjectileStartPos;
		anim.Pos_Vel = ProjectileStartVel;

		if(gIsMultiplayer)
		{
			if(gIsServer)
			{
				//net_NetLaunchEnt(id, CreatureEnt->entity_id, anim.Pos, anim.Rot, ProjectileStartVel, true);
			}
			else
			{
				//net_NetLaunchEnt(id, CreatureEnt->entity_id, anim.Pos, anim.Rot, ProjectileStartVel, false);
				break;
			}
		}

		o_AddEntityToList(id,CreatureEnt->entity_id,anim,false);
		break;
	}
}

void JumpEntity(pEntity Entity)
{
	if(!Entity)
		return;
	if(!Entity->JumpPossible)
		return;

	Entity->ent_anim.Pos_Vel.Y = jumpstep.value;

	if(Entity->entity_id == PERSO)
	{
		ds_PlaySound(9);
	}
}

void JumpCreature(int id)
{
	pEntity		CreatureEnt;

	CreatureEnt = o_FindEntity(id);
	JumpEntity(CreatureEnt);
}

// Poussee d'une entite pendant l'image, dans la loi commune.
//
// Le joueur et les creatures utilisaient deux formules sans rapport :
// celle des creatures multipliait par le temps ecoule, celle du joueur
// non, et les gains n'avaient pas la meme echelle. D'ou deux allures qui
// ne se ressemblaient pas. La montee en vitesse est desormais reglee sur
// la vitesse de pointe de l'entite : chacun met le MEME TEMPS a lancer
// sa propre allure, et le meme temps a l'eteindre. C'est cela, et non
// l'egalite des vitesses, qui fait que les deplacements se repondent.
float phy_Poussee(pEntity Ent)
{
	float	factor;
	float	pointe;
	hBool	sol;

	if(!Ent)
		return 0.0f;

	sol = phy_AuSol(Ent);

	if(sol)
		factor = groundacc.value;
	else
		factor = airacc.value;

	factor *= PHY_ACC_GAIN * phy_Pas();

	if(Ent->entity_id == PERSO)
		return factor;

	pointe = phy_GetEntityMaxSpeed(Ent->entity_id, sol);

	if(maxspeed.value > 0.0001f)
		factor *= pointe / maxspeed.value;

	return factor;
}

void MoveEntity_Forward(pEntity Entity)
{
	float	factor;
	vect_t	acceleration;

	if(!Entity)
		return;

//	if(Entity->JumpPossible)
//		ds_PlaySound3D(22,Entity->ent_anim.Pos,Entity->ent_anim.Pos_Vel);

	factor = phy_Poussee(Entity);

	acceleration.X = Sin(Entity->ent_anim.Rot.Y) * factor;
	acceleration.Y = 0;
	acceleration.Z = Cos(Entity->ent_anim.Rot.Y) * factor;
	

	Entity->ent_anim.Pos_Vel.X += acceleration.X;
	Entity->ent_anim.Pos_Vel.Y += acceleration.Y;
	Entity->ent_anim.Pos_Vel.Z += acceleration.Z;
}

void MoveCreature(pEntity CreatureEnt, vect_t MoveStep)
{
	vect_t	Dest;
	vect_t	v;
	CTRACE	ClipTrace;
	float	val;

	if(!CreatureEnt)
		return;

	if(MoveStep.X == 0 && MoveStep.Z == 0)
		return;

	MoveStep.X *= gFrameTime_msec;
	MoveStep.Y *= gFrameTime_msec;
	MoveStep.Z *= gFrameTime_msec;

	Dest.X = CreatureEnt->ent_anim.Pos.X + MoveStep.X;
	Dest.Y = CreatureEnt->ent_anim.Pos.Y ;//+ MoveStep.Y;
	Dest.Z = CreatureEnt->ent_anim.Pos.Z + MoveStep.Z;
        

	ClipTrace.Response = true;
	ClipTrace.NoRadius = false;
	ClipTrace.DontUnstuck = false;
	ClipTrace.ellipsoid = CreatureEnt->Radius;
	ClipTrace.Ent = CreatureEnt;
	ClipTrace.IsPlan = false;

	// hack
	if(gMapIntro && CreatureEnt->entity_id == ZEBAT)
	{
		CreatureEnt->ent_anim.Pos = Dest;
		goto no_col;
	}

	col_Handle(&CreatureEnt->ent_anim.Pos,Dest,&ClipTrace);
	CreatureEnt->SolidSpace = ClipTrace.solidspace;
        
no_col:
        
	if(phy_BoundPos(&CreatureEnt->ent_anim.Pos))
	{
		CreatureEnt->ent_anim.Rot.Y += 20;
		CreatureEnt->ent_anim.Rot.Y = cam_RotationCycle(CreatureEnt->ent_anim.Rot.Y);
	}

	if(	CreatureEnt->entity_id == DEPLA		||
		CreatureEnt->entity_id == ZEBAT		||
		CreatureEnt->entity_id == MORBAK	||
		CreatureEnt->entity_id == SUBZERAT	||
		CreatureEnt->entity_id == ZEMUMMY)
	{
		// HACK : pas de feinte d'IA des monstres en mode multiplayer
		if(gIsMultiplayer)
			return;

		if(ClipTrace.IsPlan)
		{
			v.Y = 0;
			v.Z = Cos(CreatureEnt->ent_anim.Rot.Y);
			v.X = Sin(CreatureEnt->ent_anim.Rot.Y);

			val = PdtScalaire(&ClipTrace.Plan.VecteurNormal,&v);

			if(val < 0)
			{
				v.X = ClipTrace.impact.X - CreatureEnt->ent_anim.Pos.X;
				v.Y = ClipTrace.impact.Y - CreatureEnt->ent_anim.Pos.Y;
				v.Z = ClipTrace.impact.Z - CreatureEnt->ent_anim.Pos.Z;
		
				val = 1.0f - PdtScalaire(&ClipTrace.Plan.VecteurNormal,&v);
				val *= 90.0f;

				//CreatureEnt->IA_wallAngle = (1.0f - PdtScalaire(&ClipTrace.Plan.VecteurNormal,&v)) * 90.0f;
				CreatureEnt->ent_anim.Rot.Y += val * 0.5f;
			}
		}
	}
}

int IsGround_UnderCreature(pEntity CreatureEnt, float factor)
{
	CTRACE	ctrace;
	vect_t	Pos;
	vect_t	Dest;

	if(!CreatureEnt)
		return false;

	if(CreatureEnt->ent_anim.Pos_Vel.Y == 0)
	{
		Pos = CreatureEnt->ent_anim.Pos;

		Dest = Pos;
		Dest.Y = Pos.Y - 5.0f; // 10

	//	Dest.Y = Pos.Y + (CreatureEnt->ent_anim.Pos_Vel.Y * gFrameTime_msec);


		ctrace.Response = false;
		ctrace.NoRadius = false;
		ctrace.DontUnstuck = true;
		ctrace.Ent = CreatureEnt;
		ctrace.ellipsoid = CreatureEnt->Radius;
		col_Handle(&Pos,Dest,&ctrace);
		CreatureEnt->SolidSpace = ctrace.solidspace;
		if(ctrace.col)
		{
			if(ctrace.type == 0)
				return JOKER;
			else
				return ctrace.type;
		}
	}

	CreatureEnt->ent_anim.Pos_Acc.Y = -(factor * gFrameTime_msec); // hack
	CreatureEnt->ent_anim.Pos_Vel.Y -= (factor * gFrameTime_msec);

	Pos = CreatureEnt->ent_anim.Pos;
	Dest = Pos;
	Dest.Y = Pos.Y + (CreatureEnt->ent_anim.Pos_Vel.Y * gFrameTime_msec);

	ctrace.Response = false;
	ctrace.NoRadius = false;
	ctrace.DontUnstuck = false;
	ctrace.ellipsoid = CreatureEnt->Radius;
	ctrace.Ent = CreatureEnt;
	col_Handle(&Pos,Dest,&ctrace);
	CreatureEnt->SolidSpace = ctrace.solidspace;
	if(ctrace.col)
	{
		if(CreatureEnt->entity_id == PERSO)
		if(CreatureEnt->ent_anim.Pos_Vel.Y < -0.5f)
		{
			PlayerHurt(CreatureEnt, (int)((-CreatureEnt->ent_anim.Pos_Vel.Y-0.5f) * 80.0f));
			if(game_heart <= 0)
			{
				ds_PlaySound3D(53, CreatureEnt->ent_anim.Pos, CreatureEnt->ent_anim.Pos);
			}
		}

		CreatureEnt->ent_anim.Pos_Vel.Y = 0;
	}
		
	CreatureEnt->ent_anim.Pos = ctrace.impact;

	if(ctrace.col)
	{
		if(ctrace.type == 0)
			return JOKER;
		else
			return ctrace.type;
	}
	return false;
}

hBool IsGround2_UpCreature(pEntity CreatureEnt)
{
	vect_t	Pos;
	vect_t	Dest;
	CTRACE	ctrace;

	if(!CreatureEnt)
		return false;

	Pos = CreatureEnt->ent_anim.Pos;
	Dest = Pos;
	Dest.Y = Pos.Y + 5.0f;
	
	ctrace.Response = false;
	ctrace.NoRadius = false;
	ctrace.DontUnstuck = true;
	ctrace.ellipsoid = CreatureEnt->Radius;
	ctrace.Ent = CreatureEnt;
	col_Handle(&Pos,Dest,&ctrace);
	if(ctrace.col)
		return true;
	else
		return false;
}

hBool IsGround_UpCreature(pEntity CreatureEnt)
{
	vect_t	Pos;
	vect_t	Dest;
	CTRACE	ctrace;

	if(!CreatureEnt)
		return false;
	if(CreatureEnt->ent_anim.Pos_Vel.Y <= 0)
		return false;

	Pos = CreatureEnt->ent_anim.Pos;

	Dest.X = Pos.X;
	Dest.Y = Pos.Y + CreatureEnt->ent_anim.Pos_Vel.Y * gFrameTime_msec;
	Dest.Z = Pos.Z;
	
	ctrace.Response = false;
	ctrace.NoRadius = false;
//	if(CreatureEnt->entity_id == PERSO)
		ctrace.DontUnstuck = false;
//	else
//		ctrace.DontUnstuck = true;
	ctrace.ellipsoid = CreatureEnt->Radius;
	ctrace.Ent = CreatureEnt;
	col_Handle(&Pos,Dest,&ctrace);
	CreatureEnt->SolidSpace = ctrace.solidspace;
	if(ctrace.col)
		return true;
	else
		return false;
}

hBool IsEntity_UnderCreature(pEntity CreatureEnt, pEntity Ent)
{
	return false;
}

hBool IsEntity_UpperCreature(pEntity CreatureEnt, pEntity Ent)
{
	return false;
}


