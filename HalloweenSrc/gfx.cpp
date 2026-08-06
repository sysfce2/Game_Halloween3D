/********************************************************
 *		Halloween - gfx : socle de rendu moderne	*
 *							*
 *	Voir gfx.h et ROADMAP.md (phase 0).		*
 ********************************************************/

#include "alloween.cpp"


//======================================================================
//	Points d'entree GL
//======================================================================

#define X(ret, name, args)	GFXPFN_##name GFX_##name = NULL;
GFX_GL_FUNCS
#undef X

gfxcaps_t	gfx_caps;

// La valeur est renseignee ici en plus de la chaine : le test de fumee
// est lu avant que Cvar_RegisterVariable ne parse le .string.
// Desactive par defaut : le test de fumee a valide la phase 0, le garder
// affiche ne fait plus que polluer l'ecran. gfxsmoke 1 pour le rallumer.
cvar_t		gfx_smoke = { GFXSMOKE, "0", 0.0f, NULL };

static hBool	gfx_init_done = false;

static GLuint	gfx_smoke_prog = 0;
static GLuint	gfx_smoke_vbo = 0;
static GLuint	gfx_smoke_ibo = 0;
static GLuint	gfx_smoke_tex = 0;
static hBool	gfx_smoke_ready = false;
static hBool	gfx_smoke_failed = false;
static int	gfx_smoke_frame = 0;


// Sur macOS les adresses sont prises directement dans le framework :
// pas de resolution runtime, donc pas de gfx_GetProc.
#ifndef __APPLE__

#ifdef H_WINDOWS
static void *gfx_GetProc(const char *name)
{
	return (void *)wglGetProcAddress(name);
}
#else
static void *gfx_GetProc(const char *name)
{
	return SDL_GL_GetProcAddress(name);
}
#endif

#endif // !__APPLE__


static hBool gfx_HasExtension(const char *ext_list, const char *name)
{
	const char	*p;
	size_t		len;

	if(ext_list == NULL || name == NULL)
		return false;

	len = strlen(name);
	p = ext_list;

	// Sous-chaine stricte : "GL_EXT_texture_array" ne doit pas matcher
	// "GL_EXT_texture_array_foo".
	while((p = strstr(p, name)) != NULL)
	{
		if(p[len] == ' ' || p[len] == '\0')
			return true;
		p += len;
	}

	return false;
}


//======================================================================
//	Initialisation
//======================================================================

hBool gfx_Init()
{
	const char	*version;
	const char	*renderer;
	const char	*glsl;
	const char	*ext_list;
	int		missing = 0;
	GLint		ival;

	if(gfx_init_done)
		return gfx_caps.ready;

	gfx_init_done = true;
	memset(&gfx_caps, 0, sizeof(gfxcaps_t));

	version = (const char *)glGetString(GL_VERSION);
	if(version == NULL)
	{
		// Pas de contexte courant : on retentera plus tard.
		gfx_init_done = false;
		return false;
	}

	renderer = (const char *)glGetString(GL_RENDERER);
	glsl = (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION);
	ext_list = (const char *)glGetString(GL_EXTENSIONS);

	strncpy(gfx_caps.version, version, sizeof(gfx_caps.version) - 1);
	if(renderer)
		strncpy(gfx_caps.renderer, renderer, sizeof(gfx_caps.renderer) - 1);
	if(glsl)
		strncpy(gfx_caps.glsl, glsl, sizeof(gfx_caps.glsl) - 1);

	sscanf(version, "%d.%d", &gfx_caps.gl_major, &gfx_caps.gl_minor);

	// Resolution des points d'entree.
#ifdef __APPLE__
	// Le framework exporte tout jusqu'a la 2.1 : adresse directe.
	#define X(ret, name, args)	GFX_##name = (GFXPFN_##name)&gl##name;
	GFX_GL_FUNCS
	#undef X
#else
	#define X(ret, name, args)	GFX_##name = (GFXPFN_##name)gfx_GetProc("gl" #name); \
					if(GFX_##name == NULL) missing++;
	GFX_GL_FUNCS
	#undef X
#endif

	gfx_caps.has_vbo = (GFX_GenBuffers != NULL && GFX_BufferData != NULL);
	gfx_caps.has_texture_array = gfx_HasExtension(ext_list, "GL_EXT_texture_array");
	gfx_caps.has_vao = (gfx_HasExtension(ext_list, "GL_APPLE_vertex_array_object") ||
			    gfx_HasExtension(ext_list, "GL_ARB_vertex_array_object"));
	gfx_caps.has_npot = gfx_HasExtension(ext_list, "GL_ARB_texture_non_power_of_two");
	gfx_caps.has_fbo = gfx_HasExtension(ext_list, "GL_EXT_framebuffer_object");

	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &ival);
	gfx_caps.max_texture_size = (int)ival;

	ival = 0;
	glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &ival);
	gfx_caps.max_texture_units = (int)ival;

	if(gfx_caps.has_texture_array)
	{
		ival = 0;
		glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS_EXT, &ival);
		gfx_caps.max_texture_layers = (int)ival;
	}

	// Le shader et le VBO sont le minimum vital : sans eux, pas de
	// monde de blocs possible sur cette machine.
	gfx_caps.ready = (gfx_caps.has_vbo && GFX_CreateShader != NULL && missing == 0);

	if(gfx_caps.ready == false)
		m_ConsPrint((char *)"gfx: socle indisponible (%d entrees GL manquantes)", missing);

	// La cvar gfx_smoke et la commande gfxinfo sont enregistrees tot,
	// par dev_RegisterVars (voir block.cpp), pour etre lisibles depuis
	// le fichier de configuration.

	return gfx_caps.ready;
}


void gfx_Shutdown()
{
	if(gfx_smoke_vbo)	GFX_DeleteBuffers(1, &gfx_smoke_vbo);
	if(gfx_smoke_ibo)	GFX_DeleteBuffers(1, &gfx_smoke_ibo);
	if(gfx_smoke_prog)	GFX_DeleteProgram(gfx_smoke_prog);
	if(gfx_smoke_tex)	glDeleteTextures(1, &gfx_smoke_tex);

	gfx_smoke_vbo = 0;
	gfx_smoke_ibo = 0;
	gfx_smoke_prog = 0;
	gfx_smoke_tex = 0;
	gfx_smoke_ready = false;
	gfx_init_done = false;
}


void gfx_Info()
{
	gfx_Init();

	if(gfx_init_done == false)
	{
		m_ConsPrint((char *)"gfx: pas de contexte GL courant");
		return;
	}

	m_ConsPrint((char *)"GL       : %s", gfx_caps.version);
	m_ConsPrint((char *)"Renderer : %s", gfx_caps.renderer);
	m_ConsPrint((char *)"GLSL     : %s", gfx_caps.glsl);
	m_ConsPrint((char *)"VBO %s  texture array %s  VAO %s",
		gfx_caps.has_vbo ? "oui" : "NON",
		gfx_caps.has_texture_array ? "oui" : "NON",
		gfx_caps.has_vao ? "oui" : "NON");
	m_ConsPrint((char *)"FBO %s  NPOT %s",
		gfx_caps.has_fbo ? "oui" : "NON",
		gfx_caps.has_npot ? "oui" : "NON");
	m_ConsPrint((char *)"tex max %d  layers max %d  units %d",
		gfx_caps.max_texture_size,
		gfx_caps.max_texture_layers,
		gfx_caps.max_texture_units);
	m_ConsPrint((char *)"socle %s", gfx_caps.ready ? "PRET" : "INDISPONIBLE");
}


//======================================================================
//	Garde d'etat
//
//	Le chemin moderne et le chemin fixed-function partagent la meme
//	machine a etats. Tout ce qu'on laisse trainer ici (buffer bind�,
//	attrib actif, programme en cours) casse le rendu legacy de la
//	frame suivante.
//======================================================================

void gfx_BeginModern()
{
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);

	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);
	glDisableClientState(GL_NORMAL_ARRAY);
}


void gfx_EndModern()
{
	GFX_UseProgram(0);

	// Crucial : un GL_ARRAY_BUFFER encore bind� ferait interpreter les
	// pointeurs clients du code legacy comme des offsets dans le buffer.
	GFX_BindBuffer(GL_ARRAY_BUFFER, 0);
	GFX_BindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

	glPopClientAttrib();
	glPopAttrib();
}


//======================================================================
//	Pont de matrices
//======================================================================

void gfx_GetMVP(float out_mvp[16])
{
	float	proj[16];
	float	modelview[16];
	int	col, row, k;
	float	sum;

	glGetFloatv(GL_PROJECTION_MATRIX, proj);
	glGetFloatv(GL_MODELVIEW_MATRIX, modelview);

	// Matrices colonne-majeures : M[colonne * 4 + ligne].
	for(col = 0; col < 4; col++)
	{
		for(row = 0; row < 4; row++)
		{
			sum = 0.0f;
			for(k = 0; k < 4; k++)
				sum += proj[k * 4 + row] * modelview[col * 4 + k];

			out_mvp[col * 4 + row] = sum;
		}
	}
}


//======================================================================
//	Compilation de programmes GLSL
//======================================================================

static GLuint gfx_CompileStage(GLenum stage, const char *src)
{
	GLuint	shader;
	GLint	status = 0;
	GLint	loglen = 0;
	char	log[1024];

	shader = GFX_CreateShader(stage);
	if(shader == 0)
		return 0;

	GFX_ShaderSource(shader, 1, &src, NULL);
	GFX_CompileShader(shader);
	GFX_GetShaderiv(shader, GL_COMPILE_STATUS, &status);

	if(status == GL_FALSE)
	{
		GFX_GetShaderInfoLog(shader, sizeof(log) - 1, &loglen, log);
		log[sizeof(log) - 1] = '\0';
		m_ConsPrint((char *)"gfx: compilation %s echouee",
			stage == GL_VERTEX_SHADER ? "vertex" : "fragment");
		m_ConsPrint((char *)"%s", log);
		GFX_DeleteShader(shader);
		return 0;
	}

	return shader;
}


GLuint gfx_BuildProgram(const char *vertex_src, const char *fragment_src)
{
	GLuint	vs;
	GLuint	fs;
	GLuint	prog;
	GLint	status = 0;
	GLint	loglen = 0;
	char	log[1024];

	if(gfx_Init() == false)
		return 0;

	vs = gfx_CompileStage(GL_VERTEX_SHADER, vertex_src);
	if(vs == 0)
		return 0;

	fs = gfx_CompileStage(GL_FRAGMENT_SHADER, fragment_src);
	if(fs == 0)
	{
		GFX_DeleteShader(vs);
		return 0;
	}

	prog = GFX_CreateProgram();
	GFX_AttachShader(prog, vs);
	GFX_AttachShader(prog, fs);
	GFX_LinkProgram(prog);
	GFX_GetProgramiv(prog, GL_LINK_STATUS, &status);

	// Les stages sont marques pour suppression : le programme les garde
	// en vie tant qu'il existe.
	GFX_DeleteShader(vs);
	GFX_DeleteShader(fs);

	if(status == GL_FALSE)
	{
		GFX_GetProgramInfoLog(prog, sizeof(log) - 1, &loglen, log);
		log[sizeof(log) - 1] = '\0';
		m_ConsPrint((char *)"gfx: link echoue");
		m_ConsPrint((char *)"%s", log);
		GFX_DeleteProgram(prog);
		return 0;
	}

	return prog;
}


//======================================================================
//	Test de fumee
//
//	Un quad texture dessine par dessus la scene, via VBO + shader.
//	Il valide d'un coup : chargement des entrees GL, compilation GLSL
//	1.20, VBO/IBO, attributs generiques, uniformes (dont une matrice),
//	texture array — et surtout que le rendu legacy survit a tout ca.
//======================================================================

typedef struct tag_gfxvertex
{
	float	x, y;
	float	u, v;

} gfxvertex_t;


static const char *gfx_smoke_vs =
	"#version 120\n"
	"attribute vec2 a_pos;\n"
	"attribute vec2 a_uv;\n"
	"uniform mat4 u_mvp;\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	v_uv = a_uv;\n"
	"	gl_Position = u_mvp * vec4(a_pos, 0.0, 1.0);\n"
	"}\n";

static const char *gfx_smoke_fs_array =
	"#version 120\n"
	"#extension GL_EXT_texture_array : require\n"
	"uniform sampler2DArray u_tex;\n"
	"uniform float u_layer;\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	gl_FragColor = texture2DArray(u_tex, vec3(v_uv, u_layer));\n"
	"}\n";

static const char *gfx_smoke_fs_2d =
	"#version 120\n"
	"uniform sampler2D u_tex;\n"
	"varying vec2 v_uv;\n"
	"void main()\n"
	"{\n"
	"	gl_FragColor = texture2D(u_tex, v_uv);\n"
	"}\n";


static void gfx_SmokeMakeTexture()
{
	// Deux couches 4x4 : citrouille et violet. Damier pour rendre
	// visible un eventuel probleme de coordonnees.
	byte	pixels[2 * 4 * 4 * 4];
	int	layer, y, x, i;

	i = 0;
	for(layer = 0; layer < 2; layer++)
	{
		for(y = 0; y < 4; y++)
		{
			for(x = 0; x < 4; x++)
			{
				hBool dark = ((x + y) & 1) ? true : false;

				if(layer == 0)
				{
					pixels[i++] = dark ? 150 : 255;
					pixels[i++] = dark ? 70 : 130;
					pixels[i++] = 20;
				}
				else
				{
					pixels[i++] = dark ? 90 : 150;
					pixels[i++] = 30;
					pixels[i++] = dark ? 130 : 200;
				}
				pixels[i++] = 255;
			}
		}
	}

	glGenTextures(1, &gfx_smoke_tex);

	if(gfx_caps.has_texture_array)
	{
		glBindTexture(GL_TEXTURE_2D_ARRAY_EXT, gfx_smoke_tex);
		GFX_TexImage3D(GL_TEXTURE_2D_ARRAY_EXT, 0, GL_RGBA, 4, 4, 2, 0,
			GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		glTexParameteri(GL_TEXTURE_2D_ARRAY_EXT, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D_ARRAY_EXT, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D_ARRAY_EXT, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D_ARRAY_EXT, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_2D_ARRAY_EXT, 0);
	}
	else
	{
		glBindTexture(GL_TEXTURE_2D, gfx_smoke_tex);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 4, 4, 0,
			GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glBindTexture(GL_TEXTURE_2D, 0);
	}
}


static hBool gfx_SmokeBuild()
{
	gfxvertex_t	verts[4];
	unsigned short	indices[6] = { 0, 1, 2, 0, 2, 3 };

	// Coordonnees directement en espace clip : le test ne depend ni de
	// la camera ni des matrices fixed-function. Coin haut droit.
	verts[0].x = 0.62f; verts[0].y = 0.60f; verts[0].u = 0.0f; verts[0].v = 0.0f;
	verts[1].x = 0.94f; verts[1].y = 0.60f; verts[1].u = 1.0f; verts[1].v = 0.0f;
	verts[2].x = 0.94f; verts[2].y = 0.92f; verts[2].u = 1.0f; verts[2].v = 1.0f;
	verts[3].x = 0.62f; verts[3].y = 0.92f; verts[3].u = 0.0f; verts[3].v = 1.0f;

	gfx_smoke_prog = gfx_BuildProgram(gfx_smoke_vs,
		gfx_caps.has_texture_array ? gfx_smoke_fs_array : gfx_smoke_fs_2d);

	if(gfx_smoke_prog == 0)
		return false;

	GFX_GenBuffers(1, &gfx_smoke_vbo);
	GFX_BindBuffer(GL_ARRAY_BUFFER, gfx_smoke_vbo);
	GFX_BufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

	GFX_GenBuffers(1, &gfx_smoke_ibo);
	GFX_BindBuffer(GL_ELEMENT_ARRAY_BUFFER, gfx_smoke_ibo);
	GFX_BufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

	GFX_BindBuffer(GL_ARRAY_BUFFER, 0);
	GFX_BindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

	gfx_SmokeMakeTexture();

	m_ConsPrint((char *)"gfx: chemin moderne operationnel (%s)",
		gfx_caps.has_texture_array ? "texture array" : "texture 2D");

	return true;
}


void gfx_DrawSmokeTest()
{
	float	mvp[16];
	float	scale;
	GLint	a_pos;
	GLint	a_uv;
	GLint	u_mvp;
	GLint	u_tex;
	GLint	u_layer;

	if(gfx_smoke.value == 0.0f)
		return;

	if(gfx_smoke_failed)
		return;

	if(gfx_Init() == false)
		return;

	if(gfx_caps.ready == false)
	{
		gfx_smoke_failed = true;
		return;
	}

	if(gfx_smoke_ready == false)
	{
		if(gfx_SmokeBuild() == false)
		{
			gfx_smoke_failed = true;
			return;
		}
		gfx_smoke_ready = true;
	}

	gfx_smoke_frame++;

	gfx_BeginModern();

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	glDisable(GL_LIGHTING);

	GFX_UseProgram(gfx_smoke_prog);

	// Matrice colonne-majeure : une pulsation d'echelle, juste pour
	// prouver que l'uniforme matriciel est bien pris en compte.
	scale = 0.85f + 0.15f * (float)sin((double)gfx_smoke_frame * 0.05);
	memset(mvp, 0, sizeof(mvp));
	mvp[0] = scale;
	mvp[5] = scale;
	mvp[10] = 1.0f;
	mvp[15] = 1.0f;

	u_mvp = GFX_GetUniformLocation(gfx_smoke_prog, "u_mvp");
	if(u_mvp >= 0)
		GFX_UniformMatrix4fv(u_mvp, 1, GL_FALSE, mvp);

	GFX_ActiveTexture(GL_TEXTURE0);

	if(gfx_caps.has_texture_array)
	{
		glBindTexture(GL_TEXTURE_2D_ARRAY_EXT, gfx_smoke_tex);

		u_layer = GFX_GetUniformLocation(gfx_smoke_prog, "u_layer");
		if(u_layer >= 0)
			GFX_Uniform1f(u_layer, ((gfx_smoke_frame / 60) % 2) ? 1.0f : 0.0f);
	}
	else
	{
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, gfx_smoke_tex);
	}

	u_tex = GFX_GetUniformLocation(gfx_smoke_prog, "u_tex");
	if(u_tex >= 0)
		GFX_Uniform1i(u_tex, 0);

	GFX_BindBuffer(GL_ARRAY_BUFFER, gfx_smoke_vbo);
	GFX_BindBuffer(GL_ELEMENT_ARRAY_BUFFER, gfx_smoke_ibo);

	a_pos = GFX_GetAttribLocation(gfx_smoke_prog, "a_pos");
	a_uv = GFX_GetAttribLocation(gfx_smoke_prog, "a_uv");

	if(a_pos >= 0)
	{
		GFX_EnableVertexAttribArray(a_pos);
		GFX_VertexAttribPointer(a_pos, 2, GL_FLOAT, GL_FALSE,
			sizeof(gfxvertex_t), (void *)0);
	}

	if(a_uv >= 0)
	{
		GFX_EnableVertexAttribArray(a_uv);
		GFX_VertexAttribPointer(a_uv, 2, GL_FLOAT, GL_FALSE,
			sizeof(gfxvertex_t), (void *)(2 * sizeof(float)));
	}

	glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, (void *)0);

	if(a_pos >= 0)	GFX_DisableVertexAttribArray(a_pos);
	if(a_uv >= 0)	GFX_DisableVertexAttribArray(a_uv);

	if(gfx_caps.has_texture_array)
		glBindTexture(GL_TEXTURE_2D_ARRAY_EXT, 0);
	else
		glBindTexture(GL_TEXTURE_2D, 0);

	gfx_EndModern();
}
