"""Compare deux jeux de modeles .ms3d en rejouant l'animation.

Comparer les nombres d'un fichier a l'autre ne veut rien dire : deux
triplets d'Euler differents decrivent la meme rotation, et deux poses de
repos differentes peuvent donner exactement la meme animation. La seule
mesure honnete est celle du resultat — la position ou finit chaque os, et
chaque sommet, a chaque instant.

Ce module rejoue donc la meme arithmetique que Model_advanceAnimation,
regle de selection des images-cles comprise, et mesure l'ecart en unites
monde. Le personnage fait environ 65 unites de haut : un ecart d'un
centieme d'unite est invisible.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from ms3d import MS3D


def identite():
    return [1.0, 0.0, 0.0, 0.0,
            0.0, 1.0, 0.0, 0.0,
            0.0, 0.0, 1.0, 0.0,
            0.0, 0.0, 0.0, 1.0]


def rotation(a):
    """m_Matrix_setRotationRadians, a l'identique — y compris sa
    disposition en colonnes."""
    cr, sr = math.cos(a[0]), math.sin(a[0])
    cp, sp = math.cos(a[1]), math.sin(a[1])
    cy, sy = math.cos(a[2]), math.sin(a[2])
    srsp, crsp = sr * sp, cr * sp

    m = identite()
    m[0], m[1], m[2] = cp * cy, cp * sy, -sp
    m[4], m[5], m[6] = srsp * cy - cr * sy, srsp * sy + cr * cy, sr * cp
    m[8], m[9], m[10] = crsp * cy + sr * sy, crsp * sy - sr * cy, cr * cp
    return m


def pose(rot, trans):
    m = rotation(rot)
    m[12], m[13], m[14] = trans[0], trans[1], trans[2]
    return m


def produit(a, b):
    """a x b, colonnes majeures — m_Matrix_postMultiply."""
    r = [0.0] * 16
    for c in range(4):
        for l in range(4):
            r[c * 4 + l] = sum(a[k * 4 + l] * b[c * 4 + k] for k in range(4))
    return r


def applique(m, v):
    return (m[0] * v[0] + m[4] * v[1] + m[8] * v[2] + m[12],
            m[1] * v[0] + m[5] * v[1] + m[9] * v[2] + m[13],
            m[2] * v[0] + m[6] * v[1] + m[10] * v[2] + m[14])


def inverse_rigide(m):
    r = identite()
    for c in range(3):
        for l in range(3):
            r[c * 4 + l] = m[l * 4 + c]
    t = (m[12], m[13], m[14])
    r[12] = -(r[0] * t[0] + r[4] * t[1] + r[8] * t[2])
    r[13] = -(r[1] * t[0] + r[5] * t[1] + r[9] * t[2])
    r[14] = -(r[2] * t[0] + r[6] * t[1] + r[10] * t[2])
    return r


def echantillonne(cles, t):
    """Regle exacte du moteur : avant la premiere cle on prend la
    premiere, apres la derniere on prend la derniere, sinon on
    interpole lineairement composante par composante."""
    if not cles:
        return None
    frame = 0
    while frame < len(cles) and cles[frame][0] < t:
        frame += 1
    if frame == 0:
        return cles[0][1]
    if frame == len(cles):
        return cles[-1][1]
    t0, p0 = cles[frame - 1]
    t1, p1 = cles[frame]
    f = (t - t0) / (t1 - t0) if t1 > t0 else 0.0
    return tuple(p0[i] + (p1[i] - p0[i]) * f for i in range(3))


def repos(m):
    """m_relative et m_absolute, comme msk_setupJoints."""
    rel, absolu = [], []
    for j in m.joints:
        r = pose(j.rotation, j.translation)
        p = m.parent_index(j)
        rel.append(r)
        absolu.append(produit(absolu[p], r) if p >= 0 else r)
    return rel, absolu


def finales(m, rel, t):
    """m_final de chaque articulation a l'instant t, en secondes."""
    out = []
    for i, j in enumerate(m.joints):
        p = m.parent_index(j)

        if not j.rot_keys and not j.pos_keys:
            # Le moteur retombe sur la pose de repos absolue.
            out.append(produit(out[p], rel[i]) if p >= 0 else rel[i])
            continue

        tr = echantillonne(j.pos_keys, t) or (0.0, 0.0, 0.0)
        ro = echantillonne(j.rot_keys, t) or (0.0, 0.0, 0.0)
        f = produit(rel[i], pose(ro, tr))
        out.append(produit(out[p], f) if p >= 0 else f)
    return out


def desosse(base):
    """Ramene les sommets en espace d'os, comme le fait msk_setupJoints
    avant tout affichage."""
    _, absolu = repos(base)
    sortis = []
    for v in base.vertices:
        if 0 <= v.bone < len(absolu):
            sortis.append((v.bone, applique(inverse_rigide(absolu[v.bone]), v.co)))
        else:
            sortis.append((-1, v.co))
    return sortis


def compare(dossier_a, dossier_b, nom, anims, pas=0.02):
    base_a = MS3D.lire(os.path.join(dossier_a, nom, nom + ".ms3d"))
    locaux = desosse(base_a)

    lignes = []
    for etiquette, suffixe in anims:
        fa = os.path.join(dossier_a, nom, nom + suffixe + ".ms3d")
        fb = os.path.join(dossier_b, nom, nom + suffixe + ".ms3d")
        if not (os.path.exists(fa) and os.path.exists(fb)):
            continue

        A, B = MS3D.lire(fa), MS3D.lire(fb)
        rel_a, _ = repos(A)
        rel_b, _ = repos(B)

        duree = A.total_frames / (A.fps or 24.0)
        pire_os = pire_sommet = 0.0

        t = 0.0
        while t <= duree + 1e-9:
            fa_m = finales(A, rel_a, t)
            fb_m = finales(B, rel_b, t)

            for ma, mb in zip(fa_m, fb_m):
                pire_os = max(pire_os, max(abs(ma[12 + k] - mb[12 + k])
                                           for k in range(3)))

            for bone, co in locaux:
                if bone < 0 or bone >= len(fa_m):
                    continue
                pa = applique(fa_m[bone], co)
                pb = applique(fb_m[bone], co)
                pire_sommet = max(pire_sommet,
                                  max(abs(pa[k] - pb[k]) for k in range(3)))
            t += pas

        lignes.append((etiquette, duree, pire_os, pire_sommet))
    return lignes


if __name__ == "__main__":
    racine = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    origine = os.path.join(racine, "distrib", "system", "model")
    converti = os.path.join(origine, "blender")

    anims = [("attente", ""), ("course", "_run"),
             ("attaque", "_attack"), ("mort", "_die")]

    print("%-10s %-9s %8s %12s %12s" % ("creature", "anim", "duree",
                                        "ecart os", "ecart sommet"))
    print("-" * 56)

    global_os = global_sommet = 0.0
    for nom in ["depla", "morbak", "zebat", "subzerat", "zemummy"]:
        for etiquette, duree, dos, dsom in compare(origine, converti, nom, anims):
            global_os = max(global_os, dos)
            global_sommet = max(global_sommet, dsom)
            print("%-10s %-9s %7.2fs %12.4f %12.4f"
                  % (nom, etiquette, duree, dos, dsom))

    print("-" * 56)
    print("ecart maximal : %.4f unite sur les os, %.4f sur les sommets"
          % (global_os, global_sommet))
    print("(le personnage mesure environ 65 unites)")
