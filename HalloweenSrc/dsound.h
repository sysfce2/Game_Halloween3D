#ifndef DSOUND_INCLUDED
#define DSOUND_INCLUDED

#include "alloween.h"
#include "bspfile.h"

#ifdef __APPLE__
#include <OpenAL/al.h>
#include <OpenAL/alc.h>
#else
#include <AL/al.h>
#include <AL/alc.h>
#endif

typedef struct {
	float x, y, z;
} AL_3DVECTOR;

typedef struct SNDOBJTAG
{
	int					nChannel;
	hBool				sound3D;
	hBool				is_3D;
	AL_3DVECTOR			al_3Dpos;
	ALuint				al_buffer;
	ALuint				channel3D[MAX_CLONESAMPLE];
	vect_t				pos[MAX_CLONESAMPLE];
	float				time_chan3D[MAX_CLONESAMPLE];

	// SDL2 audio data
	unsigned char*		sdl_data;
	unsigned int		sdl_length;

} SNDOBJ;

#ifdef H_LINUX
hBool ds_Init();
#else
hBool	ds_Init(HWND hWnd, HINSTANCE hInstance);
#endif
hBool	ds_LoadSounds();
void	ds_UnloadSounds();
hBool	ds_LoadWAVE(char *FolderPath, char *lpzFileName, int nChannel,  hBool sound3D);
hBool	ds_LoadStreamWAVE(char *lpzFileName);
hBool	ds_PlayBuffer( void );
void	ds_AdjustSoundVolumes();

// Volumes effectifs, sourdine comprise.
float	ds_VolumeSon();
float	ds_VolumeMusique();
void	ds_AdjustMusicVolumes();
hBool	ds_PlaySound(int SoundID);
hBool	ds_PlaySound3D(int SoundID, vect_t pos, vect_t vel);
void	ds_Cleanup( void );

#endif // DSOUND_INCLUDED
