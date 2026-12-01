// Copyright 2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the misc/licenses/gplv2.txt file included.

#include <utility>
#include <TargetConditionals.h>
#include "audio_core/audio_types.h"
#include "audio_core/coreaudio_sink.h"
#include "common/logging/log.h"

namespace AudioCore {
namespace {
// RemoteIO only exists on iOS/tvOS; macOS uses the default output unit.
#if TARGET_OS_IPHONE
constexpr OSType output_subtype = kAudioUnitSubType_RemoteIO;
#else
constexpr OSType output_subtype = kAudioUnitSubType_DefaultOutput;
#endif
} // namespace

CoreAudioSink::CoreAudioSink(std::string device_name) {
    OSStatus err;
    AudioComponentDescription acdesc = {
        .componentType = kAudioUnitType_Output,
        .componentSubType = output_subtype,
        .componentManufacturer = kAudioUnitManufacturer_Apple,
        .componentFlags = 0,
        .componentFlagsMask = 0,
    };
    AudioComponent component = AudioComponentFindNext(nullptr, &acdesc);
    if (component == nullptr) {
        LOG_CRITICAL(Audio_Sink, "Failed to find Sink AudioComponent");
        return;
    }
    err = AudioComponentInstanceNew(component, &audio_unit);
    if (err != noErr) {
        LOG_CRITICAL(Audio_Sink, "Failed to create new AudioComponent instance");
        return;
    }

    AudioStreamBasicDescription format_desc;
    FillOutASBDForLPCM(format_desc, (Float64)native_sample_rate, 2, 16, 16, false, false);
    err = AudioUnitSetProperty(audio_unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input,
                               0, &format_desc, sizeof format_desc);
    if (err != noErr) {
        LOG_CRITICAL(Audio_Sink, "Failed to set input property");
        return;
    }

    AURenderCallbackStruct callback{
        .inputProc = NativeCallback,
        .inputProcRefCon = this,
    };
    err = AudioUnitSetProperty(audio_unit, kAudioUnitProperty_SetRenderCallback,
                               kAudioUnitScope_Input, 0, &callback, sizeof callback);
    if (err != noErr) {
        LOG_CRITICAL(Audio_Sink, "Failed to set render callback");
        return;
    }

    err = AudioUnitInitialize(audio_unit);
    if (err != noErr) {
        LOG_CRITICAL(Audio_Sink, "Failed to initialize AudioUnit");
        return;
    }
}

CoreAudioSink::~CoreAudioSink() {
    if (!audio_unit) {
        return;
    }
    // Stopping first guarantees the render thread no longer touches this object.
    if (started) {
        if (AudioOutputUnitStop(audio_unit) != noErr) {
            LOG_CRITICAL(Audio_Sink, "Failed to stop AudioUnit Output");
        }
    }
    if (AudioUnitUninitialize(audio_unit) != noErr) {
        LOG_CRITICAL(Audio_Sink, "Failed to uninitialize AudioUnit");
    }
    AudioComponentInstanceDispose(audio_unit);
}

void CoreAudioSink::SetCallback(std::function<void(s16*, std::size_t)> cb) {
    // The render thread only starts after the callback is assigned, so no lock is needed.
    // The callback is expected to be set once, before audio output begins.
    this->cb = std::move(cb);
    if (!audio_unit || started) {
        return;
    }
    if (AudioOutputUnitStart(audio_unit) != noErr) {
        LOG_CRITICAL(Audio_Sink, "Failed to start AudioUnit Output");
        return;
    }
    started = true;
}

OSStatus CoreAudioSink::NativeCallback(void* ref_con, AudioUnitRenderActionFlags* action_flags,
                                       const AudioTimeStamp* timestamp, UInt32 bus_number,
                                       UInt32 number_frames, AudioBufferList* data) {
    CoreAudioSink* cas = (CoreAudioSink*)ref_con;
    if (cas->cb == nullptr)
        return noErr; // TODO: better error handling

    for (UInt32 i = 0; i < data->mNumberBuffers; i++) {
        const AudioBuffer buffer = data->mBuffers[i];
        cas->cb(reinterpret_cast<s16*>(buffer.mData), buffer.mDataByteSize / 4);
    }

    return noErr;
}

unsigned int CoreAudioSink::GetNativeSampleRate() const {
    if (audio_unit) {
        Float64 rate = 0;
        UInt32 size = sizeof(rate);
        if (AudioUnitGetProperty(audio_unit, kAudioUnitProperty_SampleRate, kAudioUnitScope_Input,
                                 0, &rate, &size) == noErr &&
            rate > 0) {
            return static_cast<unsigned int>(rate);
        }
    }
    return native_sample_rate;
}

std::vector<std::string> ListCoreAudioSinkDevices() {
    return {"auto"};
}
} // namespace AudioCore
