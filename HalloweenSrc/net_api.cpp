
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
		//
		// On ne retire PLUS sur vivant = 0. Un joueur annonce un
		// avatar mort le temps de charger sa map ou de traverser un
		// menu : detruire l'enveloppe a ce moment la, puis la recreer
		// au paquet suivant, faisait clignoter la creature et remettait
		// son lissage a zero a chaque fois. Le journal montrait
		// « avatar du slot 1 cree » trois fois de suite pour un seul
		// joueur. On ne retire que si la place est reellement libre.
		if(j == NULL)
		{
			if(Avatar)
			{
				o_RemoveEntityFromList(Avatar);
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
			Avatar->ent_anim.Rot = rot;
		}

		// La vitesse reste nulle : c'est le reseau qui deplace cette
		// entite, pas la physique. La laisser courir la ferait deriver
		// entre deux paquets, puis sauter en arriere au suivant.
		Avatar->ent_anim.Pos_Vel.X = 0.0f;
		Avatar->ent_anim.Pos_Vel.Y = 0.0f;
		Avatar->ent_anim.Pos_Vel.Z = 0.0f;

		Avatar->Monster_Life = (float)j->vie;

		// Un avatar qui ne se declare pas vivant garde sa place et sa
		// derniere position connue, mais ne rejoue pas de tirs.
		if(j->vivant == 0)
			continue;

		net_RejoueTirs(j, Avatar);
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
	int		slot;
	int		ligne = 2;

	if(net_udp_Actif() == false)
		return;
	if(ProgramState != PS_GAME)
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
		else if(mot && *mot)
			g_DispCenterString(14, ligne++, (char *)mot);

		g_DispCenterString(14, ligne++,
			(char *)"en attente d'un joueur...");
		return;
	}

	// Des qu'on est plusieurs, ce qui compte est QUI est la.
	//
	// Un simple compteur ne disait pas si le joueur que l'on voit dans
	// l'herbe est celui qui vient d'entrer ou une araignee de l'IA, ni
	// qui vient de partir.
	{
		char	tampon[96];
		int	n = 0;

		tampon[0] = 0;

		for(slot = 0; slot < NET_MAX_JOUEURS; slot++)
		{
			const net_joueur_t	*j = net_udp_Joueur(slot);
			char			nom[NET_NOM_MAX + 4];

			// net_udp_Joueur rend NULL pour SA propre place :
			// on se nomme donc a part, en premier.
			if(slot == net_udp_MonSlot())
			{
				snprintf(nom, sizeof(nom), "%s", "vous");
			}
			else
			{
				if(j == NULL)
					continue;

				snprintf(nom, sizeof(nom), "%s",
					j->nom[0] ? j->nom : "joueur");
			}

			if(n)
				strncat(tampon, "   ",
					sizeof(tampon) - strlen(tampon) - 1);

			strncat(tampon, nom,
				sizeof(tampon) - strlen(tampon) - 1);
			n++;
		}

		g_DispCenterString(14, ligne++, (char *)tampon);
	}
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

void net_DrawPseudos()
{
	GLdouble	mv[16], pr[16];
	GLint		vp[4];
	int		slot;

	if(net_udp_Actif() == false)
		return;
	if(ProgramState != PS_GAME)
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
		char			nom[NET_NOM_MAX + 8];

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

		// Juste au dessus de la tete, pas dedans.
		if(gluProject(Avatar->ent_anim.Pos.X,
			Avatar->ent_anim.Pos.Y + Avatar->Radius.Y * 2.2f,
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

		// Centre a la louche sur la largeur du texte : la police est a
		// chasse fixe, huit points par caractere a cette taille.
		fontDrawString((int)ex - (int)strlen(nom) * 4, (int)ey,
			(char *)nom);

		glEnable(GL_DEPTH_TEST);
		gl_ProjectView(false, 0, 0);
	}
}
