#!/bin/sh
#
# Deploiement du serveur de rendez-vous.
#
#   ./deploy.sh root@halloween.jmapp.com
#
# Ce que fait ce script, dans l'ordre :
#
#   1. copie les DEUX sources necessaires (le .cpp et net_rdv.h, qui est
#      partage avec le jeu) ;
#   2. compile SUR LE SERVEUR. C'est volontaire : un binaire compile sur
#      un Mac ne s'execute pas sur un Linux, et le fichier est assez
#      petit pour que la compilation distante ne coute rien ;
#   3. installe le service systemd et le demarre.
#
# Il ne touche a rien d'autre : ni au pare-feu, ni au reverse proxy.
# Ces deux la sont a faire une fois, a la main — voir DEPLOIEMENT.md.

set -e

CIBLE="$1"

if [ -z "$CIBLE" ]; then
	echo "usage: $0 <utilisateur@hote>"
	echo "exemple: $0 root@halloween.jmapp.com"
	exit 1
fi

ICI=$(dirname "$0")

echo "--> envoi des sources vers $CIBLE"
ssh "$CIBLE" 'mkdir -p /tmp/halloween-rdv/HalloweenSrc /tmp/halloween-rdv/HTOOLS/rdv'
scp "$ICI/halloween_rdv.cpp"              "$CIBLE:/tmp/halloween-rdv/HTOOLS/rdv/"
scp "$ICI/../../HalloweenSrc/net_rdv.h"   "$CIBLE:/tmp/halloween-rdv/HalloweenSrc/"
scp "$ICI/halloween-rdv.service"          "$CIBLE:/tmp/halloween-rdv/"

echo "--> compilation sur le serveur"
ssh "$CIBLE" 'cd /tmp/halloween-rdv/HTOOLS/rdv && \
	(g++ -O2 -o halloween_rdv halloween_rdv.cpp || \
	 g++ -O2 -o halloween_rdv halloween_rdv.cpp -lrt)'

echo "--> installation"
ssh "$CIBLE" '
	id -u halloween >/dev/null 2>&1 || \
		useradd --system --no-create-home --shell /usr/sbin/nologin halloween
	install -m 755 /tmp/halloween-rdv/HTOOLS/rdv/halloween_rdv /usr/local/bin/halloween_rdv
	install -m 644 /tmp/halloween-rdv/halloween-rdv.service \
		/etc/systemd/system/halloween-rdv.service
	systemctl daemon-reload
	systemctl enable halloween-rdv
	systemctl restart halloween-rdv
	rm -rf /tmp/halloween-rdv
	sleep 1
	systemctl --no-pager --lines=8 status halloween-rdv
'

echo
echo "--> verification depuis ici"
if curl -fsS --max-time 5 "http://$(echo "$CIBLE" | cut -d@ -f2):24661/parties.json"; then
	echo
	echo "La liste repond. Il reste a poser le reverse proxy pour le nom"
	echo "de domaine et le certificat : voir DEPLOIEMENT.md."
else
	echo
	echo "Le port 24661 ne repond pas depuis l'exterieur — c'est normal"
	echo "s'il n'est ouvert qu'en local, le reverse proxy s'en chargera."
fi
