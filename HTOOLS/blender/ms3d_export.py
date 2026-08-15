"""Reexport des creatures de Blender vers le format .ms3d.

A executer DANS Blender. Ecrit dans system/model/blender/<nom>/, a cote
des fichiers d'origine et jamais par dessus : le jeu peut alors afficher
les deux cote a cote et les comparer.

Le chemin inverse de l'import, et les memes correspondances :

  * L'os de repos de Blender, exprime relativement a son parent, redonne
    la translation et la rotation d'Euler XYZ de l'articulation.
  * Une pose d'os redonne une image-cle : position et rotation, dans cet
    ordre, telles que le moteur les recompose.

La contrainte du format reste entiere : UN SEUL os par sommet, sans
poids. Quand un sommet en cite plusieurs, on garde le plus lourd et on le
signale — c'est le seul endroit ou l'aller-retour peut perdre quelque
chose, et il vaut mieux le savoir que le decouvrir a l'ecran.
"""

import os
import sys

import bpy
from mathutils import Matrix

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SORTIE = os.path.join(RACINE, "distrib", "system", "model", "blender")
CREATURES = os.path.join(RACINE, "HTOOLS", "blender", "creatures")

if os.path.join(RACINE, "HTOOLS") not in sys.path:
    sys.path.insert(0, os.path.join(RACINE, "HTOOLS"))

import ms3d as fmt

ANIMS = [("think", ""), ("run", "_run"), ("attack", "_attack"), ("die", "_die")]


def charge(nom):
    """Ouvre le .blend de la creature sans toucher a la scene courante."""
    chemin = os.path.join(CREATURES, nom + ".blend")
    avant_obj = set(bpy.data.objects)
    avant_act = set(bpy.data.actions)

    with bpy.data.libraries.load(chemin, link=False) as (src, dst):
        dst.objects = list(src.objects)
        dst.actions = list(src.actions)

    nouveaux = [o for o in bpy.data.objects if o not in avant_obj]
    arm = next(o for o in nouveaux if o.type == "ARMATURE")
    maille = next(o for o in nouveaux if o.type == "MESH")

    # On garde les actions QU'ON VIENT de charger, au lieu de les
    # rechercher par leur nom : en cas d'homonyme Blender suffixe le
    # nouveau venu, et la recherche par nom rend l'ancien. C'est ce
    # piege qui faisait exporter des animations d'une version
    # precedente, sans qu'aucune erreur ne le signale.
    actions = {}
    for a in bpy.data.actions:
        if a not in avant_act:
            court = a.name.rsplit(".", 1)[0] if a.name[-4:-3] == "." else a.name
            actions[court] = a

    return arm, maille, nouveaux, actions


def articulations(arm):
    """Pose de repos, articulation par articulation, dans l'ordre du
    format — c'est cet ordre que citent les index d'os des sommets."""
    ordre = list(arm["ms3d_ordre_os"])
    flags = list(arm.get("ms3d_flags_os", [0] * len(ordre)))
    joints = []

    for i, nom in enumerate(ordre):
        bone = arm.data.bones[nom]
        if bone.parent is not None:
            rel = bone.parent.matrix_local.inverted() @ bone.matrix_local
            parent = bone.parent.name
        else:
            rel = bone.matrix_local.copy()
            parent = ""

        loc, rot, _ = rel.decompose()
        e = rot.to_euler("XYZ")

        joints.append(fmt.Joint(
            flags[i] if i < len(flags) else 0,
            nom, parent,
            (e.x, e.y, e.z), (loc.x, loc.y, loc.z), [], []))

    return joints, ordre


def sommets(maille, ordre):
    """Un os par sommet. Blender autorise plusieurs influences, le format
    non : on garde la plus lourde."""
    index = {nom: i for i, nom in enumerate(ordre)}
    groupes = {g.index: index.get(g.name, -1) for g in maille.vertex_groups}
    sortis = []
    partages = 0

    for v in maille.data.vertices:
        os_id = -1
        poids = -1.0
        cites = 0
        for g in v.groups:
            j = groupes.get(g.group, -1)
            if j < 0:
                continue
            cites += 1
            if g.weight > poids:
                poids = g.weight
                os_id = j
        if cites > 1:
            partages += 1
        sortis.append(fmt.Vertex(0, (v.co.x, v.co.y, v.co.z), os_id, 0))

    return sortis, partages


def triangles(maille):
    me = maille.data
    uv = me.uv_layers.active
    me.calc_loop_triangles()

    normales = [(0.0, 0.0, 1.0)] * len(me.loops)
    try:
        for i, n in enumerate(me.corner_normals):
            normales[i] = (n.vector.x, n.vector.y, n.vector.z)
    except (AttributeError, RuntimeError):
        for poly in me.polygons:
            for li in poly.loop_indices:
                normales[li] = tuple(poly.normal)

    par_face = {}
    attr = me.attributes.get("ms3d_groupe")
    if attr is not None:
        for i, d in enumerate(attr.data):
            par_face[i] = d.value

    sortis = []
    for poly in me.polygons:
        if len(poly.vertices) != 3:
            continue
        boucles = list(poly.loop_indices)
        idx = tuple(me.loops[l].vertex_index for l in boucles)
        nrm = tuple(normales[l] for l in boucles)

        if uv is not None:
            s = tuple(uv.data[l].uv[0] for l in boucles)
            # Le moteur lit (s, 1-t) : on refait le chemin en sens
            # inverse pour rendre le t du fichier.
            t = tuple(1.0 - uv.data[l].uv[1] for l in boucles)
        else:
            s = (0.0, 0.0, 0.0)
            t = (0.0, 0.0, 0.0)

        sortis.append(fmt.Triangle(0, idx, nrm, s, t, 1,
                                   par_face.get(poly.index, 0)))

    return sortis


def groupes(maille, nb_triangles):
    meta = maille.get("ms3d_groupes")
    attr = maille.data.attributes.get("ms3d_groupe")

    if meta is None or attr is None:
        # Sans metadonnee, un seul groupe portant tout : le moteur
        # l'accepte, seul l'ordre de dessin change.
        return [fmt.Group(0, "groupe", list(range(nb_triangles)), 0)]

    listes = {}
    for i, d in enumerate(attr.data):
        listes.setdefault(d.value, []).append(i)

    sortis = []
    for gi, g in enumerate(meta):
        sortis.append(fmt.Group(int(g["flags"]), str(g["nom"]),
                                listes.get(gi, []), int(g["materiau"])))
    return sortis


def materiaux(maille):
    sortis = []
    for mat in maille.data.materials:
        if mat is None:
            continue
        sortis.append(fmt.Material(
            name=mat.name.split("_", 1)[-1],
            ambient=tuple(mat.get("ms3d_ambient", (0.2, 0.2, 0.2, 1.0))),
            diffuse=tuple(mat.get("ms3d_diffuse", (0.8, 0.8, 0.8, 1.0))),
            specular=tuple(mat.get("ms3d_specular", (0.0, 0.0, 0.0, 1.0))),
            emissive=tuple(mat.get("ms3d_emissive", (0.0, 0.0, 0.0, 1.0))),
            shininess=float(mat.get("ms3d_shininess", 0.0)),
            transparency=float(mat.get("ms3d_transparency", 1.0)),
            mode=int(mat.get("ms3d_mode", 0)),
            texture=str(mat.get("ms3d_texture", "")),
            alphamap=str(mat.get("ms3d_alphamap", ""))))
    return sortis


def cles(action, ordre, joints, fps):
    """Relit les courbes d'animation et en refait des images-cles."""
    courbes = {}
    for fc in action.fcurves:
        chemin = fc.data_path
        if not chemin.startswith('pose.bones["'):
            continue
        nom = chemin.split('"')[1]
        if chemin.endswith("location"):
            genre = "pos"
        elif chemin.endswith("rotation_euler"):
            genre = "rot"
        else:
            continue
        courbes.setdefault((nom, genre), {})[fc.array_index] = fc

    for i, nom in enumerate(ordre):
        for genre, cible in (("rot", "rot_keys"), ("pos", "pos_keys")):
            trio = courbes.get((nom, genre))
            if not trio:
                continue

            images = sorted({round(kp.co[0], 5)
                             for fc in trio.values()
                             for kp in fc.keyframe_points})

            liste = []
            for f in images:
                p = tuple(trio[k].evaluate(f) if k in trio else 0.0
                          for k in range(3))
                liste.append((f / fps, p))
            setattr(joints[i], cible, liste)


def exporte(nom):
    arm, maille, nouveaux, actions = charge(nom)
    lignes = []

    base_joints, ordre = articulations(arm)
    verts, partages = sommets(maille, ordre)
    tris = triangles(maille)
    grps = groupes(maille, len(tris))
    mats = materiaux(maille)

    dossier = os.path.join(SORTIE, nom)
    os.makedirs(dossier, exist_ok=True)

    for nom_anim, suffixe in ANIMS:
        action = actions.get("%s_%s" % (nom, nom_anim))

        m = fmt.MS3D()
        m.version = int(maille.get("ms3d_version", 4))
        m.vertices = verts
        m.triangles = tris
        m.groups = grps
        m.materials = mats
        m.joints, _ = articulations(arm)

        if action is not None:
            fps = float(action.get("ms3d_fps", 24.0)) or 24.0
            m.fps = fps
            m.total_frames = int(action.get("ms3d_images", 1))
            cles(action, ordre, m.joints, fps)
        else:
            m.fps = 24.0
            m.total_frames = 1

        chemin = os.path.join(dossier, nom + suffixe + ".ms3d")
        taille = m.ecrire(chemin)
        lignes.append("%s %d o" % (nom_anim, taille))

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

    avertissement = ""
    if partages:
        avertissement = "  [%d sommets a plusieurs os, le plus lourd retenu]" % partages

    return "%-9s %d sommets, %d triangles, %d os | %s%s" % (
        nom, len(verts), len(tris), len(base_joints),
        ", ".join(lignes), avertissement)


def tout():
    noms = [f[:-6] for f in sorted(os.listdir(CREATURES)) if f.endswith(".blend")]
    return "\n".join(exporte(n) for n in noms)
