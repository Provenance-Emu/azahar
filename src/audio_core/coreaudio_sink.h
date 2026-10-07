// Copyright 2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the misc/licenses/gplv2.txt file included.

#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>
#include <AudioUnit/AudioUnit.h>

#include "audio_core/sink.h"

namespace AudioCore {
class CoreAudioSink final : public Sink {
public:
    explicit CoreAudioSink(std::string device_id);
    ~CoreAudioSink() override;

    unsigned int GetNativeSampleRate() const override;

    void SetCallback(std::function<void(s16*, std::size_t)> cb) override;

private:
    AudioUnit audio_unit = nullptr;
    bool started = false;
    std::function<void(s16*, std::size_t)> cb = nullptr;

    static OSStatus NativeCallback(void* ref_con, AudioUnitRenderActionFlags* action_flags,
                                   const AudioTimeStamp* timestamp, UInt32 bus_number,
                                   UInt32 number_frames, AudioBufferList* data);
};

std::vector<std::string> ListCoreAudioSinkDevices();
} // namespace AudioCore
