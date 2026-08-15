"""Adoucit la peau des creatures en repartissant les poids.

Le .ms3d ne savait attacher un sommet qu'a UN os, sans poids. La peau se
dechire donc aux articulations : de part et d'autre d'un coude, deux
sommets voisins suivent deux os differents, a 100 %, et l'arete entre eux
se plie net. C'est la limite qui a motive le format H3D.

Le lissage part de cette affectation rigide et la diffuse sur le
maillage : le poids d'un sommet devient une moyenne du sien et de ceux de
ses voisins. Au milieu d'un membre, tous les voisins citent le meme os et
rien ne bouge. A la jonction de deux os, les poids se melangent — et
c'est exactement la que la peau doit s'assouplir.

Rien n'est invente : l'information vient du maillage lui-meme, pas d'une
supposition sur la geometrie du squelette.
"""

import os
import sys

import bpy

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CREATURES = os.path.join(RACINE, "HTOOLS", "blender", "creatures")

if os.path.join(RACINE, "HTOOLS") not in sys.path:
    sys.path.insert(0, os.path.join(RACINE, "HTOOLS"))

import h3d as fmt

# Force et nombre de passes. Deux passes a moitie suffisent a ouvrir les
# articulations sans transformer la bete en gelee : au dela, les
# extremites perdent leur os et les mains se mettent a suivre le torse.
FORCE = 0.5
PASSES = 2


def voisins(me):
    """Adjacence du maillage, deduite des aretes."""
    adj = [[] for _ in range(len(me.vertices))]
    for e in me.edges:
        a, b = e.vertices
        adj[a].append(b)
        adj[b].append(a)
    return adj


def familles(me):
    """Regroupe les sommets qui occupent la MEME position.

    Ces maillages ne sont pas soudes : depla compte 238 sommets pour 186
    positions, en 21 morceaux distincts qui ne se touchent que par des
    sommets coincidents. En rigide ces jumeaux suivaient le meme os et
    restaient colles. Lisses chacun de leur cote, ils recoivent des poids
    differents, s'ecartent, et la peau se troue — c'est exactement ce
    qu'on a vu a l'ecran.

    On raisonne donc par famille : une position, un jeu de poids."""
    par_position = {}
    for i, v in enumerate(me.vertices):
        cle = (round(v.co.x, 4), round(v.co.y, 4), round(v.co.z, 4))
        par_position.setdefault(cle, []).append(i)

    membres = list(par_position.values())
    de_sommet = [0] * len(me.vertices)
    for f, liste in enumerate(membres):
        for i in liste:
            de_sommet[i] = f
    return membres, de_sommet


def lisse(maille, arm):
    me = maille.data
    ordre = list(arm["ms3d_ordre_os"])
    index = {n: i for i, n in enumerate(ordre)}

    # Poids de depart, tels qu'ils sortent du format d'origine.
    par_groupe = {g.index: index.get(g.name, -1) for g in maille.vertex_groups}
    poids = []
    for v in me.vertices:
        d = {}
        for g in v.groups:
            j = par_groupe.get(g.group, -1)
            if j >= 0 and g.weight > 0.0:
                d[j] = d.get(j, 0.0) + g.weight
        poids.append(d)

    adj = voisins(me)
    membres, de_sommet = familles(me)

    # Poids par famille : la moyenne de ses membres.
    fam_poids = []
    for liste in membres:
        d = {}
        for i in liste:
            for os_, w in poids[i].items():
                d[os_] = d.get(os_, 0.0) + w
        total = sum(d.values())
        fam_poids.append({o: w / total for o, w in d.items()} if total else {})

    # Adjacence entre familles : soudee, donc le lissage traverse enfin
    # les jonctions entre morceaux.
    fam_adj = [set() for _ in membres]
    for i, liste in enumerate(adj):
        fi = de_sommet[i]
        for j in liste:
            fj = de_sommet[j]
            if fi != fj:
                fam_adj[fi].add(fj)
                fam_adj[fj].add(fi)

    for _ in range(PASSES):
        suivant = []
        for f, d in enumerate(fam_poids):
            if not fam_adj[f]:
                suivant.append(dict(d))
                continue

            moyenne = {}
            for g in fam_adj[f]:
                for os_, w in fam_poids[g].items():
                    moyenne[os_] = moyenne.get(os_, 0.0) + w
            for os_ in moyenne:
                moyenne[os_] /= len(fam_adj[f])

            melange = {}
            for os_ in set(d) | set(moyenne):
                melange[os_] = ((1.0 - FORCE) * d.get(os_, 0.0)
                                + FORCE * moyenne.get(os_, 0.0))
            suivant.append(melange)
        fam_poids = suivant

    # Retour aux sommets : tous les jumeaux d'une famille recoivent le
    # MEME jeu de poids. C'est ce qui garantit qu'ils ne se separeront
    # jamais, quelle que soit l'animation.
    poids = [dict(fam_poids[de_sommet[i]]) for i in range(len(me.vertices))]

    # Le format n'accepte que quatre influences : on garde les plus
    # lourdes et on renormalise, sinon la somme ne ferait plus un et le
    # maillage retrecirait.
    partages = 0
    propres = []
    for d in poids:
        garde = sorted(d.items(), key=lambda kv: -kv[1])[: fmt.MAX_POIDS]
        garde = [(o, w) for o, w in garde if w > 0.004]
        total = sum(w for _, w in garde)
        if total <= 0.0:
            propres.append({})
            continue
        propres.append({o: w / total for o, w in garde})
        if len(garde) > 1:
            partages += 1

    # Reecriture des groupes de sommets.
    for g in list(maille.vertex_groups):
        maille.vertex_groups.remove(g)

    groupes = {}
    for i, d in enumerate(propres):
        for os_, w in d.items():
            nom = ordre[os_]
            if nom not in groupes:
                groupes[nom] = maille.vertex_groups.new(name=nom)
            groupes[nom].add([i], w, "REPLACE")

    return partages, len(me.vertices)


def traite(nom):
    chemin = os.path.join(CREATURES, nom + ".blend")
    avant_obj = set(bpy.data.objects)
    avant_act = set(bpy.data.actions)

    with bpy.data.libraries.load(chemin, link=False) as (src, dst):
        dst.objects = list(src.objects)
        dst.actions = list(src.actions)
        dst.collections = list(src.collections)

    nouveaux = [o for o in bpy.data.objects if o not in avant_obj]
    arm = next(o for o in nouveaux if o.type == "ARMATURE")
    maille = next(o for o in nouveaux if o.type == "MESH")
    col = next((c for c in bpy.data.collections if c.name == "H3D_" + nom), None)

    partages, total = lisse(maille, arm)

    bloc = set(nouveaux)
    if col:
        bloc.add(col)
    for o in nouveaux:
        if o.data is not None:
            bloc.add(o.data)
    for a in bpy.data.actions:
        if a not in avant_act:
            bloc.add(a)

    bpy.data.libraries.write(chemin, bloc, fake_user=True)

    for a in [a for a in bpy.data.actions if a not in avant_act]:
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
    if col:
        bpy.data.collections.remove(col)

    return "%-9s %d sommets sur %d partagent desormais plusieurs os (%.0f %%)" % (
        nom, partages, total, 100.0 * partages / total if total else 0.0)


def tout(noms):
    return "\n".join(traite(n) for n in noms)
