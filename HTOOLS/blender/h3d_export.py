"""Export des creatures de Blender vers le format H3D.

A executer DANS Blender. Ecrit un seul fichier par creature dans
system/model/<nom>/<nom>.h3d, a cote des .ms3d, qui restent en place :
le moteur prend le .h3d s'il existe et retombe sur les .ms3d sinon.

Trois differences avec l'export .ms3d, et ce sont les trois raisons
d'exister du format :

  * le maillage est ecrit UNE fois, pas quatre ;
  * les animations tiennent toutes dans le meme fichier, nommees ;
  * un sommet peut citer jusqu'a quatre os ponderes.

Une consequence a connaitre : les normales et les UV deviennent des
proprietes du SOMMET, alors que le .ms3d les portait par coin de
triangle. La ou deux faces se rencontrent avec des UV ou des normales
differentes — une couture de depliage, une arete vive — le sommet doit
etre dedouble. C'est fait ici automatiquement, et le compte est affiche.
"""

import os
import sys

import bpy

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MODELES = os.path.join(RACINE, "distrib", "system", "model")
CREATURES = os.path.join(RACINE, "HTOOLS", "blender", "creatures")

if os.path.join(RACINE, "HTOOLS") not in sys.path:
    sys.path.insert(0, os.path.join(RACINE, "HTOOLS"))

import h3d as fmt

# L'ordre compte : le moteur garde ses quatre premiers indices pour
# MSK_THINK, MSK_RUN, MSK_ATTACK et MSK_DIE, dont depend toute la logique
# des monstres. Les animations suivantes sont libres.
ORDRE = ["think", "run", "attack", "die"]


def charge(nom):
    chemin = os.path.join(CREATURES, nom + ".blend")
    avant_obj = set(bpy.data.objects)
    avant_act = set(bpy.data.actions)

    with bpy.data.libraries.load(chemin, link=False) as (src, dst):
        dst.objects = list(src.objects)
        dst.actions = list(src.actions)

    nouveaux = [o for o in bpy.data.objects if o not in avant_obj]
    arm = next(o for o in nouveaux if o.type == "ARMATURE")
    maille = next(o for o in nouveaux if o.type == "MESH")

    actions = {}
    for a in bpy.data.actions:
        if a not in avant_act:
            court = a.name.rsplit(".", 1)[0] if a.name[-4:-3] == "." else a.name
            actions[court] = a

    return arm, maille, nouveaux, actions


def os_de(arm):
    ordre = list(arm["ms3d_ordre_os"])
    index = {n: i for i, n in enumerate(ordre)}
    sortis = []

    for nom in ordre:
        b = arm.data.bones[nom]
        if b.parent is not None:
            rel = b.parent.matrix_local.inverted() @ b.matrix_local
            parent = index.get(b.parent.name, -1)
        else:
            rel = b.matrix_local.copy()
            parent = -1

        loc, rot, _ = rel.decompose()
        e = rot.to_euler("XYZ")
        sortis.append(fmt.Os(nom, parent, (e.x, e.y, e.z),
                             (loc.x, loc.y, loc.z)))

    return sortis, ordre


def geometrie(maille, ordre):
    """Dedouble les sommets aux coutures d'UV et de normale.

    Le .ms3d portait ces valeurs par coin de triangle ; ici elles
    appartiennent au sommet. Deux coins qui partagent un sommet mais pas
    ses UV doivent donc devenir deux sommets."""
    me = maille.data
    uv = me.uv_layers.active
    index_os = {n: i for i, n in enumerate(ordre)}
    par_groupe = {g.index: index_os.get(g.name, -1)
                  for g in maille.vertex_groups}

    normales = [(0.0, 0.0, 1.0)] * len(me.loops)
    try:
        for i, n in enumerate(me.corner_normals):
            normales[i] = (n.vector.x, n.vector.y, n.vector.z)
    except (AttributeError, RuntimeError):
        for poly in me.polygons:
            for li in poly.loop_indices:
                normales[li] = tuple(poly.normal)

    # Influences par sommet d'origine : les quatre plus lourdes, comme
    # le format le permet, renormalisees.
    influences = []
    for v in me.vertices:
        pesees = []
        for g in v.groups:
            j = par_groupe.get(g.group, -1)
            if j >= 0 and g.weight > 0.0:
                pesees.append((g.weight, j))
        pesees.sort(reverse=True)
        pesees = pesees[:fmt.MAX_POIDS]

        total = sum(w for w, _ in pesees)
        os_ = [-1] * fmt.MAX_POIDS
        poids = [0.0] * fmt.MAX_POIDS
        for k, (w, j) in enumerate(pesees):
            os_[k] = j
            poids[k] = w / total if total > 0.0 else 0.0
        influences.append((tuple(os_), tuple(poids)))

    sommets = []
    triangles = []
    cle_vers_index = {}

    for poly in me.polygons:
        if len(poly.vertices) != 3:
            continue

        idx = []
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index
            n = normales[li]
            t = tuple(uv.data[li].uv) if uv is not None else (0.0, 0.0)

            cle = (vi,
                   round(n[0], 5), round(n[1], 5), round(n[2], 5),
                   round(t[0], 6), round(t[1], 6))

            if cle not in cle_vers_index:
                co = me.vertices[vi].co
                o, w = influences[vi]
                cle_vers_index[cle] = len(sommets)
                sommets.append(fmt.Sommet((co.x, co.y, co.z), n, t, o, w))

            idx.append(cle_vers_index[cle])

        triangles.append(fmt.Triangle(tuple(idx), poly.material_index))

    return sommets, triangles, len(sommets) - len(me.vertices)


def materiaux(maille):
    sortis = []
    for m in maille.data.materials:
        if m is None:
            sortis.append(fmt.Materiau("vide", ""))
            continue
        sortis.append(fmt.Materiau(m.name, str(m.get("ms3d_texture", ""))))
    return sortis


def anim_de(action, ordre, nb_os):
    fps = float(action.get("ms3d_fps", 24.0)) or 24.0
    nom = action.name.split("_", 1)[-1]
    a = fmt.Anim(nom, fps, int(action.get("ms3d_images", 1)), nom != "die")

    courbes = {}
    for fc in action.fcurves:
        if not fc.data_path.startswith('pose.bones["'):
            continue
        os_nom = fc.data_path.split('"')[1]
        if fc.data_path.endswith("location"):
            genre = "pos"
        elif fc.data_path.endswith("rotation_euler"):
            genre = "rot"
        else:
            continue
        courbes.setdefault((os_nom, genre), {})[fc.array_index] = fc

    for i in range(nb_os):
        nom_os = ordre[i]
        for genre, cible in (("rot", a.rot_keys), ("pos", a.pos_keys)):
            trio = courbes.get((nom_os, genre))
            if not trio:
                cible.append([])
                continue
            images = sorted({round(kp.co[0], 5)
                             for fc in trio.values()
                             for kp in fc.keyframe_points})
            cible.append([(f / fps,
                           tuple(trio[k].evaluate(f) if k in trio else 0.0
                                 for k in range(3)))
                          for f in images])
    return a


def exporte(nom):
    arm, maille, nouveaux, actions = charge(nom)

    h = fmt.H3D()
    h.os, ordre = os_de(arm)
    h.sommets, h.triangles, dedoubles = geometrie(maille, ordre)
    h.materiaux = materiaux(maille)

    # Les quatre premieres dans l'ordre attendu par le moteur, les
    # autres a la suite.
    # Les quatre attendues d'abord, puis les autres — en tenant le compte
    # de celles deja prises. Sans ce compte, une action dont le nom ne
    # finit pas par un des quatre mots etait ajoutee DEUX fois : quatre
    # animations devenaient huit.
    prises = set()

    for court in ORDRE:
        a = actions.get("%s_%s" % (nom, court))
        if a is not None:
            h.anims.append(anim_de(a, ordre, len(h.os)))
            prises.add(a.name)

    for court in sorted(actions):
        a = actions[court]
        if a.name not in prises:
            h.anims.append(anim_de(a, ordre, len(h.os)))
            prises.add(a.name)

    # Recentrage vertical.
    #
    # Le moteur calcule la boite de collision sur une copie RECENTREE du
    # maillage (o_Center), mais dessine le maillage a ses coordonnees
    # d'origine. Si l'origine du modele n'est pas au centre de sa boite,
    # les deux divergent d'autant : la creature flotte au dessus du sol,
    # ou s'y enfonce.
    #
    # On aligne donc l'origine sur le centre de la boite. Le maillage ET
    # les os racine bougent ensemble, si bien qu'aucune animation n'est
    # affectee.
    if h.sommets:
        bas = min(v.pos[1] for v in h.sommets)
        haut = max(v.pos[1] for v in h.sommets)
        dy = -(bas + haut) * 0.5

        if abs(dy) > 0.001:
            for v in h.sommets:
                v.pos = (v.pos[0], v.pos[1] + dy, v.pos[2])
            for b in h.os:
                if b.parent < 0:
                    b.pos = (b.pos[0], b.pos[1] + dy, b.pos[2])

    dossier = os.path.join(MODELES, nom)
    os.makedirs(dossier, exist_ok=True)
    chemin = os.path.join(dossier, nom + ".h3d")
    taille = h.ecrire(chemin)

    for a in actions.values():
        a.use_fake_user = False
        bpy.data.actions.remove(a)
    for o in nouveaux:
        data = o.data
        bpy.data.objects.remove(o, do_unlink=True)
        if data is not None and data.users == 0:
            if isinstance(data, bpy.types.Mesh):
                bpy.data.meshes.remove(data)
            elif isinstance(data, bpy.types.Armature):
                bpy.data.armatures.remove(data)

    return "%-9s %6d o | %s (recentre de %.2f)%s" % (
        nom, taille, h.resume(), dy if h.sommets else 0.0,
        "" if dedoubles == 0 else "  [+%d sommets dedoubles]" % dedoubles)


def tout():
    noms = [f[:-6] for f in sorted(os.listdir(CREATURES)) if f.endswith(".blend")]
    return "\n".join(exporte(n) for n in noms)
