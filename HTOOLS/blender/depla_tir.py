"""Remplace l'attaque du Deplat par un recul de tir.

Son attaque d'origine est un coup de lame : le bras balaie devant lui.
Avec un tromblon en main, le geste ne veut plus rien dire.

Le nouveau geste est bati sur l'animation d'ATTENTE, pour que le corps
garde sa tenue, et n'ajoute un mouvement que sur le bras qui tire :

    a l'instant du coup, le canon se leve brusquement — l'arme encaisse
    — puis retombe en deux temps, vite d'abord, doucement ensuite.

C'est ainsi qu'un recul se lit : l'a-coup doit etre bref et le retour
long. L'inverse donnerait un geste mou.

Le recul est calcule, pas dessine : on releve la direction du bras, on la
fait pivoter autour de l'axe horizontal qui lui est perpendiculaire, et
on ramene l'ecart dans le repere de l'os.
"""

import os
import sys

import bpy
from mathutils import Euler, Matrix, Vector

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CREATURES = os.path.join(RACINE, "HTOOLS", "blender", "creatures")

# Le coup, en fraction du recul maximal, seconde par seconde. Bref a la
# detente, long au retour.
PROFIL = [
    (0.00, 0.0),
    (0.04, 1.0),    # l'a-coup, presque instantane
    (0.10, 0.70),
    (0.20, 0.35),
    (0.34, 0.12),
    (0.50, 0.0),    # retour complet
]

# Un tromblon est une arme brutale : le recul doit se voir. A 26 degres
# le geste passait inapercu.
RECUL_DEGRES = 58.0


def rotation_locale(arm, os_bras, os_main, angle_degres, bras=None):
    """Rotation de recul, exprimee dans le repere de l'os.

    L'axe est l'horizontale perpendiculaire au bras : c'est autour d'elle
    qu'un canon se releve.

    Le bras VISE, pas celui au repos. Au repos il pend a la verticale ;
    prendre cet axe la faisait partir l'arme sur le cote au lieu de la
    faire reculer."""
    b = arm.data.bones[os_bras]
    m = arm.data.bones[os_main]

    if bras is None:
        bras = (m.head_local - b.head_local).normalized()
    haut = Vector((0.0, 1.0, 0.0))

    axe = bras.cross(haut)
    if axe.length < 1e-4:
        axe = Vector((1.0, 0.0, 0.0))
    axe.normalize()

    r_modele = Matrix.Rotation(angle_degres * 3.14159265 / 180.0, 3, axe)

    repere = b.matrix_local.to_3x3()
    return repere.inverted() @ r_modele @ repere


def pose_a(action, os_nom, canal, t, fps):
    """Valeur d'un canal a un instant donne, dans une action."""
    out = [0.0, 0.0, 0.0]
    for fc in action.fcurves:
        if not fc.data_path.startswith('pose.bones["'):
            continue
        if fc.data_path.split('"')[1] != os_nom:
            continue
        if not fc.data_path.endswith(canal):
            continue
        out[fc.array_index] = fc.evaluate(t * fps)
    return out


def bati(nom="depla", os_bras="armR", os_main="handR"):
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

    attente = next(a for a in actions if a.name.endswith("_think"))
    ancienne = next(a for a in actions if a.name.endswith("_attack"))

    fps = float(attente.get("ms3d_fps", 24.0)) or 24.0

    # Direction reelle du bras, une fois la visee appliquee.
    import depla_bras
    vise = depla_bras.direction_bras(arm, attente, os_bras, os_main, 0.0, fps)
    recul = rotation_locale(arm, os_bras, os_main, RECUL_DEGRES, vise)

    # Le corps reprend l'attente ; seul le bras qui tire est reecrit.
    neuve = attente.copy()
    neuve.name = "%s_attack_neuf" % nom
    neuve.use_fake_user = True

    for fc in [f for f in neuve.fcurves
               if f.data_path.startswith('pose.bones["')
               and f.data_path.split('"')[1] == os_bras]:
        neuve.fcurves.remove(fc)

    ordre = list(arm["ms3d_ordre_os"])
    if arm.animation_data is None:
        arm.animation_data_create()
    arm.animation_data.action = neuve
    pb = arm.pose.bones[os_bras]
    pb.rotation_mode = "XYZ"

    precedent = None
    for t, part in PROFIL:
        base_rot = pose_a(attente, os_bras, "rotation_euler", t, fps)
        base_loc = pose_a(attente, os_bras, "location", t, fps)

        m = Euler(base_rot, "XYZ").to_matrix()
        if part > 0.0:
            # Recul partiel : la meme rotation, dosee.
            angle = recul.to_quaternion()
            angle = Matrix.Identity(3).to_quaternion().slerp(angle, part).to_matrix()
            m = m @ angle

        e = m.to_euler("XYZ", precedent) if precedent else m.to_euler("XYZ")
        precedent = e.copy()

        pb.location = Vector(base_loc)
        pb.rotation_euler = e
        pb.keyframe_insert("location", frame=t * fps, group=pb.name)
        pb.keyframe_insert("rotation_euler", frame=t * fps, group=pb.name)

    for fc in neuve.fcurves:
        for kp in fc.keyframe_points:
            kp.interpolation = "LINEAR"

    arm.animation_data.action = None

    neuve["ms3d_fps"] = fps
    neuve["ms3d_images"] = int(PROFIL[-1][0] * fps + 0.5)

    # L'ancienne attaque cede la place. On retire sa reference de la
    # liste AVANT de la supprimer : la relire ensuite reviendrait a
    # dereferencer un objet mort.
    nom_final = ancienne.name
    actions = [a for a in actions if a is not ancienne]

    ancienne.use_fake_user = False
    bpy.data.actions.remove(ancienne)

    neuve.name = nom_final
    actions.append(neuve)

    bloc = set(charges) | set(actions)
    for o in charges:
        if o.data is not None:
            bloc.add(o.data)
    if col:
        bloc.add(col)
    bpy.data.libraries.write(chemin, bloc, fake_user=True)

    resume = ("attaque refaite : recul de %.0f degres autour de l'axe du bras "
              "vise (%.2f, %.2f, %.2f), %d cles, %d images a %.0f i/s"
              % ((RECUL_DEGRES,) + tuple(vise)
                 + (len(PROFIL), neuve["ms3d_images"], fps)))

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

    return resume
