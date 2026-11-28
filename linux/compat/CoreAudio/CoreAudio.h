// Apple's <CoreAudio/CoreAudio.h> for Linux: the types of the buffers the game's own audio code hands round, which
// are the Mac game's on any system. No function of Core Audio is here: a mod that asks the system about a device
// has its own answer for Linux.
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

#endif
