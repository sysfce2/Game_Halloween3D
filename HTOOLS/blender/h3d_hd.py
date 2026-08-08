"""Variante moins anguleuse des creatures, a cote de la version normale.

Meme recette que celle mise au point sur le Deplat, appliquee aux cinq :

    souder — marquer les aretes vives — subdiviser — relisser les poids

Rien n'est redessine. La subdivision arrondit ce qui existe, les UV la
suivent, et les textures d'origine restent en place. Les aretes vives
comptent autant que la subdivision : tout lisser arrondirait des angles
qui doivent rester francs.

Le resultat est ecrit dans system/model/hd/<nom>/, a cote des fichiers
normaux qui ne bougent pas. Le jeu peut ainsi montrer les deux et les
comparer.

Une limite connue : un maillage fait de morceaux SEPARES ne gagne pas
grand chose. Le Morbak est bati en 24 ilots disjoints — de la chitine,
pas de la peau — et la subdivision ne peut pas coudre ce que l'auteur a
voulu disjoint.
"""

import math
import os
import sys

import bmesh
import bpy

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CREATURES = os.path.join(RACINE, "HTOOLS", "blender", "creatures")

if os.path.join(RACINE, "HTOOLS") not in sys.path:
    sys.path.insert(0, os.path.join(RACINE, "HTOOLS"))

# Angle au dela duquel une arete reste franche.
VIF = 40.0


def affine(ob, niveaux):
    """Soude, marque les aretes vives, subdivise. Rend (avant, apres)."""
    me = ob.data
    v0, f0 = len(me.vertices), len(me.polygons)

    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.001)
    bm.to_mesh(me)
    bm.free()
    me.update()

    bm = bmesh.new()
    bm.from_mesh(me)
    for e in bm.edges:
        if len(e.link_faces) == 2:
            a = e.link_faces[0].normal.angle(e.link_faces[1].normal)
            e.smooth = a <= math.radians(VIF)
        else:
            e.smooth = False
    bm.to_mesh(me)
    bm.free()
    for p in me.polygons:
        p.use_smooth = True

    # L'armature est mise de cote le temps de l'evaluation : sinon sa
    # deformation se retrouve cuite dans le maillage, puis appliquee une
    # seconde fois par le modificateur.
    arm_mod = next((m for m in ob.modifiers if m.type == "ARMATURE"), None)
    if arm_mod:
        arm_mod.show_viewport = False

    mod = ob.modifiers.new("Subdiv", "SUBSURF")
    mod.subdivision_type = "CATMULL_CLARK"
    mod.levels = mod.render_levels = niveaux
    mod.boundary_smooth = "PRESERVE_CORNERS"
    mod.uv_smooth = "PRESERVE_BOUNDARIES"

    dg = bpy.context.evaluated_depsgraph_get()
    fin = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))

    bm = bmesh.new()
    bm.from_mesh(fin)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(fin)
    bm.free()

    ob.modifiers.remove(mod)
    if arm_mod:
        arm_mod.show_viewport = True

    ancienne = ob.data
    ob.data = fin
    bpy.data.meshes.remove(ancienne)
    fin.name = ob.name + "_hd"

    return (v0, f0), (len(fin.vertices), len(fin.polygons))


def construit(nom, niveaux=1):
    import ms3d_import
    import h3d_poids
    import h3d_export

    chemin = os.path.join(CREATURES, nom + ".blend")
    avant_obj = set(bpy.data.objects)
    avant_act = set(bpy.data.actions)

    with bpy.data.libraries.load(chemin, link=False) as (src, dst):
        dst.objects = list(src.objects)
        dst.actions = list(src.actions)
        dst.collections = list(src.collections)

    charges = [o for o in bpy.data.objects if o not in avant_obj]
    arm = next(o for o in charges if o.type == "ARMATURE")
    ob = next(o for o in charges if o.type == "MESH")

    # Lier a la scene, sinon le graphe de dependances n'evalue pas ces
    # objets et le modificateur de subdivision reste lettre morte : on
    # recuperait le maillage inchange, sans la moindre erreur.
    for o in charges:
        try:
            bpy.context.scene.collection.objects.link(o)
        except RuntimeError:
            pass
    bpy.context.view_layer.update()
    actions = [a for a in bpy.data.actions if a not in avant_act]
    col = next((c for c in bpy.data.collections if c.name == "H3D_" + nom), None)

    avant, apres = affine(ob, niveaux)

    # Poids relisses sur le maillage dense : plus de sommets, donc une
    # deformation plus souple.
    partages, total = h3d_poids.lisse(ob, arm)

    # Les actions doivent porter le nom sous lequel l'exporteur va les
    # chercher. Il les retrouve par « <creature>_<anim> » ; exporte sous
    # un nom temporaire, il n'en trouvait AUCUNE et ecrivait un modele
    # sans animation — que le jeu chargeait avant de planter dessus.
    for a in actions:
        a.name = "_hd_" + a.name

    # On ecrit un .blend temporaire pour que l'exporteur, qui lit depuis
    # un fichier, y trouve la version affinee.
    temporaire = os.path.join(CREATURES, "_hd_" + nom + ".blend")
    bloc = set(charges) | set(actions) | {ob.data, arm.data}
    if col:
        bloc.add(col)
    bpy.data.libraries.write(temporaire, bloc, fake_user=True)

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

    return avant, apres, partages, total, temporaire


def tout(noms=None, niveaux=1):
    import h3d_export

    noms = noms or [f[:-6] for f in sorted(os.listdir(CREATURES))
                    if f.endswith(".blend") and not f.startswith("_hd_")]

    sortie = os.path.join(RACINE, "distrib", "system", "model", "hd")
    lignes = []

    for nom in noms:
        avant, apres, partages, total, temporaire = construit(nom, niveaux)

        # L'exporteur ecrit dans system/model/<nom>/ : on le detourne le
        # temps de la variante.
        vrai_dossier = h3d_export.MODELES
        vrai_creatures = h3d_export.CREATURES
        h3d_export.MODELES = sortie
        h3d_export.CREATURES = CREATURES
        try:
            resume = h3d_export.exporte("_hd_" + nom)
        finally:
            h3d_export.MODELES = vrai_dossier
            h3d_export.CREATURES = vrai_creatures

        # Le fichier sort sous le nom temporaire : on le remet en place.
        src = os.path.join(sortie, "_hd_" + nom)
        dst = os.path.join(sortie, nom)
        if os.path.isdir(dst):
            for f in os.listdir(dst):
                os.remove(os.path.join(dst, f))
            os.rmdir(dst)
        os.rename(src, dst)
        os.rename(os.path.join(dst, "_hd_" + nom + ".h3d"),
                  os.path.join(dst, nom + ".h3d"))
        os.remove(temporaire)

        lignes.append("%-9s %d->%d sommets, %d->%d triangles, %d/%d os partages"
                      % (nom, avant[0], apres[0], avant[1], apres[1],
                         partages, total))

    return "\n".join(lignes)
