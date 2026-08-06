/********************************************************
 *		Halloween - gfx : socle de rendu moderne	*
 *							*
 *	Chemin VBO + shaders GLSL 1.20, concu pour	*
 *	coexister avec le rendu fixed-function legacy.	*
 *	Voir ROADMAP.md, phase 0.			*
 ********************************************************/

#ifndef GFX_INCLUDED
#define GFX_INCLUDED

#include "alloween.h"

#ifdef __APPLE__
#include <OpenGL/glext.h>
#else
#include <GL/glext.h>
#endif


// Tokens EXT_texture_array : absents de certains glext.h anciens.
#ifndef GL_TEXTURE_2D_ARRAY_EXT
#define GL_TEXTURE_2D_ARRAY_EXT			0x8C1A
#endif
#ifndef GL_MAX_ARRAY_TEXTURE_LAYERS_EXT
#define GL_MAX_ARRAY_TEXTURE_LAYERS_EXT		0x88FF
#endif


//======================================================================
//	Points d'entree GL au dela de la 1.1
//
//	Sur macOS le framework exporte tout jusqu'a la 2.1 : on prend
//	l'adresse directement. Ailleurs (surtout Windows, dont les entetes
//	s'arretent a la 1.1) on resout au runtime.
//======================================================================

//	Les entetes OpenGL d'Apple ne fournissent aucun typedef PFNGL* :
//	on declare nos propres signatures, ce qui a l'avantage d'etre
//	identique sur les trois plateformes.

#define GFX_GL_FUNCS \
	X(void,   GenBuffers,			(GLsizei n, GLuint *buffers)) \
	X(void,   BindBuffer,			(GLenum target, GLuint buffer)) \
	X(void,   BufferData,			(GLenum target, GLsizeiptr size, const void *data, GLenum usage)) \
	X(void,   BufferSubData,		(GLenum target, GLintptr offset, GLsizeiptr size, const void *data)) \
	X(void,   DeleteBuffers,		(GLsizei n, const GLuint *buffers)) \
	X(GLuint, CreateShader,			(GLenum type)) \
	X(void,   ShaderSource,			(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length)) \
	X(void,   CompileShader,		(GLuint shader)) \
	X(void,   GetShaderiv,			(GLuint shader, GLenum pname, GLint *params)) \
	X(void,   GetShaderInfoLog,		(GLuint shader, GLsizei bufsize, GLsizei *length, GLchar *log)) \
	X(void,   DeleteShader,			(GLuint shader)) \
	X(GLuint, CreateProgram,		(void)) \
	X(void,   AttachShader,			(GLuint program, GLuint shader)) \
	X(void,   LinkProgram,			(GLuint program)) \
	X(void,   GetProgramiv,			(GLuint program, GLenum pname, GLint *params)) \
	X(void,   GetProgramInfoLog,		(GLuint program, GLsizei bufsize, GLsizei *length, GLchar *log)) \
	X(void,   UseProgram,			(GLuint program)) \
	X(void,   DeleteProgram,		(GLuint program)) \
	X(GLint,  GetUniformLocation,		(GLuint program, const GLchar *name)) \
	X(void,   Uniform1i,			(GLint location, GLint v0)) \
	X(void,   Uniform1f,			(GLint location, GLfloat v0)) \
	X(void,   Uniform3fv,			(GLint location, GLsizei count, const GLfloat *value)) \
	X(void,   Uniform4fv,			(GLint location, GLsizei count, const GLfloat *value)) \
	X(void,   UniformMatrix4fv,		(GLint location, GLsizei count, GLboolean transpose, const GLfloat *value)) \
	X(GLint,  GetAttribLocation,		(GLuint program, const GLchar *name)) \
	X(void,   EnableVertexAttribArray,	(GLuint index)) \
	X(void,   DisableVertexAttribArray,	(GLuint index)) \
	X(void,   VertexAttribPointer,		(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer)) \
	X(void,   ActiveTexture,		(GLenum texture)) \
	X(void,   TexImage3D,			(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLsizei depth, GLint border, GLenum format, GLenum type, const void *pixels))

#define X(ret, name, args)	typedef ret (*GFXPFN_##name) args; \
				extern GFXPFN_##name GFX_##name;
GFX_GL_FUNCS
#undef X


//======================================================================
//	Capacites detectees au runtime
//======================================================================

typedef struct tag_gfxcaps
{
	hBool	ready;			// socle initialise et utilisable
	int	gl_major;
	int	gl_minor;
	char	version[128];
	char	renderer[128];
	char	glsl[64];
	hBool	has_vbo;
	hBool	has_texture_array;
	hBool	has_vao;
	hBool	has_npot;
	hBool	has_fbo;
	int	max_texture_size;
	int	max_texture_layers;
	int	max_texture_units;

} gfxcaps_t;

extern gfxcaps_t	gfx_caps;


//======================================================================
//	API
//======================================================================

// Initialisation paresseuse : appelable a chaque frame, ne fait le
// travail qu'une fois. Evite d'avoir a trouver un point d'init commun
// aux trois plateformes (Cocoa / SDL / WGL).
hBool	gfx_Init();
void	gfx_Shutdown();

// Affiche les capacites dans la console de jeu.
void	gfx_Info();

// Garde d'etat : encadre TOUT dessin passant par le chemin moderne.
// Sauve l'etat fixed-function, puis le restaure — sans ca, le rendu
// legacy de la frame suivante part en vrille (buffer encore bind�,
// attribs encore actifs, programme encore en cours).
void	gfx_BeginModern();
void	gfx_EndModern();

// Compilation d'un programme GLSL. Renvoie 0 en cas d'echec, apres
// avoir loggue le journal du compilateur dans la console.
GLuint	gfx_BuildProgram(const char *vertex_src, const char *fragment_src);

// Pont de matrices : recupere projection * modelview telles que le
// chemin fixed-function vient de les poser. Le rendu moderne partage
// ainsi exactement la camera du moteur, sans dupliquer son code.
// A appeler avant gfx_BeginModern.
void	gfx_GetMVP(float out_mvp[16]);

// Test de fumee : dessine un quad texture via VBO + shader par dessus
// la scene. Sert a prouver que les deux chemins de rendu cohabitent.
// Pilote par la cvar gfxsmoke.
void	gfx_DrawSmokeTest();

#endif // GFX_INCLUDED
