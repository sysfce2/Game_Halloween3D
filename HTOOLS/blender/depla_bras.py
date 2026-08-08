"""Releve le bras droit du Deplat, pour qu'il vise au lieu de pointer le sol.

Ses animations ont ete faites pour un pieu jete a la main : le bras pend
le long du corps. Depuis qu'il porte un tromblon, il faut qu'il le tienne
devant lui.

La correction est un decalage CONSTANT ajoute a chaque cle de l'os armR,
dans les quatre animations. Le geste d'origine est donc conserve — le
balancement de la course, l'a-coup de l'attaque — il est simplement joue
un cran plus haut. C'est ce que ferait un animateur, et c'est reversible :
la valeur vit dans le .blend, pas dans le moteur.

La rotation est calculee, pas tatonnee : on mesure la direction actuelle
du bras, on la compare a la direction visee, et on ramene l'ecart dans le
repere propre de l'os.
"""

import os
import sys

import bpy
from mathutils import Euler, Matrix, Vector

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CREATURES = os.path.join(RACINE, "HTOOLS", "blender", "creatures")


def correction(arm, os_bras, os_main, cible_modele):
    """Rotation a ajouter a l'os, exprimee dans SON repere.

    On raisonne en espace modele — c'est la seule facon de dire « vers
    l'avant » — puis on ramene le resultat dans le repere de l'os, ou
    vivent les cles."""
    b = arm.data.bones[os_bras]
    m = arm.data.bones[os_main]

    actuelle = (m.head_local - b.head_local).normalized()
    visee = Vector(cible_modele).normalized()

    r_modele = actuelle.rotation_difference(visee).to_matrix()

    repere = b.matrix_local.to_3x3()
    return repere.inverted() @ r_modele @ repere, actuelle, visee


def applique(action, os_bras, r_local):
    """Ajoute la correction a chaque cle de rotation de l'os."""
    pistes = {}
    for fc in action.fcurves:
        if not fc.data_path.startswith('pose.bones["'):
            continue
        if fc.data_path.split('"')[1] != os_bras:
            continue
        if fc.data_path.endswith("rotation_euler"):
            pistes[fc.array_index] = fc

    if not pistes:
        return 0

    images = sorted({round(kp.co[0], 5)
                     for fc in pistes.values()
                     for kp in fc.keyframe_points})

    # Continuite des angles : le moteur interpole composante par
    # composante, deux representations equivalentes le feraient partir
    # faire un tour complet entre deux cles.
    precedent = None
    valeurs = []

    for f in images:
        e = Euler(tuple(pistes[k].evaluate(f) if k in pistes else 0.0
                        for k in range(3)), "XYZ")
        base = e.to_matrix()

        # Apres la pose existante : le geste d'origine est conserve, il
        # est joue plus haut.
        neuf = (base @ r_local).to_euler("XYZ", precedent) if precedent \
            else (base @ r_local).to_euler("XYZ")
        precedent = neuf.copy()
        valeurs.append((f, neuf))

    for k, fc in pistes.items():
        for f, e in valeurs:
            for kp in fc.keyframe_points:
                if abs(kp.co[0] - f) < 1e-4:
                    kp.co[1] = e[k]
                    kp.handle_left[1] = e[k]
                    kp.handle_right[1] = e[k]
                    break
        fc.update()

    return len(images)


def releve(nom="depla", os_bras="armR", os_main="handR",
           cible=(-0.35, 0.10, -1.0)):
    chemin = os.path.join(CREATURES, nom + ".blend")
    avant_obj = set(bpy.data.objects)
    avant_act = set(bpy.data.actions)

    with bpy.data.libraries.load(chemin, link=False) as (src, dst):
        dst.objects = list(src.objects)
        dst.actions = list(src.actions)
        dst.collections = list(src.collections)

    charges = [o for o in bpy.data.objects if o not in avant_obj]
    arm = next(o for o in charges if o.type == "ARMATURE")
    actions = [a for a in bpy.data.actions if a not in avant_act]
    col = next((c for c in bpy.data.collections if c.name == "H3D_" + nom), None)

    r_local, actuelle, visee = correction(arm, os_bras, os_main, cible)

    lignes = ["bras %s : de (%.2f, %.2f, %.2f) vers (%.2f, %.2f, %.2f)"
              % ((os_bras,) + tuple(actuelle) + tuple(visee))]

    for a in sorted(actions, key=lambda x: x.name):
        n = applique(a, os_bras, r_local)
        lignes.append("  %-16s %d cles corrigees" % (a.name, n))

    bloc = set(charges) | set(actions)
    for o in charges:
        if o.data is not None:
            bloc.add(o.data)
    if col:
        bloc.add(col)
    bpy.data.libraries.write(chemin, bloc, fake_user=True)

    for a in actions:
        a.use_fake_user = False
        bpy.data.actions.remove(a)
    for o in charges:
        d = o.data
        bpy.data.objects.remove(o, do_unlink=True)
        if d is not None and d.users == 0:
            if isinstance(d, bpy.types.Mesh):
                bpy.data.meshes.remove(d)
            elif isinstance(d, bpy.types.Armature):
                bpy.data.armatures.remove(d)
    if col:
        bpy.data.collections.remove(col)

    return "\n".join(lignes)


# ----------------------------------------------------------------------
#	Visee mesuree
# ----------------------------------------------------------------------
#
# Le decalage constant ci-dessus ne suffit pas. Il vaut environ 110
# degres — le bras pend a la verticale au repos — et compose avec des
# poses animees qui varient, il donne une direction imprevisible : selon
# la cible demandee, le bras finissait au sol, au ciel ou dans le dos.
#
# On procede donc autrement : on COMPOSE la chaine d'os pour connaitre la
# direction reellement obtenue, puis on calcule la rotation exacte qui
# l'amene sur la cible. Une seule passe suffit, et le resultat est
# verifiable — la fonction rend la direction finale mesuree.


def chaine(arm, os_nom):
    """Os depuis la racine jusqu'a celui demande."""
    out = []
    b = arm.data.bones[os_nom]
    while b is not None:
        out.append(b.name)
        b = b.parent
    out.reverse()
    return out


def pose_locale(action, os_nom, t, fps):
    """Matrice de pose d'un os a un instant donne, dans son repere."""
    loc = [0.0, 0.0, 0.0]
    rot = [0.0, 0.0, 0.0]

    for fc in action.fcurves:
        if not fc.data_path.startswith('pose.bones["'):
            continue
        if fc.data_path.split('"')[1] != os_nom:
            continue
        if fc.data_path.endswith("location"):
            loc[fc.array_index] = fc.evaluate(t * fps)
        elif fc.data_path.endswith("rotation_euler"):
            rot[fc.array_index] = fc.evaluate(t * fps)

    return (Matrix.Translation(Vector(loc))
            @ Euler(rot, "XYZ").to_matrix().to_4x4())


def matrice_modele(arm, action, os_nom, t, fps):
    """Matrice d'un os en espace modele, animation comprise."""
    m = Matrix.Identity(4)
    precedent = None

    for nom in chaine(arm, os_nom):
        b = arm.data.bones[nom]
        repos = (b.parent.matrix_local.inverted() @ b.matrix_local
                 if b.parent else b.matrix_local.copy())
        m = m @ repos @ pose_locale(action, nom, t, fps)
        precedent = nom

    return m


def direction_bras(arm, action, os_bras, os_main, t, fps):
    """Direction du membre en espace modele, telle qu'elle sera vue."""
    m = matrice_modele(arm, action, os_bras, t, fps)

    b = arm.data.bones[os_bras]
    mn = arm.data.bones[os_main]
    v = (b.matrix_local.inverted() @ mn.matrix_local).to_translation()

    return (m.to_3x3() @ v).normalized()


def vise(nom="depla", os_bras="armR", os_main="handR",
         cible=(-0.25, 0.05, -1.0)):
    """Force le bras a pointer dans une direction donnee, a chaque cle."""
    chemin = os.path.join(CREATURES, nom + ".blend")
    avant_obj = set(bpy.data.objects)
    avant_act = set(bpy.data.actions)

    with bpy.data.libraries.load(chemin, link=False) as (src, dst):
        dst.objects = list(src.objects)
        dst.actions = list(src.actions)
        dst.collections = list(src.collections)

    charges = [o for o in bpy.data.objects if o not in avant_obj]
    arm = next(o for o in charges if o.type == "ARMATURE")
    actions = [a for a in bpy.data.actions if a not in avant_act]
    col = next((c for c in bpy.data.collections if c.name == "H3D_" + nom), None)

    visee = Vector(cible).normalized()
    lignes = []

    for action in sorted(actions, key=lambda x: x.name):
        fps = float(action.get("ms3d_fps", 24.0)) or 24.0

        pistes = {}
        for fc in action.fcurves:
            if not fc.data_path.startswith('pose.bones["'):
                continue
            if fc.data_path.split('"')[1] != os_bras:
                continue
            if fc.data_path.endswith("rotation_euler"):
                pistes[fc.array_index] = fc
        if not pistes:
            continue

        images = sorted({round(kp.co[0], 5)
                         for fc in pistes.values()
                         for kp in fc.keyframe_points})

        b = arm.data.bones[os_bras]
        parent = b.parent
        repos_rel = (parent.matrix_local.inverted() @ b.matrix_local
                     if parent else b.matrix_local.copy())

        precedent = None
        neuves = []
        mesures = []

        for f in images:
            t = f / fps

            avant = direction_bras(arm, action, os_bras, os_main, t, fps)
            corr_modele = avant.rotation_difference(visee).to_matrix()

            # La correction est exprimee en espace MODELE ; on la ramene
            # dans le repere ou vivent les cles, celui de l'os une fois
            # son parent pose.
            pere = (matrice_modele(arm, action, parent.name, t, fps)
                    if parent else Matrix.Identity(4))
            base = (pere @ repos_rel).to_3x3()

            corr_locale = base.inverted() @ corr_modele @ base

            actuel = Euler(tuple(pistes[k].evaluate(f) if k in pistes else 0.0
                                 for k in range(3)), "XYZ").to_matrix()
            neuf = corr_locale @ actuel

            e = neuf.to_euler("XYZ", precedent) if precedent \
                else neuf.to_euler("XYZ")
            precedent = e.copy()
            neuves.append((f, e))

        for k, fc in pistes.items():
            for f, e in neuves:
                for kp in fc.keyframe_points:
                    if abs(kp.co[0] - f) < 1e-4:
                        kp.co[1] = e[k]
                        kp.handle_left[1] = e[k]
                        kp.handle_right[1] = e[k]
                        break
            fc.update()

        # Verification : on relit la direction obtenue.
        for f in images[:1] + images[len(images) // 2:len(images) // 2 + 1]:
            mesures.append(direction_bras(arm, action, os_bras, os_main,
                                          f / fps, fps))

        lignes.append("  %-16s %2d cles, obtenu %s"
                      % (action.name, len(images),
                         " ".join("(%.2f,%.2f,%.2f)" % tuple(m) for m in mesures)))

    bloc = set(charges) | set(actions)
    for o in charges:
        if o.data is not None:
            bloc.add(o.data)
    if col:
        bloc.add(col)
    bpy.data.libraries.write(chemin, bloc, fake_user=True)

    for a in actions:
        a.use_fake_user = False
        bpy.data.actions.remove(a)
    for o in charges:
        d = o.data
        bpy.data.objects.remove(o, do_unlink=True)
        if d is not None and d.users == 0:
            if isinstance(d, bpy.types.Mesh):
                bpy.data.meshes.remove(d)
            elif isinstance(d, bpy.types.Armature):
                bpy.data.armatures.remove(d)
    if col:
        bpy.data.collections.remove(col)

    return "visee demandee (%.2f, %.2f, %.2f)\n%s" % (
        visee.x, visee.y, visee.z, "\n".join(lignes))
