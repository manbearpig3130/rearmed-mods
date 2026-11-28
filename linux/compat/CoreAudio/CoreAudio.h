// Apple's <CoreAudio/CoreAudio.h> for Linux: the types of the buffers the game's own audio code hands round, which
// are the Mac game's on any system, and the few calls on audio devices a mod makes (Override Input Volume).
//
// Those calls are answered by RS Re-ARMed's Linux program itself: its Darwin layer has the Core Audio the game asks
// about its devices (linux/darwin/dw_audio.c there), over PipeWire, and exports it as dw_AudioObject...; a mod sees
// the devices as the game sees them, with the game's names for them, and an input's volume is the level the game
// sets at its calibration (the cable's own control, or a gain of the layer's). linux/compat.c finds them when first
// called; a program without them answers every call with an error, and the mod does nothing. CFStrings the layer
// hands out are its own, so CFStringGetCString and CFRelease here are the layer's too.
#ifndef RSM_COMPAT_COREAUDIO_H
#define RSM_COMPAT_COREAUDIO_H

#include <stdint.h>

typedef uint32_t UInt32;
typedef float Float32;
typedef double Float64;
typedef UInt32 AudioObjectID;

typedef struct AudioBuffer {
  UInt32 mNumberChannels;
  UInt32 mDataByteSize;
  void *mData;
} AudioBuffer;

typedef struct AudioBufferList {
  UInt32 mNumberBuffers;
  AudioBuffer mBuffers[1];
} AudioBufferList;

// --- the calls on devices, and what they name ---
typedef int32_t OSStatus;
typedef unsigned char Boolean;
typedef UInt32 AudioObjectPropertySelector, AudioObjectPropertyScope, AudioObjectPropertyElement;
typedef struct AudioObjectPropertyAddress {
  AudioObjectPropertySelector mSelector;
  AudioObjectPropertyScope mScope;
  AudioObjectPropertyElement mElement;
} AudioObjectPropertyAddress;

#define RSM_FOURCC(a, b, c, d) ((UInt32)(a) << 24 | (UInt32)(b) << 16 | (UInt32)(c) << 8 | (UInt32)(d))
enum {
  kAudioObjectSystemObject = 1,
  kAudioObjectPropertyElementMain = 0,
  kAudioObjectPropertyScopeGlobal = RSM_FOURCC('g', 'l', 'o', 'b'),
  kAudioDevicePropertyScopeInput = RSM_FOURCC('i', 'n', 'p', 't'),
  kAudioHardwarePropertyDevices = RSM_FOURCC('d', 'e', 'v', '#'),
  kAudioHardwarePropertyDefaultInputDevice = RSM_FOURCC('d', 'I', 'n', ' '),
  kAudioObjectPropertyName = RSM_FOURCC('l', 'n', 'a', 'm'),
  kAudioDevicePropertyVolumeScalar = RSM_FOURCC('v', 'o', 'l', 'm'),
};

OSStatus AudioObjectGetPropertyData(AudioObjectID obj, const AudioObjectPropertyAddress *a, UInt32 qsize,
                                    const void *q, UInt32 *size, void *out);
OSStatus AudioObjectGetPropertyDataSize(AudioObjectID obj, const AudioObjectPropertyAddress *a, UInt32 qsize,
                                        const void *q, UInt32 *size);
OSStatus AudioObjectSetPropertyData(AudioObjectID obj, const AudioObjectPropertyAddress *a, UInt32 qsize,
                                    const void *q, UInt32 size, const void *in);
Boolean AudioObjectHasProperty(AudioObjectID obj, const AudioObjectPropertyAddress *a);
// (The layer has no call for it: a property it has is one it takes, where it takes any.)
OSStatus AudioObjectIsPropertySettable(AudioObjectID obj, const AudioObjectPropertyAddress *a, Boolean *settable);

// The names of devices, as the layer's CFStrings
typedef const void *CFStringRef;
typedef long CFIndex;
typedef UInt32 CFStringEncoding;
enum { kCFStringEncodingUTF8 = 0x08000100 };
Boolean CFStringGetCString(CFStringRef s, char *buffer, CFIndex size, CFStringEncoding encoding);
void CFRelease(const void *object);

#endif
