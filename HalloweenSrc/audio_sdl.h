
#ifndef AUDIO_SDL_INCLUDED
#define AUDIO_SDL_INCLUDED

#include "alloween.h"
#include "bspfile.h"

#ifdef __APPLE__
#include <OpenAL/al.h>
#include <OpenAL/alc.h>
#else
#include <AL/al.h>
#include <AL/alc.h>
#endif

#ifdef H_LINUX
hBool au_Init();
#else
hBool au_Init(HWND hwnd);
#endif
void	au_UnInit();
hBool	au_LoadSound(char *name, int nChannel, hBool sound3D);
void	au_FreeSound(int SoundID);
void	au_PlaySound(int SoundID, int volume);
vect_t	au_Set3Dpos(vect_t pos);
void	au_PlaySound3D(int SoundID, vect_t pos, int volume);
void	au_StopChannel3D(int idsound, int idchan);
void	au_UpdateSound3D(int volume);
void	au_StopSound3D();
void	au_StopMusic();
hBool	au_PlayMP3(char *name, int volume);
void	au_UpdateMP3();
void	au_SetChannelVol(int volume);

#endif // AUDIO_SDL_INCLUDED
