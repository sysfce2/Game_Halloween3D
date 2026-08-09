// Music player C wrapper for AVAudioPlayer
#ifndef MUSICPLAYER_H
#define MUSICPLAYER_H

#ifdef __cplusplus
extern "C" {
#endif

int mp_LoadMusic(const char* path);
void mp_PlayMusic(float volume);
void mp_StopMusic(void);
void mp_SetVolume(float volume);
int mp_IsPlaying(void);

// Second morceau, joue en parallele : voir mp_Fondu.
int mp_ChargeNuit(const char* path);
void mp_Fondu(float nuit);
void mp_VolumeBase(float volume);

#ifdef __cplusplus
}
#endif

#endif // MUSICPLAYER_H
