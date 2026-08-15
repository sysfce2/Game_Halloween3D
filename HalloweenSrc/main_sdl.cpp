
//#include "main_sdl.h"
#include "net_udp.h"
#include "alloween.h"

#ifdef H_MAC
#include <Carbon/Carbon.h>
#include <ApplicationServices/ApplicationServices.h>
#include "KMiscTools.h"
#endif

// For macOS bundle path detection when building with SDL (H_LINUX)
#if defined(__APPLE__) && defined(H_LINUX)
#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#include <unistd.h>
#endif

#define MAX_NAME	256
#define MAX_KEY		11


int 			videoFlags;
//const SDL_VideoInfo 	*videoInfo;
//enabled by farox
#ifdef H_LINUX
SDL_Window 		*sdlWindow = NULL;
SDL_GLContext		glContext = NULL;
#endif


#ifdef H_MAC
KWindow			*fenetre;
#endif

char	ErrorMessage[255];
hBool	done;
int	window;
char	NameText[260];
char	KeyText[260];
int	shareware;
hBool	gIsMultiplayer;
hBool	gIsServer;
int	gMultiMapID = 1;
hBool	gMainProcessDone;
int	shareware2;
int	window_id;
hBool	IsWaitKey = false;
int	GlobalTextureBind = -1;
int	GlobalEntities = 0;
// Les deux derniers sont des modes d'essai : deux fenetres cote a cote
// sur un seul ecran, pour voir un hote et un invite en meme temps.
// Ajoutes EN FIN, pour ne decaler aucun indice deja enregistre dans
// les configs des joueurs.
int	ScreenX[] = { 1280, 1600, 1920, 2560, 3840, 960, 640 };
int	ScreenY[] = { 720, 900, 1080, 1440, 2160, 540, 360 };
#define	VIDEOMODE_NB	7


float swapendf32( float floatValue )
{
   union mapUnion { unsigned char bytes[ 4 ]; float floatVal; } *mapping, newMapping;
   mapping = (union mapUnion *) &floatValue;
   newMapping.bytes[ 0 ] = mapping->bytes[ 3 ];
   newMapping.bytes[ 1 ] = mapping->bytes[ 2 ];
   newMapping.bytes[ 2 ] = mapping->bytes[ 1 ];
   newMapping.bytes[ 3 ] = mapping->bytes[ 0 ];
   return newMapping.floatVal;
}

void sys_AntiPirate()
{
	shareware = 1-shareware2;
}


// KEY stuff ===
void sys_GetKeyDatas()
{
	FILE	*f;
	int		i;
	char	c;

	memset(NameText,0,MAX_NAME);
	memset(KeyText,0,MAX_NAME);
	shareware = true;

	f = fopen("system/hkey.ini","r");
	if(!f)
		return;

	fscanf(f,"NAME: ");
	i=0;
	do
	{
		c = fgetc(f);
		if(c==0)
			return;
		if(c=='\n')
			break;
		NameText[i++] = c;
	}
	while(c!='\n');

	fscanf(f,"KEY: %s",KeyText);
	fclose(f);
}
// ===


// HKEY stuff

void key_CheckGame()
{
	if(key_IsValid(NameText,KeyText))
	{
		shareware2 = 56; //'56'; // 1
	}
	else
	{
		shareware2 = 55; //'55'; // 0
	}
	shareware2 -= 55; //'55';
}

int get_sum(int number)
{
	int sum = 0;

	while(number > 9)
	{
		sum = 0;
		while(number)
		{
			sum += (number % 10);
			number /= 10;
		}
		number = sum;
	}
	return number;
}

int key_IsValid(char *name, char *key)
{
	int		i1,i2;
        FILE		*f;
       
   	#ifdef H_MAC
        f = fopen(KMiscTools::makeFilePath("system\\textures\\systex\\h1m7\\lm_big_002.tga"), "rb");
        if(!f)
            return false;
        fclose(f);
        return true;
  	#endif
        

	if(!name || !key)
		return false;
	if(strlen(name) == 0 || strlen(key) == 0)
		return false;

	// lit le nom
	i2 = 0;
	for(i1=0 ; name[i1] ; i1++)
	{
		if(i1 >= MAX_NAME)
			break;
		i2 += name[i1];
	}
	i2 = get_sum(i2);
	if(i2 != key[0]-48)
		return false;

	// lit la clee
	i2 = 0;
	for(i1=0 ; i1<MAX_KEY ; i1++)
	{
		i2 += key[i1];
	}
	i2 = get_sum(i2);
#ifdef DEMO_GAME
	if(i2 == key[5]-48)
#else
	if(i2 == key[MAX_KEY]-48)
#endif
		return true;
	return false;
}



hBool sys_RegisterWindow(char* title)
{
	return true;
}

hBool sys_CreateWindow(char* title, int width, int height, int bits)
{
	return true;
}

void sys_KillWindow()
{
}

hBool sys_CreateGL(int width, int height, int bits)
{
#ifdef H_MAC
	bool res;

	fenetre = new KWindow;

	// Get actual screen size on Mac and use it instead of hardcoded values
	int screenWidth, screenHeight;
	KMiscTools::getMainScreenSize(&screenWidth, &screenHeight);

	printf("=== sys_CreateGL MAC ===\n");
	printf("Requested: %dx%d\n", width, height);
	printf("Screen size from Mac: %dx%d\n", screenWidth, screenHeight);
	printf("videomode.value: %d\n", (int)videomode.value);
	printf("Original ScreenX[%d]=%d, ScreenY[%d]=%d\n",
		(int)videomode.value, ScreenX[(int)videomode.value],
		(int)videomode.value, ScreenY[(int)videomode.value]);

	// Override the current videomode with actual screen dimensions
	// This ensures all rendering uses the correct screen size
	ScreenX[(int)videomode.value] = screenWidth;
	ScreenY[(int)videomode.value] = screenHeight;

	printf("Updated ScreenX[%d]=%d, ScreenY[%d]=%d\n",
		(int)videomode.value, ScreenX[(int)videomode.value],
		(int)videomode.value, ScreenY[(int)videomode.value]);

	if(fullscreen.value)
	{
		res = fenetre->createGameWindow(	screenWidth,
											screenHeight,
											(int)(colordepth.value),
											false,
											NAME);
	}
	else
	{
		res = fenetre->createGameWindow(	screenWidth,
											screenHeight,
											(int)(colordepth.value),
											true,
											NAME);
	}

	return res;

#elif defined(H_LINUX)
   	if(SDL_Init( SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER ) < 0)
	{
	    m_ConsPrint("SDL_Initialization failed: %s\n", SDL_GetError());
	    return false;
	}

	// Initialize game controller
	IN_InitGameController();

	// Note: On macOS with native windows, screen dimensions are set by
	// OpenGLRenderer::resizeWithWidth:AndHeight: based on actual view size.
	// This avoids using full display dimensions that would extend under the dock.

        SDL_GL_SetAttribute( SDL_GL_DEPTH_SIZE, 24 );
        SDL_GL_SetAttribute( SDL_GL_DOUBLEBUFFER, 1 );
        SDL_GL_SetAttribute( SDL_GL_STENCIL_SIZE, 0 );
        SDL_GL_SetAttribute( SDL_GL_ALPHA_SIZE, 0 );
        SDL_GL_SetAttribute( SDL_GL_BUFFER_SIZE, (int)(colordepth.value) );

    	videoFlags = SDL_WINDOW_OPENGL;
        if(fullscreen.value)
    	{
    		videoFlags |= SDL_WINDOW_FULLSCREEN;
	}

    	// create SDL window
    	sdlWindow = SDL_CreateWindow(NAME,
    		SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
    		ScreenX[(int)videomode.value],
    		ScreenY[(int)videomode.value],
    		videoFlags);

    	if (!sdlWindow)
	{
	    m_ConsPrint("Window creation failed: %s\n", SDL_GetError());
	    return false;
	}

	glContext = SDL_GL_CreateContext(sdlWindow);
		
	return true;
#endif

#ifdef H_WINDOWS

    	// Fetch the video info
    	videoInfo = SDL_GetVideoInfo();

    	if(!videoInfo)
	{
	    fprintf( stderr, "Video query failed: %s\n",
		     SDL_GetError( ) );
	    return false;
	}

    	// the flags to pass to SDL_SetVideoMode
    	videoFlags  = SDL_OPENGL;          /* Enable OpenGL in SDL */
    	videoFlags |= SDL_GL_DOUBLEBUFFER; /* Enable double buffering */
    	videoFlags |= SDL_HWPALETTE;       /* Store the palette in hardware */
    	videoFlags |= SDL_RESIZABLE;       /* Enable window resizing */
    	if(fullscreen.value)
    	{
    		videoFlags |= SDL_FULLSCREEN;       /* Enable window resizing */
	}

    /* This checks to see if surfaces can be stored in memory */
    if ( videoInfo->hw_available )
    {
	videoFlags |= SDL_HWSURFACE;
    }
    else
    {
	videoFlags |= SDL_SWSURFACE;
        m_ConsPrint("No Hardware Accelerated Graphic mode found.. quiting\n");
        sys_end();
        return false;
    }

    /* This checks if hardware blits can be done */
    if ( videoInfo->blit_hw )
	videoFlags |= SDL_HWACCEL;

    /* Sets up OpenGL double buffering */
    SDL_GL_SetAttribute( SDL_GL_DOUBLEBUFFER, 1 );

    	// get a SDL surface
    	surface = SDL_SetVideoMode(	ScreenX[(int)videomode.value],
     				ScreenY[(int)videomode.value],
				(int)colordepth.value,
				videoFlags );

	//SDL_EnableUNICODE(1);

    	// Verify there is a surface
    	if ( !surface )
	{
	    m_ConsPrint("Video mode set failed: %s\n", SDL_GetError( ) );
	    return false;
	}

	SDL_WM_SetCaption(NAME, NULL);

	return true;
#endif
}

void sys_KillGL()
{
#ifdef H_MAC
	if(fenetre)
	{
		fenetre->terminate();
		delete fenetre;
		fenetre = NULL;
	}
#else
	if (glContext) {
		SDL_GL_DeleteContext(glContext);
		glContext = NULL;
	}
	if (sdlWindow) {
		SDL_DestroyWindow(sdlWindow);
		sdlWindow = NULL;
	}
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
#endif
}

void sys_killVID()
{
	if(gIsServer && net_dedicated.value)
		return;

	IsConsoleActive = false;

	if(gIsMultiplayer && gIsServer && net_dedicated.value)
		return;

	sys_KillGL();
	IN_UnInit();
	ds_Cleanup();
	sys_KillWindow();
}

int sys_setVID()
{
	if(gIsServer && net_dedicated.value)
		return true;

	// Bornage du mode video.
	//
	// Il s'arretait a 4, et ramenait tout le reste a 2, c'est-a-dire au
	// plein ecran : les deux modes fenetres ajoutes pour l'essai a deux
	// instances etaient donc silencieusement annules.
	if(videomode.value < 0) videomode.value = 0;
	if(videomode.value >= VIDEOMODE_NB) videomode.value = 2;

	if(!sys_CreateGL(ScreenX[(int)videomode.value],ScreenY[(int)videomode.value],(int)colordepth.value))
	{
		m_ConsPrint("CreateGLWindow FAILED");
		return false;
	}

	sys_CreateWindow(NAME,ScreenX[(int)videomode.value],ScreenY[(int)videomode.value],(int)colordepth.value);

	if(!gl_InitGL())
	{
		sys_KillGL();
		game_QuitMessage("gl_InitGL Failed.");
		return false;
	}

	if(!IN_Init())
	{
		game_QuitMessage("di_IniDInput FAILED");
		sys_KillGL();
		return false;
	}

	if(!ds_Init())
	{
		m_ConsPrint("No sound available\n");
		soundsys.value = false;
	}
	ds_LoadSounds();
	ds_AdjustSoundVolumes();
	ds_AdjustMusicVolumes();
	
	sys_setGamma(gamma_.value);
	return true;
}

/*
 *	Appliquer un reglage video SANS detruire le contexte OpenGL.
 *
 *	L'ancien chemin refaisait la fenetre : sys_killVID puis sys_setVID.
 *	Detruire le contexte detruit AUSSI tout ce que la carte tient pour
 *	nous : textures, nuanceurs, tampons de sommets. Le moteur, lui,
 *	gardait ses numeros. Il continuait donc a demander des ressources
 *	qui n'existaient plus, et le manoir revenait en aplat orange.
 *
 *	im_ReloadTextures rechargeait bien les images du moteur, mais rien
 *	ne rechargeait celles des blocs, ni la quinzaine de nuanceurs, ni
 *	les tampons de chaque morceau de carte. Et meme rechargees, les
 *	images ne retombaient pas forcement sur les memes numeros.
 *
 *	Recenser toutes ces ressources et les rebatir une par une, c'est une
 *	liste qu'il faudrait tenir a jour a chaque nouveau nuanceur. SDL2
 *	sait redimensionner une fenetre et basculer en plein ecran sans rien
 *	detruire : c'est le probleme entier qui disparait.
 *
 *	La profondeur de couleur, elle, se fixe a la creation du contexte.
 *	Elle ne peut donc plus changer en cours de route, et c'est sans
 *	consequence : plus personne ne joue en 16 bits.
 */
hBool sys_AppliqueVideo()
{
#if defined(H_LINUX)
	int	l, h;

	if(sdlWindow == NULL)
		return false;

	if(videomode.value < 0) videomode.value = 0;
	if(videomode.value >= VIDEOMODE_NB) videomode.value = 2;

	l = ScreenX[(int)videomode.value];
	h = ScreenY[(int)videomode.value];

	// On quitte le plein ecran AVANT de redimensionner : une fenetre
	// plein ecran ignore la taille qu'on lui donne.
	SDL_SetWindowFullscreen(sdlWindow, 0);

	SDL_SetWindowSize(sdlWindow, l, h);
	SDL_SetWindowPosition(sdlWindow,
		SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

	if(fullscreen.value)
		SDL_SetWindowFullscreen(sdlWindow, SDL_WINDOW_FULLSCREEN);

	// La taille en PIXELS, pas en points : sur un ecran retina les deux
	// different d'un facteur deux, et le viewport se compte en pixels.
	SDL_GL_GetDrawableSize(sdlWindow, &l, &h);

	gl_ReSizeGLScene(l, h);
	gl_ChangeFOV(fov.value);
	sys_setGamma(gamma_.value);

	return true;
#else
	sys_killVID();

	if(!sys_setVID())
		return false;

	gl_SetFog();
	im_ReloadTextures();
	return true;
#endif
}

void sys_RestartVID()
{
	sys_killVID();
	if(!sys_setVID())
	{
		ProgramState = PS_QUIT;
		return;
	}

	// remet la musique en route
	if(gNbTrack >= 8  && gNbTrack <= 11)
		game_LaunchPresMusic();
	else
		ds_LoadStreamWAVE(game_GetMusicString((int)music_track.value));

        ds_AdjustSoundVolumes();
        ds_AdjustMusicVolumes();
        
	//et recharge les textures
	im_ReloadTextures();
}

void sys_end()
{
	// le gamma de l'ecran par defaut est rï¿½tablit
	//SetDeviceGammaRamp(hDC,gGammaRamp);

	// Save config before quitting
	char path[255];
	sprintf(path, "%s%s", SYSDIR, CONFIG);
	cons_SaveConfig(path);

	sys_setGamma(1);

	Gun1LaunchedFaceList = liste_Delete(Gun1LaunchedFaceList);
	Gun3FaceList = liste_Delete(Gun3FaceList);

	sys_killVID();

	// La partie en reseau se ferme TOUJOURS, drapeau ou pas.
	//
	// Ce bloc etait conditionne a gIsMultiplayer, que les menus
	// n'arment plus depuis qu'il a fallu le retirer pour empecher le
	// jeu de mourir en entrant en partie. Fermer la fenetre laissait
	// donc le socket ouvert et n'avertissait ni les autres joueurs ni
	// le serveur de rendez-vous : la partie restait affichee sur le
	// lobby avec un code mort.
	//
	// net_udp_Ferme ne fait rien s'il n'y a rien a fermer.
	net_udp_Ferme();

	if(gIsMultiplayer)
	{
		if(gIsServer)
			sv_Destroy();
		else
			cl_Destroy();
	}

	IN_CloseGameController();
	IN_UnInit();
	cons_UninitConsole();

	if(ErrorMessage[0] != '\0') {
		printf(ErrorMessage);
	}

#ifdef H_MAC
	return; // no exit(0); on MacOS
#else
	SDL_Quit();
#endif
	
	exit(0);
}

void LoadingError(char *message)
{
	m_ConsPrint("%s\n", message);
	sys_end();
}

void w32_setGammaRamp(unsigned short *newgammaramp)
{
	//hBool res;
	//res = SetDeviceGammaRamp(hDC,newgammaramp);
	//m_ConsPrint("Gamma : %d\n",(int)res);
}

long Min(long a, long b)
{
    if(a < b)
        return a;
    return b;
}

long Max(long a, long b)
{
    if(a > b)
        return a;
    return b;
}

void sys_setGamma(float gamma)
{
	int		i;
	double		div;

#ifdef H_WIN
	unsigned short	gammaramp[3*256];
	int		value;
	hBool		res;
#endif

#ifdef H_MAC
  	float		fvalue;
   	CGGammaValue 	RedTable[256];
    CGGammaValue 	GreenTable[256];
    CGGammaValue 	BlueTable[256];
#endif

//	if(fullscreen.value == false)
//		return;
                
#ifdef H_MAC
    div = 1.0/256.0;
	for(i=0 ; i<256 ; i++)
	{
		fvalue = Min(65535.0,Max(0,pow((double)i*div,(double)gamma)*65535.0)) / 65535.0f;         
                RedTable[i] = fvalue;
                GreenTable[i] = fvalue;
                BlueTable[i] = fvalue;
	}
        CGSetDisplayTransferByTable( 0, 256, RedTable, GreenTable, BlueTable);
#endif                
      
#ifdef H_WINDOWS
	//res = GetDeviceGammaRamp(hDC, gammaramp);
	div = 1/256.0f;
	for(i=0 ; i<256 ; i++)
	{
		//value = (int)min(65535.0,max(0,pow((double)i*div,gamma)*65535.0));
		//m_ConsPrint("%d\n",value);
		//gammaramp[i+512] = gammaramp[i+256] = gammaramp[i] = value;
	}
	//res = SetDeviceGammaRamp(hDC,gammaramp);
#endif

#ifdef H_LINUX

#endif

	m_ConsPrint("Gamma set to : %f\n",(float)gamma);
}


bool warpmouse = false;
bool grabbing = false;

// La fenetre a-t-elle le focus, et a-t-on volontairement rendu la
// souris ? Deux choses differentes : on rend la souris pour aller
// ailleurs, et on la reprend en revenant.
static hBool	gFenetreActive = true;
static hBool	gSourisRendue = false;

bool sys_GameEvent(bool filtermouse)
{
#ifdef H_MAC

	IN_ReadMouse();
	IN_ReadKeyboard();
	if(fenetre)
	{
		if(fenetre->isQuit() == true)
			return false;
	}
	if(ProgramState == PS_QUIT)
		return false;
	return true;

#else
	SDL_Event event;

	while(SDL_PollEvent(&event))
	{
		switch(event.type)
		{
			case SDL_WINDOWEVENT:
				if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
				{
					printf("active app false");
					gFenetreActive = false;

					// Sinon Command reste enfoncee a vie.
					IN_OublieTouches();
				}
				else if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
				{
					printf("active app true");
					gFenetreActive = true;

					// Revenir sur la fenetre rend la visee : c'est
					// injouable autrement, et c'est aussi ce qu'on
					// attend de n'importe quel jeu.
					gSourisRendue = false;
					IN_OublieTouches();
				}
			break;

			case SDL_KEYUP:
			IN_SetKeyboard(event.key.keysym.sym, false);
			break;

			case SDL_KEYDOWN:
			//SDL_EnableUNICODE(1);

/*
			m_ConsPrint("key code: %d Unicode: %d Symbol: %d  Name: %s\n", 
					(int)event.key.keysym.scancode, 
					(int)event.key.keysym.unicode, 
					(int)event.key.keysym.sym, 
					SDL_GetKeyName( event.key.keysym.sym )
					);
*/

			IN_SetKeyboard(event.key.keysym.sym, true);
			break;

			case SDL_MOUSEBUTTONDOWN:
			// Cliquer reprend la visee, y compris sur la MEME fenetre.
			//
			// Le verrou ne sautait que sur FOCUS_GAINED, un evenement qui
			// ne vient jamais quand la fenetre n'a jamais cesse d'etre au
			// premier plan : apres Command, on ne pouvait revenir au jeu
			// qu'en passant par une autre fenetre puis en revenant.
			//
			// Ce clic la est AVALE : il sert a reprendre la main, pas a
			// tirer, et un coup de feu parti en revenant au jeu serait une
			// surprise desagreable.
			if(gFenetreActive && gSourisRendue)
			{
				gSourisRendue = false;
				IN_OublieTouches();
				break;
			}

			switch(event.button.button)
			{
				case SDL_BUTTON_LEFT:
				IN_SetMouseButons(1);
				break;

				case SDL_BUTTON_MIDDLE:
				IN_SetMouseButons(2);
				break;

				case SDL_BUTTON_RIGHT:
				IN_SetMouseButons(3);
				break;
			}
			break;

			case SDL_MOUSEBUTTONUP:
			switch(event.button.button)
			{
				case SDL_BUTTON_LEFT:
				IN_SetMouseButons(-1);
				break;

				case SDL_BUTTON_MIDDLE:
				IN_SetMouseButons(-2);
				break;

				case SDL_BUTTON_RIGHT:
				IN_SetMouseButons(-3);
				break;
			}
			break;

			case SDL_MOUSEMOTION:
			// Souris rendue : on ne la suit plus.
			//
			// Quitter le mode relatif arrete les deltas verrouilles, pas
			// les evenements de deplacement : le pointeur pouvait sortir
			// de la fenetre pendant que la vue continuait de pivoter avec
			// lui. Rendre la souris doit rendre AUSSI la visee.
			if(gSourisRendue || !gFenetreActive)
				break;

		//	printf("Mouse(%d, %d) (%d, %d)\n",
		//				event.motion.x,
		//				event.motion.y,
		//				event.motion.xrel,
		//				event.motion.yrel);

#ifdef H_LINUX
				if (!filtermouse)
				{
					warpmouse = true;
					IN_MouseGetOffet(event.motion.x, event.motion.y, event.motion.xrel, event.motion.yrel);
				}
#else
			IN_MouseGetOffet(event.motion.x, event.motion.y, event.motion.xrel, event.motion.yrel);
#endif
			break;

			case SDL_QUIT:
			return false;

			case SDL_CONTROLLERDEVICEADDED:
			m_ConsPrint("Controller connected\n");
			IN_InitGameController();
			break;

			case SDL_CONTROLLERDEVICEREMOVED:
			m_ConsPrint("Controller disconnected\n");
			IN_CloseGameController();
			break;

			case SDL_CONTROLLERBUTTONDOWN:
			IN_SetControllerButton(event.cbutton.button, true);
			break;

			case SDL_CONTROLLERBUTTONUP:
			IN_SetControllerButton(event.cbutton.button, false);
			break;

			case SDL_CONTROLLERAXISMOTION:
			IN_SetControllerAxis(event.caxis.axis, event.caxis.value);
			break;

			default:
			break;
		}
	}
	return true;
	#endif
}

const GLfloat EDGE = 50.0;
const GLfloat SQR3 = sqrt(3);
const GLfloat SQR6 = sqrt(6);

void display()
{
	/*
	GLfloat vertices[4][3] = { {0.0, 0.0, 0.0}, {EDGE, 0.0, 0.0}, {EDGE/2, EDGE*SQR3/2, 0.0}, {EDGE/2, EDGE*SQR3/6, EDGE*SQR6/3} };
	GLfloat colors[4][3] = { {1.0, 1.0, 0.5}, {0.5, 1.0, 0.5}, {0.5, 0.8, 0.5}, {0.5, 0.5, 1.0} };
	
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	
	glBegin(GL_TRIANGLES);
	//divide_triangle(vertices, colors);
	glEnd();
	glFlush();
	*/
	
	if(GameProcess())
	{
	//	break;
	}
	if(sys_GameEvent() == false)
	{
		GameProcess();
//		break;
	}
	gl_SwapBuffer();
	ds_PlayBuffer();
	
}

void MACStarter()
{
	//main_Alternate(0, NULL);
	
	m_ConsPrint("Start game Halloween()\n");

#ifdef H_LINUX
	SDL_Init(SDL_INIT_TIMER);
#endif
	
#ifdef H_MAC
	KMiscTools::initMiscTools(GAMEVERSION_LITE);
#endif
	
	memset(ErrorMessage,0,255);
	
	WorldColorR = 1;
	WorldColorG = 1;
	WorldColorB = 1;
	
	// Les parties livrees avec le jeu sont reprises dans le dossier de
	// l'utilisateur, une fois pour toutes.
	sys_RepriseSauvegardes();

	// Doit preceder m_InitConsole, qui charge la config.
	dev_RegisterVars();

	if(!m_InitConsole())
	{
		game_QuitMessage("m_InitConsole FAILED");
		//goto ending;
		return;
	}
	
	key_CheckGame();
	gIsMultiplayer = false;
	sys_AntiPirate();
	if(shareware)
	{
	}
	else
	{
	}
	
	if(!sys_setVID())
	{
		m_ConsPrint("Failed to set the video mode\n");
		//goto ending;
		return;
	}
	
	if(!im_Init())
	{
		LoadingError("im_Init FAILED!!");
	}
	
//	ProgramState = PS_DEBUG;//PS_LOADING;
	ProgramState = PS_LOADING;
}

bool MACLoop()
{
	if(GameProcess())
	{
		return false;
	}
	if(sys_GameEvent() == false)
	{
		GameProcess();
		return false;
	}
	gl_SwapBuffer();
	ds_PlayBuffer();
	return true;
}

void MACend()
{
	sys_end();
}


//by farox
#ifdef H_LINUX
int main(int argc, char **argv)
{
	// On macOS, when running from app bundle, change to Resources folder
#ifdef __APPLE__
	CFBundleRef mainBundle = CFBundleGetMainBundle();
	if(mainBundle)
	{
		CFURLRef resourcesURL = CFBundleCopyResourcesDirectoryURL(mainBundle);
		if(resourcesURL)
		{
			char path[PATH_MAX];
			if(CFURLGetFileSystemRepresentation(resourcesURL, TRUE, (UInt8*)path, PATH_MAX))
			{
				chdir(path);
				printf("Changed working directory to: %s\n", path);
			}
			CFRelease(resourcesURL);
		}
	}
#endif

	m_ConsPrint("main()\n");

	SDL_Init(SDL_INIT_TIMER);
	
	#ifdef H_MAC
		KMiscTools::initMiscTools(GAMEVERSION_LITE);
	#endif

	memset(ErrorMessage,0,255);

	WorldColorR = 1;
	WorldColorG = 1;
	WorldColorB = 1;

	// Les parties livrees avec le jeu sont reprises dans le dossier de
	// l'utilisateur, une fois pour toutes.
	sys_RepriseSauvegardes();

	// Doit preceder m_InitConsole, qui charge la config.
	dev_RegisterVars();

	if(!m_InitConsole())
	{
		game_QuitMessage("m_InitConsole FAILED");
		goto ending;
	}

	// Options de fenetre, lues AVANT tout le reste.
	//
	// Les cvars ne conviennent pas ici : elles sortent d'un fichier de
	// configuration partage par toutes les instances, et la fenetre est
	// creee bien avant que les commandes « + » soient jouees. Pour
	// lancer deux jeux cote a cote sur une meme machine, il faut donc
	// pouvoir le dire sur la ligne de commande.
	//
	//   -videomode 5   960x540      -videomode 6   640x360
	//   -fenetre       pas de plein ecran
	{
		int	k;

		for(k = 1; k < argc; k++)
		{
			if(strcmp(argv[k], "-fenetre") == 0)
				fullscreen.value = 0.0f;
			else if(strcmp(argv[k], "-videomode") == 0 && k + 1 < argc)
			{
				int	v = atoi(argv[k + 1]);

				if(v >= 0 && v < VIDEOMODE_NB)
					videomode.value = (float)v;
			}
		}
	}

	key_CheckGame();
	gIsMultiplayer = false;
	sys_AntiPirate();
	if(shareware)
	{
	}
	else
	{
	}

	if(!sys_setVID())
	{
		m_ConsPrint("Failed to set the video mode\n");
		goto ending;
	}

	if(!im_Init())
	{
		LoadingError("im_Init FAILED!!");
	}
        
	ProgramState = PS_LOADING;

/*
	if(gIsServer && net_dedicated.value)
	{
		gMainProcessDone = false;
		while(!gMainProcessDone)
		{
			gMainProcessDone = GameProcess();
		}
		goto ending;
	}
*/

//	fenetre->terminate();
//	delete fenetre;
//	fenetre = NULL;

	//glutMainLoop();
	
	
	// Commandes passees en ligne d'arguments, convention Quake :
	// tout argument commencant par « + » est joue comme s'il avait ete
	// tape dans la console, une fois le jeu pret.
	//
	//   Halloween\ 3D +hostnet
	//   Halloween\ 3D "+joincode ABC234"
	//
	// La console ne peut pas etre pilotee autrement que par le clavier
	// de la fenetre : sans cela, ni essai automatique, ni serveur lance
	// par un script.
	{
		int	i;

		for(i = 1; i < argc; i++)
		{
			if(argv[i][0] != '+')
				continue;

			m_ConsPrint((char *)"argument: %s\n", argv[i] + 1);
			m_ConsoleFindCommand(argv[i] + 1);
		}
	}

	while(1)
	{
		if(GameProcess())
		{
			break;
		}
		if(sys_GameEvent(false) == false)
		{
			GameProcess();
			break;
		}
#ifdef H_LINUX
		// mousegrab 0 : la souris reste libre (mode dev, on joue a la
		// manette et on garde la main sur le reste du bureau).
		// Command rend la souris.
		//
		// En jeu la souris est capturee : elle ne sort pas de la
		// fenetre, ce qui est indispensable pour viser mais interdit
		// d'aller cliquer ailleurs. Pour essayer le multijoueur a deux
		// fenetres sur une seule machine, il faut pouvoir passer de
		// l'une a l'autre.
		//
		// Command plutot qu'Echap : Echap ouvre le menu de pause, et
		// Command est deja la touche du systeme pour tout ce qui
		// concerne les fenetres.
		{
			hBool	cmd = IN_IsPressed(SDL_SCANCODE_LGUI)
				|| IN_IsPressed(SDL_SCANCODE_RGUI);

			// Command rend la souris, et cela TIENT.
			//
			// Relacher la touche ne suffit pas a la reprendre : elle
			// serait rattrapee avant qu'on ait pu cliquer ailleurs. Le
			// verrou ne saute qu'en revenant sur la fenetre.
			if(cmd)
				gSourisRendue = true;

			if(grabbing && (gSourisRendue || !gFenetreActive))
			{
				SDL_SetRelativeMouseMode(SDL_FALSE);
				SDL_ShowCursor(SDL_ENABLE);
				grabbing = false;
			}

			// Et la fenetre active reprend la visee. Sans cela le jeu
			// est injouable : la souris glisse hors de l'ecran au
			// premier mouvement un peu vif.
			if(ProgramState == PS_GAME && !grabbing && mousegrab.value
				&& gFenetreActive && !gSourisRendue)
			{
				SDL_SetRelativeMouseMode(SDL_TRUE);
				SDL_ShowCursor(SDL_DISABLE);
				grabbing = true;
			}
		}

		if(ProgramState != PS_GAME && grabbing)
		{
			SDL_SetRelativeMouseMode(SDL_FALSE);
			grabbing = false;
		}
		// On ne recentre le curseur QUE si la souris est prise.
		//
		// Ce recentrage est independant du mode relatif : il replace le
		// pointeur au milieu de la fenetre a chaque image, ce qui est
		// exactement ce qu'il faut pour viser sans jamais buter sur un
		// bord. Mais relacher le mode relatif ne l'arretait pas : le
		// curseur systeme reapparaissait, et se faisait aussitot
		// ramener au centre. On voyait la fleche, on ne pouvait pas la
		// deplacer.
		if(warpmouse && grabbing && ProgramState == PS_GAME
			&& mousegrab.value)
		{
			int centerx = ScreenX[(int)videomode.value] / 2;
			int centery = ScreenY[(int)videomode.value] / 2;
			SDL_WarpMouseInWindow(sdlWindow, centerx, centery);
			if(sys_GameEvent(true) == false)
			{
				GameProcess();
				break;
			}
			warpmouse = false;
		}
#endif
		gl_SwapBuffer();
		ds_PlayBuffer();
	}

	
ending:

	sys_end();
	return 0;
}

#endif // H_LINUX
