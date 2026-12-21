#pragma once

#include "codecs/es8311_audio_codec.h"
#include "audio_hardware_diagnostics.h"
#include <esp_log.h>
#include <cstdint>
#include <vector>

// Only scalar levels are logged; microphone recordings are not saved or sent.
struct AudioLevelStats {
    uint32_t samples = 0;
    uint32_t zeros = 0;
    uint32_t clipped = 0;
    int minimum = 32767;
    int maximum = -32768;
    int64_t sum = 0;
    uint64_t absolute_sum = 0;

    void Add(const std::vector<int16_t>& data) {
        for (int value : data) {
            ++samples;
            zeros += value == 0;
            clipped += value == -32768 || value == 32767;
            if (value < minimum) minimum = value;
            if (value > maximum) maximum = value;
            sum += value;
            absolute_sum += value < 0 ? -value : value;
        }
    }
};

class Es8311DiagnosticCodec : public Es8311AudioCodec {
public:
    using Es8311AudioCodec::Es8311AudioCodec;

    void Start() override {
        ESP_LOGI("AudioDiag", "v13 PIN FIX: microphone RX=GPIO21, speaker TX=GPIO6; existing physical wiring retained");
        Es8311AudioCodec::Start();
        if (!input_enabled() || !output_enabled()) {
            ESP_LOGE("AudioDiag", "v13: codec unavailable; skipping diagnostics");
            return;
        }

        ReadAudioDiagnosticRegisters(*this);
        ObserveAudioDiagnosticPins("before_tones");
        ESP_LOGI("AudioDiag", "v13: two 1000Hz test tones, 300ms each; volume=%d, gain=%.1f",
                 output_volume(), input_gain());
        // Low-amplitude PCM; preserve the user's volume setting and NVS.
        // Start runs before the audio-service tasks, so there is no competing writer.
        constexpr int16_t sine[] = {0, 765, 1414, 1848, 2000, 1848, 1414, 765,
                                    0, -765, -1414, -1848, -2000, -1848, -1414, -765};
        std::vector<int16_t> block(320); // 20ms at this board's 16kHz sample rate
        for (int chunk = 0; chunk < 50; ++chunk) {
            const bool tone = chunk < 15 || (chunk >= 25 && chunk < 40);
            for (size_t i = 0; i < block.size(); ++i) {
                block[i] = tone ? sine[i % 16] : 0;
            }
            // The final 200ms of silence also drains the preceding tone from DMA.
            Es8311AudioCodec::OutputData(block);
            // Eight DMA buffers hold 160ms at 16kHz. A write completes when
            // queued, before those samples reach the pad; observe after that delay.
            if (chunk == 12) ObserveAudioDiagnosticPins("first_tone_after_buffer");
            if (chunk == 37) ObserveAudioDiagnosticPins("second_tone_after_buffer");
        }
        ESP_LOGI("AudioDiag", "Speaker test submitted. Check for two beeps; this log does not prove sound output.");
        // Sample before network startup, so Wi-Fi cannot prevent this test.
        // Audio-service reader tasks have not started yet; there is one reader.
        ESP_LOGI("AudioDiag", "v13: local microphone test before Wi-Fi, about one second");
        for (int chunk = 0; chunk < 50; ++chunk) {
            if (!InputData(block)) {
                ESP_LOGE("AudioDiag", "Local microphone read failed; stopping test");
                break;
            }
        }
        input_stats_ = {};
        ObserveAudioDiagnosticPins("after_local_mic");
        ESP_LOGI("AudioDiag", "v13 startup diagnostics complete; normal startup continues");
    }

    bool InputData(std::vector<int16_t>& data) override {
        if (!Es8311AudioCodec::InputData(data)) return false;
        input_stats_.Add(data);
        // About one line per second of captured audio, with no per-frame logging.
        if (input_stats_.samples >= static_cast<uint32_t>(input_sample_rate())) {
            ESP_LOGI("AudioDiag", "MIC n=%lu min=%d max=%d mean=%ld abs_avg=%lu zeros=%lu clipped=%lu",
                     (unsigned long)input_stats_.samples, input_stats_.minimum, input_stats_.maximum,
                     (long)(input_stats_.sum / input_stats_.samples),
                     (unsigned long)(input_stats_.absolute_sum / input_stats_.samples),
                     (unsigned long)input_stats_.zeros, (unsigned long)input_stats_.clipped);
            input_stats_ = {};
        }
        return true;
    }

private:
    AudioLevelStats input_stats_;
};
