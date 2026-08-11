#!/usr/bin/env python3
"""Sonde le serveur de rendez-vous en UDP.

    python3 sonde_rdv.py halloween.jmapp.com 24660

Pourquoi cette sonde existe : le nom de domaine sert DEUX chemins qui
n'ont rien a voir. Le navigateur tape https://… en TCP via le proxy, le
jeu tape …:24660 en UDP brut. Meme enregistrement A, meme machine, mais
si la page repond cela ne prouve RIEN sur l'UDP — et c'est l'UDP qui
fait tout le travail.

La sonde envoie un RDV_JOIN portant un code volontairement inconnu et
attend le RDV_ERREUR. Une reponse prouve trois choses d'un coup : le
datagramme est sorti, le service tourne, et sa reponse est revenue.

Elle n'ouvre aucune partie et ne laisse aucune trace dans le serveur.
"""

import socket
import struct
import sys

RDV_PROTOCOLE = 1
RDV_JOIN = 62
RDV_ERREUR = 64
RDV_CODE_LEN = 6
RDV_NOM_MAX = 24

MOTIFS = {
    1: "code inconnu",
    2: "serveur plein",
    3: "version de protocole depareillee",
}


def sonde(hote, port, delai=3.0):
    # rdv_entete_t : type, protocole, joueurs, reserve, code[8], nom[24]
    paquet = struct.pack(
        "<BBBB8s%ds" % RDV_NOM_MAX,
        RDV_JOIN, RDV_PROTOCOLE, 0, 0,
        b"ZZZZZZ\0\0", b"sonde".ljust(RDV_NOM_MAX, b"\0"),
    )

    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(delai)

    try:
        s.sendto(paquet, (hote, port))
    except socket.gaierror:
        print("hote introuvable : %s" % hote)
        return 2

    try:
        rep, de = s.recvfrom(512)
    except socket.timeout:
        print("PAS DE REPONSE apres %.0f s depuis %s:%d en UDP" % (delai, hote, port))
        print()
        print("L'UDP ne passe pas. Trois causes, par ordre de frequence :")
        print("  - le port %d n'est pas ouvert EN UDP (une regle TCP ne suffit pas)" % port)
        print("  - le service est arrete : systemctl status halloween-rdv")
        print("  - une regle de filtrage a ete ajoutee depuis")
        return 1

    if len(rep) < 4:
        print("reponse trop courte : %d octets" % len(rep))
        return 1

    type_, protocole = rep[0], rep[1]

    if type_ != RDV_ERREUR:
        print("reponse inattendue : type=%d (attendu RDV_ERREUR=%d)" % (type_, RDV_ERREUR))
        return 1

    # rdv_pair_t = entete + ip(4) + port(2) + motif(2)
    motif = struct.unpack_from("<H", rep, len(rep) - 2)[0]

    print("RDV_ERREUR, motif=%d (%s), %d octets" % (
        motif, MOTIFS.get(motif, "?"), len(rep)))
    print("recu de %s:%d" % de)
    print()
    print("L'UDP passe dans les deux sens et le service repond.")

    return 0


if __name__ == "__main__":
    hote = sys.argv[1] if len(sys.argv) > 1 else "halloween.jmapp.com"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 24660

    sys.exit(sonde(hote, port))
