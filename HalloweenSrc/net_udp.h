/********************************************************
 *	Halloween - couche reseau UDP			*
 *							*
 *	Remplace net_temp_linux.cpp, qui n'etait qu'un	*
 *	talon vide autour de l'ancienne bibliotheque	*
 *	NetSprocket d'Apple, abandonnee depuis		*
 *	longtemps et jamais portee.			*
 ********************************************************/

#ifndef NET_UDP_INCLUDED
#define NET_UDP_INCLUDED

#include "alloween.h"


// Un hote, plus trois invites. Voir le commentaire de net_udp.cpp pour
// la raison de ce nombre : ce n'est pas une limite technique.
#define NET_MAX_JOUEURS		4

// Le protocole tient dans un seul datagramme, toujours. Aucun
// reassemblage, aucune fragmentation a gerer.
#define NET_PROTOCOLE		1
#define NET_NOM_MAX		24

// Sans nouvelles pendant ce delai, on considere le joueur parti. Assez
// long pour survivre a un pic de latence, assez court pour ne pas garder
// un fantome dans la partie.
#define NET_SILENCE_MAX		5000.0f

// Cadence d'emission. Le jeu tourne a 40-60 images par seconde ; envoyer
// a chaque image saturerait le lien sans rien apporter, l'interpolation
// cote reception faisant le reste.
#define NET_PERIODE_MS		50.0f


// Etat d'un joueur tel qu'il circule sur le reseau.
typedef struct
{
	int	slot;			// -1 = libre
	int	entity_id;		// PERSO pour l'hote, MORBAK pour un invite
	float	x, y, z;
	float	rx, ry, rz;
	int	anim;
	int	vie;
	int	vivant;
	int	arme;			// arme en main, pour choisir le projectile
	int	tirs;			// compteur de tirs, jamais remis a zero
	int	score;
	char	nom[NET_NOM_MAX];	// pseudo, affiche au dessus de l'avatar
	int	maj;			// incremente a CHAQUE etat recu ; ne
					// circule pas sur le reseau, il sert au
					// lissage a savoir quand une nouvelle
					// position est arrivee

} net_joueur_t;


hBool	net_udp_ServeurOuvre();
hBool	net_udp_ClientOuvre();
void	net_udp_Ferme();

// A appeler UNE fois par image, avant de deplacer quoi que ce soit :
// lit ce qui est arrive, emet ce qu'il faut, expire les silencieux.
void	net_udp_Process();

// Oublie le silence accumule pendant un chargement.
void	net_ReprendSouffle();

hBool	net_udp_Actif();
int	net_udp_NbJoueurs();

// Etat des autres joueurs, pour que le jeu les affiche. Renvoie NULL
// pour un slot libre ou pour le slot local.
const net_joueur_t *net_udp_Joueur(int slot);

// Slot occupe par la machine locale, -1 tant que la poignee de main
// n'est pas faite.
int	net_udp_MonSlot();

// Le jeu declare ici ce que fait le joueur local : arme en main, et un
// coup de plus a chaque tir. Le compteur circule dans l'etat ; a
// l'arrivee, la difference avec le dernier compteur vu dit combien de
// tirs rejouer. C'est ce qui permet de transmettre un evenement sur un
// transport qui perd des paquets, sans canal fiable a ecrire.
void	net_udp_DeclareTir(int arme);

// Score, tenu par l'hote.
void	net_udp_Marque(int slot, int points);

// Cote jeu : entretient une entite par joueur distant, et rejoue leurs
// tirs. A appeler apres net_udp_Process().
void	net_AvatarsProcess();

// Vrai si cette entite est le reflet d'un joueur distant. L'IA des
// monstres doit la laisser tranquille : c'est le reseau qui la pilote.
hBool	net_EstAvatarDistant(pEntity Ent);

// Tangage du regard d'un avatar, pour incliner son arme.
float	net_TangageDe(pEntity Ent);

// Marque d'un projectile venu du reseau : NET_ID_TIR + le slot de son
// auteur. Elle voyage dans id_list, que rien d'autre n'utilise sur une
// munition.
#define NET_ID_TIR	910000.0f

// Le joueur local vient de mourir, tue par ce slot. Fait monter le score
// du tueur, et rien d'autre : la reapparition regarde le jeu.
void	net_udp_DeclareMort(int tueur);

// Temps restant a la partie, en millisecondes. Negatif si aucune limite
// n'est en cours.
float	net_udp_TempsRestant();

// L'hote lance le chronometre en entrant en partie.
void	net_udp_LancePartie();

// Temps restant et scores, en haut de l'ecran.
void	net_DrawBandeau();

// La fin de partie : tableau des scores, puis retour au menu.
void	net_FinPartieProcess();
void	net_DrawFin();

// Notre propre score : net_udp_Joueur ne parle que des autres.
int	net_udp_MonScore();


// LA CONVERSATION.
//
// Longueur d'une ligne. Quatre-vingt-quinze caracteres tiennent en
// largeur d'ecran a la police du jeu ; au dela on ne lirait plus.
#define NET_CHAT_MAX	96

void	net_udp_EnvoieChat(const char *texte);

// Range une ligne recue. Definie dans net_api.cpp, avec l'affichage.
void	net_chat_Recoit(const char *nom, const char *texte);

// Saisie et affichage, appeles par le jeu.
void	net_ChatProcess();
void	net_ChatDraw();
hBool	net_ChatOuvert();


// LA GRILLE, tenue par l'hote seul.
//
// Nombre de changements gardes en memoire et repetes a chaque etat. A
// vingt etats par seconde, soixante-quatre changements couvrent trois
// secondes de pertes — et absorbent d'un coup le cratere entier
// d'une roquette, qui casse des dizaines de cases dans la meme image.
#define NET_BLOC_MEM	64

hBool	net_udp_EstHote();
void	net_udp_NoteBloc(int x, int y, int z, int type, int shape);

// Applique un changement venu de l'hote. Definie dans block.cpp : elle
// seule sait lever la garde qui interdit aux invites de toucher la
// grille.
void	blk_AppliqueReseau(int x, int y, int z, int type, int shape);

// Fait entrer dans le monde des que la place en reseau est acquise.
// A appeler a chaque image.
void	net_PretProcess();

// Sert la demande d'entree. A appeler depuis la boucle de jeu, jamais
// depuis le dessin d'une image.
void	net_EntreeDifferee();

// Charge le manoir et entre en jeu, sans passer par l'introduction.
hBool	net_EntreEnPartie();

// Rappelle le code de la partie en haut de l'ecran, tant qu'on attend.
void	net_DispCode();

// Le pseudo au dessus de chaque joueur. A appeler dans la passe 3D,
// apres les entites, camera posee.
void	net_DrawPseudos();


// Passer par le serveur de rendez-vous plutot que par une adresse en
// clair : l'hote obtient un code, l'invite le saisit. Voir net_rdv.h
// pour le mecanisme et ses limites.
hBool	net_udp_HotePublic();
hBool	net_udp_RejointCode(const char *code);
const char *net_udp_Code();

// Ce que le joueur doit lire : ou en est la connexion, et pourquoi
// elle a echoue. Chaine vide hors partie en reseau.
const char *net_udp_Message();


#endif // NET_UDP_INCLUDED
