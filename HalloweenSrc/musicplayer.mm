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
