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
#   -g N   taille des fenetres. Sans cette option, la plus grande qui
#          tient deux fois de front sur l'ecran est choisie toute
#          seule : 0=1280x720 1=1600x900 2=1920x1080 3=2560x1440
#          4=3840x2160 5=960x540 6=640x360
#   -p     passe par le serveur de rendez-vous plutot que localhost.
#          Utile pour verifier la chaine complete, sachant que la
#          connexion elle meme echouera sur une seule machine.
#   -n     sans les triches.
#
# Les triches sont ACTIVES par defaut ici, et c'est voulu : on vient
# mettre au point le rendu et le reseau, pas jouer. Mourir sous une
# araignee, chercher des munitions ou reecouter la meme ambiance a
# chaque relance ne dit rien sur ce qu'on essaie de regarder.
#
#   god    plus de degats, et les creatures nous ignorent
#   mute   silence
#   stuff  toutes les armes, munitions pleines

set -e

ICI=$(cd "$(dirname "$0")/.." && pwd)
JEU="$ICI/HalloweenSrc/project_mac/build/Debug/Halloween 3D.app/Contents/MacOS/Halloween 3D"
JOURNAUX="${TMPDIR:-/tmp}/halloween-duo"

MODE=""
RDV=0
TRICHE=1

while [ $# -gt 0 ]; do
	case "$1" in
		-g) MODE="$2"; shift 2 ;;
		-p) RDV=1; shift ;;
		-n) TRICHE=0; shift ;;
		*)  echo "usage: $0 [-g 0..6] [-p] [-n]"; exit 1 ;;
	esac
done

# La meme table que ScreenX[] / ScreenY[] de main_sdl.cpp. Elle etait
# reduite a « 5 ou 640 » ici, ce qui bloquait le duo en timbre-poste
# sur un ecran large.
taille_du_mode()				# $1 = mode -> « largeur hauteur »
{
	case "$1" in
		0) echo "1280 720"  ;;
		1) echo "1600 900"  ;;
		2) echo "1920 1080" ;;
		3) echo "2560 1440" ;;
		4) echo "3840 2160" ;;
		5) echo "960 540"   ;;
		6) echo "640 360"   ;;
		*) echo ""          ;;
	esac
}

# L'ecran est mesure AVANT de lancer, pas apres : c'est lui qui decide
# de la taille des fenetres, et la taille se donne au lancement.
BUREAU=$(osascript -e 'tell application "Finder" to get bounds of window of desktop' 2>/dev/null)
LARGEUR=$(echo "$BUREAU" | awk -F', *' '{print $3}')
HAUTEUR=$(echo "$BUREAU" | awk -F', *' '{print $4}')
[ -z "$LARGEUR" ] && LARGEUR=1440
[ -z "$HAUTEUR" ] && HAUTEUR=900

BANDEAU=140					# barre de menus + titre + un peu d'air

if [ -z "$MODE" ]; then
	# Du plus grand au plus petit, on garde le premier qui tient deux
	# fois cote a cote sans se recouvrir.
	#
	# Le 15 % en plus n'est pas de la prudence : deux fenetres qui
	# effleurent les bords de l'ecran ne laissent plus de quoi les
	# attraper pour passer de l'une a l'autre, et c'est justement ce
	# qu'on vient faire ici.
	for M in 4 3 2 1 0 5 6; do
		set -- $(taille_du_mode "$M")
		if [ $(( 2 * $1 * 115 / 100 + 30 )) -le "$LARGEUR" ] && [ $(( $2 + BANDEAU )) -le "$HAUTEUR" ]; then
			MODE="$M"
			break
		fi
	done
	[ -z "$MODE" ] && MODE=6
fi

set -- $(taille_du_mode "$MODE")
LF="$1"
HF="$2"

if [ -z "$LF" ]; then
	echo "mode video inconnu : $MODE (attendu 0 a 6)"
	exit 1
fi

echo "--> ecran ${LARGEUR}x${HAUTEUR}, fenetres en ${LF}x${HF} (mode $MODE)"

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

if [ "$TRICHE" = "1" ]; then
	TRICHES="+god +mute +stuff"
	echo "--> triches : god, mute, stuff"
else
	TRICHES=""
fi

if [ "$RDV" = "1" ]; then
	CMD_HOTE="+hostnet"
	echo "--> hote, annonce au serveur de rendez-vous"
else
	CMD_HOTE="+host"
	echo "--> hote, en ecoute directe"
fi

"$JEU" -fenetre -videomode "$MODE" $TRICHES "$CMD_HOTE" > "$JOURNAUX/hote.log" 2>&1 &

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
"$JEU" -fenetre -videomode "$MODE" $TRICHES "$CMD_INVITE" > "$JOURNAUX/invite.log" 2>&1 &

sleep 9

# Cote a cote, sans recouvrement. Largeur d'ecran et taille de fenetre
# sont deja connues : elles ont servi a choisir le mode plus haut.
MARGE=$(( (LARGEUR - 2 * LF) / 3 ))
[ "$MARGE" -lt 10 ] && MARGE=10

HAUT=$(( (HAUTEUR - BANDEAU - HF) / 2 + 40 ))
[ "$HAUT" -lt 40 ] && HAUT=40

osascript <<EOF > /dev/null 2>&1
tell application "System Events"
	set i to 0
	repeat with p in (every process whose name contains "Halloween")
		repeat with w in (every window of p)
			set position of w to {$MARGE + i * ($LF + $MARGE), $HAUT}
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
