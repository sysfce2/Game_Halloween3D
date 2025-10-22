
#include "alloween.cpp"

#include <math.h>

#ifdef __APPLE__
#include <OpenAL/al.h>
#include <OpenAL/alc.h>
#include <AudioToolbox/AudioToolbox.h>
#else
#include <AL/al.h>
#include <AL/alc.h>
#endif

#include <SDL.h>

// OpenAL globals (for music only)
static ALCdevice* alDevice = NULL;
static ALCcontext* alContext = NULL;
static ALuint gMusicSource = 0;
static ALuint gMusicBuffer = 0;
static int gMusicVolume = 100;

// SDL2 Audio for SFX
static SDL_AudioDeviceID gSdlAudioDevice = 0;
static SDL_AudioSpec gSdlAudioSpec;

// SFX Channel structure
#define MAX_SFX_CHANNELS 128
typedef struct {
    Uint8* data;
    Uint32 length;
    Uint32 position;
    int volume;  // 0-100
    int active;
} SfxChannel;

static SfxChannel gSfxChannels[MAX_SFX_CHANNELS];
static SDL_mutex* gAudioMutex = NULL;

// Audio callback for SDL2 - mixes all active SFX channels
static void sdl_audio_callback(void* userdata, Uint8* stream, int len) {
    memset(stream, 0, len);

    if (!gAudioMutex) return;

    SDL_LockMutex(gAudioMutex);

    for (int i = 0; i < MAX_SFX_CHANNELS; i++) {
        if (!gSfxChannels[i].active || !gSfxChannels[i].data)
            continue;

        Uint32 remaining = gSfxChannels[i].length - gSfxChannels[i].position;
        if (remaining == 0) {
            gSfxChannels[i].active = 0;
            continue;
        }

        Uint32 to_mix = (len < (int)remaining) ? len : remaining;

        // Mix with volume
        SDL_MixAudioFormat(stream,
                          gSfxChannels[i].data + gSfxChannels[i].position,
                          AUDIO_S16LSB,
                          to_mix,
                          gSfxChannels[i].volume * SDL_MIX_MAXVOLUME / 100);

        gSfxChannels[i].position += to_mix;

        if (gSfxChannels[i].position >= gSfxChannels[i].length) {
            gSfxChannels[i].active = 0;
        }
    }

    SDL_UnlockMutex(gAudioMutex);
}

// Load audio file using AudioToolbox (for OpenAL music)
#ifdef __APPLE__
static ALuint LoadAudioFileForOpenAL(const char* filename) {
    CFStringRef cfPath = CFStringCreateWithCString(kCFAllocatorDefault, filename, kCFStringEncodingUTF8);
    if (!cfPath) return 0;

    CFURLRef fileURL = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, cfPath, kCFURLPOSIXPathStyle, false);
    CFRelease(cfPath);
    if (!fileURL) return 0;

    ExtAudioFileRef audioFile;
    OSStatus status = ExtAudioFileOpenURL(fileURL, &audioFile);
    CFRelease(fileURL);

    if (status != noErr) {
        m_ConsPrint("Cannot open audio file: %s (error %d)\n", filename, (int)status);
        return 0;
    }

    AudioStreamBasicDescription fileFormat;
    UInt32 propSize = sizeof(fileFormat);
    ExtAudioFileGetProperty(audioFile, kExtAudioFileProperty_FileDataFormat, &propSize, &fileFormat);

    AudioStreamBasicDescription outputFormat;
    memset(&outputFormat, 0, sizeof(outputFormat));
    outputFormat.mSampleRate = fileFormat.mSampleRate;
    outputFormat.mFormatID = kAudioFormatLinearPCM;
    outputFormat.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
    outputFormat.mBitsPerChannel = 16;
    outputFormat.mChannelsPerFrame = fileFormat.mChannelsPerFrame;
    outputFormat.mBytesPerFrame = outputFormat.mChannelsPerFrame * 2;
    outputFormat.mFramesPerPacket = 1;
    outputFormat.mBytesPerPacket = outputFormat.mBytesPerFrame;

    ExtAudioFileSetProperty(audioFile, kExtAudioFileProperty_ClientDataFormat, sizeof(outputFormat), &outputFormat);

    SInt64 totalFrames;
    propSize = sizeof(totalFrames);
    ExtAudioFileGetProperty(audioFile, kExtAudioFileProperty_FileLengthFrames, &propSize, &totalFrames);

    UInt32 dataSize = (UInt32)(totalFrames * outputFormat.mBytesPerFrame);
    void* data = malloc(dataSize);

    AudioBufferList bufferList;
    bufferList.mNumberBuffers = 1;
    bufferList.mBuffers[0].mDataByteSize = dataSize;
    bufferList.mBuffers[0].mNumberChannels = outputFormat.mChannelsPerFrame;
    bufferList.mBuffers[0].mData = data;

    UInt32 frameCount = (UInt32)totalFrames;
    ExtAudioFileRead(audioFile, &frameCount, &bufferList);
    ExtAudioFileDispose(audioFile);

    ALenum format = (outputFormat.mChannelsPerFrame == 1) ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16;

    alGetError();
    ALuint buffer = 0;
    alGenBuffers(1, &buffer);

    ALenum error = alGetError();
    if (error != AL_NO_ERROR) {
        free(data);
        return 0;
    }

    alBufferData(buffer, format, data, frameCount * outputFormat.mBytesPerFrame, (ALsizei)outputFormat.mSampleRate);
    free(data);

    error = alGetError();
    if (error != AL_NO_ERROR) {
        alDeleteBuffers(1, &buffer);
        return 0;
    }

    return buffer;
}
#endif

// Load sound for SDL2 SFX system
static int LoadSoundForSDL(const char* filename, int soundIndex) {
    SDL_AudioSpec wavSpec;
    Uint8* wavData;
    Uint32 wavLength;

    if (SDL_LoadWAV(filename, &wavSpec, &wavData, &wavLength) == NULL) {
        m_ConsPrint("SDL_LoadWAV failed: %s - %s\n", filename, SDL_GetError());
        return 0;
    }

    // Convert to target format if needed
    SDL_AudioCVT cvt;
    int needConvert = SDL_BuildAudioCVT(&cvt,
                                         wavSpec.format, wavSpec.channels, wavSpec.freq,
                                         AUDIO_S16LSB, 2, 44100);

    if (needConvert < 0) {
        SDL_FreeWAV(wavData);
        return 0;
    }

    Uint8* finalData;
    Uint32 finalLength;

    if (needConvert > 0) {
        cvt.len = wavLength;
        cvt.buf = (Uint8*)malloc(wavLength * cvt.len_mult);
        memcpy(cvt.buf, wavData, wavLength);
        SDL_ConvertAudio(&cvt);
        SDL_FreeWAV(wavData);

        finalData = cvt.buf;
        finalLength = cvt.len_cvt;
    } else {
        finalData = (Uint8*)malloc(wavLength);
        memcpy(finalData, wavData, wavLength);
        SDL_FreeWAV(wavData);
        finalLength = wavLength;
    }

    // Store in sound object
    gSoundObjet[soundIndex].sdl_data = finalData;
    gSoundObjet[soundIndex].sdl_length = finalLength;

    printf("  Loaded SDL sound: %s (%u bytes)\n", filename, finalLength);
    return 1;
}

hBool lb_Init()
{
    // Initialize SDL2 Audio for SFX
    if (SDL_WasInit(SDL_INIT_AUDIO) == 0) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
            m_ConsPrint("SDL_InitSubSystem(AUDIO) failed: %s\n", SDL_GetError());
            return false;
        }
    }

    // Create audio mutex
    gAudioMutex = SDL_CreateMutex();

    // Clear SFX channels
    memset(gSfxChannels, 0, sizeof(gSfxChannels));

    // Setup SDL audio spec
    SDL_AudioSpec desired;
    memset(&desired, 0, sizeof(desired));
    desired.freq = 44100;
    desired.format = AUDIO_S16LSB;
    desired.channels = 2;
    desired.samples = 2048;
    desired.callback = sdl_audio_callback;
    desired.userdata = NULL;

    // Open audio device
    gSdlAudioDevice = SDL_OpenAudioDevice(NULL, 0, &desired, &gSdlAudioSpec, 0);
    if (gSdlAudioDevice == 0) {
        m_ConsPrint("SDL_OpenAudioDevice failed: %s\n", SDL_GetError());
        return false;
    }

    // Start audio playback
    SDL_PauseAudioDevice(gSdlAudioDevice, 0);
    printf("SDL2 Audio initialized (device %u)\n", gSdlAudioDevice);

    // Initialize OpenAL for music only
    alDevice = alcOpenDevice(NULL);
    if (!alDevice) {
        m_ConsPrint("Failed to open OpenAL device\n");
        return false;
    }

    alContext = alcCreateContext(alDevice, NULL);
    if (!alContext) {
        alcCloseDevice(alDevice);
        alDevice = NULL;
        m_ConsPrint("Failed to create OpenAL context\n");
        return false;
    }

    alcMakeContextCurrent(alContext);
    alGetError();

    // Set listener
    ALfloat listenerPos[] = {0.0f, 0.0f, 0.0f};
    ALfloat listenerVel[] = {0.0f, 0.0f, 0.0f};
    ALfloat listenerOri[] = {0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f};
    alListenerfv(AL_POSITION, listenerPos);
    alListenerfv(AL_VELOCITY, listenerVel);
    alListenerfv(AL_ORIENTATION, listenerOri);

    // Generate music source
    alGenSources(1, &gMusicSource);

    m_ConsPrint("OpenAL initialized for music\n");
    return true;
}

void lb_UnInit()
{
    lb_StopMusic();

    // Cleanup SDL audio
    if (gSdlAudioDevice) {
        SDL_CloseAudioDevice(gSdlAudioDevice);
        gSdlAudioDevice = 0;
    }

    if (gAudioMutex) {
        SDL_DestroyMutex(gAudioMutex);
        gAudioMutex = NULL;
    }

    // Cleanup OpenAL
    if (gMusicSource) {
        alDeleteSources(1, &gMusicSource);
        gMusicSource = 0;
    }
    if (gMusicBuffer) {
        alDeleteBuffers(1, &gMusicBuffer);
        gMusicBuffer = 0;
    }

    if (alContext) {
        alcMakeContextCurrent(NULL);
        alcDestroyContext(alContext);
        alContext = NULL;
    }
    if (alDevice) {
        alcCloseDevice(alDevice);
        alDevice = NULL;
    }
}

hBool lb_LoadSound(char* path, int nChannel, hBool sound3D)
{
    if(gNb_Sounds >= MAX_SAMPLE) {
        m_ConsPrint("max sound reached: %s\n", path);
        return false;
    }

    int idx = gNb_Sounds;
    gNb_Sounds++;

    gSoundObjet[idx].is_3D = sound3D;
    gSoundObjet[idx].sound3D = sound3D;
    gSoundObjet[idx].nChannel = nChannel;
    gSoundObjet[idx].sdl_data = NULL;
    gSoundObjet[idx].sdl_length = 0;
    memset(gSoundObjet[idx].channel3D, 0, sizeof(gSoundObjet[idx].channel3D));

    if (!LoadSoundForSDL(path, idx)) {
        m_ConsPrint("load wave error: %s\n", path);
        return false;
    }

    printf("ds_LoadWAVE %s\n", path);
    return true;
}

void lb_FreeSound(int SoundID)
{
    if (SoundID < 0 || SoundID >= gNb_Sounds)
        return;

    if (gSoundObjet[SoundID].sdl_data) {
        free(gSoundObjet[SoundID].sdl_data);
        gSoundObjet[SoundID].sdl_data = NULL;
        gSoundObjet[SoundID].sdl_length = 0;
    }
}

// Track which channel to steal next (round-robin)
static int gNextStealChannel = 0;

void lb_PlaySound(int SoundID, int volume)
{
    if (volume <= 0)
        return;
    if (SoundID < 0 || SoundID >= gNb_Sounds)
        return;
    if (!gSoundObjet[SoundID].sdl_data)
        return;

    SDL_LockMutex(gAudioMutex);

    // Find free channel
    int channel = -1;
    for (int i = 0; i < MAX_SFX_CHANNELS; i++) {
        if (!gSfxChannels[i].active) {
            channel = i;
            break;
        }
    }

    if (channel < 0) {
        // Steal channel using round-robin to avoid always stealing the same one
        channel = gNextStealChannel;
        gNextStealChannel = (gNextStealChannel + 1) % MAX_SFX_CHANNELS;
    }

    gSfxChannels[channel].data = gSoundObjet[SoundID].sdl_data;
    gSfxChannels[channel].length = gSoundObjet[SoundID].sdl_length;
    gSfxChannels[channel].position = 0;
    gSfxChannels[channel].volume = volume;
    gSfxChannels[channel].active = 1;

    SDL_UnlockMutex(gAudioMutex);
}

vect_t lb_Set3Dpos(vect_t pos)
{
    pos.X -= gCamera.Pos.X;
    pos.Y -= gCamera.Pos.Y;
    pos.Z -= gCamera.Pos.Z;
    return pos;
}

// 3D sound distance attenuation constants
#define SOUND3D_REF_DISTANCE 20.0f     // Distance at which volume is 100%
#define SOUND3D_MAX_DISTANCE 150.0f    // Beyond this, sound is not played

void lb_PlaySound3D(int SoundID, vect_t pos, int volume)
{
    // Calculate distance from camera to sound source
    float dx = pos.X - gCamera.Pos.X;
    float dy = pos.Y - gCamera.Pos.Y;
    float dz = pos.Z - gCamera.Pos.Z;
    float distance = sqrtf(dx*dx + dy*dy + dz*dz);

    // Don't play if too far away
    if (distance > SOUND3D_MAX_DISTANCE) {
        return;
    }

    // Calculate volume attenuation based on distance
    // Linear attenuation: full volume at REF_DISTANCE, zero at MAX_DISTANCE
    float attenuation = 1.0f;
    if (distance > SOUND3D_REF_DISTANCE) {
        attenuation = 1.0f - (distance - SOUND3D_REF_DISTANCE) / (SOUND3D_MAX_DISTANCE - SOUND3D_REF_DISTANCE);
        if (attenuation < 0.0f) attenuation = 0.0f;
    }

    int attenuatedVolume = (int)(volume * attenuation);

    // Don't play if volume is too low
    if (attenuatedVolume < 2) {
        return;
    }

    lb_PlaySound(SoundID, attenuatedVolume);
}

void lb_StopAllSounds()
{
    if (!gAudioMutex) return;

    SDL_LockMutex(gAudioMutex);
    for (int i = 0; i < MAX_SFX_CHANNELS; i++) {
        gSfxChannels[i].active = 0;
    }
    SDL_UnlockMutex(gAudioMutex);
}

void lb_SetSoundVolume(int volume)
{
    // Sound volume is applied per-sound in lb_PlaySound
}

// ========== MUSIC (OpenAL) ==========

hBool lb_LoadMusicStream(char* path)
{
    if (!alContext || !gMusicSource)
        return false;

    // Stop and free previous music
    alSourceStop(gMusicSource);
    alSourcei(gMusicSource, AL_BUFFER, 0);

    if (gMusicBuffer) {
        alDeleteBuffers(1, &gMusicBuffer);
        gMusicBuffer = 0;
    }

#ifdef __APPLE__
    gMusicBuffer = LoadAudioFileForOpenAL(path);
#else
    // Linux: load WAV directly
    // ... (not implemented for this version)
    return false;
#endif

    if (!gMusicBuffer) {
        m_ConsPrint("Failed to load music: %s\n", path);
        return false;
    }

    printf("ds_LoadStreamWAVE %s\n", path);
    return true;
}

void lb_PlayMusic(int volume)
{
    if (!gMusicSource || !gMusicBuffer)
        return;

    gMusicVolume = volume;

    alSourcei(gMusicSource, AL_BUFFER, gMusicBuffer);
    alSourcef(gMusicSource, AL_GAIN, volume / 100.0f);
    alSourcei(gMusicSource, AL_LOOPING, AL_FALSE);
    alSourcei(gMusicSource, AL_SOURCE_RELATIVE, AL_TRUE);
    alSource3f(gMusicSource, AL_POSITION, 0.0f, 0.0f, 0.0f);

    alSourcePlay(gMusicSource);
    printf("Playing music\n");
}

void lb_StopMusic()
{
    if (gMusicSource) {
        alSourceStop(gMusicSource);
    }
}

void lb_SetMusicVolume(int volume)
{
    gMusicVolume = volume;
    if (gMusicSource) {
        alSourcef(gMusicSource, AL_GAIN, volume / 100.0f);
    }
}

hBool lb_IsMusicPlaying()
{
    if (!gMusicSource)
        return false;

    ALint state;
    alGetSourcei(gMusicSource, AL_SOURCE_STATE, &state);
    return (state == AL_PLAYING);
}

// ========== Additional functions required by dsound.cpp ==========

hBool lb_PlayMP3(char* name, int volume)
{
    if (!lb_LoadMusicStream(name))
        return false;

    lb_PlayMusic(volume);
    return true;
}

void lb_UpdateMP3()
{
    // Check if music finished, could implement looping here if needed
    // For now, just a stub - music auto-stops when done
}

void lb_SetChannelVol(int volume)
{
    lb_SetMusicVolume(volume);
}

void lb_UpdateSound3D(int volume)
{
    // Update 3D sound positions - for SDL2 we just play as 2D
    // No positional audio implementation needed for basic playback
}

void lb_StopSound3D()
{
    // Stop all 3D sound channels
    lb_StopAllSounds();
}

void lb_StopChannel3D(int idsound, int idchan)
{
    // Stop a specific 3D channel - not implemented for SDL2
    // SDL2 doesn't track individual channels this way
}
