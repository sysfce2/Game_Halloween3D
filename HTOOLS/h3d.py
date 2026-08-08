"""Format H3D : le successeur du .ms3d pour les creatures de Halloween 3D.

Ce que le .ms3d refusait, et qui a motive ce format :

  * le maillage etait recopie dans CHAQUE fichier d'animation, quatre
    fois par creature, alors que le moteur n'en lit qu'un ;
  * exactement quatre animations, aux noms de fichiers figes ;
  * UN SEUL os par sommet, sans poids — d'ou des cassures aux
    articulations, impossibles a adoucir.

Ici : un fichier par creature, le maillage une fois, autant d'animations
qu'on veut, et jusqu'a quatre os ponderes par sommet.

Ce qui NE change pas, volontairement : la pose de repos reste une
translation et un triplet d'Euler XYZ par os, dans la convention exacte
de m_Matrix_setRotationRadians, et une image-cle reste un decalage
applique a cette pose. Le moteur compose deja ainsi ; garder sa
convention evite de reecrire son arithmetique, qui marche depuis 2001.

Tout est en petit-boutiste. Les chaines sont a taille fixe, terminees
par un zero.
"""

import struct

SIGNATURE = b"H3DMODL1"

NOM = 64
CHEMIN = 128
MAX_POIDS = 4


def _txt(octets):
    z = octets.find(b"\0")
    return (octets[:z] if z >= 0 else octets).decode("latin-1")


def _champ(texte, taille):
    b = texte.encode("latin-1")[: taille - 1]
    return b + b"\0" * (taille - len(b))


class Materiau:
    def __init__(self, nom="", texture=""):
        self.nom = nom
        self.texture = texture


class Os:
    def __init__(self, nom, parent, rot, pos):
        self.nom = nom
        self.parent = parent        # index, -1 pour une racine
        self.rot = rot              # Euler XYZ, radians, relatif au parent
        self.pos = pos


class Sommet:
    def __init__(self, pos, normale, uv, os, poids):
        self.pos = pos              # espace MODELE, pose de repos
        self.normale = normale
        self.uv = uv
        self.os = os                # 4 index, -1 si inutilise
        self.poids = poids          # 4 poids, somme normalisee a 1


class Triangle:
    def __init__(self, idx, materiau):
        self.idx = idx
        self.materiau = materiau


class Anim:
    def __init__(self, nom, fps, images, boucle=True):
        self.nom = nom
        self.fps = fps
        self.images = images
        self.boucle = boucle
        self.rot_keys = []          # une liste par os : [(temps, xyz), ...]
        self.pos_keys = []


class H3D:
    def __init__(self):
        self.materiaux = []
        self.os = []
        self.sommets = []
        self.triangles = []
        self.anims = []

    # ------------------------------------------------------------------

    def ecrire(self, chemin):
        o = bytearray()
        o += SIGNATURE

        o += struct.pack("<I", len(self.materiaux))
        for m in self.materiaux:
            o += _champ(m.nom, NOM) + _champ(m.texture, CHEMIN)

        o += struct.pack("<I", len(self.os))
        for b in self.os:
            o += _champ(b.nom, NOM)
            o += struct.pack("<i3f3f", b.parent, *b.rot, *b.pos)

        o += struct.pack("<I", len(self.sommets))
        for v in self.sommets:
            o += struct.pack("<3f3f2f", *v.pos, *v.normale, *v.uv)
            o += struct.pack("<4i", *v.os)
            o += struct.pack("<4f", *v.poids)

        o += struct.pack("<I", len(self.triangles))
        for t in self.triangles:
            o += struct.pack("<3Ii", *t.idx, t.materiau)

        o += struct.pack("<I", len(self.anims))
        for a in self.anims:
            o += _champ(a.nom, NOM)
            o += struct.pack("<fIBBBB", a.fps, a.images,
                             1 if a.boucle else 0, 0, 0, 0)
            for i in range(len(self.os)):
                rk = a.rot_keys[i] if i < len(a.rot_keys) else []
                pk = a.pos_keys[i] if i < len(a.pos_keys) else []
                o += struct.pack("<HH", len(rk), len(pk))
                for t, p in rk:
                    o += struct.pack("<f3f", t, *p)
                for t, p in pk:
                    o += struct.pack("<f3f", t, *p)

        with open(chemin, "wb") as f:
            f.write(bytes(o))
        return len(o)

    # ------------------------------------------------------------------

    @classmethod
    def lire(cls, chemin):
        with open(chemin, "rb") as f:
            buf = f.read()

        if buf[:8] != SIGNATURE:
            raise ValueError("%s : signature H3D absente" % chemin)

        h = cls()
        p = 8

        def lit(fmt):
            nonlocal p
            v = struct.unpack_from(fmt, buf, p)
            p += struct.calcsize(fmt)
            return v

        (n,) = lit("<I")
        for _ in range(n):
            nom = _txt(buf[p:p + NOM]); p += NOM
            tex = _txt(buf[p:p + CHEMIN]); p += CHEMIN
            h.materiaux.append(Materiau(nom, tex))

        (n,) = lit("<I")
        for _ in range(n):
            nom = _txt(buf[p:p + NOM]); p += NOM
            v = lit("<i3f3f")
            h.os.append(Os(nom, v[0], v[1:4], v[4:7]))

        (n,) = lit("<I")
        for _ in range(n):
            v = lit("<3f3f2f")
            b = lit("<4i")
            w = lit("<4f")
            h.sommets.append(Sommet(v[0:3], v[3:6], v[6:8], b, w))

        (n,) = lit("<I")
        for _ in range(n):
            v = lit("<3Ii")
            h.triangles.append(Triangle(v[0:3], v[3]))

        (n,) = lit("<I")
        for _ in range(n):
            nom = _txt(buf[p:p + NOM]); p += NOM
            fps, images, boucle, _a, _b, _c = lit("<fIBBBB")
            a = Anim(nom, fps, images, boucle != 0)
            for _ in range(len(h.os)):
                nr, np_ = lit("<HH")
                rk = []
                for _ in range(nr):
                    k = lit("<f3f")
                    rk.append((k[0], k[1:4]))
                pk = []
                for _ in range(np_):
                    k = lit("<f3f")
                    pk.append((k[0], k[1:4]))
                a.rot_keys.append(rk)
                a.pos_keys.append(pk)
            h.anims.append(a)

        return h

    def resume(self):
        partages = sum(1 for v in self.sommets
                       if sum(1 for w in v.poids if w > 0.0) > 1)
        return ("%d sommets (%d a plusieurs os), %d triangles, %d os, "
                "%d materiaux, %d animations : %s"
                % (len(self.sommets), partages, len(self.triangles),
                   len(self.os), len(self.materiaux), len(self.anims),
                   ", ".join(a.nom for a in self.anims)))
