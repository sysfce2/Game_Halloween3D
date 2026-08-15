// Test audio playback on macOS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __APPLE__
#include <OpenAL/al.h>
#include <OpenAL/alc.h>
#include <AudioToolbox/AudioToolbox.h>
#endif

static ALCdevice* alDevice = NULL;
static ALCcontext* alContext = NULL;
static ALuint gMusicSource = 0;
static ALuint gMusicBuffer = 0;

const char* getALErrorString(ALenum error) {
    switch(error) {
        case AL_NO_ERROR: return "AL_NO_ERROR";
        case AL_INVALID_NAME: return "AL_INVALID_NAME";
        case AL_INVALID_ENUM: return "AL_INVALID_ENUM";
        case AL_INVALID_VALUE: return "AL_INVALID_VALUE";
        case AL_INVALID_OPERATION: return "AL_INVALID_OPERATION";
        case AL_OUT_OF_MEMORY: return "AL_OUT_OF_MEMORY";
        default: return "Unknown error";
    }
}

#ifdef __APPLE__
static ALuint LoadAudioFileForOpenAL(const char* filename) {
    printf("Opening file: %s\n", filename);

    CFStringRef cfPath = CFStringCreateWithCString(kCFAllocatorDefault, filename, kCFStringEncodingUTF8);
    if (!cfPath) {
        printf("ERROR: Failed to create CFString from path\n");
        return 0;
    }

    CFURLRef fileURL = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, cfPath, kCFURLPOSIXPathStyle, false);
    CFRelease(cfPath);
    if (!fileURL) {
        printf("ERROR: Failed to create CFURL\n");
        return 0;
    }

    ExtAudioFileRef audioFile;
    OSStatus status = ExtAudioFileOpenURL(fileURL, &audioFile);
    CFRelease(fileURL);

    if (status != noErr) {
        printf("ERROR: ExtAudioFileOpenURL failed with error %d\n", (int)status);
        return 0;
    }
    printf("OK: File opened successfully\n");

    AudioStreamBasicDescription fileFormat;
    UInt32 propSize = sizeof(fileFormat);
    status = ExtAudioFileGetProperty(audioFile, kExtAudioFileProperty_FileDataFormat, &propSize, &fileFormat);
    if (status != noErr) {
        printf("ERROR: Failed to get file format, error %d\n", (int)status);
        ExtAudioFileDispose(audioFile);
        return 0;
    }

    printf("File format:\n");
    printf("  Sample rate: %.0f\n", fileFormat.mSampleRate);
    printf("  Channels: %u\n", fileFormat.mChannelsPerFrame);
    printf("  Bits per channel: %u\n", fileFormat.mBitsPerChannel);
    printf("  Format ID: %u\n", (unsigned int)fileFormat.mFormatID);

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

    status = ExtAudioFileSetProperty(audioFile, kExtAudioFileProperty_ClientDataFormat, sizeof(outputFormat), &outputFormat);
    if (status != noErr) {
        printf("ERROR: Failed to set client format, error %d\n", (int)status);
        ExtAudioFileDispose(audioFile);
        return 0;
    }
    printf("OK: Client format set\n");

    SInt64 totalFrames;
    propSize = sizeof(totalFrames);
    status = ExtAudioFileGetProperty(audioFile, kExtAudioFileProperty_FileLengthFrames, &propSize, &totalFrames);
    if (status != noErr) {
        printf("ERROR: Failed to get file length, error %d\n", (int)status);
        ExtAudioFileDispose(audioFile);
        return 0;
    }
    printf("Total frames: %lld\n", totalFrames);

    UInt32 dataSize = (UInt32)(totalFrames * outputFormat.mBytesPerFrame);
    printf("Data size: %u bytes\n", dataSize);

    void* data = malloc(dataSize);
    if (!data) {
        printf("ERROR: Failed to allocate memory\n");
        ExtAudioFileDispose(audioFile);
        return 0;
    }

    AudioBufferList bufferList;
    bufferList.mNumberBuffers = 1;
    bufferList.mBuffers[0].mDataByteSize = dataSize;
    bufferList.mBuffers[0].mNumberChannels = outputFormat.mChannelsPerFrame;
    bufferList.mBuffers[0].mData = data;

    UInt32 frameCount = (UInt32)totalFrames;
    status = ExtAudioFileRead(audioFile, &frameCount, &bufferList);
    ExtAudioFileDispose(audioFile);

    if (status != noErr) {
        printf("ERROR: ExtAudioFileRead failed with error %d\n", (int)status);
        free(data);
        return 0;
    }
    printf("OK: Read %u frames\n", frameCount);

    ALenum format = (outputFormat.mChannelsPerFrame == 1) ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16;
    printf("OpenAL format: %s\n", format == AL_FORMAT_MONO16 ? "MONO16" : "STEREO16");

    alGetError(); // Clear errors
    ALuint buffer = 0;
    alGenBuffers(1, &buffer);

    ALenum error = alGetError();
    if (error != AL_NO_ERROR) {
        printf("ERROR: alGenBuffers failed: %s\n", getALErrorString(error));
        free(data);
        return 0;
    }
    printf("OK: Buffer generated (ID: %u)\n", buffer);

    alBufferData(buffer, format, data, frameCount * outputFormat.mBytesPerFrame, (ALsizei)outputFormat.mSampleRate);
    free(data);

    error = alGetError();
    if (error != AL_NO_ERROR) {
        printf("ERROR: alBufferData failed: %s\n", getALErrorString(error));
        alDeleteBuffers(1, &buffer);
        return 0;
    }
    printf("OK: Buffer data loaded\n");

    return buffer;
}
#endif

int main(int argc, char* argv[]) {
    const char* musicPath = "../distrib/system/music/partyboy.mp3";

    if (argc > 1) {
        musicPath = argv[1];
    }

    printf("=== Audio Test ===\n");
    printf("Testing file: %s\n\n", musicPath);

    // Initialize OpenAL
    printf("--- Initializing OpenAL ---\n");
    alDevice = alcOpenDevice(NULL);
    if (!alDevice) {
        printf("ERROR: Failed to open OpenAL device\n");
        return 1;
    }
    printf("OK: OpenAL device opened\n");

    alContext = alcCreateContext(alDevice, NULL);
    if (!alContext) {
        printf("ERROR: Failed to create OpenAL context\n");
        alcCloseDevice(alDevice);
        return 1;
    }
    printf("OK: OpenAL context created\n");

    alcMakeContextCurrent(alContext);
    alGetError(); // Clear errors

    // Check OpenAL version
    printf("OpenAL Vendor: %s\n", alGetString(AL_VENDOR));
    printf("OpenAL Version: %s\n", alGetString(AL_VERSION));
    printf("OpenAL Renderer: %s\n", alGetString(AL_RENDERER));

    // Set listener
    ALfloat listenerPos[] = {0.0f, 0.0f, 0.0f};
    ALfloat listenerVel[] = {0.0f, 0.0f, 0.0f};
    ALfloat listenerOri[] = {0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f};
    alListenerfv(AL_POSITION, listenerPos);
    alListenerfv(AL_VELOCITY, listenerVel);
    alListenerfv(AL_ORIENTATION, listenerOri);

    // Generate source
    alGenSources(1, &gMusicSource);
    ALenum error = alGetError();
    if (error != AL_NO_ERROR) {
        printf("ERROR: alGenSources failed: %s\n", getALErrorString(error));
        return 1;
    }
    printf("OK: Source generated (ID: %u)\n", gMusicSource);

    // Load music
    printf("\n--- Loading Audio File ---\n");
#ifdef __APPLE__
    gMusicBuffer = LoadAudioFileForOpenAL(musicPath);
#else
    printf("ERROR: This test only works on macOS\n");
    return 1;
#endif

    if (!gMusicBuffer) {
        printf("ERROR: Failed to load music\n");
        return 1;
    }

    // Play music
    printf("\n--- Playing Music ---\n");
    alSourcei(gMusicSource, AL_BUFFER, gMusicBuffer);
    alSourcef(gMusicSource, AL_GAIN, 1.0f);
    alSourcei(gMusicSource, AL_LOOPING, AL_FALSE);
    alSourcei(gMusicSource, AL_SOURCE_RELATIVE, AL_TRUE);
    alSource3f(gMusicSource, AL_POSITION, 0.0f, 0.0f, 0.0f);

    alSourcePlay(gMusicSource);
    error = alGetError();
    if (error != AL_NO_ERROR) {
        printf("ERROR: alSourcePlay failed: %s\n", getALErrorString(error));
        return 1;
    }
    printf("OK: alSourcePlay called\n");

    // Check state
    ALint state;
    alGetSourcei(gMusicSource, AL_SOURCE_STATE, &state);
    printf("Source state: ");
    switch(state) {
        case AL_INITIAL: printf("AL_INITIAL\n"); break;
        case AL_PLAYING: printf("AL_PLAYING\n"); break;
        case AL_PAUSED: printf("AL_PAUSED\n"); break;
        case AL_STOPPED: printf("AL_STOPPED\n"); break;
        default: printf("Unknown (%d)\n", state); break;
    }

    // Play for 5 seconds
    printf("\nPlaying for 5 seconds...\n");
    for (int i = 0; i < 50; i++) {
        usleep(100000); // 100ms

        alGetSourcei(gMusicSource, AL_SOURCE_STATE, &state);
        if (state != AL_PLAYING) {
            printf("Playback stopped (state changed to %d)\n", state);
            break;
        }

        if (i % 10 == 0) {
            ALfloat offset;
            alGetSourcef(gMusicSource, AL_SEC_OFFSET, &offset);
            printf("Position: %.2f seconds\n", offset);
        }
    }

    // Cleanup
    printf("\n--- Cleanup ---\n");
    alSourceStop(gMusicSource);
    alDeleteSources(1, &gMusicSource);
    alDeleteBuffers(1, &gMusicBuffer);
    alcMakeContextCurrent(NULL);
    alcDestroyContext(alContext);
    alcCloseDevice(alDevice);
    printf("Done.\n");

    return 0;
}
