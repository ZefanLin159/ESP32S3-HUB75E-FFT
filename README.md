# ESP32-S3 HUB75E FFT 音乐频谱仪

基于 ESP32-S3 + INMP441 I2S 麦克风 + HUB75E 64×64 像素屏的实时音乐频谱显示器。

## 功能

- 通过 INMP441 采集环境音乐（单声道 I2S，16bit，44.1kHz）。
- 使用 `espressif/dl_fft` 的 `dl_rfft_f32` 做 1024 点实数 FFT。
- 对数频带映射到 16 根频谱柱。
- 在 64×64 HUB75E 像素屏上以彩虹柱状图实时显示。

## 硬件连接

| 功能 | 默认 GPIO |
|------|----------|
| MIC BCLK | 6 |
| MIC WS/LRC | 7 |
| MIC DIN | 3 |
| HUB75E R1 | 35 |
| HUB75E G1 | 36 |
| HUB75E B1 | 37 |
| HUB75E R2 | 14 |
| HUB75E G2 | 12 |
| HUB75E B2 | 13 |
| HUB75E A | 8 |
| HUB75E B | 18 |
| HUB75E C | 5 |
| HUB75E D | 17 |
| HUB75E E | 21 |
| HUB75E LAT | 4 |
| HUB75E OE | 15 |
| HUB75E CLK | 16 |

引脚可在 `idf.py menuconfig` 中修改：
- `FFT Spectrum Configuration -> GPIO Pins`：麦克风引脚
- `HUB75E Display Driver`：像素屏引脚

### INMP441 声道选择

INMP441 的 `L/R` 引脚必须固定接 **GND** 或 **3.3V**，不能悬空：
- `L/R = GND` → 数据在 I2S **左声道** 输出
- `L/R = 3.3V` → 数据在 I2S **右声道** 输出

当前代码默认按 `L/R = 3.3V` 配置，读取右声道（`I2S_STD_SLOT_RIGHT`）。如果改接 GND，在 `idf.py menuconfig` 中关闭：

```
FFT Spectrum Configuration -> GPIO Pins -> Microphone outputs on right I2S slot
```

或者在 `main/mic_hal.c` 中把 `I2S_STD_SLOT_RIGHT` 改为 `I2S_STD_SLOT_LEFT`。

## 构建与烧录

使用 ESP-IDF v5.4 PowerShell 或 CMD：

```powershell
cd E:\thinking\ESP32S3-HUB75E-FFT
. D:\softwares\esp\v5.4.4\.espressif\v5.4.4\esp-idf\export.ps1
idf.py set-target esp32s3
idf.py menuconfig
idf.py build
idf.py -p COMx flash monitor
```

## 可调参数

在 `idf.py menuconfig -> FFT Spectrum Configuration` 中可调整：

- `Audio sample rate`：默认 44100 Hz
- `FFT size`：默认 1024（需为 2 的幂）
- `Number of spectrum bars`：默认 16
- `Spectrum smoothing factor`：默认 70（越大越平滑）
- `Display refresh rate`：默认 30 FPS

## 16 段频谱柱说明

当前配置：`FFT_SIZE = 1024`，频率范围 `80 Hz ~ 10 kHz`，按对数划分。

| 音柱 | 频率范围 | 主要声音成分 |
|:--:|:--:|:---|
| 0 | 80 ~ 108 Hz | 次低频 / 低音鼓下半身，更多“体感” |
| 1 | 108 ~ 146 Hz | 低音 / 男声低频、大提琴 |
| 2 | 146 ~ 197 Hz | 中低音 / 贝斯、鼓的厚度 |
| 3 | 197 ~ 267 Hz | 中低音 / 男声胸腔共鸣、吉他低音弦 |
| 4 | 267 ~ 360 Hz | 中低频 / 人声与乐器主体 |
| 5 | 360 ~ 486 Hz | 中低频 / 女声中低频、军鼓 body |
| 6 | 486 ~ 657 Hz | 中频 / 人声核心，电话音质主要区域 |
| 7 | 657 ~ 888 Hz | 中频 / 人声清晰度、小提琴、吉他 |
| 8 | 888 ~ 1199 Hz | 中频 / 人声高音区、钢琴 |
| 9 | 1.2 ~ 1.62 kHz | 中高频 / 人声字音清晰度 |
| 10 | 1.62 ~ 2.19 kHz | 中高频 / 齿音、踩镲 |
| 11 | 2.19 ~ 2.95 kHz | 高频 / 吊镲、弦乐泛音 |
| 12 | 2.95 ~ 4.0 kHz | 高频 / 镲片亮度、铃鼓 |
| 13 | 4.0 ~ 5.39 kHz | 高频 / 齿音、金属打击乐 |
| 14 | 5.39 ~ 7.27 kHz | 极高频 / 镲片泛音、女声极高频 |
| 15 | 7.27 ~ 10 kHz | 极高频 / 打击乐泛音、录音环境细节 |

不同音乐类型的典型表现：

| 音乐类型 | 主要亮起的音柱 |
|:---|:---|
| 重低音 / EDM / 嘻哈 | 音柱 0~4 |
| 流行 / 摇滚 | 音柱 5~10 |
| 人声 / 清唱 | 音柱 6~9 |
| 古典 / 弦乐 | 音柱 7~14 |
| 打击乐 / 金属 | 音柱 10~15 |

## 项目结构

```
.
├── main/                 # 主程序
│   ├── app_main.c        # 入口与任务创建
│   ├── mic_hal.c/.h      # INMP441 I2S 采集
│   ├── spectrum_fft.c/.h # FFT + 频谱映射
│   └── display_task.c/.h # 显示渲染任务
└── components/
    ├── hub75e_driver/    # HUB75E DMA 驱动封装
    ├── ui_draw/          # 简单 UI 绘制
    ├── ESP32-HUB75-MatrixPanel-I2S-DMA/  # HUB75E DMA 库
    └── espressif__dl_fft/ # FFT 库
```

## 参考

- 像素屏初始化参考 `E:/thinking/ESP32S3-HUB75E`。
- HUB75E 库：[ESP32-HUB75-MatrixPanel-I2S-DMA](https://github.com/mrfaptastic/ESP32-HUB75-MatrixPanel-I2S-DMA)
- FFT 库：[espressif/dl_fft](https://components.espressif.com/components/espressif/dl_fft)
