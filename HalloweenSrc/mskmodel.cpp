
#include "alloween.cpp"


#ifdef H_LINUX

int stricmp( const char *s1, const char *s2 )
{
     while( *s1 && *s2 )
     {
         if ( tolower(*s1) != tolower(*s2) )     
		 return 1;
         s1++;
         s2++;
     }
     if ( *s1 || *s2 ) return 1;
        return 0;
}

#endif

#ifdef H_MAC

#include <ctype.h>

int stricmp( const char *s1, const char *s2 )
{
     while( *s1 && *s2 )
     {
         if ( tolower(*s1) != tolower(*s2) )     
		 return 1;
         s1++;
         s2++;
     }
     if ( *s1 || *s2 ) return 1;
        return 0;
}

#endif

#ifdef H_WINDOWS
#define	BYTE_ORDER	1
#define	BIG_ENDIAN	2
#endif




/* ---------------------------------------------------------------------
   Lecture du format H3D, successeur du .ms3d.

   Il remplit exactement la meme structure Model : tout ce qui suit —
   animation, peau, dessin — ne sait pas de quel format vient ce qu'il
   manipule, et n'a pas a le savoir.

   Ce que ce format apporte et que le .ms3d refusait : le maillage ecrit
   une fois au lieu de quatre, un nombre libre d'animations nommees, et
   jusqu'a quatre os ponderes par sommet.

   La convention de la pose de repos est INCHANGEE — translation plus
   triplet d'Euler XYZ, celle de m_Matrix_setRotationRadians. C'etait le
   but : garder l'arithmetique du moteur, qui fonctionne depuis 2001, et
   ne changer que ce qui bloquait.
   --------------------------------------------------------------------- */

#define H3D_NOM		64
#define H3D_CHEMIN	128

static byte *h3d_Lit(void *dst, byte *p, int taille)
{
	memcpy(dst, p, taille);
	return p + taille;
}


hBool msk_LoadH3D(Model *model, char *chemin)
{
	FILE		*file;
	byte		*buf, *p;
	long		taille;
	unsigned int	nb_mat, nb_os, nb_vert, nb_tri, nb_anim;
	unsigned int	i, j, k, a;
	char		nom[H3D_NOM], texture[H3D_CHEMIN];
	char		nomtex[255];
	int		*compte_par_mat;

	file = fopen(chemin, "rb");
	if(file == NULL)
		return false;

	fseek(file, 0, SEEK_END);
	taille = ftell(file);
	fseek(file, 0, SEEK_SET);

	if(taille < 8)
	{
		fclose(file);
		return false;
	}

	buf = (byte *)s_malloc(taille);
	if(fread(buf, 1, taille, file) != (size_t)taille)
	{
		fclose(file);
		s_free(buf);
		return false;
	}
	fclose(file);

	if(memcmp(buf, "H3DMODL1", 8) != 0)
	{
		m_ConsPrint((char *)"%s : signature H3D absente\n", chemin);
		s_free(buf);
		return false;
	}

	p = buf + 8;

	//	Materiaux
	p = h3d_Lit(&nb_mat, p, 4);
	model->m_numMaterials = (int)nb_mat;
	model->m_pMaterials = (Material *)s_malloc(sizeof(Material) * (nb_mat ? nb_mat : 1));
	memset(model->m_pMaterials, 0, sizeof(Material) * (nb_mat ? nb_mat : 1));

	for(i = 0; i < nb_mat; i++)
	{
		p = h3d_Lit(nom, p, H3D_NOM);
		p = h3d_Lit(texture, p, H3D_CHEMIN);

		model->m_pMaterials[i].m_pTextureFilename =
			(char *)s_malloc(strlen(texture) + 1);
		strcpy(model->m_pMaterials[i].m_pTextureFilename, texture);

		if(texture[0])
		{
			fs_GetFileNameFromPath(model->m_pMaterials[i].m_pTextureFilename,
				nomtex);
			model->m_pMaterials[i].m_texture =
				im_Load(nomtex, -1, (int)picmip.value, false);
		}
		else
			model->m_pMaterials[i].m_texture = -1;
	}

	//	Os : lus une fois, recopies dans chaque animation. C'est la
	//	structure du moteur qui le demande — chaque Anim porte sa
	//	propre copie du squelette.
	p = h3d_Lit(&nb_os, p, 4);

	{
		int	*parents = (int *)s_malloc(sizeof(int) * (nb_os ? nb_os : 1));
		char	*noms = (char *)s_malloc(H3D_NOM * (nb_os ? nb_os : 1));
		float	*rots = (float *)s_malloc(sizeof(float) * 3 * (nb_os ? nb_os : 1));
		float	*poss = (float *)s_malloc(sizeof(float) * 3 * (nb_os ? nb_os : 1));

		for(i = 0; i < nb_os; i++)
		{
			p = h3d_Lit(&noms[i * H3D_NOM], p, H3D_NOM);
			p = h3d_Lit(&parents[i], p, 4);
			p = h3d_Lit(&rots[i * 3], p, 12);
			p = h3d_Lit(&poss[i * 3], p, 12);
		}

		//	Sommets
		p = h3d_Lit(&nb_vert, p, 4);
		model->m_numVertices = (int)nb_vert;
		model->m_pVertices = (Vertex *)s_malloc(sizeof(Vertex) * (nb_vert ? nb_vert : 1));
		memset(model->m_pVertices, 0, sizeof(Vertex) * (nb_vert ? nb_vert : 1));

		//	Normales et UV appartiennent au sommet dans ce format ; le
		//	moteur les veut par coin de triangle. On les garde de cote
		//	le temps de lire les triangles.
		{
			float	*nrm = (float *)s_malloc(sizeof(float) * 3 * (nb_vert ? nb_vert : 1));
			float	*uv = (float *)s_malloc(sizeof(float) * 2 * (nb_vert ? nb_vert : 1));

			for(i = 0; i < nb_vert; i++)
			{
				p = h3d_Lit(model->m_pVertices[i].m_location, p, 12);
				p = h3d_Lit(&nrm[i * 3], p, 12);
				p = h3d_Lit(&uv[i * 2], p, 8);
				p = h3d_Lit(model->m_pVertices[i].m_bones, p, 4 * MSK_MAX_POIDS);
				p = h3d_Lit(model->m_pVertices[i].m_weights, p, 4 * MSK_MAX_POIDS);

				model->m_pVertices[i].m_boneID =
					(char)model->m_pVertices[i].m_bones[0];
			}

			//	Triangles
			p = h3d_Lit(&nb_tri, p, 4);
			model->m_numTriangles = (int)nb_tri;
			model->m_pTriangles = (Triangle *)s_malloc(sizeof(Triangle) * (nb_tri ? nb_tri : 1));
			memset(model->m_pTriangles, 0, sizeof(Triangle) * (nb_tri ? nb_tri : 1));

			compte_par_mat = (int *)s_malloc(sizeof(int) * (nb_mat ? nb_mat : 1));
			memset(compte_par_mat, 0, sizeof(int) * (nb_mat ? nb_mat : 1));

			{
				int	*mat_de_tri = (int *)s_malloc(sizeof(int) * (nb_tri ? nb_tri : 1));

				for(i = 0; i < nb_tri; i++)
				{
					unsigned int	idx[3];
					int		mat;

					p = h3d_Lit(idx, p, 12);
					p = h3d_Lit(&mat, p, 4);

					for(k = 0; k < 3; k++)
					{
						model->m_pTriangles[i].m_vertexIndices[k] = (int)idx[k];
						model->m_pTriangles[i].m_vertexNormals[k][0] = nrm[idx[k] * 3 + 0];
						model->m_pTriangles[i].m_vertexNormals[k][1] = nrm[idx[k] * 3 + 1];
						model->m_pTriangles[i].m_vertexNormals[k][2] = nrm[idx[k] * 3 + 2];
						model->m_pTriangles[i].m_s[k] = uv[idx[k] * 2 + 0];
						model->m_pTriangles[i].m_t[k] = uv[idx[k] * 2 + 1];
					}

					mat_de_tri[i] = mat;
					if(mat >= 0 && (unsigned int)mat < nb_mat)
						compte_par_mat[mat]++;
				}

				//	Un groupe de dessin par materiau : c'est ce que le
				//	moteur appelle un Mesh, et ce qui evite de rebinder
				//	une texture par triangle.
				model->m_numMeshes = (int)(nb_mat ? nb_mat : 1);
				model->m_pMeshes = (Mesh *)s_malloc(sizeof(Mesh) * model->m_numMeshes);
				memset(model->m_pMeshes, 0, sizeof(Mesh) * model->m_numMeshes);

				for(i = 0; i < nb_mat; i++)
				{
					model->m_pMeshes[i].m_materialIndex = (int)i;
					model->m_pMeshes[i].m_numTriangles = compte_par_mat[i];
					model->m_pMeshes[i].m_pTriangleIndices =
						(int *)s_malloc(sizeof(int) * (compte_par_mat[i] ? compte_par_mat[i] : 1));
					compte_par_mat[i] = 0;
				}

				for(i = 0; i < nb_tri; i++)
				{
					int	mat = mat_de_tri[i];

					if(mat < 0 || (unsigned int)mat >= nb_mat)
						continue;
					model->m_pMeshes[mat].m_pTriangleIndices[compte_par_mat[mat]++] = (int)i;
				}

				s_free(mat_de_tri);
			}

			s_free(nrm);
			s_free(uv);
		}

		//	Animations
		p = h3d_Lit(&nb_anim, p, 4);

		for(a = 0; a < nb_anim; a++)
		{
			Anim	*anim;
			float	fps;
			unsigned int	images;
			byte	boucle, pad[3];

			p = h3d_Lit(nom, p, H3D_NOM);
			p = h3d_Lit(&fps, p, 4);
			p = h3d_Lit(&images, p, 4);
			p = h3d_Lit(&boucle, p, 1);
			p = h3d_Lit(pad, p, 3);

			if(a >= MAX_ANIMMODEL)
			{
				m_ConsPrint((char *)"%s : plus de %d animations, le reste est ignore\n",
					chemin, MAX_ANIMMODEL);
				break;
			}

			anim = (Anim *)s_malloc(sizeof(Anim));
			memset(anim, 0, sizeof(Anim));
			anim->m_numJoints = (int)nb_os;
			anim->m_pTimer = (Timer *)s_malloc(sizeof(Timer));
			memset(anim->m_pTimer, 0, sizeof(Timer));
			anim->m_looping = boucle ? true : false;
			anim->m_totalTime = ((float)images * 1000.0f) / (fps > 0.0f ? fps : 24.0f);
			anim->m_pJoints = (Joint *)s_malloc(sizeof(Joint) * (nb_os ? nb_os : 1));
			memset(anim->m_pJoints, 0, sizeof(Joint) * (nb_os ? nb_os : 1));

			model->BoneAnim[0][a] = anim;

			for(i = 0; i < nb_os; i++)
			{
				unsigned short	nb_rot, nb_pos;
				Joint		*joint = &anim->m_pJoints[i];

				strncpy(joint->m_name, &noms[i * H3D_NOM], 31);
				joint->m_parent = parents[i];
				memcpy(joint->m_localRotation, &rots[i * 3], 12);
				memcpy(joint->m_localTranslation, &poss[i * 3], 12);

				p = h3d_Lit(&nb_rot, p, 2);
				p = h3d_Lit(&nb_pos, p, 2);

				joint->m_numRotationKeyframes = nb_rot;
				joint->m_pRotationKeyframes = (Kframe *)s_malloc(sizeof(Kframe) * (nb_rot ? nb_rot : 1));
				joint->m_numTranslationKeyframes = nb_pos;
				joint->m_pTranslationKeyframes = (Kframe *)s_malloc(sizeof(Kframe) * (nb_pos ? nb_pos : 1));

				for(j = 0; j < nb_rot; j++)
				{
					float	temps, par[3];

					p = h3d_Lit(&temps, p, 4);
					p = h3d_Lit(par, p, 12);
					joint->m_pRotationKeyframes[j].m_jointIndex = (int)i;
					// Le moteur compte en millisecondes.
					joint->m_pRotationKeyframes[j].m_time = temps * 1000.0f;
					memcpy(joint->m_pRotationKeyframes[j].m_parameter, par, 12);
				}

				for(j = 0; j < nb_pos; j++)
				{
					float	temps, par[3];

					p = h3d_Lit(&temps, p, 4);
					p = h3d_Lit(par, p, 12);
					joint->m_pTranslationKeyframes[j].m_jointIndex = (int)i;
					joint->m_pTranslationKeyframes[j].m_time = temps * 1000.0f;
					memcpy(joint->m_pTranslationKeyframes[j].m_parameter, par, 12);
				}
			}

			msk_setupJoints(model, (int)a);
			model->m_indexBoneAnim[0]++;
		}

		s_free(noms);
		s_free(parents);
		s_free(rots);
		s_free(poss);
	}

	s_free(compte_par_mat);
	s_free(buf);

	model->m_indexBoneAnim[0] = 0;

	m_ConsPrint((char *)"H3D: %s, %d sommets, %d os, %d animations\n",
		chemin, model->m_numVertices, (int)nb_os, (int)nb_anim);

	return true;
}


// Charge la creature en ignorant le .h3d, c'est a dire telle qu'elle
// etait en 2001. C'est la reference « avant » du visualiseur : elle ne
// doit jamais bouger, sinon comparer ne veut plus rien dire.
hBool msk_LoadMS3D(Model *msk_model, char *name)
{
	return msk_LoadDataChemin(msk_model, name, name, false);
}


// Index d'un os d'apres son nom, -1 s'il n'existe pas. C'est ce qui
// permet d'accrocher une arme a une main sans coder un numero en dur.
// Position animee d'un os, en espace MODELE. Sert a faire partir un tir
// de la gueule d'une arme plutot que du nombril de la creature.
hBool msk_PositionOs(Model *model, int maID, const char *nom, float out[3])
{
	Anim	*anim;
	int	i;

	i = msk_TrouveOs(model, maID, nom);
	if(i < 0)
		return false;

	anim = model->BoneAnim[maID][model->m_indexBoneAnim[maID]];

	// La colonne de translation de m_final : ou l'os se trouve
	// maintenant, animation comprise.
	out[0] = anim->m_pJoints[i].m_final.m_matrix[12];
	out[1] = anim->m_pJoints[i].m_final.m_matrix[13];
	out[2] = anim->m_pJoints[i].m_final.m_matrix[14];
	return true;
}


int msk_TrouveOs(Model *model, int maID, const char *nom)
{
	Anim	*anim;
	int	i;

	if(maID < 0 || maID >= MAX_CLONEMODEL)
		return -1;

	anim = model->BoneAnim[maID][model->m_indexBoneAnim[maID]];
	if(anim == NULL)
		return -1;

	for(i = 0; i < anim->m_numJoints; i++)
		if(stricmp(anim->m_pJoints[i].m_name, nom) == 0)
			return i;

	return -1;
}


hBool msk_LoadData(Model *msk_model, char *name)
{
	return msk_LoadDataChemin(msk_model, name, name, true);
}


// Meme chargement, depuis un sous dossier de system/model. Sert au
// visualiseur : il compare les creatures d'origine a celles qui sont
// repassees par Blender, sans toucher aux premieres.
hBool msk_LoadDataFrom(Model *msk_model, char *name, const char *sous)
{
	char	chemin[256];

	if(sous == NULL || sous[0] == '\0')
		return msk_LoadData(msk_model, name);

	sprintf(chemin, "%s%s", sous, name);
	return msk_LoadDataChemin(msk_model, chemin, name, true);
}


// dossier : le repertoire sous system/model. name : le prefixe des
// fichiers. Les deux coincident pour les creatures d'origine, et
// different des qu'on charge une variante.
hBool msk_LoadDataChemin(Model *msk_model, char *dossier, char *name,
	hBool h3d_permis)
{
	char	path_model[256];
	char	path_run[256];
	char	path_attack[256];
	char	path_die[256];
	hBool	res_model=true;
	hBool	res_think=true;
	hBool	res_run=true;
	hBool	res_attack=true;
	hBool	res_die=true;

	memset(path_model,0,256);
	memset(path_run,0,256);
	memset(path_attack,0,256);
	memset(path_die,0,256);

	// Le format successeur d'abord : un seul fichier, N animations,
	// des sommets a plusieurs os. On retombe sur les quatre .ms3d
	// s'il n'existe pas, si bien qu'une creature non encore
	// convertie continue de fonctionner sans rien changer.
	if(h3d_permis)
	{
		char	path_h3d[256];

		sprintf(path_h3d,"%s%s%s%s%s%s",SYSDIR,MDLDIR,dossier,"/",name,".h3d");

#ifdef H_MAC
		msk_InitModel(msk_model);
		if(msk_LoadH3D(msk_model, KMiscTools::makeFilePath(path_h3d)))
			return true;
#else
		msk_InitModel(msk_model);
		if(msk_LoadH3D(msk_model, path_h3d))
			return true;
#endif
	}

	sprintf(path_model,"%s%s%s%s%s%s",SYSDIR,MDLDIR,dossier,"/",name,".ms3d");
	sprintf(path_run,"%s%s%s%s%s%s",SYSDIR,MDLDIR,dossier,"/",name,"_run.ms3d");
	sprintf(path_attack,"%s%s%s%s%s%s",SYSDIR,MDLDIR,dossier,"/",name,"_attack.ms3d");
	sprintf(path_die,"%s%s%s%s%s%s",SYSDIR,MDLDIR,dossier,"/",name,"_die.ms3d");

	msk_InitModel(msk_model);
	res_model = msk_LoadModel(msk_model,path_model,true);
	res_think = msk_LoadModel(msk_model,path_model,false);
	res_run = msk_LoadModel(msk_model,path_run,false);
	res_attack = msk_LoadModel(msk_model,path_attack,false);
	res_die = msk_LoadModel(msk_model,path_die,false);

	msk_model->m_indexBoneAnim[0] = 0;
	
	if(!res_model || !res_think || !res_run || !res_attack || !res_die)
		return false;
	return true;
}

void msk_InitModel(Model *msk_model)
{
	int	i;
	int	j;

	msk_model->m_numMeshes = 0;
	msk_model->m_pMeshes = NULL;
	msk_model->m_numMaterials = 0;
	msk_model->m_pMaterials = NULL;
	msk_model->m_numTriangles = 0;
	msk_model->m_pTriangles = NULL;
	msk_model->m_numVertices = 0;
	msk_model->m_pVertices = NULL;
	msk_model->m_numBoneAnim = 0;
	for(i=0 ; i<MAX_CLONEMODEL ; i++)
	{
		msk_model->m_indexBoneAnim[i] = 0;
		for(j=0 ; j<MAX_ANIMMODEL ; j++)
		{
			msk_model->BoneAnim[i][j] = NULL;
		}
	}
}

hBool msk_LoadModel(Model *MilkshapeModel, char *filename, hBool LoadMesh)
{
	FILE		*file;
	byte		*pBuffer;
	long		fileSize=500000;
	const	byte	*pPtr;
	int		i, j, k;
	int		nVertices;
	int		nTriangles;
	int		vertexIndices[3];
	float		t[3];
	int		nGroups;
	int		*pTriangleIndices = NULL;
	char		materialIndex;
	int		nMaterials;
	int		parentIndex = -1;
	char		TextureName[255];
	float		animFPS;
	int		totalFrames;
	const	byte	*pTempPtr;
	JointNameLstRec	*pNameList;
	MS3DHeader	*pHeader;
	MS3DTriangle	*pTriangle;
	MS3DVertex	*pVertex;
	MS3DJoint	*pJoint1;
	MS3DJoint	*pJoint2;
	MS3DKeyframe	*pKeyframe1;
	MS3DKeyframe	*pKeyframe2;
	MS3DMaterial	*pMaterial;
	int		maID;
	int		AnimINDEX;
	int		loopvar, loopvar1, loopvar2;

	m_ConsPrint("Load ModelData: %s\n",filename);

	//menu_DispLoadMapSplash();
	//g_DispCenterString(14, 3, "Loading.. %s", filename);
	//gl_SwapBuffer();

#ifdef H_MAC
	filename = KMiscTools::makeFilePath(filename);
	file = fopen(filename,"rb");
#else
	file = fopen(filename,"rb");
#endif

	if(file==NULL)
	{
		return false;
	}
	pBuffer = (byte*)s_malloc(sizeof(byte)*fileSize);
	fread(pBuffer,sizeof(byte),fileSize,file);
	fclose(file);

	pPtr = pBuffer;
	pHeader = ( MS3DHeader* )pPtr;
	pPtr += sizeof( MS3DHeader );

	if ( strncmp( pHeader->m_ID, "MS3D000000", 10 ) != 0 )
	{
		m_ConsPrint("Not a valid Milkshape3D model file.\n");
		return false;
	}

#if BYTE_ORDER == BIG_ENDIAN
        pHeader->m_version = SWAPEND32( pHeader->m_version );
        //printf("pHeader->m_version: %d\n",  pHeader->m_version);
#endif

	if ( pHeader->m_version < 3 || pHeader->m_version > 4 )
	{
		m_ConsPrint("warning: MilkShape version: %d\n",pHeader->m_version);
		return false;
	}
	
#if BYTE_ORDER == BIG_ENDIAN
    nVertices = SWAPEND16( *(word *) pPtr );
    //printf("nVertices: %d\n", nVertices);
#else
    nVertices = *( word* )pPtr;
#endif     
        
	if(LoadMesh)
	{
		MilkshapeModel->m_numVertices = nVertices;
		MilkshapeModel->m_pVertices = (Vertex*)s_malloc(sizeof(Vertex)*nVertices);
	}
	pPtr += sizeof( word );

	for(i=0 ; i<nVertices; i++)
	{
		pVertex = ( MS3DVertex* )pPtr;
		if(LoadMesh)
		{
			MilkshapeModel->m_pVertices[i].m_boneID = pVertex->m_boneID;

			// Le .ms3d ne connait qu'un os par sommet. On le range
			// dans la premiere influence, poids plein : le melange
			// pondere se reduit alors exactement a l'ancien calcul.
			{
				int	w;

				MilkshapeModel->m_pVertices[i].m_bones[0] = pVertex->m_boneID;
				MilkshapeModel->m_pVertices[i].m_weights[0] = 1.0f;
				for(w = 1; w < MSK_MAX_POIDS; w++)
				{
					MilkshapeModel->m_pVertices[i].m_bones[w] = -1;
					MilkshapeModel->m_pVertices[i].m_weights[w] = 0.0f;
				}
			}
                        
#if BYTE_ORDER == BIG_ENDIAN
                    for(loopvar=0; loopvar<3; loopvar++)
                    {
                        MilkshapeModel->m_pVertices[i].m_location[loopvar] = swapendf32( pVertex->m_vertex[loopvar] );
                        //printf("m_location: %f\n",  MilkshapeModel->m_pVertices[i].m_location[loopvar]);
                    }
#else
                    memcpy( MilkshapeModel->m_pVertices[i].m_location, pVertex->m_vertex, sizeof( float )*3 );
#endif
                }
		pPtr += sizeof( MS3DVertex );
	}

#if BYTE_ORDER == BIG_ENDIAN
        nTriangles = SWAPEND16( *(word *) pPtr );
        //printf("nTriangles: %d\n", nTriangles);
#else
	nTriangles = *( word* )pPtr;
#endif

	if(LoadMesh)
	{
		MilkshapeModel->m_numTriangles = nTriangles;
		MilkshapeModel->m_pTriangles = (Triangle*)s_malloc(sizeof(Triangle)*nTriangles);
	}
	pPtr += sizeof( word );

	for(i=0; i<nTriangles; i++)
	{
            pTriangle = ( MS3DTriangle* )pPtr;

#if BYTE_ORDER == BIG_ENDIAN

            vertexIndices[0] = SWAPEND16( pTriangle->m_vertexIndices[0] );
            vertexIndices[1] = SWAPEND16( pTriangle->m_vertexIndices[1] );
            vertexIndices[2] = SWAPEND16( pTriangle->m_vertexIndices[2] );
         
            t[0] = 1.0f-swapendf32( pTriangle->m_t[0] );
            t[1] = 1.0f-swapendf32( pTriangle->m_t[1] );
            t[2] = 1.0f-swapendf32( pTriangle->m_t[2] );
        
            if(LoadMesh)
            {
                for(loopvar1 = 0; loopvar1 < 3; loopvar1++ )
                {
                    for(loopvar2 = 0; loopvar2 < 3; loopvar2++ )
                        MilkshapeModel->m_pTriangles[i].m_vertexNormals[ loopvar1 ][ loopvar2 ] = swapendf32( pTriangle->m_vertexNormals[ loopvar1 ][ loopvar2 ] );
                    MilkshapeModel->m_pTriangles[i].m_s[ loopvar1 ] = swapendf32( pTriangle->m_s[ loopvar1 ] );
                }
            }
#else
            vertexIndices[0] = pTriangle->m_vertexIndices[0];
            vertexIndices[1] = pTriangle->m_vertexIndices[1];
            vertexIndices[2] = pTriangle->m_vertexIndices[2];
		
            t[0] = 1.0f-pTriangle->m_t[0];
            t[1] = 1.0f-pTriangle->m_t[1];
            t[2] = 1.0f-pTriangle->m_t[2];

            if(LoadMesh)
            {
                memcpy( MilkshapeModel->m_pTriangles[i].m_vertexNormals, pTriangle->m_vertexNormals, sizeof( float )*3*3 );
                memcpy( MilkshapeModel->m_pTriangles[i].m_s, pTriangle->m_s, sizeof( float )*3 );
            }
#endif
                
            if(LoadMesh)
            {
		memcpy( MilkshapeModel->m_pTriangles[i].m_t, t, sizeof( float )*3 );
		memcpy( MilkshapeModel->m_pTriangles[i].m_vertexIndices, vertexIndices, sizeof( int )*3 );
            }
            pPtr += sizeof( MS3DTriangle );
	}

#if BYTE_ORDER == BIG_ENDIAN
    nGroups = SWAPEND16( *(word *) pPtr );
#else
    nGroups = *( word* )pPtr;
#endif
	
	if(LoadMesh)
	{
		MilkshapeModel->m_numMeshes = nGroups;
		MilkshapeModel->m_pMeshes = (Mesh*)s_malloc(sizeof(Mesh)*nGroups);
	}
	pPtr += sizeof( word );
        
	for(i=0 ; i<nGroups; i++ )
	{
		pPtr += sizeof( byte );
		pPtr += 32;

#if BYTE_ORDER == BIG_ENDIAN
    nTriangles = SWAPEND16( *(word *) pPtr );
#else
    nTriangles = *( word* )pPtr;
#endif

		pPtr += sizeof( word );
		if(LoadMesh)
                {
			pTriangleIndices = (int*)s_malloc(sizeof(int)*nTriangles);
                }
		for(j=0 ; j<nTriangles; j++)
		{
			if(LoadMesh)
                        {
#if BYTE_ORDER == BIG_ENDIAN
                            pTriangleIndices[j] = SWAPEND16( *(word *) pPtr );
#else
                            pTriangleIndices[j] = *( word* )pPtr;
#endif			
                        }
			pPtr += sizeof( word );
		}

		materialIndex = *( char* )pPtr;
		pPtr += sizeof( char );
	
		if(LoadMesh)
		{
			MilkshapeModel->m_pMeshes[i].m_materialIndex = materialIndex;
			MilkshapeModel->m_pMeshes[i].m_numTriangles = nTriangles;
			MilkshapeModel->m_pMeshes[i].m_pTriangleIndices = pTriangleIndices;
		}
	}

#if BYTE_ORDER == BIG_ENDIAN
    nMaterials = SWAPEND16( *(word *) pPtr );
#else
    nMaterials = *( word* )pPtr;
#endif

	if(LoadMesh)
	{
		MilkshapeModel->m_numMaterials = nMaterials;
		MilkshapeModel->m_pMaterials = (Material*)s_malloc(sizeof(Material)*nMaterials);
	}
	pPtr += sizeof( word );
	for(i=0 ; i<nMaterials ; i++)
	{
		if(LoadMesh)
		{
			pMaterial = ( MS3DMaterial* )pPtr;

#if BYTE_ORDER == BIG_ENDIAN
                        for(loopvar = 0; loopvar < 4; loopvar++ )
                        {
                            MilkshapeModel->m_pMaterials[i].m_ambient[ loopvar ] = swapendf32( pMaterial->m_ambient[ loopvar ] );
                            MilkshapeModel->m_pMaterials[i].m_diffuse[ loopvar ] = swapendf32( pMaterial->m_diffuse[ loopvar ] );
                            MilkshapeModel->m_pMaterials[i].m_specular[ loopvar ] = swapendf32( pMaterial->m_specular[ loopvar ] );
                            MilkshapeModel->m_pMaterials[i].m_emissive[ loopvar ] = swapendf32( pMaterial->m_emissive[ loopvar ] );
                        }
                        MilkshapeModel->m_pMaterials[i].m_shininess = swapendf32( pMaterial->m_shininess );
#else  
			memcpy( MilkshapeModel->m_pMaterials[i].m_ambient, pMaterial->m_ambient, sizeof( float )*4 );
			memcpy( MilkshapeModel->m_pMaterials[i].m_diffuse, pMaterial->m_diffuse, sizeof( float )*4 );
			memcpy( MilkshapeModel->m_pMaterials[i].m_specular, pMaterial->m_specular, sizeof( float )*4 );
			memcpy( MilkshapeModel->m_pMaterials[i].m_emissive, pMaterial->m_emissive, sizeof( float )*4 );
			MilkshapeModel->m_pMaterials[i].m_shininess = pMaterial->m_shininess;
#endif
                        
			MilkshapeModel->m_pMaterials[i].m_pTextureFilename = (char*)s_malloc(sizeof(char)*(strlen( pMaterial->m_texture )+1));						strcpy( MilkshapeModel->m_pMaterials[i].m_pTextureFilename, pMaterial->m_texture );
		}
		pPtr += sizeof( MS3DMaterial );

		if(LoadMesh)
		{
			fs_GetFileNameFromPath(MilkshapeModel->m_pMaterials[i].m_pTextureFilename,TextureName);
			m_ConsPrint("%s\n",TextureName);
			MilkshapeModel->m_pMaterials[i].m_texture = im_Load(TextureName,-1, (int)picmip.value, false);
		}
	}

	if(LoadMesh)
	{
		s_free(pBuffer);
		return true;
	}
	
	maID = 0;
	AnimINDEX = MilkshapeModel->m_indexBoneAnim[maID];
        
        //printf("AnimINDEX: %d\n", AnimINDEX);

	if(AnimINDEX >= MAX_ANIMMODEL)
	{	
		m_ConsPrint("You are trying to load too much BoneAnims to the structure.\n");
		return false;
	}

	MilkshapeModel->BoneAnim[maID][AnimINDEX] = (Anim*)s_malloc(sizeof(Anim));
	memset(MilkshapeModel->BoneAnim[maID][AnimINDEX],0,sizeof(Anim));

	MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints = 0;
	MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints = NULL;
	MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pTimer = (Timer*)s_malloc(sizeof(Timer));
	memset(MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pTimer,0,sizeof(Timer));

	MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_looping = true;
        
#if BYTE_ORDER == BIG_ENDIAN
        animFPS = swapendf32( *( float* )pPtr );
#else
	animFPS = *( float* )pPtr;
#endif
        
    //    printf("animFPS: %f\n", animFPS);
        
	pPtr += sizeof( float );
	pPtr += sizeof( float );
        
#if BYTE_ORDER == BIG_ENDIAN
        totalFrames = SWAPEND32( *( int* )pPtr );
#else
	totalFrames = *( int* )pPtr;
#endif
        
      //  printf("totalFrames: %d\n", totalFrames);
         
	pPtr += sizeof( int );
	MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_totalTime = ((float)totalFrames*1000.0f)/animFPS;
#if BYTE_ORDER == BIG_ENDIAN
	MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints = SWAPEND16( *( word* )pPtr );
#else
        MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints = *( word* )pPtr;
#endif

     //   printf("numjoints: %d\n", MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints);
        
	pPtr += sizeof( word );
	MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints = (Joint*)s_malloc(sizeof(Joint)*MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints);
	memset(MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints,0,sizeof(Joint)*MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints);
	pTempPtr = pPtr;
	pNameList = (JointNameLstRec*)s_malloc(sizeof(JointNameLstRec)*MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints);
	for(i=0 ; i<MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints; i++)
	{
		pJoint1 = ( MS3DJoint* )pTempPtr;
                
           #if BYTE_ORDER == BIG_ENDIAN
                pJoint1->m_numRotationKeyframes = SWAPEND16( pJoint1->m_numRotationKeyframes );
                pJoint1->m_numTranslationKeyframes = SWAPEND16( pJoint1->m_numTranslationKeyframes );
                
          //      printf("numrotkeys1: %d\n", pJoint1->m_numRotationKeyframes);
          //      printf("numtrankeys1: %d\n", pJoint1->m_numTranslationKeyframes);
                
                for(j=0 ; j<3 ; j++)
                {
                    pJoint1->m_rotation[j] = swapendf32( pJoint1->m_rotation[j] );
                    pJoint1->m_translation[j] = swapendf32( pJoint1->m_translation[j] );
          //          printf("## %f %f\n", pJoint1->m_rotation[j], pJoint1->m_translation[j]);
                }
          #endif
                
		pTempPtr += sizeof( MS3DJoint );
		pTempPtr += sizeof( MS3DKeyframe )*( pJoint1->m_numRotationKeyframes+pJoint1->m_numTranslationKeyframes );

		pNameList[i].m_jointIndex = i;
		pNameList[i].m_pName = pJoint1->m_name;
                
           //     printf("m_pName1: %s\n", pNameList[i].m_pName);
	}

	for(i=0 ; i<MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints; i++)
	{
		pJoint2 = ( MS3DJoint* )pPtr;
		pPtr += sizeof( MS3DJoint );
                
		if ( strlen( pJoint2->m_parentName ) > 0 )
		{
			for(j=0 ; j<MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_numJoints; j++)
			{
				if ( stricmp( pNameList[j].m_pName, pJoint2->m_parentName ) == 0 )
				{
					parentIndex = pNameList[j].m_jointIndex;
					break;
				}
			}
			if(parentIndex == -1)
			{
				m_ConsPrint("msk_LoadModel : Unable to find parent bone in MS3D file");
				return false;
			}
		}

		memcpy( MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints[i].m_localRotation, pJoint2->m_rotation, sizeof(float)*3);
		memcpy( MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints[i].m_localTranslation, pJoint2->m_translation, sizeof(float)*3);
		strncpy(MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints[i].m_name,
			pJoint2->m_name, 31);
		MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints[i].m_parent = parentIndex;
		MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints[i].m_numRotationKeyframes = pJoint2->m_numRotationKeyframes;
		MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints[i].m_pRotationKeyframes = (Kframe*)s_malloc(sizeof(Kframe)*pJoint2->m_numRotationKeyframes);
		MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints[i].m_numTranslationKeyframes = pJoint2->m_numTranslationKeyframes;
		MilkshapeModel->BoneAnim[maID][AnimINDEX]->m_pJoints[i].m_pTranslationKeyframes = (Kframe*)s_malloc(sizeof(Kframe)*pJoint2->m_numTranslationKeyframes);


		for(j=0 ; j<pJoint2->m_numRotationKeyframes; j++)
		{
			pKeyframe1 = (MS3DKeyframe*)pPtr;
			pPtr += sizeof(MS3DKeyframe);
                        
                        #if BYTE_ORDER == BIG_ENDIAN
                        pKeyframe1->m_time = swapendf32( pKeyframe1->m_time );
                        
                    //    printf("keyfram1: %f\n", pKeyframe1->m_time);
                        
                        for(k=0 ; k<3 ; k++)
                        {
                            pKeyframe1->m_parameter[k] = swapendf32( pKeyframe1->m_parameter[k] );
                    //        printf("mpara1 %f\n", pKeyframe1->m_parameter[k]);
                        }
                        #endif

			msk_setJointKeyframe(MilkshapeModel,i,j,AnimINDEX,pKeyframe1->m_time*1000.0f,pKeyframe1->m_parameter, true );
		}

		for(j=0 ; j<pJoint2->m_numTranslationKeyframes; j++)
		{
			pKeyframe2 = (MS3DKeyframe*)pPtr;
			pPtr += sizeof(MS3DKeyframe);
                        
                        #if BYTE_ORDER == BIG_ENDIAN
                        pKeyframe2->m_time = swapendf32( pKeyframe2->m_time );
                        
                   //     printf("keyfram2: %f\n", pKeyframe2->m_time);
                         
                        for(k=0 ; k<3 ; k++)
                        {
                            pKeyframe2->m_parameter[k] = swapendf32( pKeyframe2->m_parameter[k] );
                   //         printf("mpara2 %f\n", pKeyframe2->m_parameter[k]);
                        }
                        #endif
                        
			msk_setJointKeyframe(MilkshapeModel,i,j,AnimINDEX,pKeyframe2->m_time*1000.0f,pKeyframe2->m_parameter, false );
		}

	}

	s_free(pNameList);
	msk_setupJoints(MilkshapeModel,AnimINDEX);
	MilkshapeModel->m_indexBoneAnim[maID]++;

	s_free(pBuffer);
	return true;
}

void msk_setJointKeyframe(Model *model, int jointIndex, int keyframeIndex, int animIndex, float time, float *parameter, hBool isRotation)
{
	Kframe *keyframe;

	if(isRotation)
		keyframe = &(model->BoneAnim[0][animIndex]->m_pJoints[jointIndex].m_pRotationKeyframes[keyframeIndex]);
	else
		keyframe = &(model->BoneAnim[0][animIndex]->m_pJoints[jointIndex].m_pTranslationKeyframes[keyframeIndex]);

	keyframe->m_jointIndex = jointIndex;
	keyframe->m_time = time;
	memcpy(keyframe->m_parameter,parameter,sizeof(float)*3);
}

// Inverse d'une matrice rigide : la transposee de la rotation, et la
// translation ramenee dedans. Pas de cas general a traiter, ces matrices
// ne portent jamais d'echelle.
static void msk_InverseRigide(Matrix *out, const Matrix *m)
{
	int	l, c;
	float	t[3];

	m_Matrix_Identity(out->m_matrix);

	for(c = 0; c < 3; c++)
		for(l = 0; l < 3; l++)
			out->m_matrix[c * 4 + l] = m->m_matrix[l * 4 + c];

	t[0] = m->m_matrix[12];
	t[1] = m->m_matrix[13];
	t[2] = m->m_matrix[14];

	for(l = 0; l < 3; l++)
		out->m_matrix[12 + l] = -(out->m_matrix[l] * t[0]
					+ out->m_matrix[4 + l] * t[1]
					+ out->m_matrix[8 + l] * t[2]);
}


void msk_setupJoints(Model *model, int animIndex)
{
	int		i;
	Vertex	*vertex;
	Matrix	matrix;
	Joint	*joint;

	for(i=0 ; i<model->BoneAnim[0][animIndex]->m_numJoints ; i++)
	{
		joint = &(model->BoneAnim[0][animIndex]->m_pJoints[i]);
		
		m_Matrix_setRotationRadians(&joint->m_relative, joint->m_localRotation);
		m_Matrix_setTranslation(&joint->m_relative, joint->m_localTranslation);
		
		if(joint->m_parent != -1)
		{
			m_Matrix_set(&joint->m_absolute, model->BoneAnim[0][animIndex]->m_pJoints[joint->m_parent].m_absolute.m_matrix );
			m_Matrix_postMultiply(&joint->m_absolute, joint->m_relative);
		}
		else
			m_Matrix_set(&joint->m_absolute, joint->m_relative.m_matrix);
	}

	// Les sommets ne sont plus ramenes en espace d'os : ils restent en
	// espace modele, et c'est l'INVERSE de la pose de repos qu'on garde.
	//
	// C'est la meme chose ecrite autrement — final x (absolu^-1 x v) vaut
	// (final x absolu^-1) x v — mais cette forme la sait melanger
	// plusieurs os, ce que l'autre ne pouvait pas.
	for(i=0 ; i<model->BoneAnim[0][animIndex]->m_numJoints ; i++)
	{
		joint = &(model->BoneAnim[0][animIndex]->m_pJoints[i]);
		msk_InverseRigide(&joint->m_absolute_inv, &joint->m_absolute);

		// La matrice de peau n'est calculee qu'en fin d'animation.
		// Tant qu'aucune n'a tourne elle valait zero, et le modele
		// s'ecrasait sur l'origine — plus aucun monstre a l'ecran.
		// L'identite est la bonne valeur de depart : elle laisse le
		// maillage dans sa pose de repos.
		m_Matrix_Identity(joint->m_skin.m_matrix);
	}

	(void)vertex;
	(void)matrix;
}

void msk_GetModelBound(Model *model, int ID)
{
	int			i;
	int			j;
	int			k;
	int			triangleIndex;
	Triangle	pTri;
	pFace		Face;
	pFace		TempList = NULL;
	int			maID;
	Matrix		final;
	Vector		newVertex;

	maID = 0;

	for(i=0 ; i<model->BoneAnim[maID][0]->m_numJoints ; i++)
	{
		model->BoneAnim[maID][0]->m_pJoints[i].m_currentRotationKeyframe = 0;
		model->BoneAnim[maID][0]->m_pJoints[i].m_currentTranslationKeyframe = 0;
		m_Matrix_set(&model->BoneAnim[maID][0]->m_pJoints[i].m_final,model->BoneAnim[maID][0]->m_pJoints[i].m_absolute.m_matrix);
	}
	Win32Timer_reset(model->BoneAnim[maID][0]->m_pTimer);

	for(i=0 ; i<model->m_numMeshes ; i++)
	{
		for(j=0 ; j<model->m_pMeshes[i].m_numTriangles; j++)
		{
			triangleIndex = model->m_pMeshes[i].m_pTriangleIndices[j];
			pTri = model->m_pTriangles[triangleIndex];

			Face = (Face_t*)s_malloc(sizeof(Face_t));
			memset(Face,0,sizeof(Face_t));
			Face->NumberOfVertices = 3;

			for(k=0 ; k<3 ; k++)
			{
				triangleIndex = pTri.m_vertexIndices[k];

				// Les bornes gardent volontairement le calcul d'avant,
				// os unique et m_final : elles servent a la collision, et
				// les changer ici modifierait le jeu sans qu'on l'ait
				// demande.
				final = model->BoneAnim[maID][0]->m_pJoints[(int)model->m_pVertices[triangleIndex].m_boneID].m_final;

				newVertex.m_vector[0] = model->m_pVertices[triangleIndex].m_location[0];
				newVertex.m_vector[1] = model->m_pVertices[triangleIndex].m_location[1];
				newVertex.m_vector[2] = model->m_pVertices[triangleIndex].m_location[2];
				newVertex.m_vector[3] = 0;
				m_Vector_transform( &newVertex, final);

				Face->Vertice[k].X = (float)( newVertex.m_vector[0] );
				Face->Vertice[k].Y = (float)( newVertex.m_vector[1] );
				Face->Vertice[k].Z = (float)( newVertex.m_vector[2] );
			}
			Face->Next = TempList;
			TempList = Face;
		}
	}

	gEntitiesLoadedList[ID].Boundaries = liste_Delete(gEntitiesLoadedList[ID].Boundaries);
	o_CenterAndGetBound(ID,TempList);
	gEntitiesLoadedList[ID].FaceList = NULL;
	TempList = liste_Delete(TempList);
}

int msk_cloneAnimModelData(Model *Model)
{
	int maID1, maID2;
	int	i, j, k;

	maID1 = 0;
	maID2 = 0;

	while(Model->BoneAnim[maID2][0])
	{
		maID2++;
		if(maID2 >= MAX_CLONEMODEL)
			return 0;
	}

	Model->m_numBoneAnim++;
	Model->m_indexBoneAnim[maID2] = Model->m_indexBoneAnim[maID1]; // 0

	for(k=0 ; k<MAX_ANIMMODEL ; k++)
	if(Model->BoneAnim[maID1][k])
	{
		Model->BoneAnim[maID2][k] = (Anim*)s_malloc(sizeof(Anim));
		memset(Model->BoneAnim[maID2][k],0,sizeof(Anim));
		Model->BoneAnim[maID2][k]->m_totalTime = Model->BoneAnim[maID1][k]->m_totalTime;
		Model->BoneAnim[maID2][k]->m_numJoints = Model->BoneAnim[maID1][k]->m_numJoints;
		Model->BoneAnim[maID2][k]->m_looping = true;

		Model->BoneAnim[maID2][k]->m_pTimer = (Timer*)s_malloc(sizeof(Timer));
		memcpy(Model->BoneAnim[maID2][k]->m_pTimer,Model->BoneAnim[maID1][k]->m_pTimer,sizeof(Timer));

		Model->BoneAnim[maID2][k]->m_pJoints = (Joint*)s_malloc(sizeof(Joint)*Model->BoneAnim[maID1][k]->m_numJoints);
		memset(Model->BoneAnim[maID2][k]->m_pJoints,0,sizeof(Joint)*Model->BoneAnim[maID1][k]->m_numJoints);

		for(i=0 ; i<Model->BoneAnim[maID1][k]->m_numJoints ; i++)
		{
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_parent = Model->BoneAnim[maID1][k]->m_pJoints[i].m_parent;
			strncpy(Model->BoneAnim[maID2][k]->m_pJoints[i].m_name,
				Model->BoneAnim[maID1][k]->m_pJoints[i].m_name, 31);
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_currentTranslationKeyframe = Model->BoneAnim[maID1][k]->m_pJoints[i].m_currentTranslationKeyframe;
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_currentRotationKeyframe = Model->BoneAnim[maID1][k]->m_pJoints[i].m_currentRotationKeyframe;
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_numRotationKeyframes = Model->BoneAnim[maID1][k]->m_pJoints[i].m_numRotationKeyframes;
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_numTranslationKeyframes = Model->BoneAnim[maID1][k]->m_pJoints[i].m_numTranslationKeyframes;
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_localRotation[0] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_localRotation[0];
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_localRotation[1] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_localRotation[1];
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_localRotation[2] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_localRotation[2];
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_localTranslation[0] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_localTranslation[0];
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_localTranslation[1] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_localTranslation[1];
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_localTranslation[2] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_localTranslation[2];
		
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_pTranslationKeyframes = Model->BoneAnim[maID1][k]->m_pJoints[i].m_pTranslationKeyframes;
			Model->BoneAnim[maID2][k]->m_pJoints[i].m_pRotationKeyframes = Model->BoneAnim[maID1][k]->m_pJoints[i].m_pRotationKeyframes;

			for(j=0 ; j<16 ; j++)
			{
				Model->BoneAnim[maID2][k]->m_pJoints[i].m_absolute.m_matrix[j] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_absolute.m_matrix[j];
				Model->BoneAnim[maID2][k]->m_pJoints[i].m_relative.m_matrix[j] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_relative.m_matrix[j];
				Model->BoneAnim[maID2][k]->m_pJoints[i].m_final.m_matrix[j] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_final.m_matrix[j];
				// Sans cette ligne, l'inverse de la pose de repos restait a
				// zero sur les clones — et comme chaque monstre du jeu est un
				// clone, tous se seraient effondres sur l'origine. Le
				// visualiseur, lui, montre l'exemplaire 0 : il n'aurait rien
				// laisse voir.
				Model->BoneAnim[maID2][k]->m_pJoints[i].m_absolute_inv.m_matrix[j] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_absolute_inv.m_matrix[j];
				Model->BoneAnim[maID2][k]->m_pJoints[i].m_skin.m_matrix[j] = Model->BoneAnim[maID1][k]->m_pJoints[i].m_skin.m_matrix[j];
			}
		}
	}
	return maID2;
}

void msk_uncloneAnimModelData(Model *Model, int maID)
{
	int		i;
	int		k;

	k=0;
	for(k=0 ; k<MAX_ANIMMODEL ; k++)
	if(Model->BoneAnim[maID][k])
	{
		for(i=0 ; i<Model->BoneAnim[maID][k]->m_numJoints ; i++)
		{
			Model->BoneAnim[maID][k]->m_pJoints[i].m_pRotationKeyframes = NULL;
			Model->BoneAnim[maID][k]->m_pJoints[i].m_pTranslationKeyframes = NULL;
		}

		s_free(Model->BoneAnim[maID][k]->m_pJoints);
		Model->BoneAnim[maID][k]->m_pJoints = NULL;
		
		s_free(Model->BoneAnim[maID][k]->m_pTimer);
		Model->BoneAnim[maID][k]->m_pTimer = NULL;

		s_free(Model->BoneAnim[maID][k]);
		Model->BoneAnim[maID][k] = NULL;
	}
	Model->m_indexBoneAnim[maID] = 0;
	Model->m_numBoneAnim--;
}

void msk_unloadModelData(Model *MilkshapeModel)
{
	int		i;
	int		k;

	s_free(MilkshapeModel->m_pVertices);
	s_free(MilkshapeModel->m_pTriangles);

	for(k=0 ; k<MAX_ANIMMODEL ; k++)
	if(MilkshapeModel->BoneAnim[0][k])
	{
		for(i=0 ; i<MilkshapeModel->BoneAnim[0][k]->m_numJoints; i++)
		{
			s_free(MilkshapeModel->BoneAnim[0][k]->m_pJoints[i].m_pRotationKeyframes);
			MilkshapeModel->BoneAnim[0][k]->m_pJoints[i].m_pRotationKeyframes = NULL;

			s_free(MilkshapeModel->BoneAnim[0][k]->m_pJoints[i].m_pTranslationKeyframes);
			MilkshapeModel->BoneAnim[0][k]->m_pJoints[i].m_pTranslationKeyframes = NULL;
		}

		s_free(MilkshapeModel->BoneAnim[0][k]->m_pTimer);
		MilkshapeModel->BoneAnim[0][k]->m_pTimer = NULL;

		s_free(MilkshapeModel->BoneAnim[0][k]->m_pJoints);
		MilkshapeModel->BoneAnim[0][k]->m_pJoints = NULL;

		s_free(MilkshapeModel->BoneAnim[0][k]);
		MilkshapeModel->BoneAnim[0][k] = NULL;
	}

	for(i=0 ; i<MAX_CLONEMODEL ; i++)
	if(MilkshapeModel->BoneAnim[i][0])
		msk_uncloneAnimModelData(MilkshapeModel,i);

	for(i=0 ; i<MilkshapeModel->m_numMeshes ; i++)
	{
		s_free(MilkshapeModel->m_pMeshes[i].m_pTriangleIndices);
		MilkshapeModel->m_pMeshes[i].m_pTriangleIndices = NULL;
	}
	s_free(MilkshapeModel->m_pMeshes);
	MilkshapeModel->m_pMeshes = NULL;

	for(i=0 ; i<MilkshapeModel->m_numMaterials ; i++)
	{
		s_free(MilkshapeModel->m_pMaterials[i].m_pTextureFilename);
		MilkshapeModel->m_pMaterials[i].m_pTextureFilename = NULL;
	}
	s_free(MilkshapeModel->m_pMaterials);
	MilkshapeModel->m_pMaterials = NULL;
}


//========= ANIMATIONS ============//

void msk_ChangeAnim(pEntity MonsterEnt, Model *model, int newAnim)
{
	int		maID;

	maID = MonsterEnt->parent_id;

	// Une animation absente ne doit pas abattre le jeu.
	//
	// La galerie compare trois versions d'une creature — MilkShape,
	// Blender, affinee — et le fantome, ne dans Blender, n'a pas
	// d'ancetre MilkShape : sa colonne « origine » pointe un modele
	// jamais charge, dont les BoneAnim sont nuls. On lisait alors
	// m_looping a l'adresse 0x1c.
	if(!model || !MonsterEnt)
		return;
	if(maID < 0 || newAnim < 0)
		return;
	if(model->BoneAnim[maID][newAnim] == NULL)
		return;

	if(model->m_indexBoneAnim[maID] != newAnim)
	{
		model->m_indexBoneAnim[maID] = newAnim;
		if(newAnim == MSK_DIE)
			model->BoneAnim[maID][newAnim]->m_looping = false;
		else
			model->BoneAnim[maID][newAnim]->m_looping = true;
		Model_restart(MonsterEnt,model);
	}
}

double Win32Timer_getTime(Timer *m_pTimer)
{
	double timeElapsed;

	timeElapsed = disp_GetClock() - m_pTimer->m_mmTimerStart;
	return timeElapsed;
}

void Win32Timer_reset(Timer *m_pTimer)
{
	m_pTimer->m_mmTimerStart = disp_GetClock();
}

void Model_restart(pEntity MonsterEnt, Model *model)
{
	int i;
	int maID;
	int	animINDEX;

	if(!MonsterEnt)
		return;

	maID = MonsterEnt->parent_id;
	animINDEX = model->m_indexBoneAnim[maID];

	for(i=0 ; i<model->BoneAnim[maID][animINDEX]->m_numJoints ; i++)
	{
		model->BoneAnim[maID][animINDEX]->m_pJoints[i].m_currentRotationKeyframe = 0;
		model->BoneAnim[maID][animINDEX]->m_pJoints[i].m_currentTranslationKeyframe = 0;
		m_Matrix_set(&model->BoneAnim[maID][animINDEX]->m_pJoints[i].m_final,model->BoneAnim[maID][animINDEX]->m_pJoints[i].m_absolute.m_matrix);
	}
	Win32Timer_reset(model->BoneAnim[maID][animINDEX]->m_pTimer);
}

void Model_advanceAnimation(pEntity MonsterEnt, Model *model)
{
	double	time;
	int	i;
	float	transVec[3];
	Matrix	transform; //={0};
	int	frame;
	Joint	*pJoint;
	float	timeDelta;
	float	interpValue;
        float	rotVec[3]={0,0,0};	//
	Kframe	curFrame;
	Kframe	prevFrame;
	Matrix	relativeFinal;
//	Quaternion qPrev;
//	Quaternion qCur;
//	Quaternion qFinal;
	int		maID;
	int		animINDEX;

	if(!MonsterEnt)
		return;

	maID = MonsterEnt->parent_id;
	animINDEX = model->m_indexBoneAnim[maID];

	time = Win32Timer_getTime(model->BoneAnim[maID][animINDEX]->m_pTimer);
	if(time > model->BoneAnim[maID][animINDEX]->m_totalTime * animspeed.value)
	{
		if(model->BoneAnim[maID][animINDEX]->m_looping)
		{
			Model_restart(MonsterEnt,model);
			time = 0;
		}
		else
			time = model->BoneAnim[maID][animINDEX]->m_totalTime * animspeed.value;
	}

	for(i=0 ; i<model->BoneAnim[maID][animINDEX]->m_numJoints; i++)
	{
		pJoint = &(model->BoneAnim[maID][animINDEX]->m_pJoints[i]);

		if(pJoint->m_numRotationKeyframes == 0 && pJoint->m_numTranslationKeyframes == 0)
		{
			m_Matrix_set(&pJoint->m_final,pJoint->m_absolute.m_matrix);
			continue;
		}

		frame = pJoint->m_currentTranslationKeyframe;
		while(	frame<pJoint->m_numTranslationKeyframes &&
				pJoint->m_pTranslationKeyframes[frame].m_time * animspeed.value < time )
		{
			frame++;
		}
		pJoint->m_currentTranslationKeyframe = frame;

		if(frame==0 )
			memcpy( transVec, pJoint->m_pTranslationKeyframes[0].m_parameter, sizeof ( float )*3 );
		else if ( frame == pJoint->m_numTranslationKeyframes )
			memcpy( transVec, pJoint->m_pTranslationKeyframes[frame-1].m_parameter, sizeof ( float )*3 );
		else
		{
			curFrame = pJoint->m_pTranslationKeyframes[frame];
			prevFrame = pJoint->m_pTranslationKeyframes[frame-1];

			timeDelta = (curFrame.m_time * animspeed.value)-(prevFrame.m_time * animspeed.value);
			interpValue = ( float )(( time-(prevFrame.m_time * animspeed.value) )/timeDelta );

			transVec[0] = prevFrame.m_parameter[0]+( curFrame.m_parameter[0]-prevFrame.m_parameter[0] )*interpValue;
			transVec[1] = prevFrame.m_parameter[1]+( curFrame.m_parameter[1]-prevFrame.m_parameter[1] )*interpValue;
			transVec[2] = prevFrame.m_parameter[2]+( curFrame.m_parameter[2]-prevFrame.m_parameter[2] )*interpValue; 
		}

		frame = pJoint->m_currentRotationKeyframe;
		while(	frame < pJoint->m_numRotationKeyframes &&
				pJoint->m_pRotationKeyframes[frame].m_time * animspeed.value < time )
		{
			frame++;
		}
		pJoint->m_currentRotationKeyframe = frame;

		if(frame==0)
			m_Matrix_setRotationRadians(&transform,pJoint->m_pRotationKeyframes[0].m_parameter);
		else if (frame == pJoint->m_numRotationKeyframes)
			m_Matrix_setRotationRadians(&transform,pJoint->m_pRotationKeyframes[frame-1].m_parameter);
		else
		{
			curFrame = pJoint->m_pRotationKeyframes[frame];
			prevFrame = pJoint->m_pRotationKeyframes[frame-1];

			timeDelta = (curFrame.m_time * animspeed.value) - (prevFrame.m_time * animspeed.value);
			interpValue = ( float )(( time-(prevFrame.m_time * animspeed.value) )/timeDelta );

#if 0
			m_Quaternion_fromAngles(&qPrev,prevFrame.m_parameter);
			m_Quaternion_fromAngles(&qCur,curFrame.m_parameter);
			m_Quaternion_slerp(&qFinal,qPrev,qCur,interpValue);
			m_Matrix_setRotationQuaternion(&transform,qFinal);
#else
			rotVec[0] = prevFrame.m_parameter[0]+( curFrame.m_parameter[0]-prevFrame.m_parameter[0] )*interpValue;
			rotVec[1] = prevFrame.m_parameter[1]+( curFrame.m_parameter[1]-prevFrame.m_parameter[1] )*interpValue;
			rotVec[2] = prevFrame.m_parameter[2]+( curFrame.m_parameter[2]-prevFrame.m_parameter[2] )*interpValue;
			m_Matrix_setRotationRadians(&transform,rotVec);
#endif
		}

		m_Matrix_setTranslation(&transform,transVec);
		relativeFinal = pJoint->m_relative;
		m_Matrix_postMultiply(&relativeFinal,transform);

		if ( pJoint->m_parent == -1 )
			m_Matrix_set(&pJoint->m_final,relativeFinal.m_matrix);
		else
		{
			m_Matrix_set(&pJoint->m_final,model->BoneAnim[maID][animINDEX]->m_pJoints[pJoint->m_parent].m_final.m_matrix);
			m_Matrix_postMultiply(&pJoint->m_final,relativeFinal);
		}
	}

	// Matrice de peau : ce qui emmene un sommet de la pose de repos a la
	// pose courante. L'inverse vient de l'animation ZERO, qui porte la
	// pose de reference du maillage — pas de l'animation en cours.
	for(i=0 ; i<model->BoneAnim[maID][animINDEX]->m_numJoints; i++)
	{
		pJoint = &(model->BoneAnim[maID][animINDEX]->m_pJoints[i]);

		m_Matrix_set(&pJoint->m_skin, pJoint->m_final.m_matrix);
		m_Matrix_postMultiply(&pJoint->m_skin,
			model->BoneAnim[maID][0]->m_pJoints[i].m_absolute_inv);
	}
}


// Applique le melange des os a un sommet. Un seul os a poids 1 redonne
// trait pour trait l'ancien calcul.
void msk_PeauSommet(Model *model, int maID, int animINDEX, int index,
	double *out)
{
	Vertex	*v = &model->m_pVertices[index];
	Joint	*joints = model->BoneAnim[maID][animINDEX]->m_pJoints;
	int	nb = model->BoneAnim[maID][animINDEX]->m_numJoints;
	Vector	tmp;
	int	w;

	out[0] = out[1] = out[2] = 0.0;

	for(w = 0; w < MSK_MAX_POIDS; w++)
	{
		if(v->m_bones[w] < 0 || v->m_bones[w] >= nb)
			continue;
		if(v->m_weights[w] == 0.0f)
			continue;

		tmp.m_vector[0] = v->m_location[0];
		tmp.m_vector[1] = v->m_location[1];
		tmp.m_vector[2] = v->m_location[2];
		tmp.m_vector[3] = 0;

		m_Vector_transform(&tmp, joints[v->m_bones[w]].m_skin);

		out[0] += tmp.m_vector[0] * v->m_weights[w];
		out[1] += tmp.m_vector[1] * v->m_weights[w];
		out[2] += tmp.m_vector[2] * v->m_weights[w];
	}
}

// Rendu spectral : le fantome ne se dessine pas comme une creature.
//
// Les modeles passent par gl_RenderPoly, c'est a dire le chemin fixed
// function : un programme GLSL demanderait de rerouter toute la
// soumission des sommets. On obtient le spectre par les etats de rendu,
// ce que ce chemin sait faire — melange additif, ecriture de profondeur
// coupee, et une teinte vert fluo qui respire.
//
// L'additif donne l'essentiel : la matiere ne cache pas ce qu'il y a
// derriere, elle s'y AJOUTE. Les plis du drap se surimposent la ou il
// est vu de biais, et c'est cette accumulation qui fait l'ectoplasme.
hBool	msk_spectre = false;

// Embrasement de l'attaque, entre 0 et 1.
//
// Pilote par l'ETAT d'animation plutot que par un minuteur a part : un
// minuteur independant finit toujours par deriver de ce qu'on voit.
// L'embrasement monte d'un coup et retombe en une demi seconde, ce qui
// laisse une remanence apres le geste.
float	msk_spectre_attaque = 0.0f;

// Effacement du spectre, entre 0 (visible) et 1 (seuls les yeux).
float	msk_spectre_voile = 0.0f;

// Effacement IMPOSE, ou -1 pour laisser le cycle decider.
//
// La galerie n'a pas de jour ni de nuit : le calcul automatique y voyait
// un plein jour permanent et rendait le fantome invisible, ce qui est
// exactement ce qu'on ne veut pas d'un visualiseur.
float	msk_spectre_voile_force = -1.0f;

static void msk_SpectreEtat(hBool actif)
{
	if(actif)
	{
		float	t = (float)disp_GetClock() * 0.001f;
		float	p = 0.72f + 0.28f * (float)sin(t * 2.1f)
				* (0.6f + 0.4f * (float)sin(t * 0.7f));

		glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT
			| GL_CURRENT_BIT | GL_LIGHTING_BIT);

		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		glDisable(GL_LIGHTING);
		glDisable(GL_TEXTURE_2D);
		glDepthMask(GL_FALSE);
		glDisable(GL_CULL_FACE);

		// Le shader fait la couleur ; cette teinte ne sert que s'il
		// n'a pas pu etre bati.
		glColor4f(0.14f * p, 0.60f * p, 0.26f * p, 0.30f);

		blk_SpectreBind(true);
	}
	else
	{
		blk_SpectreBind(false);
		glDepthMask(GL_TRUE);
		glPopAttrib();
	}
}


void msk_draw(Model *model, pEntity Ent, float timing, float R, float G, float B)
{
	int			i, j, k;
	int			materialIndex;
	int			triangleIndex;
	Triangle	pTri;
	Matrix		final;
	Vector		newVertex;
	int			index;
	int			textID;
//	vect_t		Test;
//	vect_t		TempVect[3];
	int			animINDEX;
	float		scaling;
	int			maID;
	Render_t	rend;

	if(gIsServer && net_dedicated.value)
		return;

	maID = Ent->parent_id;
	animINDEX = model->m_indexBoneAnim[maID];

	if(msk_spectre)
	{
		if(animINDEX == MSK_ATTACK)
			msk_spectre_attaque = 1.0f;
		else if(msk_spectre_attaque > 0.0f)
		{
			msk_spectre_attaque -= gFrameTime_msec * 0.002f;
			if(msk_spectre_attaque < 0.0f)
				msk_spectre_attaque = 0.0f;
		}

		// La phase d'effacement, recalculee a l'identique de
		// monster.cpp — meme horloge, meme graine, donc meme resultat.
		{
			float	t = (float)disp_GetClock() * 0.001f;
			float	graine = (float)maID * 2.399f;
			float	c = (float)sin((double)(t * 0.55f + graine * 2.7f));

			if(msk_spectre_voile_force >= 0.0f)
			{
				msk_spectre_voile = msk_spectre_voile_force;
				msk_SpectreEtat(true);
				R = G = B = 1.0f;
				goto spectre_pret;
			}

			msk_spectre_voile = (c - 0.52f) / 0.30f;

			if(msk_spectre_voile < 0.0f)
				msk_spectre_voile = 0.0f;
			if(msk_spectre_voile > 1.0f)
				msk_spectre_voile = 1.0f;

			// De jour il reste efface en permanence : seuls ses
			// yeux flottent au dessus du pre. Le cycle d'apparition
			// ne reprend qu'a la nuit.
			// Seulement sur la map centrale : ailleurs, le cycle
			// n'existe pas et le spectre doit vivre normalement.
			if(manoir.value != 0.0f && MapDataFormat == MAP_POLYGONS)
			{
				float	j = 1.0f - blk_nuit / 0.42f;

				if(j > 0.0f && j > msk_spectre_voile)
					msk_spectre_voile = (j > 1.0f) ? 1.0f : j;
			}
		}

		msk_SpectreEtat(true);
		R = G = B = 1.0f;

spectre_pret:
		;
	}


	rend.is_texture = true;
	rend.nvert = 3;
	rend.begin_mode = RENDER_TRIANGLE;
	rend.is_depthtest = true;
	rend.is_depthmask = true;
	rend.is_draw2D = false;


	if(timing < 1000.0f)
	{
		scaling = timing / 1000.0f;
		rend.is_blend = true;
		rend.blend_src_mode = GL_SRC_ALPHA;
		rend.blend_dst_mode = GL_ONE_MINUS_SRC_ALPHA;
		rend.is_color = true;
		rend.color.R = R;
		rend.color.G = G;
		rend.color.B = B;
		rend.color.A = scaling;
	}
	else
	{
	//	rend.is_color = false;
		rend.is_color = true;
		rend.color.R = R;
		rend.color.G = G;
		rend.color.B = B;
		rend.is_blend = false;
		scaling = 1.0f;
	}

	if(IsColorScreen)
	{
		rend.is_color = true;
		rend.color.R = R * WorldColorR;
		rend.color.G = G * WorldColorG;
		rend.color.B = B * WorldColorB;
	}

	// Le spectre impose SON melange, et il faut le faire ICI.
	//
	// gl_RenderPoly reapplique le contenu de « rend » a chaque
	// polygone, et le bloc ci dessus le remet a is_blend = false des que
	// timing vaut 1000. Mon additif, pose plus haut comme en etat GL,
	// etait donc ecrase deux fois : la creature se dessinait OPAQUE, et
	// le fantome apparaissait NOIR des que le shader assombrissait sa
	// couleur — a l'effacement, precisement quand il devait disparaitre.
	if(msk_spectre)
	{
		rend.is_blend = true;
		rend.blend_src_mode = GL_SRC_ALPHA;
		rend.blend_dst_mode = GL_ONE;
		rend.is_depthmask = false;
		rend.is_texture = false;
		rend.is_color = false;
	}

	for(i=0 ; i<model->m_numMeshes ; i++)
	{
		materialIndex = model->m_pMeshes[i].m_materialIndex;
		if(materialIndex < 0)
			continue;		
		textID = model->m_pMaterials[materialIndex].m_texture;
		if(textID < 0)
			continue;
		rend.texture_id = textID;
		
		for(j=0 ; j<model->m_pMeshes[i].m_numTriangles; j++)
		{
			triangleIndex = model->m_pMeshes[i].m_pTriangleIndices[j];
			pTri = model->m_pTriangles[triangleIndex];

			for(k=0 ; k<3 ; k++)
			{
				index = pTri.m_vertexIndices[k];
				if( model->m_pVertices[index].m_boneID == -1 )
				{
					rend.xyz[k][0] = model->m_pVertices[index].m_location[0];
					rend.xyz[k][1] = model->m_pVertices[index].m_location[1];
					rend.xyz[k][2] = model->m_pVertices[index].m_location[2];
					rend.uv[k][0] = pTri.m_s[k];
					rend.uv[k][1] = pTri.m_t[k];
				}
				else
				{
					msk_PeauSommet(model, maID, animINDEX, index,
						newVertex.m_vector);

					rend.xyz[k][0] = (float)( newVertex.m_vector[0]);
					rend.xyz[k][1] = (float)( newVertex.m_vector[1]);
					rend.xyz[k][2] = (float)( newVertex.m_vector[2]);
					rend.uv[k][0] = pTri.m_s[k];
					rend.uv[k][1] = pTri.m_t[k];
				}
			}
			gl_RenderPoly(rend);
		}
	}

	if(msk_spectre)
		msk_SpectreEtat(false);
}




