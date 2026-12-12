# Prueba de Concepto (PoC) — Gargantúa I

Validación integral en banco de la aviónica de **Gargantúa I** utilizando una **STM32 NUCLEO-L476RG** (computadora de vuelo en `STM32Cube HAL`), una IMU **MPU-9250/6500**, un microservo **SG90** para despliegue de paracaídas y una **ESP32-S3 UNO (N16R8)** como enlace inalámbrico Wi-Fi, estación terrena web y caja negra (LittleFS).

![Dashboard Gargantúa I en funcionamiento](media/dashboard_poc.png)

> **Video de demostración:** [media/demo_poc_gargantua.mp4](media/demo_poc_gargantua.mp4)

---

## Estructura de la Carpeta

```text
Prueba de Concepto/
├── stm32_nucleo/           # Firmware STM32Cube HAL (IMU + FSM 6 estados + PWM SG90 + UART 10 Hz)
│   ├── platformio.ini
│   └── src/main.c
├── esp32_s3/               # Firmware ESP32-S3 N16R8 (UART RX + LittleFS CSV + AP Wi-Fi + Dashboard)
│   ├── platformio.ini
│   └── src/main.cpp
├── dashboard/              # Código fuente standalone del Dashboard Web (Gargantúa I Mission Control)
│   └── index.html
├── media/                  # Evidencia multimedia de la prueba de concepto
│   ├── dashboard_poc.png
│   └── demo_poc_gargantua.mp4
└── visor/                  # Visor 3D serial previo en Python (pygame + pyserial)
```

---

## Arquitectura y Cableado

| Subsistema | Origen | Destino | Notas |
| :--- | :--- | :--- | :--- |
| **IMU `MPU-9250/6500`** | `VCC / GND / SDA / SCL` | `NUCLEO 3V3 / GND / D14 (PB9) / D15 (PB8)` | I²C 100 kHz, dir. `0x68` |
| **Actuador `SG90`** | `Señal / 5V / GND` | `NUCLEO D7 (PA8) / 5V / GND` | `TIM1_CH1` PWM 50 Hz (`0°` cerrado ↔ `90°` abierto) |
| **Telemetría UART** | `NUCLEO D8 (PA9) / D2 (PA10) / GND` | `ESP32-S3 GPIO18 (RX) / GPIO17 (TX) / GND` | 115200 baud, 3.3 V TTL, 10 Hz |

---

## Máquina de Estados de Misión (FSM)

1. **`BOOT`:** inicialización de IMU y calibración de giroscopio (2 s). Espera pulsación del botón azul **`B1` (`PC13`)** para pasar a `ARMED`.
2. **`ARMED`:** servo `SG90` en `0°`. Pasa a `ASCENSO` ante aceleración `|A| > 1.6 g`, o directo a `DEPLOY` si la inclinación supera `60°` o hay caída libre (`|A| < 0.35 g`).
3. **`ASCENSO`:** monitoreo inercial continuo hasta detectar criterio de despliegue.
4. **`DEPLOY`:** abre el `SG90` a `90°` durante **1 s** y transiciona automáticamente a `DESCENSO`.
5. **`DESCENSO`:** mantiene el paracaídas liberado durante **10 s** y pasa a `RECUPERACION`.
6. **`RECUPERACION`:** baliza en LED; al volver a pulsar **`B1`**, cierra el servo a `0°` y regresa a `BOOT`.

---

## Uso del Dashboard Web (Estación Terrena)

1. Conéctate a la red Wi-Fi **`Gargantua-I`** (contraseña: `12345678`).
2. Abre **`http://192.168.4.1`** en el navegador (funciona 100 % offline).
3. El panel muestra en tiempo real:
   - Modelo 3D sombreado del cohete con vistas **`3D / XY / XZ / YZ`**.
   - Gauge del microservo **`SG90`** (`0° ↔ 90°`, pulso PWM y estado).
   - Barra de los **6 estados de misión** y panel de **Warnings / Alertas**.
   - Gráficas en vivo de **Orientación (`Roll/Pitch/Yaw`)**, **Aceleración `|A|`** y **Batería LiPo 2S** con duración restante estimada (`DR-GAR-02`).
   - Datos simulados de **BMP280** (Manizales) y **GNSS**, además de descarga del registro **`vuelo.csv`** almacenado en la Flash de la ESP32-S3.
