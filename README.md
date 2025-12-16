# STM32F103C8T6+ Activity Detection Model + Federated Learning (FL) + Differential Privacy (DP)

The repository contains an STM32CubeIDE project for **real-time Human Activity Recognition (HAR)** on **STM32F103C8T6 (Blue Pill)** using an MPU6050 and an SSD1306 OLED display.  
It also includes a **PC-as-server** demo of **Federated Learning (FL)** with **Differential Privacy (DP)** over **UART (USB‑TTL)** in **pc_server**.

## Features

- **Real-time sensing + inference** on STM32F103 (Cortex‑M3)
  - IMU sampling: **20 Hz**
  - Window: **90 samples (4.5 s)**, input shape **(90, 3)** (accelerometer)
  - 6 classes: **Walking, Jogging, Upstairs, Downstairs, Standing, Sitting**
- **On-device ultra-lightweight 1D CNN inference**
  - Implemented as a **manual forward pass** (without **any** package)
  - Weights stored as C arrays in `Core/Inc/model_weights.h`
- **OLED UI** (SSD1306 over I2C) for activity + confidence
- **Federated Learning (demo) over UART**
  - PC Python script acts as the **server**
  - STM32 is the **client**
  - Training strategy: **fine-tune output layer only (12→6)** using the CNN’s last hidden vector
- **Differential Privacy (demo)**
  - L2 clipping + Gaussian noise on the uploaded gradient
  - Simplified epsilon accounting

## Hardware

### Required

- STM32F103C8T6 board (Blue Pill)
- MPU6050 / MPU6000-compatible IMU
- SSD1306 OLED (128×64, I2C)
- ST‑Link (for flashing/debug)
- USB‑TTL adapter (CH340/CP2102/FT232) for UART to PC

### Wiring

#### I2C (MPU6050 + OLED share I2C1)

- **PB6** → I2C1_SCL  
- **PB7** → I2C1_SDA  
- OLED I2C address (typical): **0x3C** (7‑bit)  
- MPU6050 I2C address (typical): **0x68** (7‑bit), 8‑bit = **0xD0**

Recommended (important for stability with two I2C devices):

- External pull-ups on SDA/SCL: **2.2kΩ–4.7kΩ to 3.3V**
- Short wires, common GND, good 3.3V supply, add 0.1µF decoupling near modules

#### UART (PC FL server ↔ STM32 USART1)

- USB‑TTL **TXD → PA10 (USART1_RX)**
- USB‑TTL **RXD → PA9 (USART1_TX)**
- USB‑TTL **GND → GND** (must share ground)
- Baud: **115200**, 8N1

## Project Structure

```
ActivityRecognition_TFLite/
├── Core/
│   ├── Inc/                # headers (MPU6050, SSD1306, FL/DP modules, model weights)
│   └── Src/                # sources (main, inference, drivers, FL/DP modules)
├── Drivers/                # STM32 HAL/CMSIS
├── Middlewares/            # TensorFlow Lite sources, not used because of limited SRAM
├── pc_server/              # PC Python serial server for FL
│   ├── fl_server_serial.py
│   └── requirements.txt
└── ActivityRecognition_TFLite.ioc
```

## Model (What actually runs on STM32)

### Input / Output

- **Input**: 90×3 accelerometer window (float), `TFLM_INPUT_SIZE=270`
- **Output**: 6‑class softmax probabilities
  - 0: Walking
  - 1: Jogging
  - 2: Upstairs
  - 3: Downstairs
  - 4: Standing
  - 5: Sitting

### Architecture (ultra-light 1D CNN)

- Conv1D: 6 filters, kernel=5, stride=2 → (45, 6)
- Conv1D: 8 filters, kernel=3, stride=2 → (23, 8)
- GlobalAvgPool → (8,)
- Dense: 8→12 (ReLU)
- Dense: 12→6 (Softmax)

**Note:** For FL, only the final layer (12→6) is updated at runtime.

## Build & Flash (STM32CubeIDE)

1. Open the project folder in **STM32CubeIDE**
2. Build: **Project → Build All**
3. Flash with ST‑Link: **Run → Debug** (or Run) and start the program

## Federated Learning + DP Demo (PC as server over UART)

### Install Python dependencies

```bash
cd pc_server
pip install -r requirements.txt
```

### Run the server

```bash
python fl_server_serial.py --port COM3 --baud 115200
```

Replace `COM3` with your actual port.

### Server commands

- `hello` : handshake with STM32 client
- `get` : fetch current output-layer model (78 floats)
- `setdp <C> <sigma> <delta>` : configure DP on device
- `label <0-5>` : arm a label for the **next window**
- `step` : wait for one DP gradient update, apply it, then push the new model back
- `auto <0-5>` : `label` + `step` (recommended)
- `quit`

### Typical workflow

1. `hello`
2. `get`
3. `setdp 1.0 1.0 1e-5`
4. `auto 5` (sit still during the next 4.5s window)

Expected output (successful round):

```
[PC] ACK: LBL
[PC] UPDATE received: ...
[PC] ACK: SET
```

## Notes & Troubleshooting

### “COM port not found”

- Ensure a **USB‑TTL** adapter is connected and drivers are installed.
- Run: `python -m serial.tools.list_ports`

### “PermissionError: Access is denied”

- Another program is using the COM port. Close any serial monitor (CubeIDE terminal, PuTTY, SSCOM, etc.).

### `auto` makes one class jump to ~99%

- The demo fine-tunes only the output layer with very few labeled windows. This can overfit quickly.

- Reduce server learning rate:

  ```bash
  python fl_server_serial.py --port COM3 --baud 115200 --server_lr 0.1
  ```

- Mix labels across classes rather than repeating a single class many times.

### OLED/I2C instability

- Two I2C devices on the same bus require good pull-ups and wiring.
- Prefer **2.2kΩ–3.3kΩ** pull-ups if you see timeouts/recoveries.

