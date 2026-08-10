"""Construit un fantome, de zero, dans Blender.

Aucune banque n'a fourni ce qu'il fallait. Quaternius est bien en CC0
mais n'a pas de spectre ; sur Sketchfab les fantomes riggés existent, et
« telechargement gratuit » n'y veut pas dire CC0 — la plupart sont en
CC-BY et imposent l'attribution. Pour un jeu qu'on distribue, le plus
simple est encore de le dessiner : rien a crediter, et le style suit
celui des autres creatures.

La forme tient en trois morceaux : une tete-buste arrondie, deux bras
courts, et une trainee ondulee en guise de bas de corps. Pas de jambes —
c'est ce qui fait lire un fantome plutot qu'un personnage en drap.

Le squelette est volontairement court : six os. Le moteur interpole les
angles d'Euler composante par composante, si bien qu'une chaine longue
accumule les derives ; six os suffisent a porter les quatre animations
que le jeu attend, dans l'ordre ou il les attend :

    think — flottement sur place, bras qui ondulent
    run   — glissement en avant, trainee qui fouette
    attack— detente vers l'avant, bras jetes en avant
    die   — s'affaisse et se dissipe

Le resultat est ecrit dans HTOOLS/blender/creatures/fantome.blend, d'ou
h3d_export.py le reprend.

A lancer depuis la racine du depot :

    /Applications/Blender.app/Contents/MacOS/Blender -b \\
        --python HTOOLS/blender/fantome.py
"""

import math
import os
import sys

import bmesh
import bpy
from mathutils import Euler, Vector

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CREATURES = os.path.join(RACINE, "HTOOLS", "blender", "creatures")

NOM = "fantome"
TEXTURE = "smoke.tga"

# Les creatures du jeu font une quarantaine d'unites de haut. On batit a
# cette echelle directement : le moteur ne redimensionne pas.
HAUT = 44.0

# Os : nom, parent, tete (en espace modele), queue.
#
# L'ordre EST celui du fichier : h3d_export lit ms3d_ordre_os, et le
# moteur indexe les poids par cet ordre.
OS = [
    ("racine", None,     (0.0, 0.0,  0.0), (0.0,  6.0, 0.0)),
    ("buste",  "racine", (0.0, 6.0,  0.0), (0.0, 20.0, 0.0)),
    ("tete",   "buste",  (0.0, 20.0, 0.0), (0.0, 30.0, 0.0)),
    ("brasL",  "buste",  (7.0, 16.0, 0.0), (16.0, 12.0, 0.0)),
    ("brasR",  "buste",  (-7.0, 16.0, 0.0), (-16.0, 12.0, 0.0)),
    ("voile",  "racine", (0.0, 6.0,  0.0), (0.0, -12.0, 0.0)),
]


def vide():
    """Repart d'une scene propre."""
    bpy.ops.wm.read_factory_settings(use_empty=True)


# ----------------------------------------------------------------------
#	Le maillage
# ----------------------------------------------------------------------


def corps():
    """Tete-buste arrondie prolongee d'une trainee ondulee."""
    bm = bmesh.new()

    # Le buste : des anneaux empiles, larges aux epaules, resserres vers
    # le haut, puis evases en voile vers le bas. Une revolution plutot
    # qu'une sphere : on maitrise le profil anneau par anneau.
    #
    # (hauteur, rayon)
    # La base s'evase franchement : un fantome de jeu se reconnait a sa
    # jupe large et festonnee, pas a sa tete. Les derniers anneaux
    # gagnent donc en rayon au lieu de se resserrer.
    # Le crane est ARRONDI, pas conique.
    #
    # Le premier anneau tombait a 1,5 de rayon et la calotte se fermait
    # d'un coup : le sommet piquait. On suit maintenant une calotte
    # spherique — des anneaux serres en hauteur et larges en rayon —
    # pour que la courbure se poursuive jusqu'au sommet.
    profil = [
        (31.0, 3.2),
        (30.2, 4.6),
        (29.0, 5.8),
        (27.2, 6.9),
        (24.8, 7.8),
        (22.0, 8.3),
        (19.0, 8.5),
        (14.0, 8.5),
        (9.0, 9.5),
        (4.0, 11.0),
        (-1.0, 12.5),
        (-5.0, 13.5),
        (-9.0, 14.0),
        (-12.0, 13.5),
    ]
    # Plus de cotes : les festons demandent de la matiere pour se lire.
    cotes = 18
    anneaux = []

    for k, (y, r) in enumerate(profil):
        anneau = []
        for i in range(cotes):
            a = 2.0 * math.pi * i / cotes
            # Le bas ondule : c'est cette dentelure qui fait le drap.
            # Les festons du bas.
            #
            # Six lobes, dont l'amplitude croit vers le bas : le dernier
            # anneau ondule fort, ceux du dessus a peine. C'est ce
            # degrade qui donne une jupe et non un accordeon.
            #
            # Le rayon ET la hauteur ondulent ensemble, en opposition :
            # la ou la jupe descend le plus bas, elle avance aussi le
            # plus loin. Faire varier la seule hauteur donnerait des
            # dents plates.
            if y < 6.0:
                t = (6.0 - y) / 18.0
                onde = math.sin(a * 6.0)
                r2 = r * (1.0 + 0.10 * onde * t)
                y2 = y + 5.5 * onde * t
            else:
                r2, y2 = r, y
            anneau.append(bm.verts.new((r2 * math.cos(a), y2, r2 * math.sin(a))))
        anneaux.append(anneau)

    # La bouche, CREUSEE dans le maillage.
    #
    # On rentre les sommets qui tombent dans une ellipse a l'avant du
    # visage, d'autant plus fort qu'ils en sont proches du centre. Le
    # resultat est une vraie cavite : elle se voit de profil, elle prend
    # l'ombre, et le bord garde son epaisseur.
    #
    # Peindre une bouche sur une surface bombee ne trompait personne des
    # qu'on tournait autour de la creature.
    creux = set()

    for anneau in anneaux:
        for v in anneau:
            x, y, z = v.co
            if z <= 0.0:
                continue
            e = math.hypot(x / 6.4, (y - 12.5) / 4.6)
            if e >= 1.0:
                continue
            # Profil en cuvette : plat au fond, releve sur le pourtour.
            k2 = math.cos(e * math.pi * 0.5) ** 0.7
            v.co = (x * (1.0 - 0.28 * k2),
                    y + 0.9 * k2,
                    z - 7.5 * k2)
            creux.add(v)

    for k in range(len(anneaux) - 1):
        a, b = anneaux[k], anneaux[k + 1]
        for i in range(cotes):
            j = (i + 1) % cotes
            bm.faces.new((a[i], a[j], b[j], b[i]))

    # Calotte : le sommet du crane.
    # La calotte se ferme juste au dessus du dernier anneau : de loin,
    # elle n'est plus qu'un arrondi.
    haut = bm.verts.new((0.0, 32.0, 0.0))
    for i in range(cotes):
        j = (i + 1) % cotes
        bm.faces.new((anneaux[0][i], haut, anneaux[0][j]))

    # Le bas reste OUVERT : un fantome n'a pas de fond, et une ouverture
    # coute moins cher qu'une face qu'on ne verra jamais.

    # Plus de bras.
    #
    # Un fantome de jeu n'en a pas : la silhouette tient a la tete et a
    # la jupe, et deux moignons coniques ne faisaient que la brouiller.
    # Les os armL et armR restent en place — les quatre animations s'y
    # referent — mais plus aucun sommet ne leur est attache.

    # Plus de langue : elle encombrait la bouche et son ancrage
    # demandait un os de plus pour peu de chose.
    i_langue = len(bm.verts)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])

    # Triangulation obligatoire.
    #
    # h3d_export ignore SILENCIEUSEMENT toute face qui n'a pas trois
    # sommets : bati en quads, le fantome sortait a 22 triangles sur 124
    # faces, sans le moindre avertissement.
    bmesh.ops.triangulate(bm, faces=bm.faces[:])

    me = bpy.data.meshes.new(NOM)
    # Indices des sommets a marquer : la cavite, et le feston du bas.
    #
    # Releves AVANT bm.free() : apres, les objets bmesh sont detruits et
    # lire v.index leve une exception.
    bm.verts.index_update()

    i_creux = sorted(v.index for v in creux)
    i_bord = sorted(v.index for v in anneaux[-1])

    bm.to_mesh(me)
    bm.free()

    ob = bpy.data.objects.new(NOM, me)
    bpy.context.scene.collection.objects.link(ob)

    return ob, i_creux, i_bord


def deplie(ob, i_creux, i_bord):
    """UV cylindrique : la texture est une fumee, sans motif a respecter.

    Un depliage propre serait du luxe ici ; ce qui compte est qu'aucune
    face ne reste sans coordonnees, faute de quoi l'export les mettrait
    toutes a zero et la texture s'aplatirait en un point."""
    me = ob.data
    uv = me.uv_layers.new(name="UV")

    for poly in me.polygons:
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index
            co = me.vertices[vi].co

            # Marqueurs : deux bandes d'UV que rien d'autre n'occupe.
            #
            # C'est le seul moyen de dire au shader CE QU'IL REGARDE :
            # le reperer par la position attrapait aussi le visage, et
            # un UV ne bouge pas avec les os.
            if vi in i_creux:
                uv.data[li].uv = (0.985, 0.5)
                continue
            if vi in i_bord:
                uv.data[li].uv = (0.935, 0.5)
                continue

            u = (math.atan2(co.z, co.x) / (2.0 * math.pi)) + 0.5
            u = min(u, 0.95)
            v = (co.y + 14.0) / (HAUT + 4.0)
            uv.data[li].uv = (u, min(max(v, 0.0), 1.0))


def matiere(ob):
    m = bpy.data.materials.new(NOM)
    m["ms3d_texture"] = TEXTURE
    ob.data.materials.append(m)


# ----------------------------------------------------------------------
#	Le squelette
# ----------------------------------------------------------------------


def squelette():
    arm_data = bpy.data.armatures.new(NOM + "_arm")
    arm = bpy.data.objects.new(NOM + "_arm", arm_data)
    bpy.context.scene.collection.objects.link(arm)

    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")

    for nom, parent, tete, queue in OS:
        b = arm_data.edit_bones.new(nom)
        b.head = Vector(tete)
        b.tail = Vector(queue)
        if parent:
            b.parent = arm_data.edit_bones[parent]

    bpy.ops.object.mode_set(mode="OBJECT")

    # L'ordre des os, tel que l'exporteur et le moteur l'attendent.
    arm["ms3d_ordre_os"] = [o[0] for o in OS]

    for pb in arm.pose.bones:
        pb.rotation_mode = "XYZ"

    return arm


def poids(ob, arm):
    """Un poids par sommet, choisi sur la hauteur et l'ecartement.

    Le format en accepte quatre ; ici un seul suffit presque partout, et
    on adoucit seulement la jonction buste-voile, la seule ou une arete
    franche se verrait a l'animation."""
    for nom, _, _, _ in OS:
        ob.vertex_groups.new(name=nom)

    g = {v.name: v for v in ob.vertex_groups}

    for v in ob.data.vertices:
        co = v.co
        i = v.index

        if co.y >= 21.0:
            g["tete"].add([i], 1.0, "REPLACE")
        elif co.y >= 8.0:
            g["buste"].add([i], 1.0, "REPLACE")
        elif co.y >= 2.0:
            # La jonction : partagee entre buste et voile, pour que le
            # bas ondule sans casser net a la taille.
            t = (co.y - 2.0) / 6.0
            g["buste"].add([i], t, "REPLACE")
            g["voile"].add([i], 1.0 - t, "REPLACE")
        else:
            g["voile"].add([i], 1.0, "REPLACE")

    mod = ob.modifiers.new("Armature", "ARMATURE")
    mod.object = arm
    ob.parent = arm


# ----------------------------------------------------------------------
#	Les animations
# ----------------------------------------------------------------------


def cle(action, os_nom, image, rot=None, loc=None):
    """Pose une cle sur un os, a une image donnee."""
    for genre, val in (("rotation_euler", rot), ("location", loc)):
        if val is None:
            continue
        chemin = 'pose.bones["%s"].%s' % (os_nom, genre)
        for k in range(3):
            fc = action.fcurves.find(chemin, index=k)
            if fc is None:
                fc = action.fcurves.new(chemin, index=k, action_group=os_nom)
            fc.keyframe_points.insert(float(image), val[k])
            fc.keyframe_points[-1].interpolation = "LINEAR"


def anim(nom, images, fps=24.0):
    a = bpy.data.actions.new("%s_%s" % (NOM, nom))
    a["ms3d_fps"] = fps
    a["ms3d_images"] = images
    a.use_fake_user = True
    return a


def d(deg):
    return math.radians(deg)


def animations():
    """Les quatre que le moteur attend, dans cet ordre.

    Echantillonnees image par image, et non par poses cles.

    Le moteur interpole les angles d'Euler LINEAIREMENT entre deux cles :
    cinq poses donnent cinq segments droits, donc un geste qui casse a
    chaque cle. En posant une cle tous les deux pas, la courbe est portee
    par le fichier et non par l'interpolateur, et le mouvement redevient
    continu.

    Le second ingredient est le DEPHASAGE. Chaque os reprend l'onde du
    precedent avec un retard : le buste part, la tete suit, les bras
    trainent, le voile ferme la marche. C'est ce retard en cascade qui
    fait la pieuvre — sans lui tout le corps bat ensemble, et la creature
    ressemble a un pantin.
    """
    sorties = []

    # Retard de chaque os sur l'onde, en radians.
    lag = {"racine": 0.0, "buste": 0.35, "tete": 0.75,
           "brasL": 1.05, "brasR": 1.05, "voile": 0.55}

    def o(nom, p, k=1.0):
        """L'onde, retardee du lag propre a chaque os."""
        return math.sin(p - lag[nom]) * k


    # --- think : il respire sur place, les bras derivent --------------
    a = anim("think", 96)
    for f in range(0, 97, 2):
        p = 2.0 * math.pi * f / 96.0
        cle(a, "racine", f, loc=(1.2 * math.sin(p * 0.5), 3.0 * math.sin(p), 0.0))
        cle(a, "buste", f, rot=(d(3.0 * o("buste", p)), 0.0,
                                d(5.0 * o("buste", p * 0.5))))
        cle(a, "tete", f, rot=(d(4.0 * o("tete", p)),
                               d(10.0 * o("tete", p * 0.5)), 0.0))
        cle(a, "brasL", f, rot=(d(8.0 * o("brasL", p * 1.5)),
                                d(-6.0 * o("brasL", p)),
                                d(-16.0 + 13.0 * o("brasL", p))))
        cle(a, "brasR", f, rot=(d(8.0 * o("brasR", p * 1.5 + 0.9)),
                                d(6.0 * o("brasR", p + 0.9)),
                                d(16.0 - 13.0 * o("brasR", p + 0.9))))
        cle(a, "voile", f, rot=(d(9.0 * o("voile", p)), 0.0,
                                d(6.0 * o("voile", p * 0.5))))
        # Elle tire la langue par a coups, pas en continu : une sortie
        # franche sur la fin du cycle, le reste du temps rentree.
        u = f / 96.0
        if u < 0.55:
            sortie = 0.0
        else:
            sortie = math.sin((u - 0.55) / 0.45 * math.pi)
    sorties.append(a)

    # --- run : il file, la trainee ondule derriere lui ----------------
    a = anim("run", 48)
    for f in range(0, 49, 2):
        p = 2.0 * math.pi * f / 24.0
        cle(a, "racine", f, loc=(0.0, 2.0 * math.sin(p), 0.0),
            rot=(d(-9.0), 0.0, d(3.0 * math.sin(p * 0.5))))
        cle(a, "buste", f, rot=(d(-6.0 + 4.0 * o("buste", p)), 0.0,
                                d(7.0 * o("buste", p))))
        cle(a, "tete", f, rot=(d(5.0), d(7.0 * o("tete", p)), 0.0))
        cle(a, "brasL", f, rot=(d(10.0 * o("brasL", p)), d(-22.0),
                                d(-28.0 + 14.0 * o("brasL", p))))
        cle(a, "brasR", f, rot=(d(10.0 * o("brasR", p + 0.7)), d(22.0),
                                d(28.0 - 14.0 * o("brasR", p + 0.7))))
        cle(a, "voile", f, rot=(d(18.0 + 13.0 * o("voile", p)), 0.0,
                                d(9.0 * o("voile", p))))
    sorties.append(a)

    # --- attack : il se ramasse, puis deferle ------------------------
    #
    # Le geste precedent n'etait qu'un balancement avant-arriere : lu de
    # face, il ne se distinguait pas de la respiration du repos.
    #
    # Une attaque de spectre a trois temps, et c'est leur DUREE inegale
    # qui la rend lisible :
    #
    #   anticipation (0 a 35 %) — il se ramasse, se retracte, les bras
    #       se referment sur le corps. Lente, elle annonce le coup.
    #   deferlante (35 a 55 %) — il se jette en avant, s'etire, et les
    #       bras s'ouvrent en grand comme un linceul qu'on ecarte.
    #       Breve : c'est la brievete qui donne la violence.
    #   retrait (55 a 100 %) — il se replie, en ondulant.
    #
    # Le corps AVANCE pendant la deferlante : sans deplacement de la
    # racine, un geste de bras ne menace pas.
    a = anim("attack", 36)
    for f in range(0, 37, 2):
        t = f / 36.0

        if t < 0.35:
            # Il recule et se recroqueville.
            u = t / 0.35
            e = -math.sin(u * math.pi * 0.5) * 0.85
            ouvre = -0.55 * u
        elif t < 0.55:
            # La deferlante.
            u = (t - 0.35) / 0.20
            e = -0.85 + 1.85 * math.sin(u * math.pi * 0.5)
            ouvre = -0.55 + 1.55 * math.sin(u * math.pi * 0.5)
        else:
            # Le retrait, avec un reste d'ondulation.
            u = (t - 0.55) / 0.45
            e = 1.0 * (1.0 - u) * math.cos(u * math.pi * 0.5)
            ouvre = 1.0 * (1.0 - u)
        # Le fantome AVANCE : l'avant du modele est vers les Z positifs.
        cle(a, "racine", f, loc=(0.0, 3.5 * e, 9.0 * e))
        # Il s'incline vers sa proie, et se cambre en arriere avant.
        cle(a, "buste", f, rot=(d(-34.0 * e), 0.0, d(6.0 * ouvre)))
        cle(a, "tete", f, rot=(d(-20.0 * e), 0.0, 0.0))
        # Les bras : replies sur le corps, puis grands ouverts.
        cle(a, "brasL", f, rot=(d(-24.0 * e),
                                d(-30.0 - 55.0 * ouvre),
                                d(-18.0 - 62.0 * ouvre)))
        cle(a, "brasR", f, rot=(d(-24.0 * e),
                                d(30.0 + 55.0 * ouvre),
                                d(18.0 + 62.0 * ouvre)))
        # Le voile fouette EN RETARD sur le corps : il suit le geste.
        cle(a, "voile", f, rot=(d(38.0 * e), 0.0, d(-9.0 * ouvre)))
        # A l'attaque elle jaillit avec le corps : c'est le moment ou
    sorties.append(a)

    # --- die : il s'affaisse, en ondulant jusqu'au bout ---------------
    a = anim("die", 40)
    for f in range(0, 41, 2):
        t = f / 40.0
        p = 2.0 * math.pi * t * 2.0
        # L'ondulation s'eteint pendant que le corps tombe.
        amp = (1.0 - t) * (1.0 - t)
        cle(a, "racine", f, loc=(0.0, -20.0 * t * t + 2.0 * amp * math.sin(p), 0.0))
        cle(a, "buste", f, rot=(d(-76.0 * t + 8.0 * amp * o("buste", p)),
                                0.0, d(10.0 * amp * o("buste", p))))
        cle(a, "tete", f, rot=(d(-46.0 * t + 6.0 * amp * o("tete", p)),
                               0.0, 0.0))
        cle(a, "brasL", f, rot=(0.0, 0.0,
                                d(-86.0 * t - 12.0 * amp * o("brasL", p))))
        cle(a, "brasR", f, rot=(0.0, 0.0,
                                d(86.0 * t + 12.0 * amp * o("brasR", p))))
        cle(a, "voile", f, rot=(d(-32.0 * t + 14.0 * amp * o("voile", p)),
                                0.0, 0.0))
    sorties.append(a)

    return sorties


# ----------------------------------------------------------------------


def construit():
    vide()

    ob, i_creux, i_bord = corps()
    deplie(ob, set(i_creux), set(i_bord))
    matiere(ob)

    arm = squelette()
    poids(ob, arm)

    actions = animations()

    # Une action doit etre assignee, sinon Blender considere les autres
    # comme orphelines et les jette a l'ecriture — malgre fake_user.
    arm.animation_data_create()
    arm.animation_data.action = actions[0]

    col = bpy.data.collections.new("H3D_" + NOM)
    bpy.context.scene.collection.children.link(col)

    os.makedirs(CREATURES, exist_ok=True)
    chemin = os.path.join(CREATURES, NOM + ".blend")

    bloc = {ob, arm, ob.data, arm.data, col} | set(actions)
    bpy.data.libraries.write(chemin, bloc, fake_user=True)

    print("fantome: %d sommets, %d faces, %d os, %d animations"
          % (len(ob.data.vertices), len(ob.data.polygons), len(OS), len(actions)))
    print("fantome: ecrit dans %s" % chemin)

    return chemin


if __name__ == "__main__":
    construit()
