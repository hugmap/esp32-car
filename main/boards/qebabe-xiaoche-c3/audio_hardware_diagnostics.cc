#include "audio_hardware_diagnostics.h"
#include "config.h"
#include "codecs/es8311_audio_codec.h"

#include <driver/gpio.h>
#include <hal/gpio_ll.h>
#include <esp_log.h>
#include <esp_rom_sys.h>
#include <esp_timer.h>

namespace {
constexpr const char* kTag = "AudioHwDiag";
struct RegisterInfo { uint8_t address; const char* name; };
constexpr RegisterInfo kRegisters[] = {
    {0xfd, "CHIP_ID1"}, {0xfe, "CHIP_ID2"}, {0xff, "CHIP_VERSION"},
    {0x00, "RESET_MODE"}, {0x01, "CLOCK_SOURCE"}, {0x02, "CLOCK_DIV_MULT"},
    {0x03, "ADC_OSR"}, {0x04, "DAC_OSR"}, {0x05, "ADC_DAC_DIV"},
    {0x06, "BCLK_CONFIG"}, {0x07, "LRCK_HIGH"}, {0x08, "LRCK_LOW"},
    {0x09, "DAC_I2S_FORMAT"}, {0x0a, "ADC_I2S_FORMAT"},
    {0x0d, "SYSTEM_POWER_0D"}, {0x0e, "SYSTEM_POWER_0E"},
    {0x12, "DAC_POWER"}, {0x13, "SYSTEM_13"}, {0x14, "MIC_SELECT"},
    {0x15, "ADC_RAMP"}, {0x16, "MIC_GAIN"}, {0x17, "ADC_VOLUME"},
    {0x18, "ADC_ALC"}, {0x19, "ADC_ALC_LEVEL"}, {0x1a, "ADC_AUTOMUTE"},
    {0x1b, "ADC_HPF1"}, {0x1c, "ADC_HPF2"},
    {0x31, "DAC_MUTE"}, {0x32, "DAC_VOLUME"}, {0x37, "DAC_RAMP"},
    {0x44, "DAC_TO_ADC_TEST"}, {0x45, "GP_CONTROL"},
};
struct PinInfo { gpio_num_t pin; const char* name; };
constexpr PinInfo kPins[] = {
    {AUDIO_I2S_GPIO_MCLK, "MCK"}, {AUDIO_I2S_GPIO_BCLK, "BCK"},
    {AUDIO_I2S_GPIO_WS, "WS"}, {AUDIO_I2S_GPIO_DIN, "DO_to_ESP"},
    {AUDIO_I2S_GPIO_DOUT, "DI_from_ESP"}, {AUDIO_CODEC_PA_PIN, "EN"},
};
constexpr size_t kPinCount = sizeof(kPins) / sizeof(kPins[0]);
}

void ReadAudioDiagnosticRegisters(Es8311AudioCodec& codec) {
    ESP_LOGI(kTag, "v13 readback: 16kHz/16bit Philips I2S, ES8311 slave; read-only registers");
#if AUDIO_CODEC_USE_MCLK
    ESP_LOGI(kTag, "CLOCK TEST: external MCLK x256; expected REG01=0x3f REG02=0x00");
#else
    ESP_LOGI(kTag, "CLOCK TEST: BCLK-derived x8; MCK wiring unchanged; expected REG01=0xbf REG02=0x18");
#endif
    for (const auto& reg : kRegisters) {
        // Do not repeatedly transact on the known held-low fault path.
        if (!gpio_get_level(DISPLAY_SDA_PIN) || !gpio_get_level(DISPLAY_SCL_PIN)) {
            ESP_LOGW(kTag, "REG readback stopped: I2C line low; no retries");
            return;
        }
        int value = -1;
        if (!codec.ReadDiagnosticRegister(reg.address, value)) {
            ESP_LOGW(kTag, "REG 0x%02x read failed; stopping readback after bounded retries", reg.address);
            return;
        }
        ESP_LOGI(kTag, "REG 0x%02x %-18s = 0x%02x", reg.address, reg.name, value);
    }
}

void ObserveAudioDiagnosticPins(const char* stage) {
    // Observe the ESP32 pads while I2S keeps driving them. Do NOT reset GPIOs,
    // change directions, muxes, output signals, levels or pull resistors.
    // Only temporarily enable the input buffer, then restore its previous state.
    gpio_io_config_t original[kPinCount] = {};
    bool observe[kPinCount] = {};
    AudioPinActivity activity[kPinCount];
    for (size_t i = 0; i < kPinCount; ++i) {
        if (kPins[i].pin == GPIO_NUM_NC) continue;
        if (gpio_get_io_config(kPins[i].pin, &original[i]) != ESP_OK) continue;
        observe[i] = gpio_input_enable(kPins[i].pin) == ESP_OK;
    }
    const int64_t started = esp_timer_get_time();
    uint32_t jitter = static_cast<uint32_t>(started) | 1u;
    for (unsigned n = 0; n < 4096 && esp_timer_get_time() - started < 8000; ++n) {
        for (size_t i = 0; i < kPinCount; ++i) {
            if (observe[i]) activity[i].Add(gpio_get_level(kPins[i].pin) != 0);
        }
        // Vary sampling intervals to reduce aliasing; this is NOT a frequency meter.
        jitter ^= jitter << 13; jitter ^= jitter >> 17; jitter ^= jitter << 5;
        esp_rom_delay_us(1 + (jitter & 3));
    }
    const int64_t duration = esp_timer_get_time() - started;
    for (size_t i = 0; i < kPinCount; ++i) {
        // IDF 5.5 exposes input-enable only; restore just the input bit using
        // the same C3 low-level primitive as its internal input-disable helper.
        if (observe[i] && !original[i].ie) {
            gpio_ll_input_disable(GPIO_LL_GET_HW(0), kPins[i].pin);
        }
    }
    ESP_LOGI(kTag, "PIN stage=%s window_us=%ld; ESP32-end activity only, NOT frequency/waveform verification",
             stage, static_cast<long>(duration));
    for (size_t i = 0; i < kPinCount; ++i) {
        if (!observe[i]) {
            ESP_LOGW(kTag, "PIN %s unavailable", kPins[i].name);
            continue;
        }
        const auto& a = activity[i];
        ESP_LOGI(kTag, "PIN %s GPIO%d samples=%lu high=%lu transitions=%lu mux=%lu out_signal=%lu oe=%d peripheral_oe=%d",
                 kPins[i].name, static_cast<int>(kPins[i].pin),
                 static_cast<unsigned long>(a.samples), static_cast<unsigned long>(a.high_samples),
                 static_cast<unsigned long>(a.transitions), static_cast<unsigned long>(original[i].fun_sel),
                 static_cast<unsigned long>(original[i].sig_out), original[i].oe, original[i].oe_ctrl_by_periph);
    }
}
