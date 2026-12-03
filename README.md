<div align="center">

# 🚀 GARGANTÚA I
### Aviónica Embebida y Telemetría Propia para Cohete Experimental de Agua

![MCU](https://img.shields.io/badge/MCU-STM32F030C8T6TR-03234B?style=for-the-badge&logo=stmicroelectronics)
![EDA](https://img.shields.io/badge/EDA-Altium%20Designer%2024.2.2-A5915F?style=for-the-badge)
![PCB](https://img.shields.io/badge/PCB-2%20Capas%20FR--4-1E7E34?style=for-the-badge)
![RF](https://img.shields.io/badge/LoRa-E220--900T30D%20(30%20dBm)-1955AF?style=for-the-badge)
![UNAL](https://img.shields.io/badge/UNAL-DIEEC%20Manizales-111111?style=for-the-badge)

<br>

<img src="Docs/img/gargantua_v1_pcb_3d.png" alt="Render 3D de la PCB Gargantúa V1" width="420"/>

*Render 3D de la computadora de vuelo **Gargantúa V1** (PCB octagonal de 2 capas diseñada para la cofia de una botella PET de 3 L).*

</div>

---

## 📌 Acerca del Proyecto

**Gargantúa I** es una plataforma académica abierta de **aviónica embebida** desarrollada en la asignatura **Diseño Electrónico** (Universidad Nacional de Colombia, Sede Manizales — DIEEC).

En cohetería experimental universitaria de pequeña escala es difícil medir y analizar datos reales de vuelo sin recurrir a computadoras comerciales cerradas o motores de combustible sólido con restricciones operativas. **Gargantúa I** resuelve este problema integrando una **PCB personalizada de 2 capas** en un cohete experimental de agua reutilizable (botella PET de 3 L), capaz de:

1. **Medir** aceleración triaxial ($\pm 16\,g$), velocidad angular triaxial ($\pm 2000\text{ dps}$) y voltaje de batería LiPo 2S.
2. **Registrar** los datos a **208 Hz** en memoria no volátil NOR Flash SPI de 16 Mbit, totalmente independiente del enlace inalámbrico.
3. **Transmitir** telemetría en banda sub-GHz (**LoRa 900 MHz**) hacia una estación terrestre a 5–10 Hz.
4. **Recuperar** el vehículo de forma autónoma mediante una máquina de 6 estados y accionamiento PWM de un servomotor `SG90` para liberar el paracaídas.

> **Alcance de la Rev. Gargantúa I (MoSCoW):** se excluyen explícitamente módulos GNSS y barómetro en esta primera iteración para concentrar la validación en la confiabilidad del núcleo inercial, el almacenamiento no volátil, la potencia dual y el despliegue mecánico.

---

## 🧩 Arquitectura de Hardware y Pinout Verificado

```mermaid
flowchart LR
    BAT["LiPo 2S 7.4V (850 mAh) · JST PH J1"] --> Q1["Prot. Polaridad AP2301 (Q1)"]
    Q1 --> ADC["Monitor ADC 191k/73.2k (PA3)"]
    Q1 --> U5["Buck 3.3V TPS56528 (U5)"]
    Q1 --> U4["Buck 5.0V TPS56528 (U4)"]

    U5 -->|3.3 V| MCU["STM32F030C8T6TR · 48 MHz · 64KB Flash / 8KB SRAM"]
    ADC -->|SensI| MCU
    SWD["SWD 5p + 100R + ESD LESD5Z3.3T1G"] <-->|PA13/PA14| MCU
    IMU["IMU 6-DoF LSM6DS3TR-C"] <-->|I2C PB6/PB7 + INT1 PB0| MCU
    MCU <-->|SPI1 PA4-PA7| FLASH["NOR Flash 16 Mbit ZD25WQ16BTIGR"]
    MCU <-->|UART PA0-PA2| LORA["Radio LoRa E220-900T30D"]
    MCU -->|PWM 50 Hz PA8| SG90["Servomotor SG90 (+100 uF bulk)"]

    U4 -->|5.0 V| LORA
    U4 -->|5.0 V| SG90
```

| Subsistema | Componente | Especificación Clave | Pines `STM32F030C8T6TR` |
| :--- | :--- | :--- | :--- |
| **Microcontrolador** | `STM32F030C8T6TR` (`U1`) | ARM Cortex-M0, 48 MHz, 64 KB Flash, 8 KB SRAM, LQFP-48 | `VDD/VDDA`, `BOOT0` (`10 kΩ`) |
| **IMU 6-DoF** | `LSM6DS3TR-C` (`U2`) | ±16 g, ±2000 dps, ODR 208 Hz, dir. I²C `0x6A` (`SDO=GND`) | `PB6` (SCL), `PB7` (SDA), `PB0` (`INT1`) |
| **Memoria Local** | `ZD25WQ16BTIGR` (`U3`) | NOR Flash SPI 16 Mbit (2 MB, páginas 256 B, ~5.25 min) | `PA4` (CS#), `PA5` (SCK), `PA6/PA7` |
| **Telemetría RF** | `E220-900T30D` | LoRa 900 MHz, 30 dBm (5 V alim. / 3.3 V TTL UART) | `PA0` (TX), `PA1` (RX), `PA2` (`AUX`) |
| **Recuperación** | Servomotor `SG90` | PWM 50 Hz (1–2 ms), capacitor bulk `C23 = 100 µF` | `PA8` (`TIM1_CH1`) |
| **Alimentación** | LiPo 2S + 2× `TPS56528DDAR` | Rieles 3.3 V (`U5`) y 5.0 V (`U4`), inductores `2.2 µH`, `AP2301` (`Q1`) | Entrada `J1` (JST PH 2p) |
| **Monitor Batería** | Divisor resistivo + RC | `191 kΩ / 73.2 kΩ + 100 nF`, alerta obligatoria `< 6.8 V` | `PA3` (`ADC_IN3`) |
| **Depuración** | Conector SWD 5 pines | `3.3V, SWDIO, SWCLK, NRST, GND` + `100 Ω` + TVS `LESD5Z3.3T1G` | `PA13`, `PA14`, `NRST` |

---

## ⚡ Resumen de Potencia y Gestión Térmica (`DR-GAR-02`)

* **Eficiencia global:** **87.6 %** en operación promedio (**0.833 W** en batería, `112.4 mA`) y **88.8 %** en pico simultáneo (**7.27 W**, LoRa Tx 620 mA + SG90 stall 650 mA = **1.27 A** en 5 V).
* **Autonomía teórica (80 % DoD):** **6.04 horas (~363 min)** con batería **LiPo 2S 850 mAh** (4.62 h con alternativa de 650 mAh).
* **Gestión térmica sin disipador:** frente a los **3.05 W** que disiparía un LDO de 5 V en pico, el buck `TPS56528DDAR` disipa **0.706 W** ($T_{J,\max} = 71.3\text{ }^\circ\text{C}$ a $40\text{ }^\circ\text{C}$ ambiente $\ll 165\text{ }^\circ\text{C}$), usando únicamente el `E_PAD` soldado con 4–6 vías térmicas al plano GND.
* **Mitigación de *dropout* en 5 V:** debido a $t_{\text{OFF(min)}} = 310\text{ ns}$ ($D_{\max} \approx 80\,\%$), el buck de 5 V pierde margen bajo ~6.5 V; el ADC en `PA3` dispara alerta de batería baja en **6.8 V** (3.4 V/celda).

---

## 🧠 Arquitectura de Firmware y Registro en 8 KB de SRAM (`AN-GAR-01`)

```mermaid
stateDiagram-v2
    direction LR
    [*] --> BOOT
    BOOT --> ARMED : Sensores + Flash + Vbat ≥ 6.8V
    ARMED --> ASCENSO : Despegue detectado
    ASCENSO --> DEPLOY : Criterio inercial + ventana t
    DEPLOY --> DESCENSO : Servo SG90 90° (PWM)
    DESCENSO --> RECUPERACION : Reposo en tierra
    RECUPERACION --> [*]
```

* **Sincronización por interrupción (`INT1`):** la IMU se configura a **208 Hz** (`CTRL1_XL = 0x54`, `CTRL2_G = 0x5C`, `CTRL3_C = 0x44`, `INT1_CTRL = 0x01`) y dispara `EXTI0` en `PB0` cada **4.81 ms** para leer 12 bytes en ráfaga I²C (`~340 µs`).
* **Doble buffer *Ping-Pong* (512 B):** cada muestra se empaqueta en una trama binaria fija de **32 bytes** (`magic = 0xA55A` + `CRC-16`); **8 muestras = 1 página exacta de 256 B** (cada 38.46 ms), conmutando entre `Buffer A` y `Buffer B` para escribir por SPI1 (`~175 µs`) sin bloquear el muestreo.
* **Pre-borrado en tierra y cero `malloc`:** los bloques de 64 KB (`0xD8`, 12 ms) se borran en `ARMED` para nunca borrar en vuelo. Toda la SRAM es estática (**3,968 B / 48.4 % usados**), dejando **> 4 KB de RAM** y **> 85 % de CPU libre**.

---

## 📚 Documentación de Ingeniería (`Docs/`)

| Documento | Descripción |
| :--- | :--- |
| [**`DR-GAR-01_Definicion_Producto.pdf`**](Docs/DR-GAR-01_Definicion_Producto.pdf) | Definición de producto, 10 casos de uso, requisitos (F/NF), SRD y priorización MoSCoW. |
| [**`DR-GAR-02_Sistema_Alimentacion.pdf`**](Docs/DR-GAR-02_Sistema_Alimentacion.pdf) | Power Budget, Power Tree, análisis térmico Buck vs. LDO y criterio de batería LiPo 2S. |
| [**`DR-GAR-03_Resumen_Firmware.pdf`**](Docs/DR-GAR-03_Resumen_Firmware.pdf) | Propuesta actualizada de firmware, perfil de vuelo de 6 etapas y firmware mínimo funcional. |
| [**`DR-GAR-04_Arquitectura_Diagramas.pdf`**](Docs/DR-GAR-04_Arquitectura_Diagramas.pdf) | Diagrama de contexto (Nivel 0), diagrama de bloques de hardware y organigrama funcional. |
| [**`AN-GAR-01_Adquisicion_IMU_Flash.pdf`**](Docs/AN-GAR-01_Adquisicion_IMU_Flash.pdf) | Nota de aplicación: adquisición IMU a 208 Hz y registro NOR Flash en 8 KB de SRAM + código C. |
| [**`AN-GAR-02_Integracion_Completa_Gargantua_I.pdf`**](Docs/AN-GAR-02_Integracion_Completa_Gargantua_I.pdf) | **Nota de aplicación maestra (10 págs.):** integración completa, PCB 3D, PoC y protocolo de *bring-up*. |
| [**`Presentacion_Gargantua_I.pdf`**](Docs/Presentacion_Gargantua_I.pdf) | Presentación ejecutiva de 6 minutos (8 diapositivas). |

---

## 🧪 Prueba de Concepto (`Prueba de Concepto/`)

Incluye un prototipo funcional previo (`NUCLEO-L476RG` + IMU I²C `GY-521`) en **PlatformIO** con acceso directo a registros y un visualizador 3D en Python (`visor_imu.py`):

```powershell
cd "Prueba de Concepto"
pio run -t upload
py -m pip install -r visor/requirements.txt
py visor/visor_imu.py --demo
```

---

## 📂 Estructura del Repositorio

```text
Rocket/
├── Altium/PCB_Rocket/      # Esquemáticos, PCB 2 capas (Gargantua V1), librerías, BOM, STEP y Gerbers
├── DataSheets/             # Hojas de datos oficiales verificadas de todos los componentes críticos
├── Docs/                   # Serie documental completa (DR-GAR-01..04, AN-GAR-01..02, Presentación)
├── Prueba de Concepto/     # Firmware PoC en PlatformIO y visor serial de orientación en Python
├── Books/                  # Bibliografía de referencia en electrónica y propulsión
└── README.md
```

---

## 🚦 Estado del Proyecto

- [x] Definición de producto, SRD y priorización MoSCoW (`DR-GAR-01`)
- [x] Análisis de potencia, Power Tree y gestión térmica (`DR-GAR-02`)
- [x] Arquitectura de hardware, firmware y notas de aplicación (`DR-GAR-03`, `DR-GAR-04`, `AN-GAR-01`, `AN-GAR-02`)
- [x] Diseño de PCB de 2 capas en Altium Designer finalizado y corregido sin errores ERC/DRC
- [x] Prueba de concepto IMU + visor de orientación en Python
- [ ] Fabricación, ensamblaje y validación eléctrica en banco (*bring-up* de 8 pasos)
- [ ] Integración de firmware completo y ensayos de vuelo en cohete PET 3 L

---

<div align="center">
<sub>Proyecto académico desarrollado en la asignatura <b>Diseño Electrónico</b> · Universidad Nacional de Colombia, Sede Manizales (DIEEC).</sub>
</div>
