#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// ES8311 + NS4150B：I2S0 全双工，录放音共用 BCK/WS，采样率必须相同。
// 服务端的其他采样率由 AudioService 在播放前重采样。
#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 16000

// 声音诊断版：上电两声短音，串口每秒输出麦克风幅度；正式使用时设为 0。
#define AUDIO_DIAGNOSTICS_ENABLED 0

// 当前 v13 使用 ES8311 的 BCLK 派生时钟（16kHz / 16-bit，BCLK=512kHz）。
// MCK 仍保持生成和连接；不要因 USE_MCLK=0 拆掉现有接线。
// 接线方式见 README.md 第 2 节。
// DIN/DOUT 从 ESP32 角度命名，不能直接当作音频板 DI/DO 丝印。
#define AUDIO_CODEC_USE_MCLK 0

#define AUDIO_I2S_GPIO_MCLK GPIO_NUM_10  // 大板 MCK
#define AUDIO_I2S_GPIO_BCLK GPIO_NUM_4   // 大板 BCK
#define AUDIO_I2S_GPIO_WS   GPIO_NUM_5   // 大板 WS
#define AUDIO_I2S_GPIO_DIN  GPIO_NUM_21  // 2026-12-06 实物验证：麦克风数据进入 GPIO21
#define AUDIO_I2S_GPIO_DOUT GPIO_NUM_6   // 2026-12-06 实物验证：播放数据从 GPIO6 发出

// EN 暂按功放高电平使能配置，接线前需按该模块原理图确认。
// 低电平使能改为 true；无需 GPIO 控制时将 AUDIO_CODEC_PA_PIN 改为 GPIO_NUM_NC。
// GPIO20/21 不再用于 UART0；控制台必须走 USB Serial/JTAG 或关闭。
#define AUDIO_CODEC_PA_PIN      GPIO_NUM_20
#define AUDIO_CODEC_PA_INVERTED false

// 首选的 7 位 I2C 地址；启动时探测 0x18/0x19，并优先使用此地址。
// 传给 esp_codec_dev 时左移 1 位（0x18 -> 0x30）。SCL/SDA 与 OLED、VL53L0X 共用。
#define AUDIO_CODEC_I2C_ADDRESS 0x18

// OLED SSD1306 0.96 寸 4 脚（I2C, 地址 0x3C）
//   模块自带 4.7K 上拉（市售 4 脚 OLED 基本都带），
//   同时也满足 GPIO8/GPIO9 的 strapping 启动高电平要求
// ⚠️ 接线定稿（别和上面的注释搞混）：SDA → GPIO9，SCL → GPIO8。
//    4 针模块常见顺序 GND-VCC-SCL-SDA，插错一格就会把某根线压到 GND 上，
//    表现是 "SCL(SDA) held low"，整条总线（含测距 0x29）一起挂。
#define DISPLAY_SDA_PIN GPIO_NUM_9
#define DISPLAY_SCL_PIN GPIO_NUM_8
#define DISPLAY_WIDTH   128
#define DISPLAY_HEIGHT  64
#define DISPLAY_MIRROR_X true
#define DISPLAY_MIRROR_Y true

// MX1508 直接控制两路直流电机。GPIO2 是 strapping 引脚，复位时可能短暂拉高。
#define MOTOR_LF_GPIO GPIO_NUM_2   // Left Forward  (MX1508 IN1)
#define MOTOR_LB_GPIO GPIO_NUM_1   // Left Backward (MX1508 IN2)
#define MOTOR_RF_GPIO GPIO_NUM_3   // Right Forward (MX1508 IN3)
#define MOTOR_RB_GPIO GPIO_NUM_7   // Right Backward(MX1508 IN4)

// 应用按键：GPIO0 与 GND 间的常开按键，低电平有效。
// BOOT_BUTTON_GPIO 是历史宏名，不代表当前开发板的实体 BOOT 一定接 GPIO0。
// 空闲时唤醒，播放时打断，聆听时退出；逻辑见 HandleToggleChatEvent()。
// GPIO9 已用于共用 I2C SDA；若实体 BOOT 接 GPIO9，运行时不能用它做对话键。
// 不要将此宏直接改成 GPIO9，否则会与音频控制总线冲突。
#define BOOT_BUTTON_GPIO GPIO_NUM_0

// GPIO18/19 留给 USB Serial/JTAG。

#endif // _BOARD_CONFIG_H_
