#pragma once

#include <cstdint>

class Es8311AudioCodec;

// Counts observed levels, not physical edges: software sampling can alias a clock.
// A positive transitions count proves activity; zero cannot prove no clock.
struct AudioPinActivity {
    uint32_t samples = 0;
    uint32_t high_samples = 0;
    uint32_t transitions = 0;
    bool previous = false;

    void Add(bool high) {
        if (samples && high != previous) ++transitions;
        ++samples;
        high_samples += high;
        previous = high;
    }
};

void ReadAudioDiagnosticRegisters(Es8311AudioCodec& codec);
void ObserveAudioDiagnosticPins(const char* stage);
