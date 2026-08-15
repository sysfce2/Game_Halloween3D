"""Lecture et ecriture du format MilkShape 3D (.ms3d).

Ce module ne depend de rien : ni Blender, ni bibliotheque externe. Il est
la reference commune a l'import et a l'export, et sert aussi de preuve —
relire puis reecrire un fichier doit rendre les memes octets.

La disposition est celle que lit le moteur, dans mskmodel.cpp et
mskmodel.h. Un seul point demande de l'attention : par articulation, les
images-cles de ROTATION viennent d'abord, puis celles de TRANSLATION.

Contrainte du format, dont tout le reste decoule : un sommet ne connait
qu'un seul os (m_boneID), sans poids. C'est du skinning rigide.
"""

import struct


HEADER_ID = b"MS3D000000"


def _lire(fmt, buf, pos):
    taille = struct.calcsize(fmt)
    return struct.unpack_from(fmt, buf, pos), pos + taille


def _texte(octets):
    """Chaine C dans un champ fixe : tout ce qui suit le premier zero est
    du remplissage, et n'a pas a etre interprete."""
    z = octets.find(b"\0")
    if z >= 0:
        octets = octets[:z]
    return octets.decode("latin-1")


def _champ(texte, taille, brut=None):
    """Reecrit un champ de taille fixe.

    Les fichiers d'origine gardent du residu apres le zero terminal —
    des restes de noms plus longs. Il n'a aucun sens, mais on le rend tel
    quel quand la chaine n'a pas change : c'est ce qui permet a un aller
    et retour de rendre les MEMES octets, et donc de prouver que rien n'a
    ete perdu en chemin."""
    if brut is not None and len(brut) == taille and _texte(brut) == texte:
        return brut

    b = texte.encode("latin-1")[: taille - 1]
    return b + b"\0" * (taille - len(b))


class Vertex:
    __slots__ = ("flags", "co", "bone", "refcount")

    def __init__(self, flags, co, bone, refcount):
        self.flags = flags
        self.co = co            # (x, y, z)
        self.bone = bone        # index d'os, -1 si aucun
        self.refcount = refcount


class Triangle:
    __slots__ = ("flags", "indices", "normals", "s", "t", "smoothing", "group")

    def __init__(self, flags, indices, normals, s, t, smoothing, group):
        self.flags = flags
        self.indices = indices      # (a, b, c)
        self.normals = normals      # 3 x (x, y, z)
        self.s = s                  # 3 flottants
        self.t = t
        self.smoothing = smoothing
        self.group = group


class Group:
    __slots__ = ("flags", "name", "triangles", "material", "name_raw")

    def __init__(self, flags, name, triangles, material, name_raw=None):
        self.flags = flags
        self.name = name
        self.triangles = triangles  # indices de triangles
        self.material = material    # index de materiau, -1 si aucun
        self.name_raw = name_raw


class Material:
    __slots__ = ("name", "ambient", "diffuse", "specular", "emissive",
                 "shininess", "transparency", "mode", "texture", "alphamap",
                 "name_raw", "texture_raw", "alphamap_raw")

    def __init__(self, **kw):
        for nom in self.__slots__:
            setattr(self, nom, None)
        for k, v in kw.items():
            setattr(self, k, v)


class Joint:
    __slots__ = ("flags", "name", "parent_name", "rotation", "translation",
                 "rot_keys", "pos_keys", "name_raw", "parent_raw")

    def __init__(self, flags, name, parent_name, rotation, translation,
                 rot_keys, pos_keys, name_raw=None, parent_raw=None):
        self.flags = flags
        self.name = name
        self.parent_name = parent_name
        self.rotation = rotation        # Euler XYZ en radians, pose de repos
        self.translation = translation
        self.rot_keys = rot_keys        # [(temps, (x, y, z)), ...]
        self.pos_keys = pos_keys
        self.name_raw = name_raw
        self.parent_raw = parent_raw


class MS3D:
    def __init__(self):
        self.version = 4
        self.vertices = []
        self.triangles = []
        self.groups = []
        self.materials = []
        self.joints = []
        self.fps = 24.0
        self.current_time = 0.0
        self.total_frames = 1

    # ------------------------------------------------------------------
    #	Lecture
    # ------------------------------------------------------------------

    @classmethod
    def lire(cls, chemin):
        with open(chemin, "rb") as f:
            buf = f.read()

        m = cls()
        p = 0

        if buf[:10] != HEADER_ID:
            raise ValueError("%s : ce n'est pas un fichier MilkShape" % chemin)

        (m.version,), p = _lire("<i", buf, 10)
        if m.version not in (3, 4):
            raise ValueError("%s : version MilkShape %d non geree"
                             % (chemin, m.version))

        (n,), p = _lire("<H", buf, p)
        for _ in range(n):
            (flags, x, y, z, bone, ref), p = _lire("<B3fbB", buf, p)
            m.vertices.append(Vertex(flags, (x, y, z), bone, ref))

        (n,), p = _lire("<H", buf, p)
        for _ in range(n):
            v, p = _lire("<H3H9f3f3fBB", buf, p)
            m.triangles.append(Triangle(
                v[0], v[1:4],
                (v[4:7], v[7:10], v[10:13]),
                v[13:16], v[16:19], v[19], v[20]))

        (n,), p = _lire("<H", buf, p)
        for _ in range(n):
            (flags,), p = _lire("<B", buf, p)
            brut = buf[p:p + 32]; nom = _texte(brut); p += 32
            (nt,), p = _lire("<H", buf, p)
            tris, p = _lire("<%dH" % nt, buf, p)
            (mat,), p = _lire("<b", buf, p)
            m.groups.append(Group(flags, nom, list(tris), mat, brut))

        (n,), p = _lire("<H", buf, p)
        for _ in range(n):
            bnom = buf[p:p + 32]; nom = _texte(bnom); p += 32
            v, p = _lire("<16f2fB", buf, p)
            btex = buf[p:p + 128]; tex = _texte(btex); p += 128
            balpha = buf[p:p + 128]; alpha = _texte(balpha); p += 128
            m.materials.append(Material(
                name=nom, ambient=v[0:4], diffuse=v[4:8], specular=v[8:12],
                emissive=v[12:16], shininess=v[16], transparency=v[17],
                mode=v[18], texture=tex, alphamap=alpha,
                name_raw=bnom, texture_raw=btex, alphamap_raw=balpha))

        (m.fps, m.current_time, m.total_frames), p = _lire("<ffi", buf, p)

        (n,), p = _lire("<H", buf, p)
        for _ in range(n):
            (flags,), p = _lire("<B", buf, p)
            bnom = buf[p:p + 32]; nom = _texte(bnom); p += 32
            bpar = buf[p:p + 32]; parent = _texte(bpar); p += 32
            v, p = _lire("<3f3fHH", buf, p)
            rot, tr, nrot, npos = v[0:3], v[3:6], v[6], v[7]

            # L'ordre compte : rotations d'abord, translations ensuite.
            rk = []
            for _ in range(nrot):
                k, p = _lire("<f3f", buf, p)
                rk.append((k[0], k[1:4]))
            pk = []
            for _ in range(npos):
                k, p = _lire("<f3f", buf, p)
                pk.append((k[0], k[1:4]))

            m.joints.append(Joint(flags, nom, parent, rot, tr, rk, pk,
                                  bnom, bpar))

        return m

    # ------------------------------------------------------------------
    #	Ecriture
    # ------------------------------------------------------------------

    def ecrire(self, chemin):
        out = bytearray()
        out += HEADER_ID
        out += struct.pack("<i", self.version)

        out += struct.pack("<H", len(self.vertices))
        for v in self.vertices:
            out += struct.pack("<B3fbB", v.flags, v.co[0], v.co[1], v.co[2],
                               v.bone, v.refcount)

        out += struct.pack("<H", len(self.triangles))
        for t in self.triangles:
            out += struct.pack("<H3H", t.flags, *t.indices)
            for nrm in t.normals:
                out += struct.pack("<3f", *nrm)
            out += struct.pack("<3f", *t.s)
            out += struct.pack("<3f", *t.t)
            out += struct.pack("<BB", t.smoothing, t.group)

        out += struct.pack("<H", len(self.groups))
        for g in self.groups:
            out += struct.pack("<B", g.flags)
            out += _champ(g.name, 32, g.name_raw)
            out += struct.pack("<H", len(g.triangles))
            out += struct.pack("<%dH" % len(g.triangles), *g.triangles)
            out += struct.pack("<b", g.material)

        out += struct.pack("<H", len(self.materials))
        for mt in self.materials:
            out += _champ(mt.name, 32, mt.name_raw)
            out += struct.pack("<4f", *mt.ambient)
            out += struct.pack("<4f", *mt.diffuse)
            out += struct.pack("<4f", *mt.specular)
            out += struct.pack("<4f", *mt.emissive)
            out += struct.pack("<ffB", mt.shininess, mt.transparency, mt.mode)
            out += _champ(mt.texture, 128, mt.texture_raw)
            out += _champ(mt.alphamap, 128, mt.alphamap_raw)

        out += struct.pack("<ffi", self.fps, self.current_time,
                           self.total_frames)

        out += struct.pack("<H", len(self.joints))
        for j in self.joints:
            out += struct.pack("<B", j.flags)
            out += _champ(j.name, 32, j.name_raw)
            out += _champ(j.parent_name, 32, j.parent_raw)
            out += struct.pack("<3f", *j.rotation)
            out += struct.pack("<3f", *j.translation)
            out += struct.pack("<HH", len(j.rot_keys), len(j.pos_keys))
            for temps, par in j.rot_keys:
                out += struct.pack("<f3f", temps, *par)
            for temps, par in j.pos_keys:
                out += struct.pack("<f3f", temps, *par)

        with open(chemin, "wb") as f:
            f.write(bytes(out))

        return len(out)

    # ------------------------------------------------------------------

    def parent_index(self, joint):
        """Index du parent d'une articulation, -1 si c'est une racine.

        Le moteur resout le parent par son NOM, sans tenir compte de la
        casse : on fait pareil, sinon la hierarchie pourrait differer."""
        if not joint.parent_name:
            return -1
        cible = joint.parent_name.lower()
        for i, j in enumerate(self.joints):
            if j.name.lower() == cible:
                return i
        return -1

    def resume(self):
        return ("%d sommets, %d triangles, %d groupes, %d materiaux, "
                "%d os, %d images a %.3g i/s"
                % (len(self.vertices), len(self.triangles), len(self.groups),
                   len(self.materials), len(self.joints), self.total_frames,
                   self.fps))
