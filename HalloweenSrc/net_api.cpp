
#include "alloween.h"
#include "net_udp.h"
#include "bspfile.h"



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


// Le tangage du regard d'un avatar reseau, en degres.
//
// Zero pour tout le reste : une creature du jeu ne leve pas son arme
// vers le ciel. Le rendu en a besoin pour incliner l'arme posee sur la
// tete, et il ne connait rien du reseau — d'ou cet acces par l'entite.
float net_TangageDe(pEntity Ent)
{
	int	slot;

	if(net_EstAvatarDistant(Ent) == false)
		return 0.0f;

	slot = (int)(Ent->ent_anim.id_list - NET_ID_AVATAR);

	if(slot < 0 || slot >= NET_MAX_JOUEURS)
		return 0.0f;

	return net_tangage[slot];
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

	// La PREMIERE vue d'un joueur ne rejoue rien : son compteur porte
	// tous les coups tires avant notre arrivee, et les faire partir
	// d'un coup n'aurait aucun sens.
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

	// LA MASSUE ne lance rien : elle porte, ou elle ne porte pas.
	//
	// C'est la VICTIME qui en juge, comme pour les tirs : sa position
	// chez elle fait foi, celle qu'on interpole n'est qu'une
	// approximation. Le frappeur, lui, ne fait qu'annoncer son geste.
	if(j->arme == 1)
	{
		pEntity	Moi = o_FindEntity(PERSO);
		float	portee;
		vect_t	ecart;

		if(!Moi)
			return false;

		ecart.X = Moi->ent_anim.Pos.X - Avatar->ent_anim.Pos.X;
		ecart.Y = Moi->ent_anim.Pos.Y - Avatar->ent_anim.Pos.Y;
		ecart.Z = Moi->ent_anim.Pos.Z - Avatar->ent_anim.Pos.Z;

		portee = (Moi->Radius.X + Avatar->Radius.X) * 1.4f;

		if(ecart.X * ecart.X + ecart.Y * ecart.Y + ecart.Z * ecart.Z
			> portee * portee)
			return true;

		net_TueurEnCours = j->slot;
		fx_ColorScreen(100, 0.5f, 1, 0.2f, 0.2f, false);
		PlayerHurt(Moi, 40);
		net_TueurEnCours = -1;

		return true;
	}

	id = net_ProjectileDeArme(j->arme);

	if(id < 0)
		return false;

	// Le projectile part de l'ARME, pas du nombril.
	//
	// L'arme n'est plus une entite qu'on pourrait interroger : elle est
	// dessinee au dessus de la tete, a une hauteur que le rendu et la
	// galerie tirent tous deux de o_HauteurArmeTete. On prend la meme,
	// sans quoi le trait partirait d'ailleurs que l'arme qu'on voit.
	if(Avatar->entity_id != DEPLA)
	{
		phy_TirOrigine = Avatar->ent_anim.Pos;
		phy_TirOrigine.Y += o_HauteurArmeTete(Avatar->entity_id);
		phy_TirOrigineValide = true;
	}

	for(k = 0; k < manques; k++)
	{
		// La cadence a DEJA ete imposee chez le tireur.
		//
		// Launch refuse de partir tant que ReloadTime n'est pas retombe.
		// Or un avatar distant est ecarte de tout traitement, GunProcess
		// compris — et c'est GunProcess qui fait redescendre ce compteur.
		// Il restait donc arme a vie apres le premier coup : le premier
		// tir passait, tous les suivants disparaissaient sans un mot.
		//
		// Ce n'est pas a nous de reguler ici. Le compteur reseau dit
		// qu'un coup est parti ; il doit partir.
		Avatar->ReloadTime = 0.0f;

		// L'ELEVATION du tir, le temps du coup.
		//
		// La vitesse du projectile se calcule a partir de Rot.X de son
		// tireur. Or on force ce Rot.X a zero sur les avatars, et pour
		// une bonne raison : sinon leur corps se coucherait quand le
		// joueur regarde le ciel. Les tirs partaient donc toujours a
		// l'horizontale, quoi que vise leur auteur.
		//
		// On le pose juste pour Launch et on le retire aussitot. Rien ne
		// dessine entre les deux, le corps ne le verra pas.
		// De QUI vient ce tir. Voir NET_ID_TIR.
		phy_TirAuteur = NET_ID_TIR + (float)j->slot;

		Avatar->ent_anim.Rot.X = net_TangageDe(Avatar);
		Launch(Avatar, id, 1.0f);
		Avatar->ent_anim.Rot.X = 0.0f;
	}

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
	pEntity	vieille = o_FindEntityFromID(id);

	// L'arme n'est plus une ENTITE, elle est dessinee.
	//
	// Une entite posee a cote de la creature devait etre placee,
	// tournee, mise a l'echelle et nettoyee a la main — quatre choses
	// que gl_ArmeSurTete fait deja, et mieux, puisqu'elle corrige aussi
	// l'axe propre au modele et le recentre sur sa boite englobante.
	// C'est ce que la galerie faisait depuis le debut ; le jeu, lui,
	// bricolait des angles d'Euler et sortait la massue en travers.
	//
	// Ne reste ici qu'a DIRE quelle arme, comme pour le depla. Un seul
	// chemin desormais, donc plus d'ecart possible entre les deux.
	if(vieille)
		o_RemoveEntityFromList(vieille);

	// Les mains vides restent vides : le negatif dit le vide, zero
	// disant seulement « pas encore choisi ».
	Avatar->mst_arme = net_EntiteDeArme(j->arme);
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
	if(ProgramState != PS_GAME || gChargementEnCours)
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
		// � avatar du slot 1 cree � trois fois de suite pour un seul
		// joueur. On ne retire que si la place est reellement libre.
		if(j == NULL)
		{
			if(Avatar)
			{
				o_RemoveEntityFromList(Avatar);
				net_OteArme(slot);
				net_tirs_vus[slot] = 0;
				net_lisse[slot].amorce = false;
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
			{
				static int	plainte = 0;

				// L'echec etait silencieux : on repartait a l'image
				// suivante sans rien dire, et l'avatar n'apparaissait
				// jamais sans qu'on sache pourquoi.
				if(plainte < 3)
				{
					plainte++;
					m_ConsPrint((char *)"net: avatar slot %d IMPOSSIBLE "
						"(apparence %d, monstres %d, cvar monster %d)\n",
						slot, apparence, gNumberOfMonsters,
						(int)monster.value);
				}
				continue;
			}

			m_ConsPrint((char *)"net: avatar du slot %d cree\n", slot);
		}

		// Position et orientation viennent du reseau, telles quelles.
		// Aucune interpolation pour l'instant : a 20 envois par
		// seconde le pas se voit un peu, et c'est le premier
		// raffinement a apporter quand deux machines seront la.
		{
			vect_t	pos, rot;

			net_Lissage(slot, j, &pos, &rot);

			Avatar->ent_anim.Pos = pos;

			// Le corps ne prend QUE le cap.
			//
			// On lui posait la rotation entiere, tangage compris :
			// un joueur qui regardait le sol semblait se coucher, et
			// le ciel le mettait sur le dos. Or lever les yeux ne
			// couche personne : c'est l'arme qui pointe, pas le
			// corps.
			Avatar->ent_anim.Rot.X = 0.0f;
			Avatar->ent_anim.Rot.Y = rot.Y;
			Avatar->ent_anim.Rot.Z = 0.0f;

			// Le tangage est mis de cote pour l'arme, qui en a besoin.
			net_tangage[slot] = rot.X;
		}

		// La vitesse reste nulle : c'est le reseau qui deplace cette
		// entite, pas la physique. La laisser courir la ferait deriver
		// entre deux paquets, puis sauter en arriere au suivant.
		Avatar->ent_anim.Pos_Vel.X = 0.0f;
		Avatar->ent_anim.Pos_Vel.Y = 0.0f;
		Avatar->ent_anim.Pos_Vel.Z = 0.0f;

		Avatar->Monster_Life = (float)j->vie;

		// L'ANIMATION.
		//
		// L'IA est volontairement court-circuitee pour les avatars
		// distants : c'est elle qui les ferait courir apres nous entre
		// deux paquets. Mais c'est aussi elle qui changeait leurs
		// animations et faisait avancer le squelette. Coupee, la
		// creature glissait sur le sol, figee dans sa pose de repos.
		//
		// On la remplace par la seule chose qu'on sache vraiment : le
		// deplacement observe. S'il bouge, il court ; sinon il attend.
		{
			net_lissage_t	*L = &net_lisse[slot];
			Model		*model;
			float		dx, dy, dz, d;
			int		anim;

			model = (Avatar->entity_id == MORBAK)
				? &gModel_morbak : &gModel_depla;

			dx = L->pos1.X - L->pos0.X;
			dy = L->pos1.Y - L->pos0.Y;
			dz = L->pos1.Z - L->pos0.Z;
			d = dx * dx + dy * dy + dz * dz;

			// L'attaque prime, et tient quelques instants : un tir
			// dure moins qu'une image sur le reseau, et sans cette
			// remanence il ne se verrait jamais.
			if(net_attaque[slot] > 0.0f)
			{
				net_attaque[slot] -= gFrameTime_msec;
				anim = MSK_ATTACK;
			}
			else if(d > 1.0f)
				anim = MSK_RUN;
			else
				anim = MSK_THINK;

			msk_ChangeAnim(Avatar, model, anim);
			Model_advanceAnimation(Avatar, model);
		}

		// Un avatar qui ne se declare pas vivant garde sa place et sa
		// derniere position connue, mais ne rejoue pas de tirs.
		if(j->vivant == 0)
			continue;

		net_PoseArme(slot, j, Avatar);

		if(net_RejoueTirs(j, Avatar))
			net_attaque[slot] = 450.0f;
	}
}


/************************************************************************
 *	Entrer en partie quand le reseau est pret			*
 *									*
 *	Se connecter ne suffit pas : tant que les deux machines restent	*
 *	dans leur menu, elles se parlent sans rien avoir a se montrer.	*
 *	Il faut donc que l'ouverture d'une partie, ou l'acceptation par	*
 *	un hote, fasse ENTRER dans le monde.				*
 *									*
 *	Le manoir central, parce que c'est la qu'il y a de la place,	*
 *	des reperes et des creatures. Chacun entre des qu'il est pret,	*
 *	sans attendre l'autre : c'est plus simple, et cela laisse a	*
 *	chaque machine le temps de charger a son rythme.		*
 *									*
 *	Les creatures et le cycle jour / nuit restent actifs : une	*
 *	arene vide n'aurait plus rien du jeu.				*
 ************************************************************************/

// Renvoie faux tant que ce n'est pas le moment d'entrer.
hBool net_EntreEnPartie()
{
	// Deja dedans : rien a faire, et c'est un succes.
	if(ProgramState == PS_GAME)
		return true;

	// On n'entre QUE depuis un menu pose et stable.
	//
	// Entrer pendant la sequence de demarrage ne tenait pas : le jeu
	// achevait son amorcage APRES nous et reposait son menu par dessus,
	// annulant l'entree en silence. L'hote se croyait en partie, se
	// declarait mort faute d'etre en PS_GAME, et l'invite ne voyait
	// jamais personne. Le symptome etait a l'autre bout de la chaine.
	if(ProgramState != PS_PRES && ProgramState != PS_MODEJEU
		&& ProgramState != PS_BOOTMAP)
		return false;

	// Le chronometre part ICI, pas a l'ouverture du port.
	//
	// Entre l'ouverture et l'entree dans le manoir il s'ecoule le temps
	// d'un chargement, et l'hote aurait deja mange une minute avant que
	// quiconque ait pose un pied dans la carte.
	net_udp_LancePartie();

	m_ConsPrint((char *)"net: entree en partie sur le manoir\n");

	game_CheckMapCompleted();

	// On charge le manoir DIRECTEMENT, sans passer par PS_INTROMAP.
	//
	// Cet etat commence par l'ecran de presentation d'origine, logo et
	// fondu compris, sauf si la cvar bootmap est armee. En reseau cela
	// n'a pas de sens : l'autre joueur est deja dans le monde et vous
	// attend pendant que defile une introduction.
	game_LoadMap(-1);
	Story_SetText(0);
	game_StopCameraShow();

	// Et l'on entre pour de bon.
	//
	// Le demarrage direct (cvar bootmap) charge le manoir puis REVIENT
	// au menu, qui vient se poser sur la map : c'est voulu en solo, ou
	// le decor sert de fond a la presentation. En reseau il faut
	// traverser ce menu, pas s'y arreter, sans quoi les deux joueurs se
	// retrouvent connectes chacun devant son ecran d'accueil.
	ProgramState = PS_GAME;
	gMenu_InitFirstSel = false;

	m_ConsPrint((char *)"net: en jeu, etat %d\n", (int)ProgramState);

	return true;
}


// Demande d'entree, servie PLUS TARD.
//
// On ne charge JAMAIS une map depuis ici.
//
// net_PretProcess est appele depuis gl_SwapBuffer, c'est-a-dire au
// milieu du dessin d'une image. Or charger une map dessine elle meme
// des ecrans d'attente, qui appellent gl_SwapBuffer, qui rappelle ce
// pompage, qui recharge la map : le jeu se figeait, une image dessinee
// puis plus rien. C'est ce qui a fait echouer hostnet hier, et ce qui
// empechait l'invite d'entrer aujourd'hui : le meme defaut, vu de deux
// endroits.
//
// On se contente donc de lever un drapeau ; la boucle de jeu le servira
// entre deux images, la ou charger une map est legitime.
static hBool	net_demande = false;


void net_PretProcess()
{
	static hBool	servi = false;

	if(net_udp_Actif() == false)
	{
		servi = false;
		net_demande = false;
		return;
	}

	if(servi)
		return;

	// L'hote entre des l'ouverture ; l'invite attend d'avoir sa place,
	// sans quoi il chargerait la map pour se voir refuser ensuite.
	if(net_udp_MonSlot() < 0)
		return;

	servi = true;
	net_demande = true;
}


// A appeler depuis la boucle de jeu, ENTRE deux images.
void net_EntreeDifferee()
{
	// La conversation se lit AVANT que le jeu ne consulte le clavier :
	// voir net_ChatProcess.
	net_ChatProcess();

	if(net_demande == false)
		return;

	if(net_EntreEnPartie())
		net_demande = false;
}


// Le code de la partie, affiche EN JEU.
//
// Il ne vivait que sur l'ecran du menu, que l'hote quitte aussitot pour
// entrer dans le manoir : une fois dedans, il n'avait plus aucun moyen
// de lire le code qu'il doit communiquer. C'est le genre d'oubli qui ne
// se voit qu'a l'usage, l'information etant bien la, une seconde plus
// tot, sur un ecran qu'on ne reverra pas.
//
// Il s'efface des qu'un invite est entre : il n'a plus d'utilite, et le
// haut de l'ecran est precieux.
void net_DispCode()
{
	const char	*code;
	const char	*mot;
	int		ligne = 2;

	if(net_udp_Actif() == false)
		return;
	if(ProgramState != PS_GAME || gChargementEnCours)
		return;

	mot = net_udp_Message();

	// Tant qu'on est seul, le code prend toute la place : c'est la
	// seule chose a faire, le communiquer.
	if(net_udp_NbJoueurs() <= 1)
	{
		code = net_udp_Code();

		if(code && *code)
		{
			char	espace[32];
			int	i, n = 0;

			for(i = 0; code[i] && n < (int)sizeof(espace) - 3; i++)
			{
				espace[n++] = code[i];
				if(code[i + 1])
					espace[n++] = ' ';
			}
			espace[n] = 0;

			g_DispCenterString(14, ligne++,
				(char *)"CODE DE LA PARTIE");
			g_DispCenterString(14, ligne++, (char *)"[  %s  ]",
				espace);
		}
		// Sans code — partie directe — il n'y a rien a communiquer,
		// donc rien a afficher. L'etat de la couche reseau restait la,
		// et « mode jeu, etat 18 » ne veut rien dire pour qui joue.
		else
			;

		g_DispCenterString(14, ligne++,
			(char *)"en attente d'un joueur...");
		return;
	}

	// A PLUSIEURS, plus rien ici.
	//
	// On y listait qui etait present, et l'etat technique de la couche
	// reseau par dessus. Le bandeau porte desormais les noms ET les
	// scores : repeter les noms en haut de l'ecran ne disait rien de
	// plus, et l'etat interne n'a rien a faire sous les yeux d'un
	// joueur — il reste dans le journal, ou on le lit quand on le
	// cherche.
}


/************************************************************************
 *	Le pseudo, au dessus de la creature				*
 *									*
 *	Un joueur porte l'apparence d'un monstre : rien ne le distingue
 *	des araignees de l'IA, qui sont huit sur le terrain. On ne sait
 *	donc pas sur qui l'on tire.
 *									*
 *	Il n'existe pas de texte en trois dimensions dans ce moteur, et
 *	en fabriquer un serait disproportionne. On projette donc la
 *	position de la creature a l'ecran, comme le ferait un viseur, et
 *	l'on ecrit en deux dimensions a l'endroit obtenu.
 ************************************************************************/

//======================================================================
//	LA CONVERSATION
//======================================================================

// Les dernieres lignes dites, et l'heure a laquelle elles sont arrivees.
//
// Un anneau plutot qu'une liste : on ne garde que ce qui est encore
// lisible a l'ecran, et rien a liberer.
#define NET_CHAT_LIGNES		6
#define NET_CHAT_DUREE		12000.0f

static char	net_chat_texte[NET_CHAT_LIGNES][NET_NOM_MAX + NET_CHAT_MAX];
static float	net_chat_heure[NET_CHAT_LIGNES];
static int	net_chat_tete = 0;

// La ligne en cours de frappe.
static hBool	net_chat_ouvert = false;
static char	net_chat_saisie[NET_CHAT_MAX];
static float	net_chat_repos = 0.0f;


void net_chat_Recoit(const char *nom, const char *texte)
{
	if(texte == NULL || texte[0] == 0)
		return;

	snprintf(net_chat_texte[net_chat_tete], NET_NOM_MAX + NET_CHAT_MAX,
		"%s: %s", (nom && nom[0]) ? nom : "?", texte);

	net_chat_heure[net_chat_tete] = disp_GetClock();
	net_chat_tete = (net_chat_tete + 1) % NET_CHAT_LIGNES;
}


hBool net_ChatOuvert()
{
	return net_chat_ouvert;
}


// Une touche, une lettre.
//
// Meme mecanique que la saisie du nom dans le menu : on interroge l'etat
// du clavier avec un temps de repos, faute d'une file de caracteres dans
// ce moteur. La touche morte evite qu'un appui d'un dixieme de seconde
// n'ecrive six fois la meme lettre.
static void net_ChatFrappe()
{
	int	n = (int)strlen(net_chat_saisie);
	int	i;

	if(net_chat_repos > 0.0f)
	{
		net_chat_repos -= gFrameTime_msec;
		return;
	}

	if(IN_IsPressed(SDL_SCANCODE_BACKSPACE) && n > 0)
	{
		net_chat_saisie[n - 1] = 0;
		net_chat_repos = 120.0f;
		return;
	}

	if(n >= NET_CHAT_MAX - 1)
		return;

	if(IN_IsPressed(SDL_SCANCODE_SPACE) && n > 0)
	{
		net_chat_saisie[n] = ' ';
		net_chat_saisie[n + 1] = 0;
		net_chat_repos = 120.0f;
		return;
	}

	for(i = 0; i < 26; i++)
	if(IN_IsPressed((unsigned short)(SDL_SCANCODE_A + i)))
	{
		net_chat_saisie[n] = (char)('A' + i);
		net_chat_saisie[n + 1] = 0;
		net_chat_repos = 120.0f;
		return;
	}

	for(i = 0; i < 9; i++)
	if(IN_IsPressed((unsigned short)(SDL_SCANCODE_1 + i)))
	{
		net_chat_saisie[n] = (char)('1' + i);
		net_chat_saisie[n + 1] = 0;
		net_chat_repos = 120.0f;
		return;
	}
}


// A appeler UNE fois par image, AVANT que le jeu ne lise le clavier.
//
// L'ordre compte : la ligne ouverte, on efface les touches en sortant,
// pour que le jeu n'y voie rien. Sans cela on tirerait, sauterait et
// changerait d'arme en ecrivant — les memes touches servent aux deux.
void net_ChatProcess()
{
	static hBool	t_tenue = false;
	static hBool	entree_tenue = false;

	if(net_udp_Actif() == false || ProgramState != PS_GAME)
	{
		net_chat_ouvert = false;
		return;
	}

	if(net_chat_ouvert == false)
	{
		// T ouvre la ligne. Sur RELACHEMENT : sinon le T de l'appui
		// s'ecrirait aussitot dans la ligne qu'il vient d'ouvrir.
		if(IN_IsPressed(SDL_SCANCODE_T))
			t_tenue = true;
		else if(t_tenue)
		{
			t_tenue = false;
			net_chat_ouvert = true;
			net_chat_saisie[0] = 0;
			net_chat_repos = 150.0f;
		}
		return;
	}

	if(IN_IsPressed(SDL_SCANCODE_ESCAPE))
	{
		net_chat_ouvert = false;
		net_chat_saisie[0] = 0;
		IN_OublieTouches();
		return;
	}

	if(IN_IsPressed(SDL_SCANCODE_RETURN)
	|| IN_IsPressed(SDL_SCANCODE_KP_ENTER))
		entree_tenue = true;
	else if(entree_tenue)
	{
		entree_tenue = false;
		net_chat_ouvert = false;

		if(net_chat_saisie[0])
			net_udp_EnvoieChat(net_chat_saisie);

		net_chat_saisie[0] = 0;
		IN_OublieTouches();
		return;
	}

	net_ChatFrappe();

	// Le jeu ne doit RIEN voir de ce qu'on tape.
	IN_OublieTouches();
}


// En bas a gauche.
//
// g_DispString prend une POLICE en premier argument, pas une ligne, et
// avance son propre compteur : je lui donnais le numero de ligne comme
// taille de caractere, et tout venait s'empiler en haut sur le compteur
// d'images. g_DispStringLine est celle qui pose ou l'on veut.
//
// L'ecran fait 480 unites de haut et g_Disp compte les lignes depuis le
// HAUT, a raison d'une hauteur de police chacune : a treize, il en tient
// trente-six. Les sept dernieres sont les notres.
#define NET_CHAT_POLICE		13
#define NET_TEMPS_POLICE	24
#define NET_TEMPS_LIGNE		1
#define NET_SCORE_LIGNE		4
#define NET_CHAT_LIGNE0		28

void net_ChatDraw()
{
	float	maintenant = disp_GetClock();
	int	i;
	int	ligne = NET_CHAT_LIGNE0;

	if(net_udp_Actif() == false || ProgramState != PS_GAME)
		return;

	for(i = 0; i < NET_CHAT_LIGNES; i++)
	{
		int	k = (net_chat_tete + i) % NET_CHAT_LIGNES;

		if(net_chat_texte[k][0] == 0)
			continue;
		if(maintenant - net_chat_heure[k] > NET_CHAT_DUREE)
			continue;

		g_DispStringLine(NET_CHAT_POLICE, ligne++,
			(char *)"%s", net_chat_texte[k]);
	}

	// La ligne en cours toujours au MEME endroit, sous les autres : une
	// invite de saisie qui se deplace au gre des messages recus se
	// cherche du regard a chaque fois.
	if(net_chat_ouvert)
		g_DispStringLine(NET_CHAT_POLICE, NET_CHAT_LIGNE0 + NET_CHAT_LIGNES,
			(char *)"> %s_", net_chat_saisie);
}


//======================================================================
//	LA FIN DE LA PARTIE
//======================================================================

// Duree du tableau final, avant de rendre la main au menu.
#define NET_FIN_DUREE		9000.0f

static float	net_fin_debut = 0.0f;

// Le tableau est FIGE a l'instant de la fin.
//
// On ferme le reseau pour que personne ne continue a jouer pendant qu'on
// lit les scores — mais alors il n'y a plus d'etat a interroger. On en
// prend donc une copie avant de couper.
static char	net_fin_nom[NET_MAX_JOUEURS][NET_NOM_MAX];
static int	net_fin_score[NET_MAX_JOUEURS];
static int	net_fin_nb = 0;


void net_FinPartieProcess()
{
	float	reste;

	if(net_fin_debut > 0.0f)
	{
		if(disp_GetClock() - net_fin_debut < NET_FIN_DUREE)
			return;

		// Le temps de lecture ecoule : retour au choix du mode.
		net_fin_debut = 0.0f;
		net_fin_nb = 0;
		ProgramState = PS_MODEJEU;
		return;
	}

	if(net_udp_Actif() == false || ProgramState != PS_GAME)
		return;

	reste = net_udp_TempsRestant();

	// Negatif : aucune limite en cours. Ce n'est PAS une fin.
	if(reste < 0.0f || reste > 0.0f)
		return;

	{
		int	slot;

		net_fin_nb = 0;

		for(slot = 0; slot < NET_MAX_JOUEURS; slot++)
		{
			const net_joueur_t	*j = net_udp_Joueur(slot);

			if(j == NULL)
				continue;

			strncpy(net_fin_nom[net_fin_nb], j->nom, NET_NOM_MAX - 1);
			net_fin_nom[net_fin_nb][NET_NOM_MAX - 1] = 0;
			net_fin_score[net_fin_nb] = j->score;
			net_fin_nb++;
		}

		// Et NOUS, que net_udp_Joueur ne rend jamais : il ne parle que
		// des autres. Sans cela le vainqueur pouvait manquer au tableau.
		if(net_fin_nb < NET_MAX_JOUEURS)
		{
			strncpy(net_fin_nom[net_fin_nb], net_clname.string,
				NET_NOM_MAX - 1);
			net_fin_nom[net_fin_nb][NET_NOM_MAX - 1] = 0;
			net_fin_score[net_fin_nb] = net_udp_MonScore();
			net_fin_nb++;
		}
	}

	net_fin_debut = disp_GetClock();

	// On COUPE tout de suite.
	//
	// Laisser le lien ouvert pendant qu'on lit les scores permettrait de
	// continuer a se tirer dessus apres la fin, et le tableau bougerait
	// sous les yeux de ceux qui le lisent.
	net_udp_Ferme();
}


void net_DrawFin()
{
	int	i;
	int	ligne;
	int	meilleur = -1;

	if(net_fin_debut <= 0.0f)
		return;

	g_DispCenterString(24, 5, (char *)"FIN DE LA PARTIE");

	ligne = 10;

	for(i = 0; i < net_fin_nb; i++)
	{
		if(meilleur < 0 || net_fin_score[i] > net_fin_score[meilleur])
			meilleur = i;
	}

	for(i = 0; i < net_fin_nb; i++)
		g_DispCenterString(14, ligne++, (char *)"%s   %d",
			net_fin_nom[i], net_fin_score[i]);

	// Le vainqueur nomme, pas seulement premier de la liste : un tableau
	// de deux lignes ne dit pas de lui meme qui a gagne.
	if(meilleur >= 0)
		g_DispCenterString(14, ligne + 1, (char *)"%s l'emporte",
			net_fin_nom[meilleur]);
}


// Le bandeau de la partie : temps restant et scores.
//
// En haut a droite, la ou rien ne se passe : la vie et les munitions
// tiennent le bas de l'ecran, la visee tient le centre.
void net_DrawBandeau()
{
	float	reste;
	int	min, sec;
	int	slot;
	int	ligne = NET_SCORE_LIGNE;

	if(net_udp_Actif() == false || ProgramState != PS_GAME)
		return;

	reste = net_udp_TempsRestant();

	if(reste >= 0.0f)
	{
		// Arrondi vers le HAUT.
		//
		// Tronquer affichait 9:59 des la premiere image d'une partie de
		// dix minutes : il s'etait ecoule un millieme de seconde. Une
		// horloge qui n'atteint jamais son chiffre de depart donne
		// l'impression d'avoir deja perdu du temps.
		int	total = (int)((reste + 999.0f) / 1000.0f);

		min = total / 60;
		sec = total % 60;

		// LE CHRONOMETRE EN GRAND.
		//
		// C'est la seule chose qui commande la fin de la partie : on doit
		// pouvoir le lire d'un coup d'oeil, sans quitter la visee.
		//
		// Sa ligne ne se compte pas comme les autres. g_Disp place le
		// texte a 480 - (ligne + 1) x police : a police 24 la ligne 1
		// tombe a 432, et les scores en police 13 doivent reprendre EN
		// DESSOUS, d'ou leur ligne 4 qui tombe a 415.
		g_DispStringLine(NET_TEMPS_POLICE, NET_TEMPS_LIGNE,
			(char *)"%d:%02d", min, sec);

		ligne = NET_SCORE_LIGNE;
	}

	for(slot = 0; slot < NET_MAX_JOUEURS; slot++)
	{
		const net_joueur_t	*j = net_udp_Joueur(slot);

		if(j == NULL)
			continue;

		g_DispStringLine(NET_CHAT_POLICE, ligne++,
			(char *)"%s %d", j->nom, j->score);
	}
}



void net_DrawPseudos()
{
	GLdouble	mv[16], pr[16];
	GLint		vp[4];
	int		slot;

	if(net_udp_Actif() == false)
		return;
	if(ProgramState != PS_GAME || gChargementEnCours)
		return;

	// Les matrices TELLES QU'ELLES SONT au moment du rendu 3D. Les
	// recopier a la main depuis la camera reviendrait a refaire le
	// travail du moteur, et a se tromper des qu'il changera.
	glGetDoublev(GL_MODELVIEW_MATRIX, mv);
	glGetDoublev(GL_PROJECTION_MATRIX, pr);
	glGetIntegerv(GL_VIEWPORT, vp);

	for(slot = 0; slot < NET_MAX_JOUEURS; slot++)
	{
		const net_joueur_t	*j = net_udp_Joueur(slot);
		pEntity			Avatar;
		GLdouble		ex, ey, ez;
		vect_t			v;
		float			dist;
		char			nom[NET_NOM_MAX + 32];

		if(j == NULL || j->vivant == 0)
			continue;

		Avatar = o_FindEntityFromID(NET_ID_AVATAR + (float)slot);

		if(!Avatar)
			continue;

		v.X = Avatar->ent_anim.Pos.X - gCamera.Pos.X;
		v.Y = Avatar->ent_anim.Pos.Y - gCamera.Pos.Y;
		v.Z = Avatar->ent_anim.Pos.Z - gCamera.Pos.Z;
		dist = (float)sqrt(v.X * v.X + v.Y * v.Y + v.Z * v.Z);

		// Au dela, le nom serait illisible et encombrerait l'ecran.
		if(dist > 1600.0f)
			continue;

		// Juste au dessus de la tete, pas dedans — mais pas non plus
		// suspendu loin au dessus : a 2,2 rayons le nom flottait sans
		// qu'on voie plus a qui il appartenait.
		if(gluProject(Avatar->ent_anim.Pos.X,
			Avatar->ent_anim.Pos.Y + Avatar->Radius.Y * 0.9f,
			Avatar->ent_anim.Pos.Z,
			mv, pr, vp, &ex, &ey, &ez) == GL_FALSE)
			continue;

		// Derriere la camera : gluProject rend quand meme un point, sur
		// l'ecran et a l'envers. Sans ce test, le nom d'un joueur situe
		// dans le dos s'affiche devant soi.
		if(ez < 0.0 || ez > 1.0)
			continue;

		if(j->nom[0])
			snprintf(nom, sizeof(nom), "%s", j->nom);
		else
			snprintf(nom, sizeof(nom), "joueur %d", slot + 1);


		gl_ProjectView(true, vp[2], vp[3]);
		glDisable(GL_DEPTH_TEST);

		// DES PIXELS VERS LE REPERE DU TEXTE.
		//
		// gluProject rend des pixels reels de la fenetre ; fontDrawString
		// pose dans un repere virtuel de 640 par 480, celui ou g_Disp
		// calcule ses lignes. Les deux coincidaient a peu pres en 640x360,
		// ou j'ai ecrit ceci — en 1600x900 les pseudos partaient hors de
		// l'ecran, et le defaut n'est apparu qu'en agrandissant les
		// fenetres, longtemps apres.
		//
		// Les deux comptent l'ordonnee depuis le BAS, il n'y a donc rien
		// a retourner.
		{
			float	sx = (vp[2] > 0) ? (640.0f / (float)vp[2]) : 1.0f;
			float	sy = (vp[3] > 0) ? (480.0f / (float)vp[3]) : 1.0f;
			int	garde = gFontSize;
			float	taille;

			// LA TAILLE SUIT LA DISTANCE.
			//
			// On ne la posait pas du tout : le nom heritait de ce que le
			// dessin precedent avait laisse dans gFontSize, et s'affichait
			// en enorme quelle que soit la distance — un joueur a l'autre
			// bout de la carte barrait l'ecran.
			//
			// En 1/distance, comme tout ce qui s'eloigne en perspective,
			// et borne aux deux bouts : trop grand il masque le jeu, trop
			// petit il ne se lit plus et ne sert a rien.
			taille = 1600.0f / ((dist > 100.0f) ? dist : 100.0f);

			if(taille > 8.0f)	taille = 8.0f;
			if(taille < 5.0f)	taille = 5.0f;

			gFontSize = (int)taille;

			// Centre sur la largeur du texte. La police est a chasse fixe
			// et large d'environ la moitie de sa hauteur : le decalage doit
			// suivre la taille, sinon un nom lointain part de travers.
			fontDrawString(
				(int)((float)ex * sx) - (int)(strlen(nom) * taille / 4.0f),
				(int)((float)ey * sy), (char *)nom);

			gFontSize = garde;
		}

		glEnable(GL_DEPTH_TEST);
		gl_ProjectView(false, 0, 0);
	}
}
