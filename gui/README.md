# PYSensStudio

https://github.com/user-attachments/assets/64a28311-d8cd-44ce-a233-cc197ec5916d

Firmware and a desktop evaluation GUI for the ST **LSM6DSO16IS** IMU with its **ISPU** (Intelligent Sensor Processing Unit).

The board runs a 9-axis sensor fusion program on the ISPU. The STM32 reads the result together with the raw sensor data and streams it over USB. The GUI loads the ISPU program, then shows the orientation in 3D and plots the sensor data live.

The firmware is built in VS Code with the **STM32Cube extension**, and can be imported into STM32CubeIDE as a CMake project. The GUI uses the Qt framework through **PySide6**.

```
LIS2MDL ──aux I2C──► LSM6DSO16IS + ISPU ──I2C──► STM32F401RE ──UART/USB──► Python GUI
 (mag)               (acc, gyro, fusion)          (firmware)    (ST-LINK VCP)  (PySide6)
```

## Hardware

- [NUCLEO-F401RE](https://www.st.com/en/evaluation-tools/nucleo-f401re.html)
- [X-NUCLEO-IKS4A1](https://www.st.com/en/evaluation-tools/x-nucleo-iks4a1.html) motion MEMS and environmental sensor shield
- USB cable for the ST-LINK

### IKS4A1 jumper setting

The fusion needs the magnetometer behind the LSM6DSO16IS sensor hub. Set the shield to **mode 2, LSM6DSO16IS sensor hub**:

| Jumper | Position |
|---|---|
| J4 | 7-8 (HUB2_SDx = SENS_SDA) |
| J5 | 7-8 (HUB2_SCx = SENS_SCL) |

In this mode the LIS2MDL is on the auxiliary bus. It does not show up in an I2C scan from the STM32. See UM3239 for the full jumper table.

### Pins

| Function | STM32 pin | Notes |
|---|---|---|
| I2C1 SCL / SDA | PB8 / PB9 | Arduino I2C, 1 MHz |
| USART2 TX / RX | PA2 / PA3 | ST-LINK virtual COM port, 115200 8N1 |
| LSM6DSO16IS INT1 | PC0 (A5) | EXTI0, ISPU data-ready |

## Repository layout

```
firmware/nucleo-f401re/iks4a1/   STM32 firmware (CubeMX + CMake)
  iks4a1.ioc                     CubeMX configuration
  lib/app/                       command interface, streaming state machine
  lib/serial/                    UART with RX circular DMA and TX DMA
  lib/sensor/                    I2C register access, WHO_AM_I scan
  lib/log/                       printf-style logging over SWV/ITM (not in the build yet)
gui/                             Python GUI (uv project)
  src/gui/app.py                 main window, 3D view, plots
  src/gui/worker.py              load and stream worker threads
  src/gui/examples/              ISPU programs in ST JSON format
```

## Firmware

### Build

Requirements: CMake, Ninja, the Arm GNU toolchain (`arm-none-eabi-gcc`), and STM32CubeProgrammer for flashing. The STM32Cube extension for VS Code installs all of them.

```powershell
cd firmware/nucleo-f401re/iks4a1
cmake --preset Debug
cmake --build --preset Debug
```

### Flash

```powershell
STM32_Programmer_CLI -c port=SWD -w build/Debug/iks4a1.elf -v -rst
```

The project also opens in STM32CubeIDE through the `.ioc` file.

## Serial protocol

### Commands

Text lines at 115200 baud, ended with `\r\n`. Numbers accept decimal or `0x` hex.

| Command | Reply | Action |
|---|---|---|
| `HELP` | command list | Print all commands |
| `READY` | `OK` | Check that the board is ready |
| `PING` | `PONG` | Connection test |
| `WRITE <reg> <value>` | `OK` | Write one LSM6DSO16IS register |
| `DELAY <ms>` | `OK` | Wait, used by configuration files |
| `START` | `OK` | Start streaming |
| `STOP` | `OK` | Stop streaming |

Errors are replied as `ERROR: <reason>`. Unknown commands are replied as `UNKNOWN: <command>`.

Commands are accepted while streaming, so `STOP` works at any time.

### Stream packet

While streaming, the board sends one binary packet per ISPU data-ready interrupt, at about 104 Hz. Each packet is 37 bytes, little-endian:

| Offset | Size | Type | Content | Source |
|---|---|---|---|---|
| 0 | 16 | 4 × float32 | quaternion x, y, z, w | ISPU_DOUT 0x10 to 0x1F |
| 16 | 1 | uint8 | mag accuracy: 0 uncalibrated, 1 poor, 2 good, 3 best | ISPU_DOUT 0x20 |
| 17 | 6 | 3 × int16 | mag x, y, z | sensor hub, SENSOR_HUB_1 to 6 |
| 23 | 6 | 3 × int16 | gyro x, y, z | 0x22 to 0x27 |
| 29 | 6 | 3 × int16 | acc x, y, z | 0x28 to 0x2D |
| 35 | 2 | bytes | `\r\n` | end marker |

Python format string: `"<4fB3h3h3h"`, followed by `\r\n`.

Note that the quaternion order is **x, y, z, w**. Qt's `QQuaternion` expects w first.

The data bytes can contain `0x0D 0x0A` themselves. The receiver must read fixed 37-byte packets and only check the last two bytes. It must not split the stream with `readline()`.

#### Read sequence per sample

The three blocks live in different register pages of the LSM6DSO16IS. The page is selected with `FUNC_CFG_ACCESS` (0x01):

```
0x01 = 0x80   ISPU page        read 17 bytes from 0x10   quaternion + accuracy
0x01 = 0x40   sensor hub page  read  6 bytes from 0x02   magnetometer
0x01 = 0x00   main page        read 12 bytes from 0x22   gyro, acc
```

The firmware always returns to the main page, also after an I2C error.

## GUI

### Requirements

- Python 3.14
- [uv](https://docs.astral.sh/uv/)

### Run

```powershell
cd gui
uv sync
uv run gui
```

### Use

1. Plug in the Nucleo. Its ST-LINK port appears in the **Port** list.
2. Click **Connect**. The GUI sends `READY` and `PING` to check the firmware.
3. Choose **Sensor fusion 9-axis** and click **Load**. The GUI sends the configuration to the sensor, one register write at a time.
4. Click **Start**. The 3D board follows the real board, and the plots show acc, gyro and mag.
5. Move the board slowly in a figure-8 until the mag accuracy shows **Good** or **Best**.

### ISPU programs

The examples in `src/gui/examples/` use ST's JSON register configuration format (`"type": "reg_config"`). Each file has:

- `configuration`: the ordered register writes and delays that load the ISPU program and configure the sensors
- `outputs`: the name, type and register address of each ISPU output

The included `sensor_fusion_9x.json` comes from ST's [st-mems-ispu](https://github.com/STMicroelectronics/st-mems-ispu/blob/master/examples/ism330is_lsm6dso16is/sensor_fusion_9x/output/sensor_fusion_9x.json) repository. It runs on the LSM6DSO16IS and the ISM330IS.

### Development

```powershell
uv run ruff check --fix
uv run ruff format
```

Auto-restart on file changes:

```powershell
uv run watchfiles gui.app.main src
```

## Status and known limitations

- Loading the fusion program takes a few minutes. It has about 27,000 register writes, and each one waits for its own `OK`. A burst write command, or loading the program from firmware flash, would make it much faster.
- The packet has no sequence counter or timestamp yet, so lost packets are not detected.
- Error replies use the `ERROR:` prefix, not a fixed `OK` / `ERR` pair.

## References

- [UM3239: Getting started with the X-NUCLEO-IKS4A1](https://www.st.com/resource/en/user_manual/um3239-getting-started-with-the-xnucleoiks4a1-motion-mems-and-environmental-sensor-expansion-board-for-stm32-nucleo-stmicroelectronics.pdf)
- [AN5799: LSM6DSO16IS always-on 3-axis accelerometer and 3-axis gyroscope with ISPU](https://www.st.com/resource/en/application_note/an5799-lsm6dso16is-alwayson-3axis-accelerometer-and-3axis-gyroscope-with-ispu--intelligent-sensor-processing-unit-stmicroelectronics.pdf)
- [AN5069: LIS2MDL ultralow-power, high-performance 3-axis magnetometer](https://www.st.com/resource/en/application_note/an5069-lis2mdl-ultralowpower-highperformance-3axis-magnetometer-stmicroelectronics.pdf)
- [st-mems-ispu: ISPU examples, sensor fusion 9x](https://github.com/STMicroelectronics/st-mems-ispu/blob/master/examples/ism330is_lsm6dso16is/sensor_fusion_9x/output/sensor_fusion_9x.json)


