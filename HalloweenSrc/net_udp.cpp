/************************************************************************
 *	Halloween - couche reseau UDP					*
 *									*
 *	Ce qu'il y avait avant, et pourquoi on repart de zero		*
 *									*
 *	net_client.cpp, net_server.cpp, net_common.cpp et net_dcomp.cpp	*
 *	existent toujours dans le depot mais ne sont compiles NULLE	*
 *	PART : commentes dans le CMake, absents des projets Xcode et	*
 *	Visual Studio. Ils reposent sur NetSprocket, la bibliotheque	*
 *	reseau d'Apple des annees 90, abandonnee et jamais portee. Le	*
 *	seul fichier compile, net_temp_linux.cpp, ne contenait que des	*
 *	fonctions vides.						*
 *									*
 *	Cote jeu, tous les appels reseau sont eux aussi en commentaire	*
 *	(voir game.cpp autour de PS_LAUNCHMULTI). Le mode multijoueur	*
 *	est donc une maquette : la camera sait deja se poser dans une	*
 *	morbak, mais rien ne circule entre deux machines.		*
 *									*
 *	Il n'y a donc rien a preserver, et c'est une chance : on ecrit	*
 *	un transport neuf, portable, sans compatibilite a tenir.	*
 *									*
 *									*
 *	Choix de conception						*
 *									*
 *	UDP et non TCP. Un jeu d'action rejette de toute facon l'etat	*
 *	perime : retransmettre une position vieille de 200 ms coute une	*
 *	saccade pour livrer une information qui ne sert plus. On accepte	*
 *	la perte et l'on emet souvent.					*
 *									*
 *	Chaque machine simule SON avatar et annonce son etat ; l'hote	*
 *	rediffuse le tout. C'est ce que fait deja le jeu, ou le client	*
 *	deplace lui meme sa morbak et ou l'hote la voit bouger. Le	*
 *	revers est connu : un client peut mentir sur sa position. Pour	*
 *	un jeu entre amis, cela se paie moins cher qu'une simulation	*
 *	autoritaire a ecrire entierement.				*
 *									*
 *	Datagrammes de taille fixe, sans allocation ni fragmentation.	*
 *	Le plus gros paquet, l'etat complet a quatre joueurs, tient en	*
 *	moins de 200 octets.						*
 ************************************************************************/

#include "alloween.h"
#include "net_udp.h"

#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
typedef int		socklen_t;
#define NET_INVALIDE	INVALID_SOCKET
typedef SOCKET		net_socket_t;
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#define NET_INVALIDE	(-1)
typedef int		net_socket_t;
#endif


//======================================================================
//	Paquets
//======================================================================

enum
{
	NET_HELLO = 1,		// invite -> hote : je veux entrer
	NET_BIENVENUE,		// hote -> invite : tu es le slot N
	NET_REFUS,		// hote -> invite : non, et voici pourquoi
	NET_ETAT_UN,		// invite -> hote : voici mon avatar
	NET_ETAT_TOUS,		// hote -> invites : voici tout le monde
	NET_ADIEU		// des deux cotes : je m'en vais
};

// En-tete commun. Le champ protocole en tete permet de refuser
// proprement une version depareillee plutot que de lire n'importe quoi.
typedef struct
{
	byte	type;
	byte	protocole;
	byte	slot;
	byte	nb;

} net_entete_t;

typedef struct
{
	net_entete_t	e;
	char		nom[NET_NOM_MAX];
	char		motdepasse[NET_NOM_MAX];

} net_hello_t;

typedef struct
{
	net_entete_t	e;
	int		map;

} net_bienvenue_t;

// L'etat d'un avatar. Des flottants bruts : les deux bouts sont des
// machines a virgule flottante IEEE et de meme boutisme sur les cibles
// visees (x86-64 et arm64 sont tous deux petit-boutistes). Si un jour
// une cible gros-boutiste apparait, c'est ICI qu'il faudra convertir.
typedef struct
{
	float	x, y, z;
	float	rx, ry, rz;
	int	entity_id;
	int	anim;
	int	vie;
	int	vivant;
	int	arme;
	int	tirs;
	int	score;

} net_avatar_t;

typedef struct
{
	net_entete_t	e;
	net_avatar_t	a;

} net_etat_un_t;

typedef struct
{
	net_entete_t	e;
	net_avatar_t	a[NET_MAX_JOUEURS];
	byte		occupe[NET_MAX_JOUEURS];

} net_etat_tous_t;


//======================================================================
//	Etat local
//======================================================================

typedef struct
{
	hBool			used;
	struct sockaddr_in	adr;
	float			vu;		// derniere reception, en ms
	char			nom[NET_NOM_MAX];
	net_avatar_t		a;

} net_place_t;

static net_socket_t	net_sock = NET_INVALIDE;
static hBool		net_ouvert = false;
static hBool		net_hote = false;
static int		net_mon_slot = -1;
static float		net_dernier_envoi = 0.0f;
static net_place_t	net_places[NET_MAX_JOUEURS];
static struct sockaddr_in net_adr_hote;
static net_joueur_t	net_vue[NET_MAX_JOUEURS];
static int		net_arme_locale = 0;
static int		net_tirs_locaux = 0;


static void net_Log(const char *fmt, ...)
{
	char	tampon[512];
	va_list	args;

	va_start(args, fmt);
	vsnprintf(tampon, sizeof(tampon), fmt, args);
	va_end(args);

	m_ConsPrint((char *)"net: %s\n", tampon);
}


//======================================================================
//	Socket
//======================================================================

static hBool net_SocketCree(hBool serveur)
{
	struct sockaddr_in	local;

#ifdef _WIN32
	{
		static hBool	demarre = false;
		WSADATA		wsa;

		if(!demarre)
		{
			if(WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
			{
				net_Log("WSAStartup a echoue");
				return false;
			}
			demarre = true;
		}
	}
#endif

	net_sock = socket(AF_INET, SOCK_DGRAM, 0);

	if(net_sock == NET_INVALIDE)
	{
		net_Log("socket impossible");
		return false;
	}

	// Non bloquant : la boucle de jeu ne doit JAMAIS attendre le
	// reseau. Une image perdue a attendre un paquet se voit ; un paquet
	// perdu ne se voit pas.
#ifdef _WIN32
	{
		u_long	nb = 1;

		ioctlsocket(net_sock, FIONBIO, &nb);
	}
#else
	fcntl(net_sock, F_SETFL, O_NONBLOCK);
#endif

	memset(&local, 0, sizeof(local));
	local.sin_family = AF_INET;
	local.sin_addr.s_addr = htonl(INADDR_ANY);

	// L'hote ecoute sur un port connu ; l'invite laisse le systeme en
	// choisir un, sinon deux instances sur la meme machine se disputent
	// le meme port — et c'est precisement ainsi qu'on teste.
	local.sin_port = serveur ? htons((unsigned short)net_port.value) : 0;

	if(bind(net_sock, (struct sockaddr *)&local, sizeof(local)) < 0)
	{
		net_Log("bind impossible sur le port %d",
			(int)net_port.value);
		net_udp_Ferme();
		return false;
	}

	return true;
}


static int net_Envoie(const void *data, int taille,
			const struct sockaddr_in *vers)
{
	if(net_sock == NET_INVALIDE)
		return -1;

	return (int)sendto(net_sock, (const char *)data, taille, 0,
			(const struct sockaddr *)vers, sizeof(*vers));
}


static hBool net_MemeAdresse(const struct sockaddr_in *a,
				const struct sockaddr_in *b)
{
	return (a->sin_addr.s_addr == b->sin_addr.s_addr
		&& a->sin_port == b->sin_port);
}


//======================================================================
//	Cote hote
//======================================================================

static int net_PlaceTrouve(const struct sockaddr_in *adr)
{
	int	i;

	for(i = 0; i < NET_MAX_JOUEURS; i++)
	if(net_places[i].used)
	if(net_MemeAdresse(&net_places[i].adr, adr))
		return i;

	return -1;
}


static void net_HoteHello(const net_hello_t *h, const struct sockaddr_in *adr)
{
	net_bienvenue_t	b;
	int		slot;

	memset(&b, 0, sizeof(b));
	b.e.protocole = NET_PROTOCOLE;

	if(h->e.protocole != NET_PROTOCOLE)
	{
		b.e.type = NET_REFUS;
		net_Envoie(&b, sizeof(b), adr);
		net_Log("refus : protocole %d, attendu %d",
			(int)h->e.protocole, NET_PROTOCOLE);
		return;
	}

	// Deja connu : la reponse s'est perdue, l'invite reessaie. On lui
	// renvoie SA place plutot que d'en consommer une seconde.
	slot = net_PlaceTrouve(adr);

	if(slot < 0)
	{
		// Le slot 0 est celui de l'hote, on cherche a partir de 1.
		for(slot = 1; slot < NET_MAX_JOUEURS; slot++)
			if(net_places[slot].used == false)
				break;

		if(slot >= NET_MAX_JOUEURS)
		{
			b.e.type = NET_REFUS;
			net_Envoie(&b, sizeof(b), adr);
			net_Log("refus : partie pleine");
			return;
		}

		memset(&net_places[slot], 0, sizeof(net_places[slot]));
		net_places[slot].used = true;
		net_places[slot].adr = *adr;
		strncpy(net_places[slot].nom, h->nom, NET_NOM_MAX - 1);

		// Les invites incarnent une creature : c'est le parti pris du
		// jeu, et la camera sait deja se poser dans une morbak.
		net_places[slot].a.entity_id = MORBAK;
		net_places[slot].a.vivant = 1;
		net_places[slot].a.vie = 100;

		net_Log("%s entre, slot %d", net_places[slot].nom, slot);
	}

	net_places[slot].vu = gTotalTime_msec;

	b.e.type = NET_BIENVENUE;
	b.e.slot = (byte)slot;
	b.map = (int)net_mapid.value;
	net_Envoie(&b, sizeof(b), adr);
}


static void net_HoteDiffuse()
{
	net_etat_tous_t	p;
	int		i;

	memset(&p, 0, sizeof(p));
	p.e.type = NET_ETAT_TOUS;
	p.e.protocole = NET_PROTOCOLE;
	p.e.nb = (byte)net_udp_NbJoueurs();

	for(i = 0; i < NET_MAX_JOUEURS; i++)
	if(net_places[i].used)
	{
		p.a[i] = net_places[i].a;
		p.occupe[i] = 1;
	}

	for(i = 1; i < NET_MAX_JOUEURS; i++)
	if(net_places[i].used)
	{
		p.e.slot = (byte)i;
		net_Envoie(&p, sizeof(p), &net_places[i].adr);
	}
}


static void net_HoteExpire()
{
	int	i;

	for(i = 1; i < NET_MAX_JOUEURS; i++)
	if(net_places[i].used)
	if(gTotalTime_msec - net_places[i].vu > NET_SILENCE_MAX)
	{
		net_Log("%s ne repond plus, place liberee",
			net_places[i].nom);
		net_places[i].used = false;
	}
}


//======================================================================
//	Reception
//======================================================================

static void net_Recoit()
{
	char			tampon[1024];
	struct sockaddr_in	de;
	socklen_t		lg;
	int			n;
	int			garde;

	// Borne le nombre de paquets traites par image : un flot hostile ou
	// un client emballe ne doit pas pouvoir bloquer la boucle de jeu.
	for(garde = 0; garde < 64; garde++)
	{
		lg = sizeof(de);
		n = (int)recvfrom(net_sock, tampon, sizeof(tampon), 0,
				(struct sockaddr *)&de, &lg);

		if(n < (int)sizeof(net_entete_t))
			return;

		net_entete_t	*e = (net_entete_t *)tampon;

		if(net_hote)
		{
			int	slot;

			if(e->type == NET_HELLO && n >= (int)sizeof(net_hello_t))
			{
				net_HoteHello((net_hello_t *)tampon, &de);
				continue;
			}

			slot = net_PlaceTrouve(&de);

			if(slot < 0)
				continue;

			net_places[slot].vu = gTotalTime_msec;

			if(e->type == NET_ADIEU)
			{
				net_Log("%s quitte la partie",
					net_places[slot].nom);
				net_places[slot].used = false;
			}
			else if(e->type == NET_ETAT_UN
				&& n >= (int)sizeof(net_etat_un_t))
			{
			{
				// Le score est tenu par l'hote : on garde le sien
				// plutot que celui que l'invite annonce, sans quoi
				// il lui suffirait de se declarer vainqueur.
				int	garde = net_places[slot].a.score;

				net_places[slot].a = ((net_etat_un_t *)tampon)->a;
				net_places[slot].a.score = garde;
			}
			}
		}
		else
		{
			// L'invite n'ecoute que son hote : tout autre
			// expediteur est ignore sans facon.
			if(!net_MemeAdresse(&de, &net_adr_hote))
				continue;

			if(e->type == NET_BIENVENUE)
			{
				if(net_mon_slot < 0)
					net_Log("accepte, slot %d", (int)e->slot);
				net_mon_slot = (int)e->slot;
			}
			else if(e->type == NET_REFUS)
			{
				net_Log("connexion refusee par l'hote");
				net_udp_Ferme();
				return;
			}
			else if(e->type == NET_ETAT_TOUS
				&& n >= (int)sizeof(net_etat_tous_t))
			{
				net_etat_tous_t	*p = (net_etat_tous_t *)tampon;
				int		i;

				for(i = 0; i < NET_MAX_JOUEURS; i++)
				{
					net_places[i].used = p->occupe[i] ? true : false;
					net_places[i].a = p->a[i];
				}

				net_places[0].vu = gTotalTime_msec;
			}
		}
	}
}


//======================================================================
//	Emission
//======================================================================

// Releve l'avatar local dans le monde du jeu.
static void net_RelieAvatar(net_avatar_t *a)
{
	pEntity	Ent;

	memset(a, 0, sizeof(*a));

	// L'hote est le chasseur, l'invite est la creature.
	a->entity_id = net_hote ? PERSO : MORBAK;

	Ent = o_FindEntity(a->entity_id);

	if(!Ent)
		return;

	a->x  = Ent->ent_anim.Pos.X;
	a->y  = Ent->ent_anim.Pos.Y;
	a->z  = Ent->ent_anim.Pos.Z;
	a->rx = Ent->ent_anim.Rot.X;
	a->ry = Ent->ent_anim.Rot.Y;
	a->rz = Ent->ent_anim.Rot.Z;
	a->vie = (int)Ent->Monster_Life;
	a->vivant = 1;
	a->arme = net_arme_locale;
	a->tirs = net_tirs_locaux;

	if(net_mon_slot >= 0)
		a->score = net_places[net_mon_slot].a.score;
}


// Le jeu previent a chaque tir. Le compteur ne redescend jamais : c'est
// sa PROGRESSION qui porte l'information, pas sa valeur.
void net_udp_DeclareTir(int arme)
{
	if(net_ouvert == false)
		return;

	net_arme_locale = arme;
	net_tirs_locaux++;
}


void net_udp_Marque(int slot, int points)
{
	if(net_hote == false)
		return;
	if(slot < 0 || slot >= NET_MAX_JOUEURS)
		return;

	net_places[slot].a.score += points;
}


static void net_Emet()
{
	if(gTotalTime_msec - net_dernier_envoi < NET_PERIODE_MS)
		return;

	net_dernier_envoi = gTotalTime_msec;

	if(net_hote)
	{
		{
			int	garde = net_places[0].a.score;

			net_RelieAvatar(&net_places[0].a);
			net_places[0].a.entity_id = PERSO;
			net_places[0].a.score = garde;
		}
		net_HoteDiffuse();
	}
	else if(net_mon_slot < 0)
	{
		// Pas encore admis : on frappe a la porte, et l'on continue
		// tant qu'on n'a pas de reponse. Le paquet peut se perdre.
		net_hello_t	h;

		memset(&h, 0, sizeof(h));
		h.e.type = NET_HELLO;
		h.e.protocole = NET_PROTOCOLE;
		strncpy(h.nom, net_clname.string, NET_NOM_MAX - 1);
		strncpy(h.motdepasse, net_password.string, NET_NOM_MAX - 1);

		net_Envoie(&h, sizeof(h), &net_adr_hote);
	}
	else
	{
		net_etat_un_t	p;

		memset(&p, 0, sizeof(p));
		p.e.type = NET_ETAT_UN;
		p.e.protocole = NET_PROTOCOLE;
		p.e.slot = (byte)net_mon_slot;
		net_RelieAvatar(&p.a);

		net_Envoie(&p, sizeof(p), &net_adr_hote);
	}
}


//======================================================================
//	Interface
//======================================================================

hBool net_udp_ServeurOuvre()
{
	int	i;

	net_udp_Ferme();

	if(net_SocketCree(true) == false)
		return false;

	for(i = 0; i < NET_MAX_JOUEURS; i++)
		memset(&net_places[i], 0, sizeof(net_places[i]));

	// L'hote occupe le slot 0 des l'ouverture : il est deja la.
	net_places[0].used = true;
	net_places[0].a.entity_id = PERSO;
	net_places[0].a.vivant = 1;
	net_places[0].a.vie = 100;
	strncpy(net_places[0].nom, net_svname.string, NET_NOM_MAX - 1);

	net_hote = true;
	net_ouvert = true;
	net_mon_slot = 0;

	net_Log("hote ouvert sur le port %d, %d places",
		(int)net_port.value, NET_MAX_JOUEURS);

	return true;
}


hBool net_udp_ClientOuvre()
{
	struct addrinfo	indices;
	struct addrinfo	*res = NULL;
	char		port[16];

	net_udp_Ferme();

	if(net_SocketCree(false) == false)
		return false;

	// Resolution du nom : « localhost » doit marcher aussi bien qu'une
	// adresse en clair, c'est ce qu'on tape pour essayer a deux
	// instances sur la meme machine.
	memset(&indices, 0, sizeof(indices));
	indices.ai_family = AF_INET;
	indices.ai_socktype = SOCK_DGRAM;

	snprintf(port, sizeof(port), "%d", (int)net_port.value);

	if(getaddrinfo(net_ip.string, port, &indices, &res) != 0 || res == NULL)
	{
		net_Log("hote introuvable : %s", net_ip.string);
		net_udp_Ferme();
		return false;
	}

	memcpy(&net_adr_hote, res->ai_addr, sizeof(net_adr_hote));
	freeaddrinfo(res);

	net_hote = false;
	net_ouvert = true;
	net_mon_slot = -1;
	net_dernier_envoi = 0.0f;

	net_Log("connexion a %s:%d demandee", net_ip.string,
		(int)net_port.value);

	return true;
}


void net_udp_Ferme()
{
	if(net_ouvert && net_sock != NET_INVALIDE)
	{
		net_entete_t	adieu;

		memset(&adieu, 0, sizeof(adieu));
		adieu.type = NET_ADIEU;
		adieu.protocole = NET_PROTOCOLE;

		// Un adieu poli evite a l'autre bout d'attendre cinq secondes
		// avant de comprendre. Il peut se perdre : le delai reste la
		// pour cela.
		if(net_hote)
		{
			int	i;

			for(i = 1; i < NET_MAX_JOUEURS; i++)
				if(net_places[i].used)
					net_Envoie(&adieu, sizeof(adieu),
						&net_places[i].adr);
		}
		else if(net_mon_slot >= 0)
			net_Envoie(&adieu, sizeof(adieu), &net_adr_hote);
	}

	if(net_sock != NET_INVALIDE)
	{
#ifdef _WIN32
		closesocket(net_sock);
#else
		close(net_sock);
#endif
		net_sock = NET_INVALIDE;
	}

	net_ouvert = false;
	net_hote = false;
	net_mon_slot = -1;
}


void net_udp_Process()
{
	if(net_ouvert == false)
		return;

	net_Recoit();

	if(net_hote)
		net_HoteExpire();
	else if(net_mon_slot >= 0
		&& gTotalTime_msec - net_places[0].vu > NET_SILENCE_MAX)
	{
		net_Log("l'hote ne repond plus");
		net_udp_Ferme();
		return;
	}

	net_Emet();
}


hBool net_udp_Actif()
{
	return net_ouvert;
}


int net_udp_NbJoueurs()
{
	int	i, n = 0;

	for(i = 0; i < NET_MAX_JOUEURS; i++)
		if(net_places[i].used)
			n++;

	return n;
}


const net_joueur_t *net_udp_Joueur(int slot)
{
	net_joueur_t	*v;

	if(slot < 0 || slot >= NET_MAX_JOUEURS)
		return NULL;
	if(net_places[slot].used == false)
		return NULL;
	if(slot == net_mon_slot)
		return NULL;

	v = &net_vue[slot];

	v->slot = slot;
	v->entity_id = net_places[slot].a.entity_id;
	v->x = net_places[slot].a.x;
	v->y = net_places[slot].a.y;
	v->z = net_places[slot].a.z;
	v->rx = net_places[slot].a.rx;
	v->ry = net_places[slot].a.ry;
	v->rz = net_places[slot].a.rz;
	v->anim = net_places[slot].a.anim;
	v->vie = net_places[slot].a.vie;
	v->vivant = net_places[slot].a.vivant;
	v->arme = net_places[slot].a.arme;
	v->tirs = net_places[slot].a.tirs;
	v->score = net_places[slot].a.score;

	return v;
}


int net_udp_MonSlot()
{
	return net_mon_slot;
}
