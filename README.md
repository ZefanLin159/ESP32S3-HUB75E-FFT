# ESP32-S3 HUB75E FFT 音乐频谱仪

基于 ESP32-S3 + INMP441 I2S 麦克风 + HUB75E 64×64 像素屏的实时音乐频谱显示器。

## 功能

- 通过 INMP441 采集环境音乐（单声道 I2S，16bit，44.1kHz）。
- 使用 `espressif/dl_fft` 的 `dl_rfft_f32` 做 512 点实数 FFT。
- 对数频带映射到 16 根频谱柱。
- 在 64×64 HUB75E 像素屏上以彩虹柱状图实时显示。

## 硬件连接

| 功能 | 默认 GPIO |
|------|----------|
| MIC BCLK | 10 |
| MIC WS/LRC | 11 |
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
- `FFT size`：默认 512（需为 2 的幂）
- `Number of spectrum bars`：默认 16
- `Spectrum smoothing factor`：默认 70（越大越平滑）
- `Display refresh rate`：默认 30 FPS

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
