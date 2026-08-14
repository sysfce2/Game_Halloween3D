
#include "alloween.h"
#include "net_udp.h"



//NSpGameReference        _gameReference = NULL;
hBool                           _response;
hBool                           _approved;
//HANDLE                          hReceiveThread = NULL;
//HANDLE                          hSendThread = NULL;
//LPVOID                          lpParameter;
//LPVOID                          lpParameter2;
dword                           dwIdReceiveThread = 0;
dword                           dwIdSendThread = 0;
//DWORD WINAPI            net_Process2(LPVOID lpThreadParameter);
//DWORD WINAPI            net_Process(LPVOID lpThreadParameter);
char                            gNetBitKeys;
char                            gNetBitKeys_back;
uint                            gSV_FrameID;
uint                            gCL_FrameID;
int                                     gSV_score;
int                                     gCL_score;


void    net_SendServerScores()
{
}

void    net_SendClientHurt(int health)
{
}

void    net_NetLaunchEnt(int entid, int launcherid, vect_t startpos, vect_t rot, vect_t vel, short IsServer)
{
}

void    net_DispNetInfos()
{
}

void    net_LagometerProcess()
{
}

// Le socket est ouvert par sv_Create ou cl_Create ; net_Init ne sert
// plus qu'a marquer l'entree en partie.
void    net_Init()
{
}

void    net_UnInit()
{
	net_udp_Ferme();
}
		
void    net_StopMultiplayer()
{
	net_udp_Ferme();
}

void    net_SendVectorState(pEntity Ent, int vstate)
{
}

void    net_RemoveClientEnt(pEntity Ent)
{
}

void    net_DispPodium()
{
}

hBool 	cl_Create()
{
	return net_udp_ClientOuvre();
}

void	cl_Destroy()
{
	net_udp_Ferme();
}


void sv_Create()
{
	net_udp_ServeurOuvre();
}

void sv_Destroy()
{
	net_udp_Ferme();
}




/************************************************************************
 *	Les autres joueurs, dans le monde local				*
 *									*
 *	La couche UDP livre des positions ; encore faut-il que le jeu	*
 *	les incarne. On entretient une entite par joueur distant, creee	*
 *	a son arrivee, deplacee a chaque image, retiree a son depart.	*
 *									*
 *	Quelle apparence ? Celle que le jeu s'etait deja choisie :	*
 *	l'hote est le chasseur, les invites sont des morbaks. Un invite	*
 *	voit donc l'hote sous les traits d'un DEPLA, et non d'un PERSO,	*
 *	pour une raison tres concrete : o_FindEntity(PERSO) doit	*
 *	continuer a designer SON propre joueur, sans ambiguite.	*
 ************************************************************************/

// Identifiant reserve aux avatars distants. On se sert du meme mecanisme
// que la table de reapparition, id_list, plutot que d'un tableau de
// pointeurs : une entite peut etre liberee ailleurs, un pointeur garde
// deviendrait pendouillant.
#define NET_ID_AVATAR	900000.0f

// L'arme portee par un joueur distant, dans la meme plage : elle est
// ainsi ecartee de l'IA et du ramassage par net_EstAvatarDistant, au
// meme titre que la creature qui la porte.
#define NET_ID_ARME	(NET_ID_AVATAR + 32.0f)

static int	net_tirs_vus[NET_MAX_JOUEURS];


/************************************************************************
 *	Lissage des avatars distants					*
 *									*
 *	Les positions arrivent vingt fois par seconde, le jeu en
 *	dessine soixante : posee telle quelle, la creature avance par
 *	sauts de trois images. On garde donc les DEUX dernieres
 *	positions connues et on se place entre elles.
 *									*
 *	On part de la position AFFICHEE et non de la derniere recue :
 *	si un paquet arrive avant la fin du trajet precedent, repartir
 *	de la cible produirait un a-coup en arriere.
 ************************************************************************/

typedef struct
{
	int	vu;		// dernier compteur traite
	vect_t	pos0, pos1;
	vect_t	rot0, rot1;
	float	t0;		// horloge a la reception de pos1
	float	duree;		// intervalle observe entre deux paquets
	hBool	amorce;

} net_lissage_t;

static net_lissage_t	net_lisse[NET_MAX_JOUEURS];

// Remanence de l'animation d'attaque, en millisecondes.
static float		net_attaque[NET_MAX_JOUEURS];

// Tangage du regard, retire du corps et rendu a l'arme.
static float		net_tangage[NET_MAX_JOUEURS];


static float net_Horloge2()
{
	static long	origine = -1;

	if(origine < 0)
		origine = disp_GetClock();

	return (float)(disp_GetClock() - origine);
}


// Interpolation d'un angle par le PLUS COURT chemin.
//
// De 350 a 10 degres, la difference brute vaut -340 : la creature ferait
// presque un tour complet a l'envers pour aller la ou il suffisait de
// tourner de vingt degres.
static float net_LerpAngle(float a, float b, float k)
{
	float	d = b - a;

	while(d > 180.0f)	d -= 360.0f;
	while(d < -180.0f)	d += 360.0f;

	return a + d * k;
}


// Range une position recue, et rend la position a afficher maintenant.
static void net_Lissage(int slot, const net_joueur_t *j,
			vect_t *pos, vect_t *rot)
{
	net_lissage_t	*L = &net_lisse[slot];
	float		maintenant = net_Horloge2();
	float		k;

	if(L->amorce == false || j->maj == 0)
	{
		L->amorce = true;
		L->vu = j->maj;
		L->pos0.X = L->pos1.X = j->x;
		L->pos0.Y = L->pos1.Y = j->y;
		L->pos0.Z = L->pos1.Z = j->z;
		L->rot0.X = L->rot1.X = j->rx;
		L->rot0.Y = L->rot1.Y = j->ry;
		L->rot0.Z = L->rot1.Z = j->rz;
		L->t0 = maintenant;
		L->duree = 50.0f;
	}
	else if(j->maj != L->vu)
	{
		// Nouvel etat : le trajet en cours devient le point de depart,
		// pris la ou il en est reellement.
		float	ecoule = maintenant - L->t0;

		if(L->duree > 0.0f)
		{
			k = ecoule / L->duree;
			if(k < 0.0f) k = 0.0f;
			if(k > 1.0f) k = 1.0f;
		}
		else
			k = 1.0f;

		L->pos0.X = L->pos0.X + (L->pos1.X - L->pos0.X) * k;
		L->pos0.Y = L->pos0.Y + (L->pos1.Y - L->pos0.Y) * k;
		L->pos0.Z = L->pos0.Z + (L->pos1.Z - L->pos0.Z) * k;
		L->rot0.X = net_LerpAngle(L->rot0.X, L->rot1.X, k);
		L->rot0.Y = net_LerpAngle(L->rot0.Y, L->rot1.Y, k);
		L->rot0.Z = net_LerpAngle(L->rot0.Z, L->rot1.Z, k);

		L->pos1.X = j->x;
		L->pos1.Y = j->y;
		L->pos1.Z = j->z;
		L->rot1.X = j->rx;
		L->rot1.Y = j->ry;
		L->rot1.Z = j->rz;

		// L'intervalle est MESURE, pas suppose : il suit la cadence
		// reelle, qui varie avec la charge et la latence. Borne des deux
		// cotes, sans quoi une coupure d'une seconde ferait glisser la
		// creature au ralenti pendant tout ce temps.
		L->duree = ecoule;
		if(L->duree < 20.0f)	L->duree = 20.0f;
		if(L->duree > 300.0f)	L->duree = 300.0f;

		L->t0 = maintenant;
		L->vu = j->maj;
	}

	k = (L->duree > 0.0f) ? (maintenant - L->t0) / L->duree : 1.0f;

	if(k < 0.0f) k = 0.0f;
	if(k > 1.0f) k = 1.0f;	// pas d'extrapolation : on prefere une
				// creature qui attend a une creature qui
				// traverse un mur avant de revenir

	pos->X = L->pos0.X + (L->pos1.X - L->pos0.X) * k;
	pos->Y = L->pos0.Y + (L->pos1.Y - L->pos0.Y) * k;
	pos->Z = L->pos0.Z + (L->pos1.Z - L->pos0.Z) * k;

	rot->X = net_LerpAngle(L->rot0.X, L->rot1.X, k);
	rot->Y = net_LerpAngle(L->rot0.Y, L->rot1.Y, k);
	rot->Z = net_LerpAngle(L->rot0.Z, L->rot1.Z, k);
}


hBool net_EstAvatarDistant(pEntity Ent)
{
	if(!Ent)
		return false;

	return (Ent->ent_anim.id_list >= NET_ID_AVATAR
		&& Ent->ent_anim.id_list < NET_ID_AVATAR + 64.0f);
}


// Le projectile que lance une arme donnee. Meme table que le tir local,
// dans input.cpp : si l'une change, l'autre doit suivre.
static int net_ProjectileDeArme(int arme)
{
	switch(arme)
	{
		case 2:	return FLECHE;
		case 3:	return BOMBE;
		case 4:	return SPINE;
		case 5:	return ROQUETTE;
		default: return -1;
	}
}


// Rejoue les tirs manques.
//
// Le compteur ne fait que monter : sa PROGRESSION donne le nombre de
// coups partis depuis la derniere fois. Un paquet perdu ne perd donc pas
// le tir, il le retarde. On borne la rafale : apres une coupure longue,
// rejouer trente roquettes d'un coup serait pire que de les oublier.
static hBool net_RejoueTirs(const net_joueur_t *j, pEntity Avatar)
{
	int	manques;
	int	id;
	int	k;

	if(!Avatar || j->slot < 0 || j->slot >= NET_MAX_JOUEURS)
		return false;

	// Premiere vue de ce joueur : on prend son compteur comme reference
	// sans rien rejouer, sinon on tirerait tout son historique.
	if(net_tirs_vus[j->slot] == 0 && j->tirs > 0)
	{
		net_tirs_vus[j->slot] = j->tirs;
		return false;
	}

	manques = j->tirs - net_tirs_vus[j->slot];

	if(manques <= 0)
		return false;

	net_tirs_vus[j->slot] = j->tirs;

	if(manques > 3)
		manques = 3;

	id = net_ProjectileDeArme(j->arme);

	if(id < 0)
		return false;

	// Le projectile part de l'ARME, pas du nombril.
	//
	// phy_TirOrigine est le mecanisme prevu par le moteur pour cela :
	// le depla s'en sert deja pour tirer depuis la gueule de son
	// tromblon plutot que depuis son centre. On lui donne la position
	// de l'arme portee, qui est justement placee la ou il faut.
	{
		pEntity	Arme = o_FindEntityFromID(NET_ID_ARME
					+ (float)j->slot);

		if(Arme)
		{
			phy_TirOrigine = Arme->ent_anim.Pos;
			phy_TirOrigineValide = true;
		}
	}

	for(k = 0; k < manques; k++)
		Launch(Avatar, id, 1.0f);

	return true;
}


// L'entite d'une arme, d'apres le numero que le joueur annonce.
static int net_EntiteDeArme(int arme)
{
	switch(arme)
	{
		case 1:	return SABRE;
		case 2:	return GUN1;
		case 3:	return GUN2;
		case 4:	return GUN3;
		case 5:	return GUN4;
	}

	return -1;
}


// Pose l'arme du joueur distant : DANS LA MAIN quand la creature en a
// une, au dessus de la tete sinon.
//
// Le depla porte son tromblon a la main droite, et le moteur sait deja
// ou elle se trouve : msk_PositionOs rend la position d'un os nomme,
// c'est ainsi que le depla vise avec sa propre arme. On s'en sert pour
// y accrocher celle du joueur.
//
// La morbak n'a pas de main : lui coller un lance roquettes sous le
// ventre ne dirait rien. Au dessus de la tete, l'arme se lit comme un
// attribut du joueur, ce qu'elle est.
static void net_PoseArme(int slot, const net_joueur_t *j, pEntity Avatar)
{
	float	id = NET_ID_ARME + (float)slot;

	// LE DEPLA passe par le mecanisme du moteur.
	//
	// gl_ArmeSurOs accroche deja une arme du jeu a la main droite du
	// depla, correctement posee et suivant l'animation : c'est ainsi
	// qu'il porte son tromblon. Lui greffer une entite de plus a cote
	// revenait a refaire, moins bien, un travail deja fait. D'ou le
	// manche qui traversait le corps.
	//
	// On se contente donc de LUI DIRE quelle arme tenir, et elle change
	// au meme endroit du bras quand le joueur change d'arme.
	if(Avatar->entity_id == DEPLA)
	{
		pEntity	vieille = o_FindEntityFromID(id);

		if(vieille)
			o_RemoveEntityFromList(vieille);

		Avatar->mst_arme = net_EntiteDeArme(j->arme);

		if(Avatar->mst_arme < 0)
			Avatar->mst_arme = 0;

		return;
	}
	pEntity	Arme;
	int	voulue = net_EntiteDeArme(j->arme);

	vect_t	decal;
	float	sin_y, cos_y;

	// UNE SEULE arme par joueur.
	//
	// o_FindEntityFromID rend toujours le PREMIER porteur de cet
	// identifiant : un doublon glisse derriere lui resterait invisible
	// a la recherche, immobile, et s'accumulerait. On parcourt donc la
	// liste entiere plutot que de se fier a la recherche.
	{
		pEntity	Ent, suivant;
		int	vus = 0;

		for(Ent = gEntitiesList; Ent; Ent = suivant)
		{
			suivant = Ent->Next;

			if(Ent->ent_anim.id_list != id)
				continue;
			if(Ent->player_holded)
				continue;

			vus++;

			if(vus > 1)
			{
				o_RemoveEntityFromList(Ent);
				m_ConsPrint((char *)"net: arme en double retiree "
					"(slot %d)\n", slot);
			}
		}
	}

	Arme = o_FindEntityFromID(id);

	// Arme changee : on jette l'ancienne plutot que d'essayer de la
	// transformer.
	if(Arme && Arme->entity_id != voulue)
	{
		o_RemoveEntityFromList(Arme);
		Arme = NULL;
	}

	if(voulue < 0)
	{
		if(Arme)
			o_RemoveEntityFromList(Arme);
		return;
	}

	if(!Arme)
	{
		ANIMENTITY	anim;

		o_ClearAnimFields(&anim);
		anim.id_list = id;
		anim.Pos = Avatar->ent_anim.Pos;

		o_AddEntityToList(voulue, -1, anim, false);

		Arme = o_FindEntityFromID(id);

		if(!Arme)
			return;
	}

	decal.X = 0.0f;
	decal.Y = Avatar->Radius.Y * 2.0f;
	decal.Z = 0.0f;

	// Calage fin, a l'oeil.
	//
	// La position d'un os donne le point d'accroche, pas la pose de
	// l'objet : un manche se tient par son milieu, un canon pointe vers
	// l'avant, et chaque modele a son propre repere. Cela ne se calcule
	// pas, cela se regarde. D'ou ces reglages, sur le modele de gunhand*
	// qui existe deja pour l'arme tenue en vue subjective.
	decal.X += netarmex.value;
	decal.Y += netarmey.value;
	decal.Z += netarmez.value;

	// Le decalage est exprime dans le repere de la creature : il faut
	// le faire tourner avec elle, sinon l'arme reste plantee au nord
	// pendant que son porteur se retourne.
	sin_y = Sin(Avatar->ent_anim.Rot.Y);
	cos_y = Cos(Avatar->ent_anim.Rot.Y);

	Arme->ent_anim.Pos.X = Avatar->ent_anim.Pos.X
			+ decal.X * cos_y + decal.Z * sin_y;
	Arme->ent_anim.Pos.Y = Avatar->ent_anim.Pos.Y + decal.Y;
	Arme->ent_anim.Pos.Z = Avatar->ent_anim.Pos.Z
			- decal.X * sin_y + decal.Z * cos_y;

	// Le cap, plus le tangage du regard.
	//
	// C'est le moteur lui meme qui donne la correspondance : dans
	// Launch, un projectile part avec Rot.Y + 90 et Rot.Z = -Rot.X. Le
	// decalage de quatre-vingt-dix degres fait passer l'elevation de
	// l'axe X a l'axe Z ; on suit la meme regle plutot que d'en deviner
	// une autre.
	Arme->ent_anim.Rot.Y = Avatar->ent_anim.Rot.Y + netarmerot.value;
	Arme->ent_anim.Rot.X = 0.0f;
	Arme->ent_anim.Rot.Z = net_tangage[slot] * netarmetang.value;

	Arme->ent_anim.Siz.X = netarmesize.value;
	Arme->ent_anim.Siz.Y = netarmesize.value;
	Arme->ent_anim.Siz.Z = netarmesize.value;
	Arme->ent_anim.Rot_Vel.Y = 0.0f;
	Arme->ent_anim.Pos_Vel.X = 0.0f;
	Arme->ent_anim.Pos_Vel.Y = 0.0f;
	Arme->ent_anim.Pos_Vel.Z = 0.0f;
	Arme->IsGravity = false;
}


// Retire l'arme d'un joueur parti.
static void net_OteArme(int slot)
{
	pEntity	Arme = o_FindEntityFromID(NET_ID_ARME + (float)slot);

	if(Arme)
		o_RemoveEntityFromList(Arme);
}


void net_AvatarsProcess()
{
	int	slot;

	if(net_udp_Actif() == false)
		return;

	// Pas d'avatars hors partie, et surtout pas PENDANT un chargement.
	//
	// Le pompage reseau vit dans gl_SwapBuffer, qui est aussi traverse
	// par les images dessinees pendant le chargement des textures : on
	// y touchait la liste des entites avant qu'elle existe. C'est le
	// meme piege que le champ d'herbe, seme sur une grille encore vide.
	if(ProgramState != PS_GAME)
		return;

	for(slot = 0; slot < NET_MAX_JOUEURS; slot++)
	{
		const net_joueur_t	*j = net_udp_Joueur(slot);
		float			id = NET_ID_AVATAR + (float)slot;
		pEntity			Avatar = o_FindEntityFromID(id);

		// Parti, ou jamais venu : on retire son enveloppe.
		//
		// On ne retire PLUS sur vivant = 0. Un joueur annonce un
		// avatar mort le temps de charger sa map ou de traverser un
		// menu : detruire l'enveloppe a ce moment la, puis la recreer
		// au paquet suivant, faisait clignoter la creature et remettait
		// son lissage a zero a chaque fois. Le journal montrait
