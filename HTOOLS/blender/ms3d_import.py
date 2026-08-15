"""Import des creatures de Halloween 3D dans Blender.

A executer DANS Blender. Ne touche pas au fichier ouvert : chaque
creature est ecrite dans son propre .blend via bpy.data.libraries.write,
puis retiree de la session.

Correspondances etablies en lisant le moteur (mskmodel.cpp, maths.cpp),
pas devinees :

  * m_Matrix_setRotationRadians compose R = Rz(a2) . Ry(a1) . Rx(a0).
    C'est exactement l'ordre 'XYZ' de Blender : les angles d'Euler du
    format passent tels quels, sans conversion.

  * L'articulation animee vaut relative x transform, ou relative est la
    pose de repos et transform l'image-cle. Blender compose une pose de
    la meme facon : pose = repos x matrix_basis. Une image-cle du format
    devient donc directement une position et une rotation d'os posee.

  * Les sommets du fichier sont en pose de repos, en espace modele. Le
    moteur les ramene en espace d'os ; ici l'armature EST la pose de
    repos, donc le maillage se cree tel quel.

Aucune conversion d'axes : le format est en Y vers le haut, Blender en Z.
Les convertir ferait passer les angles d'Euler par une recomposition
matricielle, avec sa perte de precision et son ambiguite de
decomposition — et c'est la fidelite de l'aller-retour qui compte ici.
Un objet vide « _VUE », tourne de 90 degres, sert de parent d'affichage :
la creature se presente droite a l'ecran sans qu'une seule donnee ait
bouge.
"""

import os
import sys

import bpy
from mathutils import Euler, Matrix, Vector

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MODELES = os.path.join(RACINE, "distrib", "system", "model")
TEXTURES = os.path.join(RACINE, "distrib", "system", "textures")

if os.path.join(RACINE, "HTOOLS") not in sys.path:
    sys.path.insert(0, os.path.join(RACINE, "HTOOLS"))

import ms3d as fmt

CREATURES = ["depla", "morbak", "zebat", "subzerat", "zemummy"]

# Le fichier de base sert a la fois de maillage et d'animation d'attente,
# exactement comme msk_LoadData le fait.
ANIMS = [("think", ""), ("run", "_run"), ("attack", "_attack"), ("die", "_die")]


def matrice_locale(joint):
    """Pose de repos d'une articulation, relative a son parent."""
    rot = Euler(joint.rotation, "XYZ").to_matrix().to_4x4()
    return Matrix.Translation(Vector(joint.translation)) @ rot


def matrices_absolues(m):
    """Chaine les poses de repos, comme msk_setupJoints."""
    absolues = []
    for j in m.joints:
        loc = matrice_locale(j)
        p = m.parent_index(j)
        absolues.append(absolues[p] @ loc if p >= 0 else loc)
    return absolues


def cherche_texture(nom):
    if not nom:
        return None
    base = os.path.basename(nom.replace("\\", "/"))
    for dossier, _, fichiers in os.walk(TEXTURES):
        for f in fichiers:
            if f.lower() == base.lower():
                return os.path.join(dossier, f)
    return None


def construit_materiaux(m, nom_creature):
    mats = []
    for i, mt in enumerate(m.materials):
        mat = bpy.data.materials.new("%s_%s" % (nom_creature, mt.name or "mat%d" % i))
        mat.use_nodes = True
        mat["ms3d_texture"] = mt.texture
        mat["ms3d_alphamap"] = mt.alphamap
        mat["ms3d_shininess"] = mt.shininess
        mat["ms3d_transparency"] = mt.transparency
        mat["ms3d_mode"] = mt.mode
        mat["ms3d_ambient"] = list(mt.ambient)
        mat["ms3d_diffuse"] = list(mt.diffuse)
        mat["ms3d_specular"] = list(mt.specular)
        mat["ms3d_emissive"] = list(mt.emissive)

        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        chemin = cherche_texture(mt.texture)
        if bsdf and chemin:
            tex = mat.node_tree.nodes.new("ShaderNodeTexImage")
            try:
                tex.image = bpy.data.images.load(chemin, check_existing=True)
                mat.node_tree.links.new(bsdf.inputs["Base Color"], tex.outputs["Color"])
            except RuntimeError:
                pass
        mats.append(mat)
    return mats


def construit_armature(m, nom_creature, collection):
    arm_data = bpy.data.armatures.new(nom_creature + "_squelette")
    arm_obj = bpy.data.objects.new(nom_creature + "_armature", arm_data)
    collection.objects.link(arm_obj)

    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode="EDIT")

    absolues = matrices_absolues(m)
    os_crees = []

    for i, j in enumerate(m.joints):
        eb = arm_data.edit_bones.new(j.name or "os%d" % i)
        eb.head = (0.0, 0.0, 0.0)
        eb.tail = (0.0, 1.0, 0.0)
        eb.matrix = absolues[i]
        os_crees.append(eb.name)

    for i, j in enumerate(m.joints):
        p = m.parent_index(j)
        if p >= 0:
            eb = arm_data.edit_bones[os_crees[i]]
            eb.parent = arm_data.edit_bones[os_crees[p]]
            eb.use_connect = False

    bpy.ops.object.mode_set(mode="OBJECT")

    # Ce que le format sait et que Blender ne saurait pas redire : les
    # drapeaux, et l'ordre exact des articulations, dont depend l'index
    # d'os porte par chaque sommet.
    arm_obj["ms3d_ordre_os"] = os_crees
    arm_obj["ms3d_flags_os"] = [j.flags for j in m.joints]

    return arm_obj, os_crees


def construit_maillage(m, nom_creature, collection, arm_obj, os_crees, mats):
    me = bpy.data.meshes.new(nom_creature + "_maillage")
    me.from_pydata([Vector(v.co) for v in m.vertices],
                   [], [list(t.indices) for t in m.triangles])
    me.update()

    for mat in mats:
        me.materials.append(mat)

    uv = me.uv_layers.new(name="UV")
    for i, tri in enumerate(m.triangles):
        boucle = me.polygons[i].loop_start
        for k in range(3):
            # Le moteur envoie (s, 1-t) a OpenGL : on stocke la meme
            # valeur, pour que ce qu'on voit dans Blender soit ce que
            # voit le jeu.
            uv.data[boucle + k].uv = (tri.s[k], 1.0 - tri.t[k])

    # Le groupe decide du materiau ET doit etre rendu tel quel a
    # l'export : on l'inscrit par face.
    attr = me.attributes.new("ms3d_groupe", "INT", "FACE")
    par_face = [0] * len(m.triangles)
    for gi, g in enumerate(m.groups):
        for ti in g.triangles:
            if ti < len(par_face):
                par_face[ti] = gi
                if 0 <= g.material < len(mats):
                    me.polygons[ti].material_index = g.material
    attr.data.foreach_set("value", par_face)

    me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))

    ob = bpy.data.objects.new(nom_creature, me)
    collection.objects.link(ob)

    ob["ms3d_groupes"] = [
        {"nom": g.name, "flags": g.flags, "materiau": g.material}
        for g in m.groups
    ]
    ob["ms3d_version"] = m.version

    # Un os par sommet, poids plein : c'est tout ce que le format sait
    # exprimer.
    groupes = {}
    for i, v in enumerate(m.vertices):
        if v.bone < 0 or v.bone >= len(os_crees):
            continue
        nom = os_crees[v.bone]
        if nom not in groupes:
            groupes[nom] = ob.vertex_groups.new(name=nom)
        groupes[nom].add([i], 1.0, "REPLACE")

    ob.parent = arm_obj
    mod = ob.modifiers.new("Armature", "ARMATURE")
    mod.object = arm_obj

    return ob


IDENTITE = Matrix.Identity(4)


def valeur_a(cles, t):
    """Parametre d'une piste a un instant donne. Les pistes de rotation
    et de translation sont alignees dans tous les fichiers du jeu — c'est
    verifie —, la recherche exacte suffit donc presque toujours."""
    if not cles:
        return (0.0, 0.0, 0.0)
    for temps, par in cles:
        if abs(temps - t) < 1e-6:
            return par
    if t <= cles[0][0]:
        return cles[0][1]
    if t >= cles[-1][0]:
        return cles[-1][1]
    for k in range(1, len(cles)):
        t0, p0 = cles[k - 1]
        t1, p1 = cles[k]
        if t0 <= t <= t1:
            f = (t - t0) / (t1 - t0) if t1 > t0 else 0.0
            return tuple(p0[i] + (p1[i] - p0[i]) * f for i in range(3))
    return cles[-1][1]


# Tolerances de simplification, dans les unites de chaque piste :
# radians pour les rotations, unites monde pour les positions. Elles ont
# ete choisies en mesurant, pas au jugé — voir HTOOLS/ms3d_compare.py.
TOL_ROTATION = 0.004
TOL_POSITION = 0.03


def simplifie_courbe(points, tol):
    """Douglas-Peucker sur une courbe (image, valeur).

    L'interpolation du moteur est LINEAIRE : une cle posee sur le segment
    qui joint ses voisines n'apporte donc rigoureusement rien, et la
    retirer ne change pas une seule image. C'est ce qui rend la
    simplification legitime ici — ailleurs, avec des courbes de Bezier,
    elle serait une approximation."""
    if len(points) < 3:
        return list(range(len(points)))

    garde = [0, len(points) - 1]
    pile = [(0, len(points) - 1)]

    while pile:
        a, b = pile.pop()
        if b - a < 2:
            continue

        xa, ya = points[a]
        xb, yb = points[b]
        pente = (yb - ya) / (xb - xa) if xb != xa else 0.0

        pire, ou = 0.0, -1
        for k in range(a + 1, b):
            x, y = points[k]
            ecart = abs(y - (ya + pente * (x - xa)))
            if ecart > pire:
                pire, ou = ecart, k

        if pire > tol and ou > 0:
            garde.append(ou)
            pile.append((a, ou))
            pile.append((ou, b))

    return sorted(garde)


def simplifie(action):
    """Allege les courbes d'une action. Rend (avant, apres) en nombre de
    cles, pour pouvoir dire ce qu'on a gagne."""
    avant = apres = 0

    for fc in action.fcurves:
        points = [(kp.co[0], kp.co[1]) for kp in fc.keyframe_points]
        avant += len(points)

        tol = (TOL_ROTATION if fc.data_path.endswith("rotation_euler")
               else TOL_POSITION)
        garde = set(simplifie_courbe(points, tol))
        apres += len(garde)

        for i in range(len(points) - 1, -1, -1):
            if i not in garde:
                fc.keyframe_points.remove(fc.keyframe_points[i], fast=True)
        fc.update()

    return avant, apres


def construit_action(m, base, nom_action, arm_obj, os_crees):
    """Une image-cle du format devient une pose d'os.

    Une difficulte, decouverte en mesurant : chaque fichier d'animation
    porte SON PROPRE squelette de repos, parfois tres different du
    fichier de base — jusqu'a onze unites d'ecart. Blender n'a qu'une
    pose de repos par armature.

    On rebase donc les cles sur le repos de base. Le moteur calcule
    repos x cle ; en posant cle' = repos_base^-1 x repos_anim x cle, le
    produit repos_base x cle' redonne exactement la meme matrice. La
    pose est identique a chaque cle ; entre deux cles l'interpolation,
    qui se fait composante par composante sur les angles, peut devier
    d'un cheveu — c'est le seul endroit ou l'aller-retour n'est pas
    exact, et le comparateur le mesure."""
    action = bpy.data.actions.new(nom_action)
    action.use_fake_user = True
    if arm_obj.animation_data is None:
        arm_obj.animation_data_create()
    arm_obj.animation_data.action = action

    fps = m.fps if m.fps > 0.0 else 24.0

    for i, j in enumerate(m.joints):
        if i >= len(os_crees):
            break
        pb = arm_obj.pose.bones.get(os_crees[i])
        if pb is None:
            continue
        pb.rotation_mode = "XYZ"

        correction = matrice_locale(base.joints[i]).inverted() @ matrice_locale(j)

        instants = sorted({round(t, 6) for t, _ in j.rot_keys}
                          | {round(t, 6) for t, _ in j.pos_keys})

        # Une articulation sans aucune cle garde la pose de repos de SON
        # fichier : une cle unique la restitue.
        if not instants:
            instants = [0.0]

        # Une cle par image, en plus des cles d'origine.
        #
        # Rebaser change la representation des angles, et le moteur
        # interpole les angles composante par composante : entre deux
        # cles eloignees, deux representations equivalentes tracent deux
        # chemins differents. Sur l'attaque du rat, dont une cle saute de
        # 3,9 radians d'un coup, l'ecart atteignait toute la hauteur du
        # personnage. Poser une cle a chaque image rend le chemin
        # insensible a la representation : entre deux images voisines, il
        # n'y a plus assez d'angle pour diverger.
        if correction != IDENTITE and m.total_frames > 0:
            instants = sorted(set(instants)
                              | {round(f / fps, 6)
                                 for f in range(m.total_frames + 1)})

        # Continuite des angles. Une matrice de rotation admet plusieurs
        # triplets d'Euler equivalents, et to_euler en choisit un au
        # hasard. Or le moteur interpole les angles COMPOSANTE PAR
        # COMPOSANTE : si deux cles voisines tombent sur deux
        # representations eloignees, l'os part faire un tour complet
        # entre les deux. On impose donc a chaque cle la representation
        # la plus proche de la precedente.
        precedent = None

        for t in instants:
            cle = (Matrix.Translation(Vector(valeur_a(j.pos_keys, t)))
                   @ Euler(valeur_a(j.rot_keys, t), "XYZ").to_matrix().to_4x4())
            loc, quat, _ = (correction @ cle).decompose()

            angles = (quat.to_euler("XYZ", precedent) if precedent
                      else quat.to_euler("XYZ"))
            precedent = angles.copy()

            pb.location = loc
            pb.rotation_euler = angles
            pb.keyframe_insert("location", frame=t * fps, group=pb.name)
            pb.keyframe_insert("rotation_euler", frame=t * fps, group=pb.name)

    # Interpolation lineaire : c'est ce que fait le moteur entre deux
    # cles (interpolation composante par composante, pas de courbe).
    for fc in action.fcurves:
        for kp in fc.keyframe_points:
            kp.interpolation = "LINEAR"

    avant, apres = simplifie(action)
    action["ms3d_cles"] = "%d -> %d" % (avant, apres)

    action["ms3d_fps"] = fps
    action["ms3d_images"] = m.total_frames
    arm_obj.animation_data.action = None
    return action


def importe(nom_creature):
    dossier = os.path.join(MODELES, nom_creature)
    base = fmt.MS3D.lire(os.path.join(dossier, nom_creature + ".ms3d"))

    collection = bpy.data.collections.new("H3D_" + nom_creature)
    bpy.context.scene.collection.children.link(collection)

    mats = construit_materiaux(base, nom_creature)
    arm_obj, os_crees = construit_armature(base, nom_creature, collection)
    construit_maillage(base, nom_creature, collection, arm_obj, os_crees, mats)

    # Parent d'affichage : redresse la creature a l'ecran sans toucher
    # a une seule donnee.
    vue = bpy.data.objects.new(nom_creature + "_VUE", None)
    vue.rotation_euler = Euler((1.5707963267948966, 0.0, 0.0), "XYZ")
    collection.objects.link(vue)
    arm_obj.parent = vue

    rapport = []
    for nom_anim, suffixe in ANIMS:
        chemin = os.path.join(dossier, nom_creature + suffixe + ".ms3d")
        if not os.path.exists(chemin):
            rapport.append("%s: absent" % nom_anim)
            continue
        m = base if suffixe == "" else fmt.MS3D.lire(chemin)
        if len(m.joints) != len(base.joints):
            rapport.append("%s: %d os au lieu de %d, ignoree"
                           % (nom_anim, len(m.joints), len(base.joints)))
            continue
        a = construit_action(m, base, "%s_%s" % (nom_creature, nom_anim),
                             arm_obj, os_crees)
        rapport.append("%s: %d images, cles %s"
                       % (nom_anim, m.total_frames, a.get("ms3d_cles", "?")))

    return collection, base, rapport


def datablocks(collection):
    d = {collection}
    for ob in collection.objects:
        d.add(ob)
        if ob.data is not None:
            d.add(ob.data)
        if ob.animation_data and ob.animation_data.action:
            d.add(ob.animation_data.action)
    for a in bpy.data.actions:
        if a.name.startswith(collection.name[4:] + "_"):
            d.add(a)
    return d


def nettoie(collection):
    prefixe = collection.name[4:] + "_"

    # Les actions AUSSI. Les oublier laissait des homonymes dans la
    # session : au reimport Blender renommait les nouvelles en « .001 »,
    # et l'export, qui les cherchait par leur nom, retombait sur les
    # peripees d'un import precedent.
    for a in list(bpy.data.actions):
        if a.name.startswith(prefixe):
            a.use_fake_user = False
            bpy.data.actions.remove(a)

    for ob in list(collection.objects):
        data = ob.data
        bpy.data.objects.remove(ob, do_unlink=True)
        if data is not None and data.users == 0:
            if isinstance(data, bpy.types.Mesh):
                bpy.data.meshes.remove(data)
            elif isinstance(data, bpy.types.Armature):
                bpy.data.armatures.remove(data)
    bpy.data.collections.remove(collection)


def tout(sortie=None):
    sortie = sortie or os.path.join(RACINE, "HTOOLS", "blender", "creatures")
    os.makedirs(sortie, exist_ok=True)

    lignes = []
    for nom in CREATURES:
        collection, base, rapport = importe(nom)
        chemin = os.path.join(sortie, nom + ".blend")
        bpy.data.libraries.write(chemin, datablocks(collection), fake_user=True)
        lignes.append("%-9s %s | %s" % (nom, base.resume(), ", ".join(rapport)))
        nettoie(collection)

    return "\n".join(lignes)
