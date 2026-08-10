// Music player implementation using AVPlayer (more robust than AVAudioPlayer for MP3)
#import <AVFoundation/AVFoundation.h>
#include "musicplayer.h"

static AVPlayer* gMusicPlayer = nil;
static float gMusicVolume = 1.0f;

int mp_LoadMusic(const char* path) {
    // Stop any previous music
    mp_StopMusic();

    NSString* pathStr = [NSString stringWithUTF8String:path];
    NSURL* url = [NSURL fileURLWithPath:pathStr];

    // Check if file exists
    if (![[NSFileManager defaultManager] fileExistsAtPath:pathStr]) {
        NSLog(@"Music file not found: %@", pathStr);
        return 0;
    }

    AVPlayerItem* playerItem = [AVPlayerItem playerItemWithURL:url];
    if (!playerItem) {
        NSLog(@"Failed to create AVPlayerItem for: %@", pathStr);
        return 0;
    }

    gMusicPlayer = [AVPlayer playerWithPlayerItem:playerItem];
    if (!gMusicPlayer) {
        NSLog(@"Failed to create AVPlayer");
        return 0;
    }

    printf("[MusicPlayer] Loaded: %s\n", path);
    return 1;
}

void mp_PlayMusic(float volume) {
    if (!gMusicPlayer) {
        printf("[MusicPlayer] Cannot play: no music loaded\n");
        return;
    }

    gMusicVolume = volume;
    gMusicPlayer.volume = volume;

    // En boucle, indefiniment.
    //
    // AVPlayer n'a pas de numberOfLoops — c'est AVAudioPlayer qui en a
    // un. Il faut donc l'empecher de s'arreter en fin d'element, puis
    // le rembobiner soi meme quand la notification tombe.
    //
    // Pose ICI, dans musicplayer.mm : c'est ce fichier qui joue
    // reellement la musique. Un second lecteur du meme nom trainait dans
    // libbass.mm, non compile, ou deux corrections sont parties sans le
    // moindre effet. Le fichier a fini par etre supprime.
    gMusicPlayer.actionAtItemEnd = AVPlayerActionAtItemEndNone;

    {
        static id  observateur = nil;

        if (observateur)
            [[NSNotificationCenter defaultCenter] removeObserver:observateur];

        observateur = [[NSNotificationCenter defaultCenter]
            addObserverForName:AVPlayerItemDidPlayToEndTimeNotification
                        object:gMusicPlayer.currentItem
                         queue:nil
                    usingBlock:^(NSNotification *note) {
            // CMTime construit a la main.
            //
            // Ni kCMTimeZero ni CMTimeMake ne sont disponibles : la
            // cible ne lie pas CoreMedia. CMTime n'est qu'un struct C,
            // et kCMTimeFlags_Valid une constante d'enumeration — le
            // remplir soi meme ne demande donc rien au lieur.
            CMTime zero;

            zero.value = 0;
            zero.timescale = 1;
            zero.flags = kCMTimeFlags_Valid;
            zero.epoch = 0;

            [gMusicPlayer seekToTime:zero];
            [gMusicPlayer play];
        }];
    }

    [gMusicPlayer play];
    printf("[MusicPlayer] Playing (volume: %.2f)\n", volume);
}

void mp_StopMusic(void) {
    if (gMusicPlayer) {
        [gMusicPlayer pause];
        gMusicPlayer = nil;
    }
}

void mp_SetVolume(float volume) {
    gMusicVolume = volume;
    if (gMusicPlayer) {
        gMusicPlayer.volume = volume;
    }
}

int mp_IsPlaying(void) {
    if (!gMusicPlayer) {
        return 0;
    }
    return (gMusicPlayer.rate > 0) ? 1 : 0;
}


// ======================================================================
//	Fondu enchaine entre deux morceaux
// ======================================================================
//
// Le manoir a deux ambiances : celle d'origine sous le ciel orange, la
// nouvelle a la nuit. Plutot que de couper l'une pour lancer l'autre —
// ce qui s'entend, et casse net l'atmosphere — on les fait jouer TOUTES
// LES DEUX en permanence, et l'on croise leurs volumes.
//
// Elles restent donc synchronisees : on retombe au meme endroit du
// morceau qu'on avait quitte, et il n'y a aucun silence au passage.

static AVPlayer	*gMusiqueNuit = nil;
static float	gVolumeBase = 0.5f;

int mp_ChargeNuit(const char* path) {
    NSString *p = [NSString stringWithUTF8String:path];
    NSURL *url = [NSURL fileURLWithPath:p];

    if (!url)
        return 0;

    gMusiqueNuit = [AVPlayer playerWithURL:url];

    if (!gMusiqueNuit)
        return 0;

    gMusiqueNuit.volume = 0.0f;
    gMusiqueNuit.actionAtItemEnd = AVPlayerActionAtItemEndNone;

    {
        static id observateur = nil;

        if (observateur)
            [[NSNotificationCenter defaultCenter] removeObserver:observateur];

        observateur = [[NSNotificationCenter defaultCenter]
            addObserverForName:AVPlayerItemDidPlayToEndTimeNotification
                        object:gMusiqueNuit.currentItem
                         queue:nil
                    usingBlock:^(NSNotification *note) {
            CMTime zero;

            zero.value = 0;
            zero.timescale = 1;
            zero.flags = kCMTimeFlags_Valid;
            zero.epoch = 0;

            [gMusiqueNuit seekToTime:zero];
            [gMusiqueNuit play];
        }];
    }

    [gMusiqueNuit play];
    printf("[MusicPlayer] Nuit chargee: %s\n", path);
    return 1;
}

// nuit va de 0 (ciel orange) a 1 (nuit noire).
void mp_Fondu(float nuit) {
    float f;

    if (nuit < 0.0f) nuit = 0.0f;
    if (nuit > 1.0f) nuit = 1.0f;

    // Un basculement FRANC, et non un fondu etale sur tout le cycle.
    //
    // A volumes proportionnels, les deux morceaux se superposaient la
    // moitie du temps : on entendait une bouillie plutot qu'un
    // changement d'ambiance. On resserre donc l'echange autour du
    // crepuscule — smoothstep entre 0,40 et 0,60 — si bien que chaque
    // morceau est SEUL a jouer la plus grande partie du temps.
    f = (nuit - 0.40f) / 0.20f;

    if (f < 0.0f) f = 0.0f;
    if (f > 1.0f) f = 1.0f;

    f = f * f * (3.0f - 2.0f * f);

    if (gMusicPlayer)
        gMusicPlayer.volume = gVolumeBase * (1.0f - f);

    if (gMusiqueNuit)
        gMusiqueNuit.volume = gVolumeBase * f;
}

void mp_VolumeBase(float volume) {
    gVolumeBase = volume;
}
