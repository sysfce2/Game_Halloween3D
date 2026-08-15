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
#include "net_rdv.h"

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
	NET_ADIEU,		// des deux cotes : je m'en vais
	NET_PERCE,		// vers le pair : ouvre un trou dans ma box
	NET_MORT,		// victime -> hote : untel m'a eu
	NET_CHAT		// une ligne de conversation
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
	int		tueur;

} net_mort_t;

// Un changement de bloc : la case, et son etat APRES coup.
//
// On transporte le resultat, pas le geste. Rejouer « une roquette a
// explose ici » demanderait a chacun de refaire le meme calcul et
// ramenerait la divergence qu'on veut supprimer.
typedef struct
{
	int	seq;

	// Des SHORTS, pas des entiers, et ce n'est pas de l'avarice.
	//
	// Un cratere de roquette casse plusieurs dizaines de cases dans la
	// MEME image : l'anneau doit etre plus grand que la plus grosse
	// bouffee, sinon le surplus est perdu sans retour. Or il voyage dans
	// chaque etat, vingt fois par seconde, et un paquet qui depasse
	// l'unite de transmission se fait couper en deux — deux fois plus
	// d'occasions de le perdre en entier.
	//
	// Douze octets par case tiennent soixante-quatre changements dans un
	// paquet d'un millier d'octets, loin de la limite.
	short	x, y, z;
	byte	type;
	byte	shape;

} net_bloc_t;

// Une ligne de conversation.
//
// Elle passe TOUJOURS par l'hote, meme entre deux invites : eux ne se
// connaissent pas, seul l'hote a l'adresse de tout le monde. C'est aussi
// ce qui garantit que chacun lit les lignes dans le meme ordre.
typedef struct
{
	net_entete_t	e;
	char		nom[NET_NOM_MAX];
	char		texte[NET_CHAT_MAX];

} net_chat_t;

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
	// Les noms voyagent avec l'etat : sans eux, un invite ne connait
	// que le sien et ne peut nommer personne. Quatre-vingt-seize octets
	// de plus par paquet, vingt fois par seconde : negligeable devant
	// ce que coute d'ignorer qui l'on affronte.
	char		nom[NET_MAX_JOUEURS][NET_NOM_MAX];

	// LES BLOCS CASSES ET REPOUSSES.
	//
	// Chaque machine simulait sa propre copie des projectiles : deux
	// trajectoires a un cheveu pres creusaient deux crateres differents,
	// et les deux cartes divergeaient sans retour.
	//
	// L'hote seul touche desormais la grille. Il tient un numero d'ordre
	// et emet les DERNIERS changements a chaque etat, vingt fois par
	// seconde : un invite qui perd un paquet retrouve l'evenement dans
	// les suivants sans qu'on ait a le lui renvoyer.
	int		bloc_seq;
	net_bloc_t	bloc[NET_BLOC_MEM];

	// Le temps qui reste, decide par l'HOTE.
	//
	// Chacun pourrait compter de son cote depuis le debut, mais deux
	// horloges qui partent a deux instants differents ne finissent pas
	// ensemble. Une seule fait foi, les autres la lisent.
	int		reste_ms;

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
	int			maj;	// nombre d'etats recus

} net_place_t;

static net_socket_t	net_sock = NET_INVALIDE;
static hBool		net_ouvert = false;
// Debut de la partie, chez l'hote. Zero tant qu'aucune n'a commence.
static float	net_debut_partie = 0.0f;

// Duree d'une partie. Dix minutes, comme demande.
#define NET_DUREE_PARTIE	600000.0f
static hBool		net_hote = false;
static int		net_mon_slot = -1;
static float		net_dernier_envoi = 0.0f;
static net_place_t	net_places[NET_MAX_JOUEURS];
static struct sockaddr_in net_adr_hote;
static net_joueur_t	net_vue[NET_MAX_JOUEURS];
static int		net_arme_locale = 0;
static int		net_tirs_locaux = 0;

// Ce que le joueur doit lire a l'ecran.
//
// Tout ce qui arrivait au reseau ne se disait que dans la console :
// code inconnu, partie complete, hote muet. Le joueur, lui, restait
// devant un menu immobile sans savoir s'il devait attendre, retaper son
// code ou renoncer. Un etat qui ne se voit pas n'existe pas.
static char		net_message[96] = { 0 };


static void net_Dit(const char *m)
{
	strncpy(net_message, m, sizeof(net_message) - 1);
	net_message[sizeof(net_message) - 1] = 0;
}

static int net_Envoie(const void *data, int taille,
			const struct sockaddr_in *vers);
static float net_Horloge();

// Rendez-vous. Tant qu'on attend l'adresse d'un pair on interroge le
// serveur ; une fois qu'on l'a, on perce, puis on l'oublie.
static hBool		net_rdv_attend = false;
static struct sockaddr_in net_rdv_adr;
static char		net_rdv_code[RDV_CODE_LEN + 2] = { 0 };
static float		net_rdv_dernier = 0.0f;
static float		net_perce_fin = 0.0f;
static struct sockaddr_in net_perce_cible;
static hBool		net_perce_actif = false;


static hBool net_Resout(const char *nom, int port, struct sockaddr_in *out)
{
	struct addrinfo	indices;
	struct addrinfo	*res = NULL;
	char		p[16];

	memset(&indices, 0, sizeof(indices));
	indices.ai_family = AF_INET;
	indices.ai_socktype = SOCK_DGRAM;

	snprintf(p, sizeof(p), "%d", port);

	if(getaddrinfo(nom, p, &indices, &res) != 0 || res == NULL)
		return false;

	memcpy(out, res->ai_addr, sizeof(*out));
	freeaddrinfo(res);

	return true;
}


// Le percage proprement dit.
//
// On envoie quelques paquets vides vers le pair. Ils seront presque tous
// jetes par sa box, et ce n'est pas grave : ce ne sont pas eux qui
// comptent, c'est le fait de SORTIR qui ouvre, dans notre propre box, le
// chemin du retour. Sans cela le premier paquet du pair serait rejete.
static void net_Perce()
{
	net_entete_t	p;

	if(net_perce_actif == false)
		return;

	if(net_Horloge() > net_perce_fin)
	{
		net_perce_actif = false;
		return;
	}

	memset(&p, 0, sizeof(p));
	p.type = NET_PERCE;
	p.protocole = NET_PROTOCOLE;

	net_Envoie(&p, sizeof(p), &net_perce_cible);
}


static void net_PerceVers(const struct sockaddr_in *cible)
{
	net_perce_cible = *cible;
	net_perce_actif = true;

	// Trois secondes d'insistance : au dela ce n'est plus une question
	// de patience mais de NAT symetrique, et aucun essai de plus n'y
	// changera rien.
	net_perce_fin = net_Horloge() + 3000.0f;
}


// Horloge de la couche reseau, en millisecondes depuis le lancement.
//
// net_Horloge() ne convient PAS : malgre son nom, ce n'est pas un
// temps total mais un accumulateur remis a zero toutes les 250 ms pour
// calculer le nombre d'images par seconde (display.cpp). S'en servir
// rendait tous les delais d'ici absurdes : une annonce attendue au bout
// de 500 ms n'etait jamais envoyee, l'ecart ne depassant jamais 250.
//
// disp_GetClock, lui, monte sans jamais redescendre.
static float net_Horloge()
{
	static long	origine = -1;

	if(origine < 0)
		origine = disp_GetClock();

	return (float)(disp_GetClock() - origine);
}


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

	net_places[slot].vu = net_Horloge();

	b.e.type = NET_BIENVENUE;
	b.e.slot = (byte)slot;
	b.map = (int)net_mapid.value;
	net_Envoie(&b, sizeof(b), adr);
}



// Temps restant, en millisecondes.
//
// Chez l'hote il se CALCULE ; chez l'invite il est LU dans le dernier
// etat recu. Une seule horloge fait foi — deux qui partiraient a deux
// instants differents ne finiraient pas ensemble.
static float	net_reste_recu = -1.0f;

float net_udp_TempsRestant()
{
	float	reste;

	if(net_ouvert == false)
		return -1.0f;

	if(net_hote == false)
		return net_reste_recu;

	if(net_debut_partie <= 0.0f)
		return -1.0f;

	// Seul : la duree PLEINE, pas ce qu'il en reste.
	//
	// On repoussait le depart a chaque image, mais le calcul comptait
	// quand meme les quelques millisecondes ecoulees depuis — d'ou un
	// 9:59 fige, qui laisse croire que le temps court deja.
	if(net_udp_NbJoueurs() <= 1)
		return NET_DUREE_PARTIE;

	reste = NET_DUREE_PARTIE - (net_Horloge() - net_debut_partie);

	return (reste > 0.0f) ? reste : 0.0f;
}


// L'hote lance le chronometre en entrant en partie.
void net_udp_LancePartie()
{
	if(net_hote)
		net_debut_partie = net_Horloge();
}


// La victime previent l'hote. Chez l'hote, on se marque soi-meme.
// Envoie une ligne. L'hote la diffuse, l'invite la lui confie.
// L'anneau des derniers changements, et le numero d'ordre courant.
static net_bloc_t	net_bloc[NET_BLOC_MEM];
static int		net_bloc_seq = 0;

// Chez l'invite : le dernier numero applique.
static int		net_bloc_vu = 0;


// Notre propre score.
//
// net_udp_Joueur rend NULL pour notre slot — il ne decrit que les
// autres. Le tableau final avait donc toutes les chances d'oublier
// celui qui le lit, vainqueur compris.
int net_udp_MonScore()
{
	if(net_ouvert == false || net_mon_slot < 0)
		return 0;

	return net_places[net_mon_slot].a.score;
}


hBool net_udp_EstHote()
{
	return (hBool)(net_ouvert && net_hote);
}


// L'hote note un changement de grille. Sans effet ailleurs.
void net_udp_NoteBloc(int x, int y, int z, int type, int shape)
{
	net_bloc_t	*e;

	if(net_udp_EstHote() == false)
		return;

	net_bloc_seq++;

	e = &net_bloc[net_bloc_seq % NET_BLOC_MEM];

	e->seq = net_bloc_seq;
	e->x = (short)x;
	e->y = (short)y;
	e->z = (short)z;
	e->type = (byte)type;
	e->shape = (byte)shape;
}


// L'invite applique ce qu'il n'a pas encore vu, dans l'ordre.
static void net_BlocsApplique(const net_etat_tous_t *p)
{
	int	seq;

	if(p->bloc_seq <= net_bloc_vu)
		return;

	// Premier etat recu : on se cale sans rien rejouer. La carte est
	// celle du depart, les changements d'avant ne nous concernent pas.
	if(net_bloc_vu == 0)
	{
		net_bloc_vu = p->bloc_seq;
		return;
	}

	// Trop de retard : l'anneau a tourne, des changements sont perdus
	// pour de bon. On le DIT plutot que de faire comme si de rien
	// n'etait — une carte silencieusement fausse est pire qu'une carte
	// fausse et signalee.
	if(p->bloc_seq - net_bloc_vu > NET_BLOC_MEM)
	{
		net_Log("%d changements de blocs perdus",
			p->bloc_seq - net_bloc_vu - NET_BLOC_MEM);
		net_bloc_vu = p->bloc_seq - NET_BLOC_MEM;
	}

	for(seq = net_bloc_vu + 1; seq <= p->bloc_seq; seq++)
	{
		const net_bloc_t	*e = &p->bloc[seq % NET_BLOC_MEM];

		if(e->seq != seq)
			continue;

		blk_AppliqueReseau(e->x, e->y, e->z, e->type, e->shape);
	}

	net_bloc_vu = p->bloc_seq;
}


void net_udp_EnvoieChat(const char *texte)
{
	net_chat_t	p;
	int		i;

	if(net_ouvert == false || texte == NULL || texte[0] == 0)
		return;

	memset(&p, 0, sizeof(p));
	p.e.type = NET_CHAT;
	p.e.protocole = NET_PROTOCOLE;
	p.e.slot = (byte)net_mon_slot;
	strncpy(p.nom, net_clname.string, NET_NOM_MAX - 1);
	strncpy(p.texte, texte, NET_CHAT_MAX - 1);

	// On se lit soi-meme tout de suite, sans attendre l'aller-retour :
	// un texte qui met un tour a s'afficher donne l'impression d'avoir
	// rate la touche, et l'on retape.
	net_chat_Recoit(p.nom, p.texte);

	if(net_hote)
	{
		for(i = 1; i < NET_MAX_JOUEURS; i++)
		if(net_places[i].used)
		{
			p.e.slot = (byte)i;
			net_Envoie(&p, sizeof(p), &net_places[i].adr);
		}
	}
	else
		net_Envoie(&p, sizeof(p), &net_adr_hote);
}


void net_udp_DeclareMort(int tueur)
{
	net_mort_t	m;

	if(net_ouvert == false)
		return;
	if(tueur < 0 || tueur >= NET_MAX_JOUEURS)
		return;
	if(tueur == net_mon_slot)
		return;

	if(net_hote)
	{
		net_udp_Marque(tueur, 1);
		return;
	}

	memset(&m, 0, sizeof(m));
	m.e.type = NET_MORT;
	m.e.protocole = NET_PROTOCOLE;
	m.e.slot = (byte)net_mon_slot;
	m.tueur = tueur;

	net_Envoie(&m, sizeof(m), &net_adr_hote);
}


// Le tampon de reception doit contenir le plus gros paquet.
//
// Cet echec est SILENCIEUX a l'execution : le systeme tronque, le test
// de taille rejette, et l'on cherche la panne du cote du reseau. Autant
// que le compilateur le dise.
typedef char net_tampon_assez_grand[
	(sizeof(net_etat_tous_t) <= 4096) ? 1 : -1];


static void net_HoteDiffuse()
{
	net_etat_tous_t	p;
	int		i;

	memset(&p, 0, sizeof(p));
	p.e.type = NET_ETAT_TOUS;
	p.e.protocole = NET_PROTOCOLE;
	p.e.nb = (byte)net_udp_NbJoueurs();
	p.reste_ms = (int)net_udp_TempsRestant();
	p.bloc_seq = net_bloc_seq;
	memcpy(p.bloc, net_bloc, sizeof(p.bloc));

	for(i = 0; i < NET_MAX_JOUEURS; i++)
	if(net_places[i].used)
	{
		p.a[i] = net_places[i].a;
		p.occupe[i] = 1;
		strncpy(p.nom[i], net_places[i].nom, NET_NOM_MAX - 1);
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
	if(net_Horloge() - net_places[i].vu > NET_SILENCE_MAX)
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
	// Plus grand que le plus gros paquet, avec de la marge.
	//
	// Il valait 1024 quand l'etat en faisait 1072 : recvfrom TRONQUE
	// sans rien dire, le test de taille echouait, aucun etat n'etait
	// jamais applique — et l'invite en concluait que l'hote etait mort.
	// Le controle ci-dessous refuse desormais de compiler si l'ecart
	// revient.
	char			tampon[4096];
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

		// Les reponses du rendez-vous arrivent sur le MEME socket que
		// le jeu : c'est indispensable, la box ne fabrique une
		// correspondance que pour le socket qui a emis. On les trie
		// donc ici, avant tout le reste.
		if(e->type >= RDV_HOTE && e->type <= RDV_AUTO
			&& n >= (int)sizeof(rdv_entete_t))
		{
			rdv_pair_t	*r = (rdv_pair_t *)tampon;

			if(e->type == RDV_CODE)
			{
				if(strcmp(net_rdv_code, r->e.code) != 0)
				{
					strncpy(net_rdv_code, r->e.code, RDV_CODE_LEN);
					net_rdv_code[RDV_CODE_LEN] = 0;
					net_Log("partie ouverte, code %s", net_rdv_code);
				}
			}
			else if(e->type == RDV_PAIR && n >= (int)sizeof(rdv_pair_t))
			{
				struct sockaddr_in	pair;

				memset(&pair, 0, sizeof(pair));
				pair.sin_family = AF_INET;
				pair.sin_addr.s_addr = r->ip;
				pair.sin_port = r->port;

				net_Dit("hote trouve, connexion...");
				net_Log("pair annonce : %s:%d",
					inet_ntoa(pair.sin_addr),
					(int)ntohs(pair.sin_port));

				net_PerceVers(&pair);

				// L'invite peut des lors parler a l'hote : ses
				// HELLO feront eux memes le reste du percage.
				if(net_hote == false)
				{
					net_adr_hote = pair;
					net_rdv_attend = false;
				}
			}
			else if(e->type == RDV_ERREUR && n >= (int)sizeof(rdv_pair_t))
			{
				if(r->motif == RDV_ERR_INCONNU)
				{
					net_Dit("ce code ne correspond a aucune partie");
					net_Log("code inconnu : %s", net_rdv_code);
				}
				else if(r->motif == RDV_ERR_PLEIN)
				{
					net_Dit("le serveur est sature");
					net_Log("le rendez-vous est plein");
				}
				else if(r->motif == RDV_ERR_AUCUNE)
				{
					net_Dit("aucune partie libre pour l'instant");
					net_Log("aucune partie ouverte, ou toutes completes");
				}
				else
					net_Log("rendez-vous : version depareillee");

				net_rdv_attend = false;
			}

			continue;
		}

		if(e->type == NET_PERCE)
			continue;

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

			net_places[slot].vu = net_Horloge();

			if(e->type == NET_CHAT
				&& n >= (int)sizeof(net_chat_t))
			{
				net_chat_t	*c = (net_chat_t *)tampon;
				int		k;

				c->nom[NET_NOM_MAX - 1] = 0;
				c->texte[NET_CHAT_MAX - 1] = 0;

				net_chat_Recoit(c->nom, c->texte);

				// L'hote REPASSE la ligne aux autres : deux invites
				// n'ont aucun moyen de se parler directement.
				for(k = 1; k < NET_MAX_JOUEURS; k++)
				if(net_places[k].used && k != slot)
				{
					c->e.slot = (byte)k;
					net_Envoie(c, sizeof(*c), &net_places[k].adr);
				}
			}
			else if(e->type == NET_MORT
				&& n >= (int)sizeof(net_mort_t))
			{
				// C'est la VICTIME qui annonce, pas le tueur.
				//
				// Chacun est seul juge des coups qu'il encaisse : sa
				// position chez lui fait foi, celle qu'on interpole
				// n'est qu'une approximation. Et se declarer tueur
				// serait une porte ouverte a qui voudrait tricher.
				net_udp_Marque(((net_mort_t *)tampon)->tueur, 1);
			}
			else if(e->type == NET_ADIEU)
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
				net_places[slot].maj++;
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
				net_Dit("connecte");
				net_mon_slot = (int)e->slot;
			}
			else if(e->type == NET_REFUS)
			{
				net_Log("connexion refusee par l'hote");
				net_udp_Ferme();
				return;
			}
			else if(e->type == NET_CHAT
				&& n >= (int)sizeof(net_chat_t))
			{
				net_chat_t	*c = (net_chat_t *)tampon;

				c->nom[NET_NOM_MAX - 1] = 0;
				c->texte[NET_CHAT_MAX - 1] = 0;
				net_chat_Recoit(c->nom, c->texte);
			}
			else if(e->type == NET_ETAT_TOUS
				&& n >= (int)sizeof(net_etat_tous_t))
			{
				net_reste_recu = (float)((net_etat_tous_t *)tampon)->reste_ms;
				net_BlocsApplique((net_etat_tous_t *)tampon);
				net_etat_tous_t	*p = (net_etat_tous_t *)tampon;
				int		i;

				for(i = 0; i < NET_MAX_JOUEURS; i++)
				{
					net_places[i].used = p->occupe[i] ? true : false;
					net_places[i].a = p->a[i];
					net_places[i].maj++;
					strncpy(net_places[i].nom, p->nom[i],
						NET_NOM_MAX - 1);
				}

				net_places[0].vu = net_Horloge();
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

	// Ce que les AUTRES verront : l'hote en chasseur, l'invite en
	// creature. C'est une apparence, pas une entite.
	a->entity_id = net_hote ? PERSO : MORBAK;

	// Hors partie il n'y a pas d'avatar a relever, et la liste des
	// entites peut ne pas exister encore : on annonce une position
	// nulle plutot que d'aller la chercher.
	if(ProgramState != PS_GAME)
		return;

	// Ce que JE pilote : toujours le PERSO.
	//
	// On cherchait ici l'entite portant l'apparence annoncee, donc une
	// MORBAK chez l'invite. Or l'invite joue un PERSO comme tout le
	// monde : la recherche tombait sur une araignee de l'IA, ou sur
	// rien, et l'avatar partait avec vivant = 0. L'hote le recevait
	// donc mort et ne l'affichait jamais. Chacun voyait l'autre
	// connecte, et personne ne voyait personne.
	Ent = o_FindEntity(PERSO);

	if(!Ent)
		return;

	a->x  = Ent->ent_anim.Pos.X;
	a->y  = Ent->ent_anim.Pos.Y;
	a->z  = Ent->ent_anim.Pos.Z;
	// Le TANGAGE vient de la camera, pas de l'entite.
	//
	// Rot.X du joueur reste a zero : rien ne l'y ecrit, le regard
	// vertical vivant dans gCamera.Rot.X. On envoyait donc un tangage
	// toujours nul, et l'arme des joueurs distants restait obstinement
	// a l'horizontale quoi qu'ils visent.
	a->rx = gCamera.Rot.X;
	a->ry = Ent->ent_anim.Rot.Y;
	a->rz = Ent->ent_anim.Rot.Z;
	a->vie = (int)Ent->Monster_Life;
	a->vivant = 1;
	// L'arme portee se lit MAINTENANT, pas au dernier coup de feu.
	//
	// net_arme_locale n'etait renseignee que par net_udp_DeclareTir :
	// tant que le joueur ne tirait pas, les autres voyaient la valeur
	// initiale, zero. D'ou une massue ramassee qui n'apparaissait chez
	// personne, et un changement d'arme qui ne se voyait pas.
	net_arme_locale = gPlayerHasGun;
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


static void net_RdvInterroge()
{
	rdv_entete_t	q;

	if(net_rdv_attend == false)
		return;

	// Toutes les demi-secondes : assez pour ne pas trainer au
	// lancement, assez peu pour ne pas marteler le serveur.
	if(net_Horloge() - net_rdv_dernier < 500.0f)
		return;

	net_rdv_dernier = net_Horloge();

	memset(&q, 0, sizeof(q));
	q.protocole = RDV_PROTOCOLE;

	if(net_hote)
	{
		// L'hote se re-annonce sans fin. La repetition prouve qu'il
		// est toujours la ET maintient ouverte la correspondance de
		// sa box, qu'une inactivite de trente secondes refermerait.
		q.type = RDV_HOTE;

		// Ce que la page web affichera. L'effectif est recalcule a
		// chaque annonce : elle se met donc a jour toute seule quand
		// quelqu'un entre ou sort.
		strncpy(q.nom, net_svname.string, RDV_NOM_MAX - 1);
		q.joueurs = (unsigned char)net_udp_NbJoueurs();
	}
	else if(net_rdv_code[0])
	{
		q.type = RDV_JOIN;
		strncpy(q.code, net_rdv_code, RDV_CODE_LEN);
	}
	else
	{
		// Sans code : n'importe quelle partie ou il reste de la place.
		// Le serveur choisit, et repond par le meme RDV_PAIR.
		q.type = RDV_AUTO;
	}

	net_Envoie(&q, sizeof(q), &net_rdv_adr);
}


static void net_Emet()
{
	net_RdvInterroge();
	net_Perce();

	if(net_Horloge() - net_dernier_envoi < NET_PERIODE_MS)
		return;

	net_dernier_envoi = net_Horloge();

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
		// Rien a qui parler tant que le rendez-vous n'a pas repondu.
		if(net_rdv_attend)
			return;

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

	net_Dit("partie ouverte");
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

		// On previent AUSSI le serveur de rendez-vous.
		//
		// Le prevenir n'etait pas prevu : une partie quittee restait
		// affichee sur le lobby jusqu'a ses trente secondes d'oubli,
		// avec un code mort, et le placement automatique y envoyait des
		// arrivants vers quelqu'un deja revenu a son menu.
		if(net_hote && net_rdv_adr.sin_port != 0)
		{
			rdv_entete_t	f;

			memset(&f, 0, sizeof(f));
			f.type = RDV_FERME;
			f.protocole = RDV_PROTOCOLE;

			net_Envoie(&f, sizeof(f), &net_rdv_adr);
		}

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
	net_message[0] = 0;
	memset(&net_rdv_adr, 0, sizeof(net_rdv_adr));
	net_rdv_attend = false;
}


// A appeler apres une operation longue et bloquante, un chargement de
// carte typiquement.
//
// Pendant ce temps la, personne ne pompe le reseau : les horodatages
// vieillissent alors que rien n'est casse. En sortant, chacun regardait
// le silence accumule et concluait que l'autre etait mort. Le delai est
// cense mesurer une liaison rompue, pas notre propre occupation.
void net_ReprendSouffle()
{
	int	i;

	if(net_ouvert == false)
		return;

	for(i = 0; i < NET_MAX_JOUEURS; i++)
		net_places[i].vu = net_Horloge();
}

void net_udp_Process()
{
	if(net_ouvert == false)
		return;

	net_Recoit();

	if(net_hote)
	{
		// LE CHRONOMETRE NE COURT PAS TOUT SEUL.
		//
		// Il partait a l'entree dans le manoir, si bien que l'hote arrive
		// le premier voyait fondre ses dix minutes pendant qu'il
		// attendait quelqu'un. On le repousse tant qu'on est seul : la
		// partie commence quand il y a une partie.
		if(net_udp_NbJoueurs() <= 1)
			net_debut_partie = net_Horloge();

		net_HoteExpire();
	}
	else if(net_mon_slot >= 0
		&& net_Horloge() - net_places[0].vu > NET_SILENCE_MAX)
	{
		net_Dit("l'hote ne repond plus");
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
	v->maj = net_places[slot].maj;
	strncpy(v->nom, net_places[slot].nom, NET_NOM_MAX - 1);
	v->nom[NET_NOM_MAX - 1] = 0;

	return v;
}


int net_udp_MonSlot()
{
	return net_mon_slot;
}


//======================================================================
//	Passer par le rendez-vous
//======================================================================

hBool net_udp_HotePublic()
{
	if(net_udp_ServeurOuvre() == false)
		return false;

	if(net_Resout(net_rdvip.string, (int)net_rdvport.value,
		&net_rdv_adr) == false)
	{
		net_Log("rendez-vous introuvable : %s", net_rdvip.string);
		net_udp_Ferme();
		return false;
	}

	net_rdv_code[0] = 0;
	net_rdv_attend = true;
	net_rdv_dernier = 0.0f;

	net_Log("annonce de la partie a %s", net_rdvip.string);

	return true;
}


// Rejoindre : par code, ou au hasard des places libres.
//
// Un code vide n'est pas une erreur, c'est une demande : � mets moi ou
// il reste de la place �. C'est ce que veut un joueur qui arrive sans
// que personne ne lui ait rien communique.
hBool net_udp_RejointCode(const char *code)
{
	if(net_udp_ClientOuvre() == false)
		return false;

	if(net_Resout(net_rdvip.string, (int)net_rdvport.value,
		&net_rdv_adr) == false)
	{
		net_Log("rendez-vous introuvable : %s", net_rdvip.string);
		net_udp_Ferme();
		return false;
	}

	if(code && *code)
		strncpy(net_rdv_code, code, RDV_CODE_LEN);
	else
		net_rdv_code[0] = 0;

	net_rdv_code[RDV_CODE_LEN] = 0;

	// On efface l'adresse posee par net_udp_ClientOuvre : c'est le
	// rendez-vous qui donnera la vraie, et parler avant serait parler
	// dans le vide.
	memset(&net_adr_hote, 0, sizeof(net_adr_hote));

	net_rdv_attend = true;
	net_rdv_dernier = 0.0f;

	if(net_rdv_code[0])
	{
		net_Dit("recherche de la partie...");
		net_Log("recherche de la partie %s", net_rdv_code);
	}
	else
	{
		net_Dit("recherche d'une partie ouverte...");
		net_Log("recherche d'une partie ouverte");
	}

	return true;
}


const char *net_udp_Code()
{
	return net_rdv_code;
}


const char *net_udp_Message()
{
	return net_message;
}
