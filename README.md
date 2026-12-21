# 小智语音小车 · ESP32-C3

![小智语音小车宣传图，白色双轮车身和蓝色 OLED 表情屏](docs/images/esp32-car-banner.jpg)

说一句「你好小智，向前走两秒」，让小车听懂指令、转动车轮。想自己驾驶时，打开手机浏览器就能接管方向和速度。

**固件 2.1.0** · ESP32-C3 4MB · ESP-IDF v5.5.4 · GPL-3.0 · 创客老龙

[硬件接线](#wiring) · [语音示例](#voice) · [网页遥控](#remote) · [编译与烧录](#build) · [交流群](#community)

## 1. 项目介绍

这是一台两轮差速小车。ESP32-C3 负责本地唤醒、音频采集和播放、驱动电机、显示表情以及提供网页遥控。联网后，小智语音服务负责对话，并通过 MCP 工具把自然语言指令交给小车执行。

- **语音驾驶**　控制方向、速度和时长，也可以让小车跳舞、转圈或执行一串动作。
- **网页遥控**　在同一局域网内用摇杆驾驶，调整速度上限和电机方向。
- **OLED 表情**　屏幕会眨眼、显示情绪和待机时钟，也可以切换到对话文字。
- **激光测距**　支持水平朝前安装的 VL53L0X，网页可查看距离和调整阈值。

本仓库发布 4MB 直驱版固件源码。首次使用可从[编译与烧录](#build)开始。

<a id="wiring"></a>
## 2. 硬件配置

| 模块 | 型号及用途 |
| --- | --- |
| 主控 | ESP32-C3，4MB Flash，DIO 80 MHz |
| 音频 | ES8311 编解码器 + NS4150B 功放，I²S0 全双工，录放音均为 16 kHz |
| 显示 | SSD1306 OLED，128 × 64，I²C 地址 0x3C 或 0x3D |
| 电机 | MX1508 双 H 桥，四路 GPIO 直接控制左右两个直流减速电机 |
| 测距 | VL53L0X，水平朝前，I²C 地址 0x29 |
| 按键 | GPIO0 与 GND 之间接常开按键，低电平有效 |

### 接线速查

下表的输入、输出方向以 **ESP32-C3** 为准。引脚定义见 [config.h](main/boards/qebabe-xiaoche-c3/config.h)。

| ESP32-C3 引脚 | 连接位置 | 用途 |
| --- | --- | --- |
| GPIO8 / GPIO9 | SCL / SDA | OLED、ES8311 和 VL53L0X 共用 I²C 总线 |
| GPIO4 / GPIO5 / GPIO10 | BCK / WS / MCK | I²S 位时钟、帧时钟、主时钟 |
| **GPIO21** | 音频模块录音数据输出端 | 麦克风数据进入 ESP32-C3，DIN / RX |
| **GPIO6** | 音频模块播放数据输入端 | ESP32-C3 发出播放数据，DOUT / TX |
| GPIO20 | NS4150B 功放 EN | 固件默认高电平使能 |
| GPIO2 / GPIO1 | MX1508 IN1 / IN2 | 左电机正转 / 反转 |
| GPIO3 / GPIO7 | MX1508 IN3 / IN4 | 右电机正转 / 反转 |
| GPIO0 | 应用按键 | 单击控制对话，双击切换屏幕模式 |
| GPIO18 / GPIO19 | USB D− / D+ | USB Serial/JTAG 烧录与日志 |

断电接线，各模块共地。数字信号和 I²C 上拉使用 3.3 V，模块供电请核对所用板卡规格。功放 EN 接 GPIO20，勿接主控的 EN 复位脚。接音频数据线时按收发方向核对模块丝印。

GPIO9 已用作 SDA。如果开发板的 BOOT 键接在 GPIO9，运行时请用独立的 GPIO0 应用按键控制对话。首次测试建议架空车轮，确认方向后再放到平地低速试车。

<a id="voice"></a>
## 3. 语音控制

联网并完成激活后，说「你好小智」或单击应用按键唤醒，再试试下面的说法。

| 试着说 | 小车执行的动作 |
| --- | --- |
| 「往前走」「后退」 | 双轮同向行驶 |
| 「左转」「右转」「原地转圈」 | 左右轮差速或反向旋转 |
| 「用一半速度前进 3 秒」 | 按指定速度和时长行驶 |
| 「边往前走边向左拐」 | 调节左右轮速度，走出弧线 |
| 「跳舞 5 秒」「扭一扭」 | 执行预设动作，配合屏幕表情 |
| 「前面有多远？」 | 读取前向测距数据 |
| 「停下」 | 停止电机和探索动作 |

语音服务会根据指令选择工具。固件提供 21 种预设动作及表情指令，还支持连续编排。速度指令会叠加网页设置的全局速度上限。

<details>
<summary>开发者示例 · 查看差速控制参数</summary>

调用 <code>self.motor.drive</code> 时，下面的参数表示直行 3 秒，油门为 50%。

```json
{
  "steer": 0,
  "throttle": 50,
  "duration_ms": 3000
}
```

转向和油门的取值范围均为 -100 到 100，单次持续时间为 100 到 10000 毫秒。油门为负时后退。将油门设为 0、转向设为 100 或 -100 可原地转向。工具实现见 [板级控制代码](main/boards/qebabe-xiaoche-c3/compact_wifi_board.cc)。

</details>

**按键操作**　待机时单击可唤醒，播报中单击可打断，聆听时单击可退出。双击可在表情与对话文字之间切换。

<a id="remote"></a>
## 4. 网页遥控

1. 让手机或电脑与小车连接同一局域网。在串口日志中找到 `Got IP` 后面的地址，也可以从路由器的设备列表查看。
2. 在浏览器输入小车的 HTTP 地址，例如 `http://192.168.1.23/`。请替换为实际 IP。
3. 点 **进入控制页面**。控制期间语音交互暂停。只想唤醒或打断对话时，可在首页点 **切换对话**。
4. 将速度滑块调低，拖动摇杆或按方向键试车。需要停车时点 **立即停止**。
5. 点 **退出控制** 恢复语音交互。

| 网页选项 | 用法 |
| --- | --- |
| 速度 | 在 30% 至 100% 之间设置全局速度上限 |
| 屏幕 | 选择表情或对话文字 |
| 接线修正 | 左右电机对调，或分别反转左、右电机方向，修改后自动保存 |
| 距离保护 | 查看 VL53L0X 测距值，按毫米调整参数后点 **保存阈值** |

建议只在可信局域网中使用遥控页面，避免将设备的 HTTP 端口暴露到公网。

<a id="build"></a>
## 5. 编译与烧录

### 准备环境

安装 Git 和 [ESP-IDF v5.5.4](https://docs.espressif.com/projects/esp-idf/zh_CN/v5.5.4/esp32c3/get-started/index.html)，安装工具链时选择 ESP32-C3。首次编译需联网，ESP-IDF 组件管理器会按 [依赖锁定文件](dependencies.lock) 下载组件。

**Windows**　打开安装包提供的 ESP-IDF v5.5.4 PowerShell，确认 `idf.py --version` 能输出版本号。

**macOS**　在终端加载 ESP-IDF 环境。下例使用默认安装位置，请按实际路径调整。

```sh
. "$HOME/esp/esp-idf/export.sh"
idf.py --version
```

### 克隆并编译

两个系统均可在已加载 ESP-IDF 的终端中执行下面的命令。

```sh
git clone https://github.com/hugmap/esp32-car.git
cd esp32-car
idf.py -D IDF_TARGET=esp32c3 build
```

项目默认使用 `qebabe-xiaoche-c3` 板型、[4MB 分区表](partitions/v2/4m.csv) 和 ES8311 音频。首次构建会生成配置、中文提示音索引、字体和「你好小智」唤醒模型资源，无需手动复制旧工程的配置。

### 烧录与串口监视

用支持数据传输的 USB 线连接开发板，选择实际端口。首次请执行完整的 `flash`，将引导程序、分区表、应用和资源一起写入。

**Windows**　可在设备管理器查看 COM 口。

```powershell
idf.py -p COM3 flash monitor
```

**macOS**　先列出 USB 串口，再将示例端口替换为实际设备名。

```sh
ls /dev/cu.usb*
idf.py -p /dev/cu.usbmodem1101 flash monitor
```

按 `Ctrl+]` 退出串口监视器。公开版默认关闭开机测试音和麦克风幅度日志。如需排查音频，可在 [config.h](main/boards/qebabe-xiaoche-c3/config.h) 中将 `AUDIO_DIAGNOSTICS_ENABLED` 改为 `1`，重新编译并烧录。

### 第一次联网

1. 未保存 Wi-Fi 时，小车会进入配网模式。用手机连接屏幕显示的 `Xiaozhi-XXXX` 热点。
2. 打开配网页。如果没有自动弹出，可访问 `http://192.168.4.1/`。选择 2.4 GHz Wi-Fi 并填写密码。
3. 连网后，若屏幕显示激活码，按小智服务的提示在控制台添加设备并完成激活。
4. 等待设备进入待机状态，说「你好小智」测试对话。手机切回同一局域网后即可使用[网页遥控](#remote)。

更换 Wi-Fi 时，按住 **GPIO0 应用按键** 再上电，进入配网模式后松开。

## 6. 目录结构

| 位置 | 内容 |
| --- | --- |
| [main/boards/qebabe-xiaoche-c3](main/boards/qebabe-xiaoche-c3/) | 引脚、按键、音频初始化、电机动作与激光测距 |
| [main/boards/common](main/boards/common/) | 公共板级接口与联网逻辑 |
| [main/audio](main/audio/) | ES8311、音频服务与本地唤醒 |
| [main/display](main/display/) | OLED 表情、时钟与文字显示 |
| [main/web_server](main/web_server/) | 内置遥控网页及 WebSocket 服务 |
| [main/protocols](main/protocols/) | MQTT 与 WebSocket 通信 |
| [main/assets](main/assets/) | 语言文本、提示音与公共音效 |
| [scripts](scripts/) | 语言头文件生成与固件资源打包 |
| [partitions/v2](partitions/v2/) | 4MB Flash 分区布局 |

## 7. 开源地址

[https://github.com/hugmap/esp32-car.git](https://github.com/hugmap/esp32-car.git)

反馈问题时，请附上固件版本、模块型号、复现步骤和相关日志。发布日志前请隐去 Wi-Fi 信息、设备标识和激活码。

## 8. 许可证

本项目由 **创客老龙** 基于 [mohutubiao/ZHINENG-xiaoche-C3MINI](https://github.com/mohutubiao/ZHINENG-xiaoche-C3MINI) 二次开发，针对 4MB ESP32-C3 小车适配 ES8311 + NS4150B 音频模块。原始语音助手框架来自 [78/xiaozhi-esp32](https://github.com/78/xiaozhi-esp32)。

固件整体采用 **GNU General Public License v3.0**。使用、修改和分发时请遵守 [LICENSE](LICENSE)。上游版权声明、第三方组件和素材来源见 [NOTICE](NOTICE)。

<a id="community"></a>
## 9. 交流

**抖音：创客老龙**

欢迎分享你做的小车。用抖音扫一扫下方分享码，加入「电子 DIY 资料分享」群聊。

<p align="center">
  <img src="docs/images/douyin-group.jpg" width="300" alt="抖音群聊分享码，电子 DIY 资料分享">
</p>
