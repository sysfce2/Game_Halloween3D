#!/bin/sh
#
# Deux instances du jeu, hote et invite, sur une seule machine.
#
#   HTOOLS/duo.sh
#
# Pourquoi ce script existe
#
#   Essayer le multijoueur demandait sept manipulations : lancer,
#   descendre dans le menu, heberger, lire un code, aller dans l'autre
#   fenetre, descendre, taper le code. A refaire a chaque compilation.
#
#   Et surtout : entre deux fenetres de la MEME machine, passer par le
#   serveur de rendez-vous ne peut pas marcher. Il rend a chacune
#   l'adresse publique de l'autre — la meme box — et la plupart des box
#   refusent qu'on leur parle ainsi de l'interieur. Ce n'est pas un
#   defaut du jeu, c'est le hairpinning, et aucune correction n'y
#   changera rien.
#
#   Ce script prend donc le chemin DIRECT, sans rendez-vous : l'hote
#   ecoute, l'invite se connecte a localhost. C'est le gameplay a deux
#   qu'on veut mettre au point ici, pas la traversee des box.
#
# Options
#
#   -g N   taille des fenetres : 5 = 960x540, 6 = 640x360 (defaut)
#   -p     passe par le serveur de rendez-vous plutot que localhost.
#          Utile pour verifier la chaine complete, sachant que la
#          connexion elle meme echouera sur une seule machine.

set -e

ICI=$(cd "$(dirname "$0")/.." && pwd)
JEU="$ICI/HalloweenSrc/project_mac/build/Debug/Halloween 3D.app/Contents/MacOS/Halloween 3D"
JOURNAUX="${TMPDIR:-/tmp}/halloween-duo"

MODE=6
RDV=0

while [ $# -gt 0 ]; do
	case "$1" in
		-g) MODE="$2"; shift 2 ;;
		-p) RDV=1; shift ;;
		*)  echo "usage: $0 [-g 5|6] [-p]"; exit 1 ;;
	esac
done

if [ ! -x "$JEU" ]; then
	echo "Le jeu n'est pas compile :"
	echo "  $JEU"
	echo
	echo "  cd HalloweenSrc/project_mac"
	echo "  xcodebuild -project Halloween3D.xcodeproj -target 'Halloween 3D' -configuration Debug"
	exit 1
fi

mkdir -p "$JOURNAUX"

echo "--> on ferme ce qui traine"
pkill -f "Halloween 3D" 2>/dev/null || true
sleep 2

if [ "$RDV" = "1" ]; then
	CMD_HOTE="+hostnet"
	echo "--> hote, annonce au serveur de rendez-vous"
else
	CMD_HOTE="+host"
	echo "--> hote, en ecoute directe"
fi

"$JEU" -fenetre -videomode "$MODE" "$CMD_HOTE" > "$JOURNAUX/hote.log" 2>&1 &

# L'invite attend que l'hote ait pris son port et charge le manoir.
# Se connecter avant ne casse rien — l'invite reessaie toutes les
# 500 ms — mais le journal est plus lisible dans l'ordre.
sleep 9

if [ "$RDV" = "1" ]; then
	CODE=$(grep -a "partie ouverte, code" "$JOURNAUX/hote.log" | tail -1 | awk '{print $NF}')

	if [ -z "$CODE" ]; then
		echo "!!! pas de code recu du rendez-vous ; on reste en direct"
		CMD_INVITE="+join localhost"
	else
		echo "--> code de la partie : $CODE"
		CMD_INVITE="+joincode $CODE"
	fi
else
	CMD_INVITE="+join localhost"
fi

echo "--> invite, $CMD_INVITE"
"$JEU" -fenetre -videomode "$MODE" "$CMD_INVITE" > "$JOURNAUX/invite.log" 2>&1 &

sleep 9

# Cote a cote, sans recouvrement. La largeur de l'ecran est lue plutot
# que supposee : deux fenetres de 960 ne tiennent pas sur un portable.
LARGEUR=$(osascript -e 'tell application "Finder" to get item 3 of (get bounds of window of desktop)')
[ "$MODE" = "5" ] && LF=960 || LF=640
MARGE=$(( (LARGEUR - 2 * LF) / 3 ))
[ "$MARGE" -lt 10 ] && MARGE=10

osascript <<EOF > /dev/null 2>&1
tell application "System Events"
	set i to 0
	repeat with p in (every process whose name contains "Halloween")
		repeat with w in (every window of p)
			set position of w to {$MARGE + i * ($LF + $MARGE), 200}
			set i to i + 1
		end repeat
	end repeat
end tell
EOF

echo
echo "--> etat du reseau"
grep -a "^net:" "$JOURNAUX/hote.log"   | sed 's/^/    hote   /' || true
grep -a "^net:" "$JOURNAUX/invite.log" | sed 's/^/    invite /' || true

echo
echo "Journaux :"
echo "    $JOURNAUX/hote.log"
echo "    $JOURNAUX/invite.log"
echo
echo "Pour les suivre :  tail -f $JOURNAUX/*.log"
echo "Pour tout fermer :  pkill -f 'Halloween 3D'"
