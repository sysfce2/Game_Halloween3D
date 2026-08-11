# Serveur de rendez-vous Halloween 3D — déploiement

Cible : `halloween.jmapp.com` (163.172.54.229)

Ce service **ne transporte aucune donnée de partie**. Il met deux joueurs
en relation, puis se tait : le jeu circule ensuite directement entre les
machines. Sa consommation est de l'ordre de quelques dizaines de paquets
par partie.

Il sert aussi la page qui liste les parties ouvertes.

---

## Ce qu'il écoute

| port | protocole | pour quoi | exposition |
|---|---|---|---|
| **24660** | **UDP** | le jeu, mise en relation | **doit être ouvert sur Internet** |
| 24661 | TCP | la page et son JSON | local seulement, derrière le proxy |

> **Le point à ne pas manquer : le 24660 est en UDP.** C'est celui-là qui
> fait tout le travail. Un pare-feu configuré pour du web n'ouvre que du
> TCP — le service démarrerait, la page s'afficherait, et aucune partie
> ne se connecterait jamais.

---

## Installation

Depuis un poste ayant accès SSH au serveur :

```sh
./deploy.sh root@halloween.jmapp.com
```

Le script copie les sources, **compile sur le serveur** — un binaire
compilé sur macOS ne s'exécute pas sur Linux — installe le service
systemd et le démarre. Il ne touche ni au pare-feu ni au reverse proxy.

Prérequis sur le serveur : `g++` et `systemd`. Rien d'autre, aucune
bibliothèque.

---

## Pare-feu

```sh
# UDP 24660 : c'est le service lui-même.
ufw allow 24660/udp

# TCP 24661 : inutile de l'ouvrir, le proxy l'atteint en local.
```

Chez Scaleway, penser aussi au **groupe de sécurité** dans la console :
la règle UDP entrante y est à ajouter séparément d'`ufw`.

---

## Nom de domaine et certificat

### Avec Caddy (le plus court)

```caddy
halloween.jmapp.com {
	reverse_proxy localhost:24661
}
```

Le certificat est obtenu et renouvelé tout seul.

### Avec nginx

```nginx
server {
	listen 80;
	server_name halloween.jmapp.com;

	location / {
		proxy_pass http://127.0.0.1:24661;
		proxy_set_header Host $host;
	}
}
```

puis `certbot --nginx -d halloween.jmapp.com`.

> Le reverse proxy ne concerne **que la page**. Le jeu, lui, parle
> directement en UDP sur le 24660 : il ne passe ni par nginx, ni par
> Caddy, ni par TLS.

---

## Vérifier

```sh
# le service tourne
systemctl status halloween-rdv

# il écoute bien en UDP
ss -lunp | grep 24660

# la liste répond
curl http://127.0.0.1:24661/parties.json
# -> {"parties":[]}

# et depuis l'extérieur, une fois le proxy en place
curl https://halloween.jmapp.com/parties.json
```

Les entrées et sorties sont tracées sur la sortie standard, donc
consultables avec :

```sh
journalctl -u halloween-rdv -f
```

---

## Mettre à jour

Relancer `deploy.sh`. Le service est redémarré ; les parties en cours
sont perdues, mais elles se réannoncent d'elles-mêmes dans la seconde —
l'hôte répète son annonce toutes les 500 ms.

---

## Ce qui peut clocher

**La page s'affiche, aucune partie n'apparaît.** L'UDP 24660 n'est pas
ouvert, ou pas en UDP. C'est de loin la cause la plus fréquente.

**Une partie apparaît puis disparaît au bout de 30 secondes.** L'hôte a
fermé son jeu, ou ses annonces n'arrivent plus. Le service oublie
volontairement toute partie muette depuis 30 secondes, sans quoi un jeu
fermé brutalement réserverait son code pour toujours.

**Deux joueurs se voient dans la liste mais n'arrivent pas à se
connecter.** C'est la limite connue du procédé : les NAT dits symétriques
allouent un port différent par destination, et le trou percé vers le
serveur ne vaut alors rien pour le pair. Environ 8 à 15 % des cas, plus
en 4G et en entreprise. Ce n'est pas un défaut de configuration du
serveur, et il n'y a rien à y faire de ce côté — le repli prévu est le
relais de Steam.
