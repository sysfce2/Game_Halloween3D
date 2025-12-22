// Music player implementation using AVAudioPlayer
#import <AVFoundation/AVFoundation.h>
#include "musicplayer.h"

static AVAudioPlayer* gMusicPlayer = nil;

int mp_LoadMusic(const char* path) {
    // Stop any previous music
    mp_StopMusic();

    NSString* pathStr = [NSString stringWithUTF8String:path];
    NSURL* url = [NSURL fileURLWithPath:pathStr];

    NSError* error = nil;
    gMusicPlayer = [[AVAudioPlayer alloc] initWithContentsOfURL:url error:&error];

    if (error) {
        NSLog(@"Error loading music: %@", error);
        gMusicPlayer = nil;
        return 0;
    }

    if (!gMusicPlayer) {
        NSLog(@"Failed to create AVAudioPlayer");
        return 0;
    }

    // Prepare the player
    [gMusicPlayer prepareToPlay];
    gMusicPlayer.numberOfLoops = 0; // Play once

    printf("[MusicPlayer] Loaded: %s\n", path);
    return 1;
}

void mp_PlayMusic(float volume) {
    if (!gMusicPlayer) {
        printf("[MusicPlayer] Cannot play: no music loaded\n");
        return;
    }

    gMusicPlayer.volume = volume;

    BOOL success = [gMusicPlayer play];
    if (!success) {
        printf("[MusicPlayer] play() returned NO\n");
    } else {
        printf("[MusicPlayer] Playing (volume: %.2f)\n", volume);
    }
}

void mp_StopMusic(void) {
    if (gMusicPlayer) {
        [gMusicPlayer stop];
        gMusicPlayer = nil;
    }
}

void mp_SetVolume(float volume) {
    if (gMusicPlayer) {
        gMusicPlayer.volume = volume;
    }
}

int mp_IsPlaying(void) {
    if (!gMusicPlayer) {
        return 0;
    }
    return gMusicPlayer.isPlaying ? 1 : 0;
}
