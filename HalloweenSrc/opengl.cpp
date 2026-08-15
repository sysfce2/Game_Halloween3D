
#include "alloween.h"
#include "net_udp.h"

#ifdef H_WIN
#include "misc/Glext.h"
#endif

#ifdef H_LINUX
extern SDL_Window *sdlWindow;
#endif

#include "display.h"




float	WorldColorR;
float	WorldColorG;
float	WorldColorB;

float	gLavaOff_sin;
float	gLavaOff_cos;

hBool	gIsFog = false;
float	gIsEclair;

const char *gl_vendor;
const char *gl_renderer;
const char *gl_version;
const char *gl_extensions;


#define __ARB_ENABLE true		// Used To Disable ARB Extensions Entirely

/*
PFNGLMULTITEXCOORD1FARBPROC		glMultiTexCoord1fARB	= NULL;
PFNGLMULTITEXCOORD2FARBPROC		glMultiTexCoord2fARB	= NULL;
PFNGLMULTITEXCOORD3FARBPROC		glMultiTexCoord3fARB	= NULL;
PFNGLMULTITEXCOORD4FARBPROC		glMultiTexCoord4fARB	= NULL;
PFNGLACTIVETEXTUREARBPROC		glActiveTextureARB		= NULL;
PFNGLCLIENTACTIVETEXTUREARBPROC	glClientActiveTextureARB= NULL;	

*/
hBool	gMultiTexturing = false;



hBool gl_isInString(char *string, const char *search)
{
	int		pos=0;
	int		maxpos=strlen(search)-1;
	int		len=strlen(string);	
	char	*other;
	int		i;

	for(i=0; i<len; i++) {
		if ((i==0) || ((i>1) && string[i-1]=='\n')) {				// New Extension Begins Here!
			other=&string[i];			
			pos=0;													// Begin New Search
			while (string[i]!='\n') {								// Search Whole Extension-String
				if (string[i]==search[pos]) pos++;					// Next Position
				if ((pos>maxpos) && string[i+1]=='\n') return true; // We Have A Winner!
				i++;
			}			
		}
	}	
	return false;													// Sorry, Not Found!
}

hBool gl_initMultitexture()
{
	return true;

	/*
	char	*extensions;
	int		len;
	int		i;

	int		maxTexelUnits = 1;										// Number Of Texel-Pipelines. This Is At Least 1.

	return true;	// HACK


	m_ConsPrint("gl_initMultitexture\n");

	extensions = strdup((char *) glGetString(GL_EXTENSIONS));			// Fetch Extension String
	len = strlen(extensions);
	for (i=0 ; i<len ; i++)										// Separate It By Newline Instead Of Blank
		if (extensions[i]==' ')
			extensions[i]='\n';

	if (gl_isInString(extensions,"GL_ARB_multitexture")				// Is Multitexturing Supported?
		&& __ARB_ENABLE												// Override-Flag
		&& gl_isInString(extensions,"GL_EXT_texture_env_combine"))		// Is texture_env_combining Supported?
	{	
		glGetIntegerv(GL_MAX_TEXTURE_UNITS_ARB,&maxTexelUnits);
		glMultiTexCoord1fARB	= (PFNGLMULTITEXCOORD1FARBPROC)		wglGetProcAddress("glMultiTexCoord1fARB");
		glMultiTexCoord2fARB	= (PFNGLMULTITEXCOORD2FARBPROC)		wglGetProcAddress("glMultiTexCoord2fARB");
		glMultiTexCoord3fARB	= (PFNGLMULTITEXCOORD3FARBPROC)		wglGetProcAddress("glMultiTexCoord3fARB");
		glMultiTexCoord4fARB	= (PFNGLMULTITEXCOORD4FARBPROC)		wglGetProcAddress("glMultiTexCoord4fARB");
		glActiveTextureARB		= (PFNGLACTIVETEXTUREARBPROC)		wglGetProcAddress("glActiveTextureARB");
		glClientActiveTextureARB= (PFNGLCLIENTACTIVETEXTUREARBPROC)	wglGetProcAddress("glClientActiveTextureARB");		

		m_ConsPrint("The GL_ARB_multitexture extension will be used. feature supported!\n",extensions);
	
		return true;
	}
	return false;
*/
}

uint gl_GetBlendMode(int mode)
{
	switch (mode)
	{
		case 0:	 return GL_ZERO;
		case 1:	 return GL_ONE;
		case 2:	 return GL_SRC_COLOR;
		case 3:	 return GL_ONE_MINUS_SRC_COLOR;
		case 4:	 return GL_SRC_ALPHA;
		case 5:	 return GL_ONE_MINUS_SRC_ALPHA;
		case 6:	 return GL_DST_ALPHA;
		case 7:	 return GL_ONE_MINUS_DST_ALPHA;
		default: return GL_ZERO;
	}
}

void gl_SetFog()
{
	GLuint fogMode[]= { GL_EXP, GL_EXP2, GL_LINEAR }; // Storage For Three Types Of Fog 
	GLuint fogfilter; // Which Fog To Use 
	//GLfloat fogColor[4]= {0.0f, 0.0f, 0.0f, 1.0f}; // Fog Color
	GLfloat fogColor[4]= {1.0f, 0.25f, 0.0f, 1.0f}; // Fog Color
	
	fogfilter = (int)fogmode.value % 3;

 	glFogi(GL_FOG_MODE, fogMode[fogfilter]); 	// Fog Mode 
 	glFogfv(GL_FOG_COLOR, fogColor); 			// Set Fog Color 
 	glFogf(GL_FOG_DENSITY, fogdensity.value); 	// How Dense Will The Fog Be 
 	glHint(GL_FOG_HINT, GL_DONT_CARE); 			// Fog Hint Value 
 	glFogf(GL_FOG_START, 50.0f); 				// Fog Start Depth 
 	glFogf(GL_FOG_END,  MAX_CAMERA); 			// Fog End Depth 
 	glEnable(GL_FOG); 							// Enables GL_FOG 
	gIsFog = true;
}

void gl_StopFog()
{
	glDisable(GL_FOG);
	gIsFog = false;
}



void gl_DrawNormal(Face_t *pCurr)
{
	vect_t	StartPos;
	int		i;
	float	divn = 1.0f;

	if(gIsServer && net_dedicated.value)
		return;

	glDisable(GL_TEXTURE_2D);
	glColor3f(WorldColorR,WorldColorG,WorldColorB);
	glPointSize(4);

	if(pCurr)
	{
		StartPos.X = 0;
		StartPos.Y = 0;
		StartPos.Z = 0;
		for(i=0 ; i<pCurr->NumberOfVertices ; i++)
		{
			StartPos.X += pCurr->Vertice[i].X;
			StartPos.Y += pCurr->Vertice[i].Y;
			StartPos.Z += pCurr->Vertice[i].Z;
		}
		StartPos.X /= (float)pCurr->NumberOfVertices;
		StartPos.Y /= (float)pCurr->NumberOfVertices;
		StartPos.Z /= (float)pCurr->NumberOfVertices;

		glBegin(GL_LINES);
			glVertex3f(StartPos.X,StartPos.Y,StartPos.Z);
			glVertex3f(StartPos.X+pCurr->Plan.VecteurNormal.X/divn,StartPos.Y+pCurr->Plan.VecteurNormal.Y/divn,StartPos.Z+pCurr->Plan.VecteurNormal.Z/divn);
		glEnd();

		glBegin(GL_POINTS);
			glVertex3f(StartPos.X+pCurr->Plan.VecteurNormal.X/divn,StartPos.Y+pCurr->Plan.VecteurNormal.Y/divn,StartPos.Z+pCurr->Plan.VecteurNormal.Z/divn);
		glEnd();
	}

	glPointSize(1);
}

void gl_DrawVectors(Face_t *ListFace)
{
	Face_t	*pCurr;

	if(gIsServer && net_dedicated.value)
		return;

	for(pCurr=ListFace ; pCurr ; pCurr=pCurr->Next)
		gl_DrawNormal(pCurr);
}

void gl_DrawVector(vect_t *pos, vect_t *v, float scale)
{
	if(gIsServer && net_dedicated.value)
		return;

	glDisable(GL_TEXTURE_2D);
	glPointSize(4);
	glColor3f(WorldColorR,WorldColorG,WorldColorB);

	if(v)
	{
		v->X *= scale;
		v->Y *= scale;
		v->Z *= scale;
		glBegin(GL_LINES);
			glVertex3f(pos->X,pos->Y,pos->Z);
			glVertex3f(pos->X+v->X,pos->Y+v->Y,pos->Z+v->Z);
		glEnd();

		glBegin(GL_POINTS);
			glVertex3f(pos->X+v->X,pos->Y+v->Y,pos->Z+v->Z);
		glEnd();
	}

	glPointSize(1);
}

void gl_DrawBoundingBox(pEntity	Entity)
{
	BOUNDINGBOX	bbox;
	vect_t		Pos={0,0,0};
	vect_t		Dir={0,0,1};

	if(gIsServer && net_dedicated.value)
		return;

	glPointSize(4);
	glLineWidth(1);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_DEPTH_TEST);
	glColor3f(WorldColorR,WorldColorG,WorldColorB);

	bbox = Entity->ent_bbox;

	glPushMatrix();
	glTranslatef(Entity->ent_anim.Pos.X, Entity->ent_anim.Pos.Y, Entity->ent_anim.Pos.Z);	  

	glBegin(GL_LINES);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMin.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMin.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMin.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMax.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMax.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMax.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMin.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMax.Y,bbox.BoxMax.Z);

		glVertex3f(bbox.BoxMax.X,bbox.BoxMin.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMin.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMin.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMax.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMax.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMax.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMin.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMax.Y,bbox.BoxMax.Z);

		glVertex3f(bbox.BoxMin.X,bbox.BoxMin.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMin.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMax.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMax.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMin.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMin.Y,bbox.BoxMax.Z);
		glVertex3f(bbox.BoxMin.X,bbox.BoxMax.Y,bbox.BoxMin.Z);
		glVertex3f(bbox.BoxMax.X,bbox.BoxMax.Y,bbox.BoxMin.Z);
	glEnd();

	// draw entity dir vector
	glRotatef(Entity->ent_anim.Rot.X, 1.0, 0.0, 0.0);
	glRotatef(Entity->ent_anim.Rot.Y, 0.0, 1.0, 0.0);
	glRotatef(Entity->ent_anim.Rot.Z, 0.0, 0.0, 1.0);
	gl_DrawVector(&Pos,&Dir,10);

	glPopMatrix();
	glPointSize(1);
}




void gl_DrawFaces(Face_t *FaceList, vect_t pos)
{
	Face_t	*pCurr;

	if(gIsServer && net_dedicated.value)
		return;

	for(pCurr=FaceList ; pCurr ; pCurr=pCurr->Next)
	{
		if(!game_FalconMode)
		if(pCurr->Type == INVISIBLE || pCurr->Type == MOREINVISIBLE)
			continue;

		if(pCurr->Type == ACTIONBRUSH)
		{
			pCurr->Plan.PointOnPlane.X = pCurr->Vertice[0].X;
			pCurr->Plan.PointOnPlane.Y = pCurr->Vertice[0].Y;
			pCurr->Plan.PointOnPlane.Z = pCurr->Vertice[0].Z;
		}
		else
		{
			if(!FastCull(pCurr, pos))
				continue;
		}

		switch(pCurr->Type)
		{
			case LAVA:
			shader_Lave(pCurr);
			break;

		//	case GUN1:
		//	case GUN2:
		//	case GUN3:
		//	shader_Gun(pCurr);
		//	break;
		}

		disp_Face(pCurr);

		if(lightmap.value && gMapLightened)
		{
			shader_Lightmap(pCurr);
		}
	}
}



void gl_RenderFace_ENV(Face_t *pFace, int angleY)
{
	int			i;
	vect_t		vn;
	Render_t	rend;

	if(gIsServer && net_dedicated.value)
		return;
	if(!pFace)
		return;
	// Attention : cette fonction sert aussi au rendu des entites
	// (monstres, armes, torches). Ne rien masquer ici pour cacher le
	// decor — c'est fait dans disp_World, en sautant bsp_DrawMap.
	if(!draw_face.value)
		return;

	rend.is_blend = false;
	rend.is_color = true;
	rend.color.R = WorldColorR;
	rend.color.G = WorldColorG;
	rend.color.B = WorldColorB;
	rend.color.A = 1;
	rend.is_texture = true;
	rend.texture_id = pFace->TextureID;
	rend.nvert = pFace->NumberOfVertices;
	rend.begin_mode = GL_POLYGON;
	rend.is_depthtest = true;
	rend.is_depthmask = true;
	rend.is_draw2D = false;

	// Les lettres de HALLOWEEN sont rendues en spectre.
	//
	// L'etat GL pose autour de l'appel ne sert a rien : gl_RenderPoly
	// reapplique le Render_t a chaque polygone et ecrase tout. La
	// transparence doit donc etre demandee ICI, dans la structure.
	if(gLettreSpectre)
	{
		rend.is_blend = true;
		rend.blend_src_mode = GL_SRC_ALPHA;
		rend.blend_dst_mode = GL_ONE;
		rend.is_depthmask = false;
	}

	for(i=0 ; i<pFace->NumberOfVertices ; i++)
	{
		vn.X = pFace->Vertice[i].NX;
		vn.Y = pFace->Vertice[i].NY;
		vn.Z = pFace->Vertice[i].NZ;

		vn = m_RotateY(vn, (float)angleY);

		rend.uv[i][0] = vn.X;
		rend.uv[i][1] = vn.Z;
		rend.xyz[i][0] = pFace->Vertice[i].X;
		rend.xyz[i][1] = pFace->Vertice[i].Y;
		rend.xyz[i][2] = pFace->Vertice[i].Z;
	}

	gl_RenderPoly(rend);

/*
	glColor3f(WorldColorR,WorldColorG,WorldColorB);
	gl_BindTexture(pFace->TextureID);

	glBegin(GL_POLYGON);
	for(i=0 ; i<pFace->NumberOfVertices ; i++)
	{
		vn.X = pFace->Vertice[i].NX;
		vn.Y = pFace->Vertice[i].NY;
		vn.Z = pFace->Vertice[i].NZ;

		vn = m_RotateY(vn, (float)angleY);

		glTexCoord2f(vn.X, vn.Z);
	//	glTexCoord2f(vn.X * pFace->Vertice[i].U, vn.Z * pFace->Vertice[i].V);
		glVertex3f(pFace->Vertice[i].X,pFace->Vertice[i].Y,pFace->Vertice[i].Z);
	}
	glEnd();

	glColor3f(WorldColorR,WorldColorG,WorldColorB);
	*/
}

// Repere complet posant l'arme le long d'une direction.
//
// La rotation minimale — celle qui amene simplement X sur la direction —
// ne dit rien du ROULIS : il en sort une valeur arbitraire, qui change
// avec l'angle du bras. Les armes se retrouvaient inclinees a 45 degres
// sans qu'aucun reglage n'y puisse rien.
//
// On construit donc les trois axes. L'arme est dessinee allongee sur X,
// ses cotes sur Z ; en imposant a Z de rester HORIZONTAL, elle reste a
// plat quelle que soit l'inclinaison du bras.
static void gl_ReperArme(float m[16], const float dir[3])
{
	float	x[3], y[3], z[3], n;
	int	k;

	for(k = 0; k < 16; k++)
		m[k] = (k % 5) ? 0.0f : 1.0f;

	n = (float)sqrt(dir[0]*dir[0] + dir[1]*dir[1] + dir[2]*dir[2]);
	if(n < 0.0001f)
		return;

	x[0] = dir[0] / n; x[1] = dir[1] / n; x[2] = dir[2] / n;

	// z = x ^ haut, l'horizontale perpendiculaire au canon.
	z[0] = x[1] * 0.0f - x[2] * 1.0f;
	z[1] = x[2] * 0.0f - x[0] * 0.0f;
	z[2] = x[0] * 1.0f - x[1] * 0.0f;

	n = (float)sqrt(z[0]*z[0] + z[1]*z[1] + z[2]*z[2]);
	if(n < 0.0001f)
	{
		// Bras a la verticale : plus d'horizontale privilegiee.
		z[0] = 1.0f; z[1] = 0.0f; z[2] = 0.0f;
		n = 1.0f;
	}
	z[0] /= n; z[1] /= n; z[2] /= n;

	// y = z ^ x, ce qui complete un repere direct.
	y[0] = z[1] * x[2] - z[2] * x[1];
	y[1] = z[2] * x[0] - z[0] * x[2];
	y[2] = z[0] * x[1] - z[1] * x[0];

	// Colonnes majeures. Reste a savoir LEQUEL des deux axes
	// transverses de l'arme doit rester horizontal — celui des branches
	// de l'arbalete, du chien du tromblon. Rien dans le fichier ne le
	// dit, donc c'est une cvar.
	m[0] = x[0]; m[1] = x[1]; m[2] = x[2];

	if(gunhandaxe.value != 0.0f)
	{
		// L'axe Y du modele reste horizontal. On envoie l'ancien Y sur
		// Z en le niant, faute de quoi l'arme serait rendue en miroir.
		m[4] = z[0];  m[5] = z[1];  m[6] = z[2];
		m[8] = -y[0]; m[9] = -y[1]; m[10] = -y[2];
	}
	else
	{
		m[4] = y[0]; m[5] = y[1]; m[6] = y[2];
		m[8] = z[0]; m[9] = z[1]; m[10] = z[2];
	}
}


// Longueur d'un modele d'arme, sur son axe le plus long, mesuree une
// fois pour toutes.
//
// C'est ce qui permet de poser n'importe quelle arme sans constante
// ecrite a la main : le tromblon fait 41 unites, l'arbalete 35, et un
// reglage exprime en unites absolues, cale sur l'un, envoyait l'autre
// a cote.
// Longueur d'une arme, et SUR QUEL AXE elle est couchee.
//
// On ne mesurait que l'axe X, en supposant que toute arme y soit
// allongee. Vrai du tromblon et de l'arbalete, faux de la massue : on
// mesurait alors son EPAISSEUR, et comme l'echelle vaut 41,2 divise par
// cette longueur, elle sortait grande comme un arbre.
//
// On prend donc la plus grande des trois dimensions, et l'on retient
// laquelle : la suite s'en sert pour coucher le bon axe le long du
// bras.
// Teinte d'une arme.
//
// Le lance bombes et le lance roquettes partagent le MEME modele : sans
// couleur, rien ne les distingue dans les mains d'un adversaire, alors
// qu'on ne s'approche pas de l'un comme de l'autre. La crosse de l'un
// est brune, celle de l'autre rouge.
static void gl_TeinteArme(int arme, float *r, float *g, float *b)
{
	*r = 1.0f; *g = 1.0f; *b = 1.0f;

	if(arme == GUN2)
	{
		*r = 0.85f; *g = 0.55f; *b = 0.30f;	// brun
	}
	else if(arme == GUN4)
	{
		*r = 1.00f; *g = 0.28f; *b = 0.22f;	// rouge
	}
}


// Centre de la boite englobante d'une arme.
//
// L'origine d'un modele n'a aucune raison d'etre en son milieu : elle
// est la ou l'auteur l'a laissee. Poser un objet a une position revient
// donc a poser SON ORIGINE, et l'objet pend a cote. C'est ainsi qu'une
// arme censee flotter au dessus d'une creature se retrouvait dans son
// dos.
static void gl_CentreArme(int arme, float out[3])
{
	static float	connus[MAX_ENTITIES_TYPE][3];
	static hBool	mesure[MAX_ENTITIES_TYPE];

	Face_t	*f;
	float	mn[3] = { 1e30f, 1e30f, 1e30f };
	float	mx[3] = { -1e30f, -1e30f, -1e30f };
	int	i, k;

	out[0] = out[1] = out[2] = 0.0f;

	if(arme < 0 || arme >= MAX_ENTITIES_TYPE)
		return;

	if(mesure[arme] == false)
	{
		for(f = gEntitiesLoadedList[arme].FaceList; f; f = f->Next)
		for(i = 0; i < f->NumberOfVertices; i++)
		{
			float	v[3];

			v[0] = f->Vertice[i].X;
			v[1] = f->Vertice[i].Y;
			v[2] = f->Vertice[i].Z;

			for(k = 0; k < 3; k++)
			{
				if(v[k] < mn[k]) mn[k] = v[k];
				if(v[k] > mx[k]) mx[k] = v[k];
			}
		}

		for(k = 0; k < 3; k++)
			connus[arme][k] = (mx[k] > mn[k])
					? ((mn[k] + mx[k]) * 0.5f) : 0.0f;

		mesure[arme] = true;
	}

	out[0] = connus[arme][0];
	out[1] = connus[arme][1];
	out[2] = connus[arme][2];
}


static float gl_MesureArme(int arme, int *axe)
{
	static float	connues[MAX_ENTITIES_TYPE];
	static int	axes[MAX_ENTITIES_TYPE];
	static hBool	mesuree[MAX_ENTITIES_TYPE];

	Face_t	*f;
	float	mn[3] = { 1e30f, 1e30f, 1e30f };
	float	mx[3] = { -1e30f, -1e30f, -1e30f };
	float	d[3];
	int	i, k, meilleur;

	if(arme < 0 || arme >= MAX_ENTITIES_TYPE)
	{
		if(axe) *axe = 0;
		return 1.0f;
	}

	if(mesuree[arme])
	{
		if(axe) *axe = axes[arme];
		return connues[arme];
	}

	for(f = gEntitiesLoadedList[arme].FaceList; f; f = f->Next)
	for(i = 0; i < f->NumberOfVertices; i++)
	{
		float	v[3];

		v[0] = f->Vertice[i].X;
		v[1] = f->Vertice[i].Y;
		v[2] = f->Vertice[i].Z;

		for(k = 0; k < 3; k++)
		{
			if(v[k] < mn[k]) mn[k] = v[k];
			if(v[k] > mx[k]) mx[k] = v[k];
		}
	}

	meilleur = 0;

	for(k = 0; k < 3; k++)
	{
		d[k] = (mx[k] > mn[k]) ? (mx[k] - mn[k]) : 0.0f;
		if(d[k] > d[meilleur])
			meilleur = k;
	}

	mesuree[arme] = true;
	axes[arme] = meilleur;
	connues[arme] = (d[meilleur] > 0.0f) ? d[meilleur] : 1.0f;

	if(axe) *axe = meilleur;

	return connues[arme];
}


float gl_LongueurArme(int arme)
{
	return gl_MesureArme(arme, NULL);
}


// Dessine un modele du jeu a une position, couche sur une direction.
//
// Sert au visualiseur pour montrer le VRAI projectile — la fleche de
// l'arbalete, le plomb du tromblon — plutot qu'un trait dessine pour
// l'occasion.
void gl_ModeleOriente(int id, const float pos[3], const float dir[3],
	float echelle)
{
	gl_ModeleOrienteRoule(id, pos, dir, echelle, 0.0f);
}


void gl_ModeleOrienteRoule(int id, const float pos[3], const float dir[3],
	float echelle, float roulis)
{
	Face_t	*f;
	float	repere[16];

	if(id < 0 || id >= MAX_ENTITIES_TYPE)
		return;

	f = gEntitiesLoadedList[id].FaceList;
	if(f == NULL)
		return;

	gl_ReperArme(repere, dir);

	glPushMatrix();
	glTranslatef(pos[0], pos[1], pos[2]);
	glMultMatrixf(repere);
	glScalef(echelle, echelle, echelle);

	// Le roulis autour de l'axe couche.
	//
	// Coucher le grand axe d'un objet ne dit rien de la face qui doit
	// regarder le ciel : une arme pouvait se retrouver sur le flanc,
	// correctement orientee et pourtant de travers.
	glRotatef(roulis, 1.0f, 0.0f, 0.0f);

	// On couche le bon axe du MODELE sur X, comme pour une arme tenue.
	//
	// gl_ReperArme couche l'axe X du modele sur la direction demandee,
	// en supposant l'objet allonge dans cette direction. La massue ne
	// l'est pas : posee au dessus d'une creature, elle pointait le ciel.
	// Cette rotation est ecrite en dernier, donc appliquee en premier.
	{
		int	axe = 0;
		float	c[3];

		gl_MesureArme(id, &axe);

		if(axe == 1)
			glRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
		else if(axe == 2)
			glRotatef(90.0f, 0.0f, 1.0f, 0.0f);

		// Et l'on ramene le MILIEU du modele sur l'origine, avant tout
		// le reste : sans cela l'objet pend a cote du point demande, et
		// une arme censee flotter au dessus d'une creature se retrouve
		// dans son dos.
		gl_CentreArme(id, c);
		glTranslatef(-c[0], -c[1], -c[2]);
	}

	{
		float	tr, tg, tb;

		gl_TeinteArme(id, &tr, &tg, &tb);

		for( ; f; f = f->Next)
			gl_RenderFace(f, NULL, false, tr, tg, tb, 1.0f);
	}

	glPopMatrix();
}


// Accroche un modele du jeu a un os d'une creature.
//
// Pas de nouveau systeme d'attachement a inventer : m_final donne deja
// le repere anime de l'os, et le moteur sait deja dessiner une liste de
// faces. Il suffit de dessiner l'une dans l'autre — l'arme suit alors
// les quatre animations sans qu'une seule cle soit touchee.
void gl_ArmeSurOs(Model *model, pEntity Ent, const char *os, int arme,
	pEntity PlayerEnt, float R, float G, float B)
{
	Face_t	*f;
	int	maID, animINDEX, i;

	if(!Ent)
		return;

	maID = Ent->parent_id;
	animINDEX = model->m_indexBoneAnim[maID];

	if(model->BoneAnim[maID][animINDEX] == NULL)
		return;

	i = msk_TrouveOs(model, maID, os);
	if(i < 0)
		return;

	f = gEntitiesLoadedList[arme].FaceList;
	if(f == NULL)
		return;

	{
		Joint		*joint = &model->BoneAnim[maID][animINDEX]->m_pJoints[i];
		const float	*repos = joint->m_absolute.m_matrix;
		float		dir[3], aligne[16];

		// Direction du membre : du parent vers l'os, au repos. Une arme
		// tenue prolonge l'avant-bras — c'est cet axe qu'il faut suivre,
		// pas l'avant du personnage.
		if(joint->m_parent >= 0)
		{
			const float	*pere =
				model->BoneAnim[maID][animINDEX]->m_pJoints[joint->m_parent].m_absolute.m_matrix;

			dir[0] = repos[12] - pere[12];
			dir[1] = repos[13] - pere[13];
			dir[2] = repos[14] - pere[14];
		}
		else
		{
			dir[0] = 0.0f; dir[1] = -1.0f; dir[2] = 0.0f;
		}

		// La gueule evasee du tromblon est du cote +X du modele : c'est
		// mesure, pas suppose. Coucher +X sur l'axe du bras mettait
		// donc la crosse en avant. On retourne l'arme.
		if(gunhandflip.value != 0.0f)
		{
			dir[0] = -dir[0]; dir[1] = -dir[1]; dir[2] = -dir[2];
		}

		gl_ReperArme(aligne, dir);

		glPushMatrix();

		// Repere de la PEAU : un deplacement du modele vers le modele
		// anime. L'arme y suit la main en position ET en rotation, sans
		// heriter de l'orientation arbitraire du repere de l'os.
		glMultMatrixf(joint->m_skin.m_matrix);
		glTranslatef(repos[12], repos[13], repos[14]);

		// L'axe du canon se couche sur l'axe du bras, puis le roulis
		// oriente la crosse dans la main.
		glMultMatrixf(aligne);
		// Le roulis, plus une correction PAR ARME.
		//
		// gunhandrot est regle pour les armes a feu, dont le canon
		// prolonge l'avant-bras. La massue n'a ni canon ni crosse :
		// c'est un manche que l'on tient par le bout, et le meme roulis
		// la met en travers du bras. Une arme qui n'est pas un fusil
		// n'a aucune raison de se tenir comme un fusil.
		glRotatef(gunhandrot.value
			+ ((arme == SABRE) ? armemassuerot.value : 0.0f),
			1.0f, 0.0f, 0.0f);
			// Echelle et prise exprimees en FRACTION de la longueur de
		// l'arme, jamais en unites absolues : c'est ce qui fait qu'un
		// meme reglage vaut pour le tromblon comme pour l'arbalete.
		{
			float	longueur = gl_LongueurArme(arme);
			float	e = gunhandsize.value * 41.2f / longueur;

			glScalef(e, e, e);

			// La crosse dans la main : on recule d'une demi longueur,
			// moins une marge pour que la prise morde un peu.
			glTranslatef(-(longueur * 0.5f - 4.5f) + gunhandx.value,
				gunhandy.value, gunhandz.value);

			// Et l'on couche le bon axe du MODELE sur X.
			//
			// Tout ce qui precede suppose une arme allongee sur X.
			// Cette rotation est la derniere ecrite, donc la premiere
			// appliquee aux sommets : elle remet le modele dans l'axe
			// attendu avant que quoi que ce soit d'autre ne le touche.
			{
				int	axe = 0;

				gl_MesureArme(arme, &axe);

				if(axe == 1)
					glRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
				else if(axe == 2)
					glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
			}
		}
	}

	{
		float	tr, tg, tb;

		gl_TeinteArme(arme, &tr, &tg, &tb);

		for( ; f; f = f->Next)
			gl_RenderFace(f, PlayerEnt, false, R * tr, G * tg, B * tb,
				1.0f);
	}

	glPopMatrix();
}


// L'arme des creatures SANS MAIN, posee au dessus de la tete.
//
// Elle etait dessinee ici comme une entite ordinaire, avec des angles
// d'Euler, tandis que la galerie passait par gl_ModeleOrienteRoule. Or
// cette routine ne fait pas que tourner : elle corrige l'axe propre au
// modele et ramene le milieu de la boite englobante sur le point vise.
// Aucun reglage d'angle ne pouvait donc rattraper l'ecart — la massue
// sortait couchee en travers de l'araignee alors qu'elle etait droite
// dans la galerie.
//
// Les deux passent maintenant par ICI. La galerie cesse d'etre un
// apercu qui ressemble au jeu pour en devenir un qui lui est identique
// par construction.
//
// A l'appel, la matrice porte deja le repere de la creature : position,
// cap et echelle. C'est vrai dans gl_DrawEntity comme dans la galerie,
// et c'est ce qui rend le meme code valable des deux cotes.
//
//   pique  : inclinaison du canon, positif vers le haut
//   baisse : abaissement, pour le balancement du coup
void gl_ArmeSurTete(pEntity Ent, int arme, float pique, float baisse)
{
	float	pos[3] = { 0.0f, 0.0f, 0.0f };
	float	dir[3] = { 0.0f, 0.0f, 1.0f };
	float	l;

	if(!Ent || arme <= 0)
		return;

	l = gl_LongueurArme(arme);

	pos[1] = o_HauteurArmeTete(Ent->entity_id) - baisse;

	// « pique » est un ANGLE, en degres, pas une pente.
	//
	// Je le versais tel quel dans le vecteur de direction, dont une
	// composante vaut au plus un : vingt degres de regard donnaient un
	// vecteur vingt fois plus haut que long, et l'arme se dressait a la
	// verticale au dessus de la creature. Il faut en prendre le sinus.
	dir[0] = 0.0f;
	dir[1] = Sin(pique);
	dir[2] = Cos(pique) * armetetesens.value;

	gl_ModeleOrienteRoule(arme, pos, dir,
		(l > 0.1f) ? (30.0f / l) : 1.0f, armeteteroll.value);
}


void gl_RenderEntity(pEntity Entity, pEntity PlayerEnt, float R, float G, float B)
{
	Face_t	*pCurr;
	Face_t	*FaceList;
	float	timing;
	float	A;
	vect_t	w;
	vect_t	v;
	float	angle;
	float	val;
	hBool	IsBlend;
	float	R_copy, G_copy, B_copy;
	float	DistanceObjCam;

	if(gIsServer && net_dedicated.value)
		return;
	if(!Entity)
		return;

	IsBlend = false;

	if(Entity->Timing)
		timing = Entity->Time_msec;
	else
		timing = 2000.0f;

	if(gIsMultiplayer && !gIsServer && Entity->entity_id == PERSO)
	{
		return;
	}

	if(Entity->entity_id == DEPLA)
	{
		msk_draw(&gModel_depla, Entity,timing, R, G, B);

		// Le Deplat porte une arme DU JEU, accrochee a sa main droite :
		// le modele d'origine, pas une copie. Laquelle depend de ce
		// qu'il a tire a sa naissance.
		if(gunhand.value != 0.0f && o_ArmeDeCreature(Entity))
			gl_ArmeSurOs(&gModel_depla, Entity, "handR",
				o_ArmeDeCreature(Entity), PlayerEnt, R, G, B);
		return;
	}
	else if(Entity->entity_id == MORBAK)
	{
		msk_draw(&gModel_morbak, Entity,timing, R, G, B);
		gl_ArmeSurTete(Entity, Entity->mst_arme,
			net_TangageDe(Entity) * netarmetang.value, 0.0f);
		return;
	}
	else if(Entity->entity_id == ZEBAT)
	{
		msk_draw(&gModel_zebat, Entity,timing, R, G, B);
		gl_ArmeSurTete(Entity, Entity->mst_arme,
			net_TangageDe(Entity) * netarmetang.value, 0.0f);
		return;
	}
	else if(Entity->entity_id == SUBZERAT)
	{
		msk_draw(&gModel_subzerat, Entity,timing, R, G, B);
		gl_ArmeSurTete(Entity, Entity->mst_arme,
			net_TangageDe(Entity) * netarmetang.value, 0.0f);
		return;
	}
	else if(Entity->entity_id == ZEMUMMY)
	{
		msk_draw(&gModel_zemummy, Entity,timing, R, G, B);
		gl_ArmeSurTete(Entity, Entity->mst_arme,
			net_TangageDe(Entity) * netarmetang.value, 0.0f);
		return;
	}
	else if(Entity->entity_id == FANTOME)
	{
		// En jeu comme dans la galerie : le fantome se dessine en
		// spectre, additif et sans profondeur.
		msk_spectre = true;
		msk_draw(&gModel_fantome, Entity,timing, R, G, B);
		msk_spectre = false;
		gl_ArmeSurTete(Entity, Entity->mst_arme,
			net_TangageDe(Entity) * netarmetang.value, 0.0f);
		return;
	}
//	else if(Entity->entity_id == FIOLE1 ||
//			Entity->entity_id == FIOLE2 ||
//			Entity->entity_id == FIOLE3)
//	{
//	}



	if(Entity->entity_id == SKYDOME)
	{
		IsBlend = true;
		R = 0.83f;
		G = 1.0f;
		B = 0.25f;

		/*
		// disparition du ciel nuageux la nuit
		if(gHeure >= 22*3600 && gHeure < 23*3600)
		{
			float fval = (1-(gHeure - 22*3600) / 3600.0f);
			R = fval*WorldColorR;
			G = fval*WorldColorG;
			B = fval*WorldColorB;
		}
		// nuit sans nuage
		else if(gHeure >= 23*3600 || gHeure < 4*3600)
		{
			R = G = B = 0;
		}
		// aparition du ciel nuageux la nuit
		else if(gHeure >= 4*3600 && gHeure < 5*3600)
		{
			float fval = ((gHeure - 4*3600) / 3600.0f);
			R = fval*WorldColorR;
			G = fval*WorldColorG;
			B = fval*WorldColorB;
		}
		else
		{
			R = WorldColorR;
			G = WorldColorG;
			B = WorldColorB;
		}
		*/
	}

	DistanceObjCam = m_Distance(Entity->ent_anim.Pos, gCamera.Pos);
	
	// hack
	if(Entity->player_holded == false)
	if(Entity->entity_id != SKYDOME)
	if(DistanceObjCam > 1500)
	{
		return;
	}

	if(Entity->Blending)
	{
		IsBlend = true;
		A = Entity->BlendVal;
	}
	else
	{
		A = 1;
	}

	if(	Entity->entity_id != FIOLE1 && 
		Entity->entity_id != FIOLE2 && 
		Entity->entity_id != FIOLE3)
	{
		if(Entity->player_holded)
		{
			IsBlend = false;
			gForceNoDepthTest = false;
			glClear(GL_DEPTH_BUFFER_BIT);
		}
	}

	if(Entity->entity_id == GUN1 && Entity->player_holded && PlayerEnt->ReloadTime > 0)
	{
		FaceList = Gun1LaunchedFaceList;
	}
	else if(Entity->entity_id == GUN3 && Entity->player_holded)
	{
		FaceList = Gun3FaceList;
	}
	else
	{
		FaceList = Entity->FaceList;
	}

	// CHEAT MODE
	if(gCheatMode_pumpkin)
	if(	Entity->entity_id == BOMBE ||
		Entity->entity_id == FLECHE ||
		Entity->entity_id == EXPLOSION ||
		Entity->entity_id == SPIKE)
	{
		if(o_FindEntity(PUMPKIN))
		{
			FaceList = o_FindEntity(PUMPKIN)->FaceList;
		}
	}
	
	// Les lettres de HALLOWEEN portent leur propre shader : braise et or
	// le jour, spectral la nuit, avec un halo de bord qui les detache du
	// decor. Le programme est lie AUTOUR de la boucle — la reflexion
	// d'environnement continue a etre soumise, son resultat est
	// simplement remplace par le fragment.
	hBool	lettre_shader = false;

	if(Entity->entity_id >= H && Entity->entity_id <= N)
	{
		lettre_shader = blk_LettreBind(true);
		gLettreSpectre = lettre_shader;
	}

	for(pCurr=FaceList ; pCurr ; pCurr = pCurr->Next)
	{
		if( Entity->entity_id >= H && Entity->entity_id <= N)
		{
			IsBlend = false;
			if(DistanceObjCam < 500)
			{
				gl_RenderFace_ENV(pCurr, (int)Entity->ent_anim.Rot.Y);
				continue;
			}
		}
		else if(Entity->entity_id == SKYDOME)
		{
			shader_Sky(pCurr);
			shader_Skydome(pCurr);
		}

		R_copy = R;
		G_copy = G;
		B_copy = B;
		
		// eclairage selon la normale face a la camera
		/*
		if(DistanceObjCam < 500)
		if(lightmap.value)
		if(Entity->player_holded == false)
		if(	Entity->entity_id == GUN1 ||
			Entity->entity_id == GUN2 ||
			Entity->entity_id == GUN3 || 
			Entity->entity_id == AMO1 ||
			Entity->entity_id == AMO2 ||
			Entity->entity_id == AMO3) 
		{
			v = pCurr->Plan.VecteurNormal;
			angle = cam_RotationCycle(Entity->ent_anim.Rot.Y);
			v = m_RotateY(v, angle); // rotate Y,X,Z
				
			angle = cam_RotationCycle(Entity->ent_anim.Rot.X);
			v = m_RotateX(v, angle); // rotate Y,X,Z
				
			angle = cam_RotationCycle(Entity->ent_anim.Rot.Z);
			v = m_RotateZ(v, angle); // rotate Y,X,Z

			w.X = gCamera.Pos.X - Entity->ent_anim.Pos.X;
			w.Y = gCamera.Pos.Y - Entity->ent_anim.Pos.Y;
			w.Z = gCamera.Pos.Z - Entity->ent_anim.Pos.Z;

			Normalize(&w);
				
			val = 0.20f + (0.80f * PdtScalaire(&v, &w));
	
			R = R * val;
			G = G * val;
			B = B * val;
			IsBlend = false;
		}
		*/

		if(IsBlend)
		{
			pCurr->blend_src = GL_SRC_ALPHA;
			pCurr->blend_dst = GL_ONE_MINUS_SRC_ALPHA; //GL_DST_ALPHA;
		}
		if(pCurr->Type == FLAMES)
		{
			IsBlend = true;
			// Additive blending: black becomes transparent, bright colors add
			pCurr->blend_src = GL_ONE;
			pCurr->blend_dst = GL_ONE;
		}
		switch(Entity->entity_id)
		{
			case FIOLE1:
			case FIOLE2:
			case FIOLE3:
			case EXPLOSION:
			IsBlend = true;
			// Additive blending for effects
			pCurr->blend_src = GL_ONE;
			pCurr->blend_dst = GL_ONE;
			break;
		}
		
		if(DistanceObjCam > 600)
		if(Entity->player_holded == false)
		if(Entity->entity_id != SMOKE)
		if(Entity->entity_id != EXPLOSION)
		{
			IsBlend = false;
		}
				
		gl_RenderFace(pCurr, PlayerEnt, IsBlend, R, G, B, A);

		R = R_copy;
		G = G_copy;
		B = B_copy;
		
		// speed hack
	//	if(IsBlend)
	//	if(m_Distance(Entity->ent_anim.Pos, gCamera.Pos) > 1500)
	//		break;
	}

	if(lettre_shader)
	{
		blk_LettreBind(false);
		gLettreSpectre = false;
	}

	gForceNoDepthTest = false;
}

void gl_DrawHoldedEntity(pEntity Entity, pEntity PlayerEnt, float R, float G, float B)
{
	float	Xrecul;
	float	Zrecul;

	if(gIsServer && net_dedicated.value)
		return;

	if(!Entity)
		return;
	if(!player_view.value)
		return;
	if(!drawgun.value)
		return;

	if(gAllGoalCleared && ProgramState == PS_ENDSCORE)
		return;

	Xrecul = 0;

	if(gPlayerGunRecul)
		Zrecul = gPlayerGunRecul * 0.004f;
	else
		Zrecul = 0;

	if(Entity->entity_id == GUN1 || Entity->entity_id == GUN1B)
	{
		Zrecul -= 10.0f; // 15
	}
	else if(Entity->entity_id == GUN3 || Entity->entity_id == GUN3B)
	{
		Entity->ent_anim.Rot.Y = 274.0f; //280.0f;
		Zrecul *= 2.0f;
		Xrecul = 4.0f;
	}

	glPushMatrix();
	glLoadIdentity();

	glTranslatef(-gPlayerBobWalkstep*0.1f + Xrecul, -gPlayerBobWalkstep*0.3f, -gPlayerBobWalkstep*0.2f + Zrecul);

	gl_DrawEntity(Entity,PlayerEnt, R, G, B);
	glPopMatrix();
}

void gl_DrawActionBrush(pFace FaceList, vect_t campos, vect_t Mov, vect_t Rot, vect_t Siz)
{
	if(gIsServer && net_dedicated.value)
		return;

	glPushMatrix();
	{
		glTranslatef(Mov.X, Mov.Y, Mov.Z);
		glRotatef(Rot.X, 1.0, 0.0, 0.0);
		glRotatef(Rot.Y, 0.0, 1.0, 0.0);
		glRotatef(Rot.Z, 0.0, 0.0, 1.0);
		glScalef(Siz.X,Siz.Y,Siz.Z);

		// Mesure ponctuelle : Julien voit la composition de la nouvelle
		// texture de porte tomber de travers. On veut la plage de
		// coordonnees reellement utilisee, pas une supposition.
		{
			static int	dit = 0;

			if(dit < 40)
			{
				pFace	f = FaceList;
				float	u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
				int	nf = 0, tex = -1;

				while(f)
				{
					int	k;

					tex = f->TextureID;
					for(k = 0; k < f->NumberOfVertices; k++)
					{
						if(f->Vertice[k].U < u0) u0 = f->Vertice[k].U;
						if(f->Vertice[k].U > u1) u1 = f->Vertice[k].U;
						if(f->Vertice[k].V < v0) v0 = f->Vertice[k].V;
						if(f->Vertice[k].V > v1) v1 = f->Vertice[k].V;
					}
					nf++;
					f = f->Next;
				}

				dit++;
				fprintf(stderr, "brosse: %d faces, texture %d (%s), "
					"u[%.2f..%.2f] v[%.2f..%.2f]\n", nf, tex,
					(tex >= 0 && tex < TEXTURELOADED)
						? TextureList[tex].name : "?",
					u0, u1, v0, v1);
			}
		}

		gl_DrawFaces(FaceList,campos);
	}
	glPopMatrix();
}

void gl_DrawEntity(pEntity Entity, pEntity PlayerEnt, float R, float G, float B)
{
	float	Y_offset = 0;

	if(gIsServer && net_dedicated.value)
		return;

	gl_PushMatrix();
	{
		if(Entity->player_holded == false)
		if(	(Entity->entity_id >= H && Entity->entity_id <= N) ||
			(Entity->entity_id == GUN1 || Entity->entity_id == GUN2 || Entity->entity_id == GUN3) )
		{
			o_OscilleYprocess(Entity);
			Y_offset = Entity->ent_anim.oscille_Y;
		}
		else
		{
			Y_offset = 0;
		}
		glTranslatef(Entity->ent_anim.Pos.X, Entity->ent_anim.Pos.Y+Y_offset, Entity->ent_anim.Pos.Z);
	
		// hack
		if(Entity->entity_id == PERSO)
		{
			glRotatef(Entity->ent_anim.Rot.Y, 0.0, 1.0, 0.0);
		//	glRotatef(Entity->ent_anim.Rot.X, 1.0, 0.0, 0.0);
		//	glRotatef(Entity->ent_anim.Rot.Z, 0.0, 0.0, 1.0);
		}
		else
		{
			glRotatef(Entity->ent_anim.Rot.Y, 0.0, 1.0, 0.0);
			glRotatef(Entity->ent_anim.Rot.X, 1.0, 0.0, 0.0);
			glRotatef(Entity->ent_anim.Rot.Z, 0.0, 0.0, 1.0);
		}
		
		glScalef(Entity->ent_anim.Siz.X,Entity->ent_anim.Siz.Y,Entity->ent_anim.Siz.Z);
		gl_RenderEntity(Entity, PlayerEnt, R, G, B);
	}
	gl_PopMatrix();
}








void gl_RenderFace(Face_t *pFace, pEntity PlayerEnt, hBool isBlend, float R, float G, float B, float A)
{
	int		i;
	vect_t		rotmat;
	Color_t		color;
	Render_t	rend;

	if(!pFace)
		return;

	if(!draw_face.value)
		return;

	rend.is_blend = false;

	if(pFace->Type == FLAMES)
	{
		gl_PushMatrix();
		rotmat.X = 0;
		rotmat.Y = PlayerEnt->ent_anim.Rot.Y+90.0f;
		rotmat.Z = 0;
		gl_RotateMatrix(rotmat);
	}

	if(isBlend)
	{
		rend.is_blend = true;
		rend.blend_src_mode = pFace->blend_src; //gl_GetBlendMode((int)bms.value); //GL_SRC_ALPHA;
		rend.blend_dst_mode = pFace->blend_dst; //gl_GetBlendMode((int)bmd.value); //GL_DST_ALPHA;
	}
	else
	{
		rend.is_blend = false;
	}

	rend.is_texture = true;
	rend.texture_id = pFace->TextureID;
	rend.nvert = pFace->NumberOfVertices;

	rend.is_color = true;
	rend.color.R = R;
	rend.color.G = G;
	rend.color.B = B;
	rend.color.A = A;

	if(IsColorScreen)
	{
		rend.color.R *= WorldColorR;
		rend.color.G *= WorldColorG;
		rend.color.B *= WorldColorB;
	}

	rend.begin_mode = RENDER_TRIANGLE; //RENDER_POLYGON;
	rend.is_depthtest = true;
	if(gForceNoDepthTest)
	{
		rend.is_depthmask = false;
	}
	else
	{
		rend.is_depthmask = true;
	}
	rend.is_draw2D = false;

	for(i=0 ; i<rend.nvert ; i++)
	{
		rend.xyz[i][0] = pFace->Vertice[i].X;
		rend.xyz[i][1] = pFace->Vertice[i].Y;
		rend.xyz[i][2] = pFace->Vertice[i].Z;
		rend.uv[i][0] = pFace->Vertice[i].U;
		rend.uv[i][1] = pFace->Vertice[i].V;
	}
	gl_RenderPoly(rend);


	if(pFace->Type == FLAMES)
	{
		gl_PopMatrix();
	}

	color.R = WorldColorR;
	color.G = WorldColorG;
	color.B = WorldColorB;
	gl_SetGlobalColor(color);
}








int gl_InitGL()
{
#ifdef H_MAC
	GlobalTextureBind = -1;
	glClearColor(0,0,0,0);
	glColor3f(WorldColorR,WorldColorG,WorldColorB);
	glClearDepth(1.0);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glShadeModel(GL_FLAT);
	glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	glClear(GL_DEPTH_BUFFER_BIT);
	glClear(GL_COLOR_BUFFER_BIT);
	gl_ChangeFOV(fov.value);
	gMultiTexturing = gl_initMultitexture();
#else
	GlobalTextureBind = -1;
	glClearColor(0,0,0,0);
	glColor3f(WorldColorR,WorldColorG,WorldColorB);
	glClearDepth(1.0);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glShadeModel(GL_FLAT);
	glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	glClear(GL_DEPTH_BUFFER_BIT);
	glClear(GL_COLOR_BUFFER_BIT);
	gl_ChangeFOV(fov.value);
	gMultiTexturing = gl_initMultitexture();
#endif
	
	gl_vendor = (const char *) glGetString (GL_VENDOR);
	m_ConsPrint("GL_VENDOR: %s\n", gl_vendor);
	gl_renderer = (const char *) glGetString (GL_RENDERER);
	m_ConsPrint ("GL_RENDERER: %s\n", gl_renderer);
	gl_version = (const char *) glGetString (GL_VERSION);
	m_ConsPrint ("GL_VERSION: %s\n", gl_version);
	gl_extensions = (const char *) glGetString (GL_EXTENSIONS);
	m_ConsPrint ("GL_EXTENSIONS: %s\n", gl_extensions);

	return true;								
}

void gl_Perspective( GLdouble fovY, GLdouble aspect, GLdouble zNear, GLdouble zFar )
{
	const GLdouble pi = 3.1415926535897932384626433832795;
	GLdouble fW, fH;
	
	//fH = tan( (fovY / 2) / 180 * pi ) * zNear;
	fH = tan( fovY / 360 * pi ) * zNear;
	fW = fH * aspect;
	
	glFrustum( -fW, fW, -fH, fH, zNear, zFar );
}

void gl_ReSizeGLScene(int Width, int Height)
{
	if(Height == 0)
		Height = 1;
	glViewport(0, 0, Width, Height);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	gl_Perspective(45.0f,(GLfloat)Width/(GLfloat)Height,0.1f,100.0f);
	glMatrixMode(GL_MODELVIEW);
}

void gl_ChangeFOV(float fov)
{
	float	aspect;
	double  znear = 4.0f;
	double	zfar = MAX_CAMERA + 500; // hack
	double	left, right, top, bottom;

	if(fov>=175.0f)
		fov = 175.0f;
	else if(fov<40.0f)
		fov = 40.0f;

	int screenW = ScreenX[(int)videomode.value];
	int screenH = ScreenY[(int)videomode.value];

#ifdef __APPLE__
	// On macOS, get the current viewport that was set by OpenGLRenderer::resizeWithWidth:AndHeight:
	// This gives us the actual window/view dimensions
	GLint viewport[4] = {0, 0, 0, 0};
	glGetIntegerv(GL_VIEWPORT, viewport);

	static int vpLogCount = 0;
	if (vpLogCount < 5) {
		printf("__APPLE__ viewport: %d x %d (hardcoded: %dx%d)\n",
			viewport[2], viewport[3], screenW, screenH);
		vpLogCount++;
	}

	// Use viewport dimensions if valid (set by OpenGLRenderer before this call)
	if (viewport[2] > 0 && viewport[3] > 0) {
		screenW = viewport[2];
		screenH = viewport[3];
		// Update global arrays so other code uses correct dimensions
		ScreenX[(int)videomode.value] = screenW;
		ScreenY[(int)videomode.value] = screenH;
	}
#endif

	static int logCount = 0;
	if(logCount < 5) {
		printf("=== gl_ChangeFOV ===\n");
		printf("videomode=%d, using: %dx%d\n",
			(int)videomode.value, screenW, screenH);
		logCount++;
	}

	aspect = (float)screenW / (float)screenH;
#ifndef __APPLE__
	// On non-macOS, set the viewport here
	// On macOS, viewport is already set by OpenGLRenderer::resizeWithWidth:AndHeight:
	glViewport(0, 0, screenW, screenH);
#endif
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();

	glMatrixMode(GL_PROJECTION);
		top = znear * tan( fov*0.5f * PI/360.0f );
		bottom = -top;
		left = bottom * aspect;
		right = top * aspect;
		glFrustum(left, right, bottom, top, znear, zfar);
	glMatrixMode(GL_MODELVIEW);							
}

void gl_ClearScreen()
{
	if(gIsServer && net_dedicated.value)
		return;

	if(ProgramState != PS_LOGO)
	{
		if(gMenu_InitFirstSel)
			return;
	}

	if(draw_tris.value)
	{
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		gPrintLine=0;
		return;
	}

	// HACK
	// Le moteur ne nettoie pas la couleur en jeu : il compte sur le
	// decor BSP pour recouvrir tout l'ecran. En mode cubise ce decor
	// n'est plus dessine, et le vide garde alors l'image de la frame
	// precedente — d'ou la bouillie de pixels. On nettoie donc.
	if(ProgramState == PS_GAME && gMapIntro == false && blockonly.value == 0.0f)
	{
		glClear(GL_DEPTH_BUFFER_BIT);
	}
	else
	{
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	}
	gPrintLine=0;
}

void gl_SwapBuffer()
{
	// Le reseau, une fois par image.
	//
	// Ici et pas ailleurs : c'est le seul point que TOUTES les images
	// traversent, quel que soit l'ecran. Place dans GameProcess, le
	// pompage n'etait appele qu'une poignee de fois hors partie, les
	// menus tournant dans leur propre boucle : l'annonce au serveur de
	// rendez-vous ne partait donc jamais, alors que c'est justement
	// depuis le menu qu'on ouvre une partie et qu'on attend du monde.
	//
	// Les deux appels ne font rien tant qu'aucune partie n'est ouverte.
	net_udp_Process();
	net_PretProcess();
	net_AvatarsProcess();

	if(gIsServer && net_dedicated.value)
		return;

	// Chemin de rendu moderne (VBO + shaders). Dessine en dernier, par
	// dessus la scene fixed-function. Voir ROADMAP.md, phase 0.
	gfx_DrawSmokeTest();

	// Viseur et vignette : ici et pas avant, car la vignette efface le
	// tampon de profondeur.
	blk_DrawOverlay();
	/*
	if(ProgramState != PS_LOGO)
	{
		if(gMenu_InitFirstSel)
			return;
	}
	*/

#ifdef H_WINDOWS
	SwapBuffers(hDC);
#else
	//SDL_GL_SwapBuffers();
	//KWindow::flipBackBuffer();
#endif

#ifdef H_LINUX
	SDL_GL_SwapWindow(sdlWindow);
#endif

}

void gl_LoadSurfaceTexture(byte *surf, uint sformat, uint scolor_format1, uint scolor_format2, int w, int h, int id)
{
	GLuint	tid;
    
	tid = (GLuint)id;
	//glGenTextures(1, &tid);
	glBindTexture(GL_TEXTURE_2D, tid);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	// La police n'a pas de mipmap. Depuis qu'elle est en 1024, ses
	// glyphes font 64 texels pour environ 28 pixels a l'ecran : le
	// texte est donc REDUIT, et la carte choisissait un niveau de
	// mipmap deja flou. C'est ce halo que Julien voit. Sans mipmap,
	// l'echantillonnage se fait sur l'image pleine et le trait reste
	// net.
	if(id >= 0 && id < TEXTURELOADED && strstr(TextureList[id].name, "font"))
	{
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_FALSE);
	}
	else
	{
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
	}
	
//	gluBuild2DMipmaps(GL_TEXTURE_2D, scolor_format1, w, h, scolor_format2, sformat, surf);
	glTexImage2D( GL_TEXTURE_2D,0, scolor_format1, w, h, 0, scolor_format2, sformat, surf );

//	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, _nWidth, _nHeight, 0, GL_BGRA, GL_UNSIGNED_BYTE/*GL_UNSIGNED_INT_8_8_8_8_REV*/, 0);
	//	gluBuild2DMipmaps(GL_TEXTURE_2D, 4, _nHeight, _nHeight, GL_RGBA, GL_UNSIGNED_BYTE, _pData);

	
	
	s_free(surf);
}

void gl_BindTexture(int id)
{
	if(gIsServer && net_dedicated.value)
		return;
                
      //  #ifdef H_MAC
      //  id = id - 1;
      //  #endif

	if(GlobalTextureBind == id)
		return;
	GlobalTextureBind = id;
	glBindTexture(GL_TEXTURE_2D, id);
}

void gl_CameraView()
{
	glLoadIdentity();
	glRotatef(-gCamera.Rot.X, 1.0, 0.0, 0.0);
	glRotatef(-gCamera.Rot.Y, 0.0, 1.0, 0.0);
	glRotatef(-gCamera.Rot.Z, 0.0, 0.0, 1.0);
	glTranslatef(-gCamera.Pos.X, -gCamera.Pos.Y, -gCamera.Pos.Z);
}

void gl_SetClearColor(Color_t color)
{
	glClearColor(color.R, color.G, color.B, color.A);
}

void gl_SetGlobalColor(Color_t color)
{
	glColor3f(color.R, color.G, color.B);
}

void gl_SetGlobalColorA(Color_t color)
{
	glColor4f(color.R, color.G, color.B, color.A);
}

void gl_PushMatrix()
{
	glPushMatrix();
}

void gl_PopMatrix()
{
	glPopMatrix();
}

void gl_TranslateMatrix(vect_t trans)
{
	glTranslatef(trans.X, trans.Y, trans.Z);
}

void gl_RotateMatrix(vect_t rot)
{
	glRotatef(rot.X, 1.0, 0.0, 0.0);
	glRotatef(rot.Y, 0.0, 1.0, 0.0);
	glRotatef(rot.Z, 0.0, 0.0, 1.0);
}

void gl_ScaleMatrix(vect_t scale)
{
	glScalef(scale.X, scale.Y, scale.Z);
}

void gl_ProjectView(hBool IsProjOn, int ortho_w, int ortho_h)
{
	if(IsProjOn)
	{
		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glLoadIdentity();
		glOrtho(0, ortho_w, 0, ortho_h, -100, 100);
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
		glLoadIdentity();
	}
	else
	{
		glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
		glPopMatrix();
	}
}

void gl_RenderPoly(Render_t render)
{
	int index;

	if(gIsServer && net_dedicated.value)
		return;

	if(render.is_draw2D)
	{
		gl_ProjectView(true, render.ortho_w, render.ortho_h);
	}

	// texture information
	if(render.is_texture)
	{
		if(notextures.value)
			return;
		glEnable(GL_TEXTURE_2D);
		//glBindTexture(GL_TEXTURE_2D, render.texture_id);
		gl_BindTexture(render.texture_id);
	}
	else
		glDisable(GL_TEXTURE_2D);

	// depthtest information
	if(render.is_depthtest)
		glEnable(GL_DEPTH_TEST);
	else
		glDisable(GL_DEPTH_TEST);

	if(render.is_depthmask)
		glDepthMask(GL_TRUE);
	else
		glDepthMask(GL_FALSE);

	// blending information
	if(render.is_blend)
	{
		glEnable(GL_BLEND);
		glBlendFunc(render.blend_src_mode, render.blend_dst_mode);
	}
	else
		glDisable(GL_BLEND);

	// color information
	if(render.is_color)
	{
		glColor4f(render.color.R,render.color.G,render.color.B,render.color.A);
	}
	else
	{
		glColor4f(1,1,1,1);
	}

	// draw it
        if(render.is_draw2D || draw_face.value)
        {
            glBegin(render.begin_mode);
            for(index=0 ; index<render.nvert ; index++)
            {
		if(render.is_texture)
			glTexCoord2fv(render.uv[index]);
		glVertex3fv(render.xyz[index]);
            }
            glEnd();
        }

	// mode fils de fer
	if(draw_tris.value)
	{
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_TEXTURE_2D);
		glColor4f(1,1,1,1);
		glBegin(GL_LINE_LOOP);
		for(index=0 ; index<render.nvert ; index++)
			glVertex3fv(render.xyz[index]);
		glEnd();
	}


	if(render.is_draw2D)
	{
		gl_ProjectView(false, render.ortho_w, render.ortho_h);
	}
}


