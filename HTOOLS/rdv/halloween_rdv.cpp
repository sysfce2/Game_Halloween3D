/************************************************************************
 *	Halloween - serveur de rendez-vous				*
 *									*
 *	Un binaire a part, sans rien du jeu : ni OpenGL, ni SDL, ni	*
 *	donnees. Il tient dans un socket et un tableau.			*
 *									*
 *	Compilation :							*
 *	  clang++ -O2 -o halloween_rdv halloween_rdv.cpp		*
 *	  g++     -O2 -o halloween_rdv halloween_rdv.cpp		*
 *									*
 *	Lancement :							*
 *	  ./halloween_rdv [port]        (24660 par defaut)		*
 *									*
 *	Il n'a besoin d'aucun droit particulier, ne lit ni n'ecrit	*
 *	aucun fichier, et ne garde rien en memoire au dela de trente	*
 *	secondes. Voir net_rdv.h pour ce qu'il fait et ce qu'il ne fait	*
 *	pas.								*
 ************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#include "../../HalloweenSrc/net_rdv.h"


typedef struct
{
	int			used;
	char			code[RDV_CODE_LEN + 2];
	char			nom[RDV_NOM_MAX];
	int			joueurs;
	struct sockaddr_in	hote;
	long			vu;		// millisecondes

} rdv_partie_t;


static rdv_partie_t	parties[RDV_MAX_PARTIES];
static int		sock = -1;


static long rdv_Millis()
{
	struct timespec	t;

	clock_gettime(CLOCK_MONOTONIC, &t);

	return (long)t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}


static void rdv_Trace(const struct sockaddr_in *a, const char *quoi,
			const char *code)
{
	char	ip[64];

	inet_ntop(AF_INET, &a->sin_addr, ip, sizeof(ip));

	printf("[%s:%d] %s %s\n", ip, (int)ntohs(a->sin_port), quoi,
		code ? code : "");
	fflush(stdout);
}


// Code tire au hasard, verifie unique. L'alphabet exclut O/0 et I/1 :
// un code se dicte de vive voix, il ne doit pas se confondre.
static void rdv_CodeNeuf(char *out)
{
	static const char	*alpha = RDV_ALPHABET;
	int			n = (int)strlen(alpha);
	int			i, essai;

	for(essai = 0; essai < 64; essai++)
	{
		int	pris = 0;

		for(i = 0; i < RDV_CODE_LEN; i++)
			out[i] = alpha[rand() % n];
		out[RDV_CODE_LEN] = 0;

		for(i = 0; i < RDV_MAX_PARTIES; i++)
			if(parties[i].used && strcmp(parties[i].code, out) == 0)
				pris = 1;

		if(!pris)
			return;
	}
}


static int rdv_Trouve(const char *code)
{
	int	i;

	for(i = 0; i < RDV_MAX_PARTIES; i++)
		if(parties[i].used && strcmp(parties[i].code, code) == 0)
			return i;

	return -1;
}


// Une partie dont l'hote s'est tu depuis trente secondes est oubliee.
// Sans cela, un jeu ferme brutalement reserverait son code pour toujours.
static void rdv_Expire()
{
	long	t = rdv_Millis();
	int	i;

	for(i = 0; i < RDV_MAX_PARTIES; i++)
	if(parties[i].used)
	if(t - parties[i].vu > RDV_PARTIE_TTL_MS)
	{
		printf("partie %s oubliee\n", parties[i].code);
		fflush(stdout);
		parties[i].used = 0;
	}
}


static void rdv_Envoie(const void *p, int n, const struct sockaddr_in *a)
{
	sendto(sock, p, n, 0, (const struct sockaddr *)a, sizeof(*a));
}


static void rdv_Erreur(const struct sockaddr_in *a, int motif)
{
	rdv_pair_t	r;

	memset(&r, 0, sizeof(r));
	r.e.type = RDV_ERREUR;
	r.e.protocole = RDV_PROTOCOLE;
	r.motif = (unsigned short)motif;

	rdv_Envoie(&r, sizeof(r), a);
}


// L'hote annonce sa partie, et le repete. La repetition sert deux fois :
// elle prouve qu'il est toujours la, et elle maintient ouverte la
// correspondance que sa box a fabriquee.
static void rdv_Hote(const rdv_entete_t *h, const struct sockaddr_in *a)
{
	rdv_pair_t	r;
	int		i, libre = -1;

	// Deja annonce ? On ne consomme pas un second code.
	for(i = 0; i < RDV_MAX_PARTIES; i++)
	{
		if(parties[i].used == 0)
		{
			if(libre < 0)
				libre = i;
			continue;
		}

		if(parties[i].hote.sin_addr.s_addr == a->sin_addr.s_addr
			&& parties[i].hote.sin_port == a->sin_port)
		{
			parties[i].vu = rdv_Millis();
			strncpy(parties[i].nom, h->nom, RDV_NOM_MAX - 1);
			parties[i].joueurs = h->joueurs;

			memset(&r, 0, sizeof(r));
			r.e.type = RDV_CODE;
			r.e.protocole = RDV_PROTOCOLE;
			strcpy(r.e.code, parties[i].code);
			rdv_Envoie(&r, sizeof(r), a);
			return;
		}
	}

	if(libre < 0)
	{
		rdv_Erreur(a, RDV_ERR_PLEIN);
		return;
	}

	memset(&parties[libre], 0, sizeof(parties[libre]));
	parties[libre].used = 1;
	parties[libre].hote = *a;
	parties[libre].vu = rdv_Millis();
	rdv_CodeNeuf(parties[libre].code);
	strncpy(parties[libre].nom, h->nom, RDV_NOM_MAX - 1);
	parties[libre].joueurs = h->joueurs;

	memset(&r, 0, sizeof(r));
	r.e.type = RDV_CODE;
	r.e.protocole = RDV_PROTOCOLE;
	strcpy(r.e.code, parties[libre].code);
	rdv_Envoie(&r, sizeof(r), a);

	rdv_Trace(a, "ouvre la partie", parties[libre].code);
}


// Un invite demande un code. On donne a CHACUN l'adresse de l'autre, et
// dans cet ordre : l'hote d'abord, pour qu'il ait perce son trou avant
// que le premier paquet de l'invite n'arrive.
static void rdv_Join(const rdv_entete_t *h, const struct sockaddr_in *a)
{
	rdv_pair_t	r;
	int		i = rdv_Trouve(h->code);

	if(i < 0)
	{
		rdv_Trace(a, "demande un code inconnu :", h->code);
		rdv_Erreur(a, RDV_ERR_INCONNU);
		return;
	}

	memset(&r, 0, sizeof(r));
	r.e.type = RDV_PAIR;
	r.e.protocole = RDV_PROTOCOLE;
	strcpy(r.e.code, parties[i].code);

	// A l'hote : voici l'invite.
	r.ip = a->sin_addr.s_addr;
	r.port = a->sin_port;
	rdv_Envoie(&r, sizeof(r), &parties[i].hote);

	// A l'invite : voici l'hote.
	r.ip = parties[i].hote.sin_addr.s_addr;
	r.port = parties[i].hote.sin_port;
	rdv_Envoie(&r, sizeof(r), a);

	rdv_Trace(a, "rejoint", parties[i].code);
}



/************************************************************************
 *	La page web des parties en cours				*
 *									*
 *	Un second socket, en TCP celui la, sur son propre port. Il ne	*
 *	sert que deux choses : la page, et la liste en JSON qu'elle	*
 *	rafraichit toute seule.						*
 *									*
 *	Pas de bibliotheque web, pas de fichier a deployer : la page	*
 *	est dans le binaire. On depose un executable sur le serveur et	*
 *	c'est fini. Il se place derriere un nginx ou un caddy pour le	*
 *	nom de domaine et le certificat, par un simple proxy_pass.	*
 ************************************************************************/

static int web_sock = -1;


static void web_Json(char *out, int taille)
{
	int	n = 0;
	int	i;
	int	premier = 1;
	long	t = rdv_Millis();

	n += snprintf(out + n, taille - n, "{\"parties\":[");

	for(i = 0; i < RDV_MAX_PARTIES && n < taille - 256; i++)
	{
		if(parties[i].used == 0)
			continue;

		n += snprintf(out + n, taille - n,
			"%s{\"code\":\"%s\",\"nom\":\"%s\",\"joueurs\":%d,"
			"\"places\":%d,\"complete\":%s}",
			premier ? "" : ",",
			parties[i].code,
			parties[i].nom[0] ? parties[i].nom : "partie",
			parties[i].joueurs,
			RDV_PLACES,
			parties[i].joueurs >= RDV_PLACES ? "true" : "false");

		premier = 0;
	}

	snprintf(out + n, taille - n, "]}");
}


static const char *web_page =
"<!doctype html><html lang=\"fr\"><head><meta charset=\"utf-8\">"
"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
"<title>Halloween 3D - parties en cours</title><style>"
":root{--sol:#141319;--carte:#1c1b24;--trait:#302e3c;--txt:#e9e7f0;"
"--doux:#9a96ab;--braise:#ef8843;--vert:#4cb98a}"
"*{box-sizing:border-box}"
"body{margin:0;background:var(--sol);color:var(--txt);"
"font:16px/1.6 -apple-system,BlinkMacSystemFont,'Segoe UI',system-ui,sans-serif}"
".p{max-width:44rem;margin:0 auto;padding:3rem 1.25rem 5rem}"
"h1{font-family:'Avenir Next Condensed',Futura,'Trebuchet MS',sans-serif;"
"font-size:clamp(2rem,6vw,2.9rem);margin:.2rem 0 .4rem;letter-spacing:-.01em}"
".s{text-transform:uppercase;letter-spacing:.18em;font-size:.72rem;"
"color:var(--braise);font-weight:600}"
".c{color:var(--doux);margin:0 0 2rem;max-width:60ch}"
"table{width:100%;border-collapse:collapse;background:var(--carte);"
"border:1px solid var(--trait);border-radius:3px;overflow:hidden}"
"th{text-align:left;font-size:.72rem;text-transform:uppercase;"
"letter-spacing:.1em;color:var(--doux);font-weight:600;"
"padding:.7rem .9rem;border-bottom:1px solid var(--trait)}"
"td{padding:.7rem .9rem;border-bottom:1px solid var(--trait)}"
"tr:last-child td{border-bottom:0}"
"code{font-family:'SF Mono',ui-monospace,Menlo,monospace;font-size:1.05rem;"
"letter-spacing:.12em;color:var(--braise)}"
"button{font:inherit;font-size:.82rem;color:var(--txt);background:none;"
"border:1px solid var(--trait);border-radius:2px;padding:.25rem .6rem;"
"cursor:pointer}button:hover{border-color:var(--braise);color:var(--braise)}"
".v{display:inline-block;width:.5rem;height:.5rem;border-radius:50%;"
"background:var(--vert);margin-right:.5rem}"
".x{padding:2.5rem .9rem;text-align:center;color:var(--doux)}"
"tr.f{opacity:.45}tr.f .v{background:var(--doux)}"
".m{margin-top:2.75rem;border-top:1px solid var(--trait);padding-top:1.75rem}"
".m h2{font-family:'Avenir Next Condensed',Futura,'Trebuchet MS',sans-serif;"
"font-size:1.45rem;margin:0 0 .9rem;letter-spacing:-.01em}"
".m ol{margin:0 0 1.1rem;padding-left:1.15rem;color:var(--doux);max-width:60ch}"
".m li{margin-bottom:.5rem}.m li b{color:var(--txt);font-weight:600}"
".m p{color:var(--doux);max-width:60ch;margin:0 0 .8rem}"
".m a{color:var(--braise)}"
"footer{margin-top:2rem;color:var(--doux);font-size:.875rem;max-width:60ch}"
"</style></head><body><div class=\"p\">"
"<div class=\"s\">Halloween 3D</div><h1>Parties en cours</h1>"
"<p class=\"c\">Note le code, puis tape <code>joincode CODE</code> dans la "
"console du jeu. Une partie disparait d'ici trente secondes apres que son "
"hote a ferme.</p>"
"<table><thead><tr><th>Partie</th><th>Code</th><th>Joueurs</th><th></th></tr>"
"</thead><tbody id=\"t\"></tbody></table>"
"<section class=\"m\"><h2>Jouer a plusieurs</h2><ol>"
"<li><b>L'hote ouvre une partie</b> depuis le jeu. Le serveur lui rend un code "
"de six caracteres, et la partie apparait dans la liste ci-dessus.</li>"
"<li><b>Les invites relevent le code</b> — ici, ou dicte de vive voix : "
"l'alphabet exclut le O et le zero, le I et le un, pour qu'aucun caractere ne "
"se confonde au telephone.</li>"
"<li><b>Chacun tape <code>joincode CODE</code></b> dans la console du jeu. "
"Jusqu'a quatre joueurs par partie.</li></ol>"
"<p>Une partie sans nouvelles depuis trente secondes s'efface d'elle-meme : un "
"jeu ferme brutalement ne garde pas son code pour autant.</p>"
"<p>Il arrive que la liaison directe ne s'etablisse pas — environ une box sur "
"dix, davantage en 4G et en entreprise, n'ouvre pas le passage. Il n'y a rien a "
"regler de votre cote.</p>"
"<p><a href=\"https://jmapp.com/halloween3d.php\">Le jeu, et ou le "
"telecharger</a></p></section>"
"<footer>Ce serveur ne fait que mettre les joueurs en relation : une fois la "
"partie lancee, le jeu circule directement entre les machines et ne passe "
"plus par ici.</footer></div><script>"
"function copie(c){navigator.clipboard&&navigator.clipboard.writeText("
"'joincode '+c)}"
"function maj(){fetch('/parties.json').then(r=>r.json()).then(d=>{"
"var t=document.getElementById('t');"
"if(!d.parties.length){t.innerHTML='<tr><td colspan=4 class=\"x\">"
"Aucune partie ouverte pour le moment.</td></tr>';return}"
"t.innerHTML=d.parties.map(p=>'<tr class=\"'+(p.complete?'f':'')+'\">'+"
"'<td><span class=\"v\"></span>'+p.nom+'</td>'+"
"'<td><code>'+p.code+'</code></td>'+"
"'<td>'+p.joueurs+' / '+(p.places||4)+(p.complete?' complete':'')+'</td>'+"
"'<td>'+(p.complete?'':'<button onclick=\"copie(\\''+p.code+'\\')\">copier</button>')+'</td></tr>'"
").join('')}).catch(()=>{})}"
"maj();setInterval(maj,5000);"
"</script></body></html>";


static void web_Sert()
{
	struct sockaddr_in	de;
	socklen_t		lg = sizeof(de);
	int			c;
	char			req[1024];
	char			corps[8192];
	char			rep[24576];
	int			n;

	c = accept(web_sock, (struct sockaddr *)&de, &lg);

	if(c < 0)
		return;

	n = (int)recv(c, req, sizeof(req) - 1, 0);

	if(n <= 0)
	{
		close(c);
		return;
	}

	req[n] = 0;

	if(strncmp(req, "GET /parties.json", 17) == 0)
	{
		web_Json(corps, sizeof(corps));
		snprintf(rep, sizeof(rep),
			"HTTP/1.1 200 OK\r\n"
			"Content-Type: application/json; charset=utf-8\r\n"
			"Cache-Control: no-store\r\n"
			"Access-Control-Allow-Origin: *\r\n"
			"Content-Length: %d\r\n"
			"Connection: close\r\n\r\n%s",
			(int)strlen(corps), corps);
	}
	else
	{
		snprintf(rep, sizeof(rep),
			"HTTP/1.1 200 OK\r\n"
			"Content-Type: text/html; charset=utf-8\r\n"
			"Content-Length: %d\r\n"
			"Connection: close\r\n\r\n%s",
			(int)strlen(web_page), web_page);
	}

	send(c, rep, (int)strlen(rep), 0);
	close(c);
}


static void web_Ouvre(int port)
{
	struct sockaddr_in	local;
	int			oui = 1;

	web_sock = socket(AF_INET, SOCK_STREAM, 0);

	if(web_sock < 0)
		return;

	setsockopt(web_sock, SOL_SOCKET, SO_REUSEADDR, &oui, sizeof(oui));

	memset(&local, 0, sizeof(local));
	local.sin_family = AF_INET;
	local.sin_addr.s_addr = htonl(INADDR_ANY);
	local.sin_port = htons((unsigned short)port);

	if(bind(web_sock, (struct sockaddr *)&local, sizeof(local)) < 0
		|| listen(web_sock, 8) < 0)
	{
		fprintf(stderr, "page web indisponible : port %d pris\n", port);
		close(web_sock);
		web_sock = -1;
		return;
	}

	printf("page des parties sur le port %d\n", port);
	fflush(stdout);
}


// L'hote raccroche.
//
// Sans ce message, une partie quittee restait affichee jusqu'a ses
// trente secondes d'oubli : le lobby proposait un code mort, et le
// placement automatique y envoyait des arrivants vers quelqu'un qui
// etait deja revenu a son menu. Le delai reste la pour les departs
// brutaux, coupure de courant comprise ; ce message sert aux autres,
// c'est-a-dire a presque tous.
static void rdv_Ferme(const struct sockaddr_in *a)
{
	int	i;

	for(i = 0; i < RDV_MAX_PARTIES; i++)
	{
		if(parties[i].used == 0)
			continue;

		if(parties[i].hote.sin_addr.s_addr != a->sin_addr.s_addr
			|| parties[i].hote.sin_port != a->sin_port)
			continue;

		rdv_Trace(a, "ferme la partie", parties[i].code);
		parties[i].used = 0;
		return;
	}
}


// Placer un joueur qui ne connait aucun code.
//
// On choisit la partie la PLUS REMPLIE parmi celles qui ont encore de
// la place. Prendre la plus vide disperserait les arrivants sur des
// parties a un joueur, ou personne ne trouve personne ; en remplissant
// d'abord, on obtient des parties jouables, et une nouvelle ne s'ouvre
// que lorsque les precedentes sont completes.
static void rdv_Auto(const rdv_entete_t *h, const struct sockaddr_in *a)
{
	rdv_pair_t	r;
	int		i, choix = -1;

	for(i = 0; i < RDV_MAX_PARTIES; i++)
	{
		if(parties[i].used == 0)
			continue;
		if(parties[i].joueurs >= RDV_PLACES)
			continue;

		// Ne pas le renvoyer chez lui : une partie hebergee par la
		// meme adresse est vraisemblablement la sienne.
		if(parties[i].hote.sin_addr.s_addr == a->sin_addr.s_addr
			&& parties[i].hote.sin_port == a->sin_port)
			continue;

		if(choix < 0 || parties[i].joueurs > parties[choix].joueurs)
			choix = i;
	}

	if(choix < 0)
	{
		rdv_Trace(a, "cherche une partie : aucune libre", 0);
		rdv_Erreur(a, RDV_ERR_AUCUNE);
		return;
	}

	memset(&r, 0, sizeof(r));
	r.e.type = RDV_PAIR;
	r.e.protocole = RDV_PROTOCOLE;
	strcpy(r.e.code, parties[choix].code);

	r.ip = a->sin_addr.s_addr;
	r.port = a->sin_port;
	rdv_Envoie(&r, sizeof(r), &parties[choix].hote);

	r.ip = parties[choix].hote.sin_addr.s_addr;
	r.port = parties[choix].hote.sin_port;
	rdv_Envoie(&r, sizeof(r), a);

	rdv_Trace(a, "place automatiquement dans", parties[choix].code);
}


int main(int argc, char **argv)
{
	struct sockaddr_in	local;
	int			port = RDV_PORT_DEFAUT;

	if(argc > 1)
		port = atoi(argv[1]);

	srand((unsigned int)time(NULL));
	memset(parties, 0, sizeof(parties));

	sock = socket(AF_INET, SOCK_DGRAM, 0);

	if(sock < 0)
	{
		fprintf(stderr, "socket impossible\n");
		return 1;
	}

	memset(&local, 0, sizeof(local));
	local.sin_family = AF_INET;
	local.sin_addr.s_addr = htonl(INADDR_ANY);
	local.sin_port = htons((unsigned short)port);

	if(bind(sock, (struct sockaddr *)&local, sizeof(local)) < 0)
	{
		fprintf(stderr, "port %d deja pris\n", port);
		return 1;
	}

	web_Ouvre(argc > 2 ? atoi(argv[2]) : RDV_PORT_WEB);

	printf("rendez-vous Halloween sur le port %d\n", port);
	printf("(il ne transporte aucune donnee de partie)\n");
	fflush(stdout);

	for(;;)
	{
		char			tampon[512];
		struct sockaddr_in	de;
		socklen_t		lg = sizeof(de);
		struct timeval		tv;
		fd_set			lecture;
		int			n;

		// Une seconde d'attente au plus : de quoi expirer les
		// parties mortes meme quand plus personne ne parle.
		FD_ZERO(&lecture);
		FD_SET(sock, &lecture);
		if(web_sock >= 0)
			FD_SET(web_sock, &lecture);

		tv.tv_sec = 1;
		tv.tv_usec = 0;

		if(select((web_sock > sock ? web_sock : sock) + 1,
			&lecture, NULL, NULL, &tv) > 0)
		{
			if(web_sock >= 0 && FD_ISSET(web_sock, &lecture))
				web_Sert();

			if(FD_ISSET(sock, &lecture))
			{
				n = (int)recvfrom(sock, tampon, sizeof(tampon), 0,
						(struct sockaddr *)&de, &lg);

				if(n >= (int)sizeof(rdv_entete_t))
				{
					rdv_entete_t	*e = (rdv_entete_t *)tampon;

					e->code[RDV_CODE_LEN] = 0;

					if(e->protocole != RDV_PROTOCOLE)
						rdv_Erreur(&de, RDV_ERR_PROTOCOLE);
					else if(e->type == RDV_HOTE)
						rdv_Hote(e, &de);
					else if(e->type == RDV_JOIN)
						rdv_Join(e, &de);
					else if(e->type == RDV_AUTO)
						rdv_Auto(e, &de);
					else if(e->type == RDV_FERME)
						rdv_Ferme(&de);
				}
			}
		}

		rdv_Expire();
	}

	return 0;
}
