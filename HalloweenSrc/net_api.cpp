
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

static int	net_tirs_vus[NET_MAX_JOUEURS];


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
static void net_RejoueTirs(const net_joueur_t *j, pEntity Avatar)
{
	int	manques;
	int	id;
	int	k;

	if(!Avatar || j->slot < 0 || j->slot >= NET_MAX_JOUEURS)
		return;

	// Premiere vue de ce joueur : on prend son compteur comme reference
	// sans rien rejouer, sinon on tirerait tout son historique.
	if(net_tirs_vus[j->slot] == 0 && j->tirs > 0)
	{
		net_tirs_vus[j->slot] = j->tirs;
		return;
	}

	manques = j->tirs - net_tirs_vus[j->slot];

	if(manques <= 0)
		return;

	net_tirs_vus[j->slot] = j->tirs;

	if(manques > 3)
		manques = 3;

	id = net_ProjectileDeArme(j->arme);

	if(id < 0)
		return;

	for(k = 0; k < manques; k++)
		Launch(Avatar, id, 1.0f);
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
		if(j == NULL || j->vivant == 0)
		{
			if(Avatar)
			{
				o_RemoveEntityFromList(Avatar);
				net_tirs_vus[slot] = 0;
			}
			continue;
		}

		if(!Avatar)
		{
			ANIMENTITY	anim;
			int		apparence;

			// L'hote se montre en depla, les invites en morbak.
			apparence = (j->entity_id == PERSO) ? DEPLA : MORBAK;

			o_ClearAnimFields(&anim);
			anim.id_list = id;
			anim.Pos.X = j->x;
			anim.Pos.Y = j->y;
			anim.Pos.Z = j->z;

			o_AddEntityToList(apparence, apparence, anim, false);

			Avatar = o_FindEntityFromID(id);

			if(!Avatar)
				continue;

			m_ConsPrint((char *)"net: avatar du slot %d cree\n", slot);
		}

		// Position et orientation viennent du reseau, telles quelles.
		// Aucune interpolation pour l'instant : a 20 envois par
		// seconde le pas se voit un peu, et c'est le premier
		// raffinement a apporter quand deux machines seront la.
		Avatar->ent_anim.Pos.X = j->x;
		Avatar->ent_anim.Pos.Y = j->y;
		Avatar->ent_anim.Pos.Z = j->z;
		Avatar->ent_anim.Rot.X = j->rx;
		Avatar->ent_anim.Rot.Y = j->ry;
		Avatar->ent_anim.Rot.Z = j->rz;

		// La vitesse reste nulle : c'est le reseau qui deplace cette
		// entite, pas la physique. La laisser courir la ferait deriver
		// entre deux paquets, puis sauter en arriere au suivant.
		Avatar->ent_anim.Pos_Vel.X = 0.0f;
		Avatar->ent_anim.Pos_Vel.Y = 0.0f;
		Avatar->ent_anim.Pos_Vel.Z = 0.0f;

		Avatar->Monster_Life = (float)j->vie;

		net_RejoueTirs(j, Avatar);
	}
}
