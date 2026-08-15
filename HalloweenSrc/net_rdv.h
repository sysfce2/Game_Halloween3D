/************************************************************************
 *	Halloween - protocole de rendez-vous				*
 *									*
 *	Partage entre le jeu et le petit serveur de HTOOLS/rdv. Les	*
 *	deux compilent CE fichier : une structure qui change d'un cote	*
 *	casse la compilation de l'autre, au lieu de produire deux	*
 *	binaires qui ne se comprennent plus en silence.			*
 *									*
 *									*
 *	A quoi sert ce serveur, et surtout a quoi il ne sert PAS	*
 *									*
 *	Deux joueurs derriere leur box ne peuvent pas s'appeler : ni	*
 *	l'un ni l'autre ne connait l'adresse publique que sa box	*
 *	fabrique, et aucune des deux ne laisse entrer un paquet qu'elle	*
 *	n'a pas sollicite.						*
 *									*
 *	Le serveur ne fait donc qu'une chose : il regarde d'ou vient	*
 *	chaque paquet — c'est l'adresse publique — et donne a chacun	*
 *	celle de l'autre. Ensuite ils s'envoient des paquets		*
 *	simultanement : les premiers sont jetes par la box d'en face,	*
 *	mais chaque paquet SORTANT ouvre au passage un trou dans sa	*
 *	propre box pour le retour. Au bout de quelques essais, ca	*
 *	passe.								*
 *									*
 *	Le serveur ne voit alors plus rien : le jeu circule en direct	*
 *	entre les machines. Il ne transporte aucune donnee de partie,	*
 *	ne coute presque aucune bande passante, et peut tenir sur	*
 *	n'importe quelle petite machine.				*
 *									*
 *									*
 *	Ce qui echoue, et qu'il faut savoir				*
 *									*
 *	Les NAT dits symetriques allouent un port different par		*
 *	destination : le trou perce vers le serveur ne vaut alors rien	*
 *	pour le pair. Environ 8 a 15 % des connexions, davantage en 4G	*
 *	et en entreprise. Il faudra un repli — le relais de Steam s'y	*
 *	prete, gratuitement, pour cette minorite.			*
 ************************************************************************/

#ifndef NET_RDV_INCLUDED
#define NET_RDV_INCLUDED

#define RDV_PROTOCOLE		1
#define RDV_PORT_DEFAUT		24660

// Code de partie, celui qu'on se communique de vive voix. Six caracteres
// pris dans un alphabet sans O ni 0, sans I ni 1 : ils se dictent au
// telephone sans etre confondus.
#define RDV_CODE_LEN		6
#define RDV_ALPHABET		"ABCDEFGHJKLMNPQRSTUVWXYZ23456789"

// Une partie oubliee disparait : un hote qui ferme son jeu ne laisse pas
// son code reserve pour toujours.
#define RDV_PARTIE_TTL_MS	30000

#define RDV_MAX_PARTIES		256

// Effectif maximum d'une partie. Doit valoir NET_MAX_JOUEURS ; il est
// redit ici pour que le serveur de rendez-vous, qui ne connait rien du
// jeu, sache reconnaitre une partie complete.
#define RDV_PLACES		4

// Nom de la partie, affiche sur la page web.
#define RDV_NOM_MAX		24

// Port du petit serveur web qui liste les parties. Separe du port de
// jeu : l'un parle UDP, l'autre HTTP.
#define RDV_PORT_WEB		24661


enum
{
	RDV_HOTE = 60,		// hote -> rdv : j'ouvre, et je le repete
	RDV_CODE,		// rdv -> hote : voici ton code
	RDV_JOIN,		// invite -> rdv : je veux ce code
	RDV_PAIR,		// rdv -> les deux : voici l'autre
	RDV_ERREUR,		// rdv -> demandeur : code inconnu, ou plein
	RDV_AUTO,		// invite -> rdv : n'importe quelle partie ou
				// il reste de la place
	RDV_FERME		// hote -> rdv : j'arrete, oublie ma partie
};

// Motifs d'erreur, pour dire au joueur ce qui cloche plutot que
// « connexion impossible ».
enum
{
	RDV_ERR_INCONNU = 1,
	RDV_ERR_PLEIN,
	RDV_ERR_PROTOCOLE,
	RDV_ERR_AUCUNE		// aucune partie ouverte, ou toutes pleines
};


// Les paquets de rendez-vous voyagent sur LE MEME socket que le jeu :
// c'est indispensable, la box ne fabrique une correspondance que pour le
// socket qui a emis. Leur type commence donc a 60 pour ne jamais croiser
// ceux du jeu.
typedef struct
{
	unsigned char	type;
	unsigned char	protocole;
	unsigned char	joueurs;	// effectif annonce, pour la page web
	unsigned char	reserve2;
	char		code[RDV_CODE_LEN + 2];
	char		nom[RDV_NOM_MAX];

} rdv_entete_t;

// Adresse publique d'un pair, telle que le serveur l'a vue.
typedef struct
{
	rdv_entete_t	e;
	unsigned int	ip;		// en ordre reseau
	unsigned short	port;		// en ordre reseau
	unsigned short	motif;		// pour RDV_ERREUR

} rdv_pair_t;


#endif // NET_RDV_INCLUDED
