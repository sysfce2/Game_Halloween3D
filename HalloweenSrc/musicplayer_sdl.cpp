/********************************************************
 *	Halloween - lecteur de musique portable		*
 *							*
 *	Contrepartie de musicplayer.mm, qui n'existe	*
 *	que sur Apple. Voir le commentaire ci dessous	*
 *	pour la raison d'etre de ce fichier.		*
 ********************************************************/

#include "alloween.h"

#ifndef __APPLE__

#include "musicplayer.h"

/************************************************************************
 *									*
 *	Pourquoi ce fichier existe					*
 *									*
 *	Les huit fonctions mp_* etaient implementees UNIQUEMENT dans	*
 *	musicplayer.mm, un fichier Objective-C++ compile par le seul	*
 *	projet Xcode. Or block.cpp et game.cpp les appellent sans	*
 *	garde de plateforme :						*
 *									*
 *	  block.cpp   mp_VolumeBase, mp_Fondu   (cycle jour / nuit)	*
 *	  game.cpp    mp_ChargeNuit					*
 *									*
 *	Ces appels ont ete ajoutes avec le cycle jour / nuit, valide	*
 *	sur macOS seulement. Sur toute autre plateforme le lien		*
 *	echoue : symboles introuvables. Ce n'est donc pas « Windows	*
 *	n'aura pas de musique », c'est « Windows et Linux ne se lient	*
 *	plus du tout ».							*
 *									*
 *									*
 *	Pourquoi SDL_mixer, et pourquoi optionnel			*
 *									*
 *	SDL2 seul ne decode pas le MP3, et toutes les musiques du jeu	*
 *	sont des MP3. SDL_mixer le fait, sous licence zlib comme SDL	*
 *	lui meme : rien ne s'oppose a son emploi dans un produit	*
 *	proprietaire.							*
 *									*
 *	Mais exiger une deuxieme dependance pour reussir un premier	*
 *	build serait une mauvaise facon de le decouvrir. On teste donc	*
 *	la presence de l'en-tete : absent, le jeu se lie et tourne en	*
 *	silence, avec un mot dans la console. Present, la musique	*
 *	joue. Dans les deux cas, le lien passe.				*
 *									*
 ************************************************************************/

#if defined(__has_include)
#  if __has_include(<SDL_mixer.h>)
#    include <SDL_mixer.h>
#    define MP_MIXER 1
#  elif __has_include(<SDL2/SDL_mixer.h>)
#    include <SDL2/SDL_mixer.h>
#    define MP_MIXER 1
#  endif
#endif


#ifdef MP_MIXER

// La bibliotheque est demandee ICI, et non dans les dependances du
// projet : sinon le lien reclamerait SDL2_mixer.lib meme quand l'en-tete
// est absent, c'est-a-dire precisement dans le cas ou l'on a choisi de
// s'en passer. Demandee depuis la source, elle suit la meme condition
// que le code qui l'utilise.
#ifdef _MSC_VER
#pragma comment(lib, "SDL2_mixer.lib")
#endif


// Deux morceaux joues EN MEME TEMPS, pas l'un apres l'autre.
//
// Le cycle jour / nuit croise les deux ambiances : il faut donc les
// entendre ensemble le temps du fondu. Mix_PlayMusic ne gere qu'un seul
// flux a la fois ; on passe donc par des extraits joues sur deux canaux
// reserves, dont on regle le volume separement.
//
// Le prix est la memoire : un MP3 est decode en entier, soit quelques
// dizaines de Mo par morceau la ou un flux n'en prendrait aucun. Pour
// deux morceaux de trois minutes, cela reste sans commune mesure avec
// les textures du jeu.
#define MP_CANAL_JOUR	0
#define MP_CANAL_NUIT	1

static Mix_Chunk	*mp_jour = NULL;
static Mix_Chunk	*mp_nuit = NULL;
static float		mp_volume_base = 1.0f;
static float		mp_part_nuit = 0.0f;
static hBool		mp_pret = false;
static hBool		mp_joue = false;


static void mp_Ouvre()
{
	if(mp_pret)
		return;

	if(Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0)
	{
		m_ConsPrint((char *)"musique: SDL_mixer indisponible (%s)\n",
			Mix_GetError());
		return;
	}

	Mix_AllocateChannels(4);
	mp_pret = true;
}


// Applique le volume des deux canaux d'apres le fondu courant.
static void mp_Applique()
{
	int	v;

	if(!mp_pret)
		return;

	v = (int)(mp_volume_base * (1.0f - mp_part_nuit) * MIX_MAX_VOLUME);
	if(v < 0) v = 0;
	if(v > MIX_MAX_VOLUME) v = MIX_MAX_VOLUME;
	Mix_Volume(MP_CANAL_JOUR, v);

	v = (int)(mp_volume_base * mp_part_nuit * MIX_MAX_VOLUME);
	if(v < 0) v = 0;
	if(v > MIX_MAX_VOLUME) v = MIX_MAX_VOLUME;
	Mix_Volume(MP_CANAL_NUIT, v);
}


extern "C" int mp_LoadMusic(const char *path)
{
	mp_Ouvre();

	if(!mp_pret || !path)
		return 0;

	if(mp_jour)
	{
		Mix_HaltChannel(MP_CANAL_JOUR);
		Mix_FreeChunk(mp_jour);
		mp_jour = NULL;
	}

	mp_jour = Mix_LoadWAV(path);

	if(!mp_jour)
	{
		m_ConsPrint((char *)"musique: %s illisible (%s)\n", path,
			Mix_GetError());
		return 0;
	}

	mp_joue = false;
	return 1;
}


extern "C" int mp_ChargeNuit(const char *path)
{
	mp_Ouvre();

	if(!mp_pret || !path)
		return 0;

	if(mp_nuit)
	{
		Mix_HaltChannel(MP_CANAL_NUIT);
		Mix_FreeChunk(mp_nuit);
		mp_nuit = NULL;
	}

	mp_nuit = Mix_LoadWAV(path);

	if(!mp_nuit)
	{
		m_ConsPrint((char *)"musique: %s illisible (%s)\n", path,
			Mix_GetError());
		return 0;
	}

	// Elle demarre tout de suite, muette : c'est le fondu qui la fait
	// apparaitre. La lancer au moment de la nuit tomberait au milieu
	// d'une mesure, et surtout desynchroniserait les deux morceaux.
	if(mp_joue)
	{
		Mix_PlayChannel(MP_CANAL_NUIT, mp_nuit, -1);
		mp_Applique();
	}

	return 1;
}


extern "C" void mp_PlayMusic(float volume)
{
	if(!mp_pret || !mp_jour)
		return;

	mp_volume_base = volume;

	Mix_PlayChannel(MP_CANAL_JOUR, mp_jour, -1);

	if(mp_nuit)
		Mix_PlayChannel(MP_CANAL_NUIT, mp_nuit, -1);

	mp_joue = true;
	mp_Applique();
}


extern "C" void mp_StopMusic(void)
{
	if(!mp_pret)
		return;

	Mix_HaltChannel(MP_CANAL_JOUR);
	Mix_HaltChannel(MP_CANAL_NUIT);
	mp_joue = false;
}


extern "C" void mp_SetVolume(float volume)
{
	mp_volume_base = volume;
	mp_Applique();
}


extern "C" void mp_VolumeBase(float volume)
{
	mp_volume_base = volume;
	mp_Applique();
}


extern "C" void mp_Fondu(float nuit)
{
	if(nuit < 0.0f) nuit = 0.0f;
	if(nuit > 1.0f) nuit = 1.0f;

	mp_part_nuit = nuit;
	mp_Applique();
}


extern "C" int mp_IsPlaying(void)
{
	if(!mp_pret)
		return 0;

	return Mix_Playing(MP_CANAL_JOUR) ? 1 : 0;
}


#else	// pas de SDL_mixer


// Talons. Le jeu se lie, tourne et se joue ; il est simplement muet.
//
// Un mot une seule fois : repete a chaque changement de map, il noierait
// la console sans rien apprendre de plus.
static void mp_Previent()
{
	static hBool	dit = false;

	if(dit)
		return;

	dit = true;
	m_ConsPrint((char *)"musique: compile sans SDL_mixer, pas de musique\n");
}

extern "C" int mp_LoadMusic(const char *path)	{ (void)path; mp_Previent(); return 0; }
extern "C" int mp_ChargeNuit(const char *path)	{ (void)path; return 0; }
extern "C" void mp_PlayMusic(float volume)	{ (void)volume; }
extern "C" void mp_StopMusic(void)		{ }
extern "C" void mp_SetVolume(float volume)	{ (void)volume; }
extern "C" void mp_VolumeBase(float volume)	{ (void)volume; }
extern "C" void mp_Fondu(float nuit)		{ (void)nuit; }
extern "C" int mp_IsPlaying(void)		{ return 0; }


#endif	// MP_MIXER

#endif	// !__APPLE__
