# 🚀 GARGANTÚA I — Aviónica y Telemetría Experimental

Computadora de vuelo en PCB personalizada de 2 capas para un cohete experimental de agua (botella PET de 3 L), desarrollada en la asignatura **Diseño Electrónico** — **Universidad Nacional de Colombia, Sede Manizales (DIEEC)**.

## Arquitectura de Hardware (Rev. Gargantúa I)

| Subsistema | Componente | Especificación / Interfaz |
| :--- | :--- | :--- |
| **Microcontrolador** | `STM32F030C8T6TR` | ARM Cortex-M0, 48 MHz, 64 KB Flash, 8 KB SRAM, LQFP-48 |
| **IMU 6-DoF** | `LSM6DS3TR-C` | Acelerómetro ±16 g, Giroscopio ±2000 dps, I²C (`PB6/PB7`) + `INT1 (PB0)` |
| **Memoria No Volátil** | `ZD25WQ16BTIGR` | NOR Flash SPI 16 Mbit (2 MB, páginas 256 B), `PA4–PA7` |
| **Telemetría RF** | `E220-900T30D` | LoRa 900 MHz, 30 dBm, UART (`PA0/PA1`) + `AUX (PA2)` |
| **Actuador** | `SG90` | Servomotor PWM 50 Hz (`PA8`), capacitor bulk 100 µF |
| **Alimentación** | LiPo 2S (850 mAh) + 2× `TPS56528DDAR` | Rieles independientes 3.3 V y 5.0 V, MOSFET `AP2301`, ADC batería (`PA3`) |
| **Depuración** | Conector SWD 5 pines | `3.3V, SWDIO, SWCLK, NRST, GND` + 100 Ω + ESD `LESD5Z3.3T1G` |

*(En esta primera iteración se excluyen explícitamente módulos GNSS y barómetro).*

---

## Estructura del Repositorio

* **[`Docs/`](Docs/)** — Documentación formal de ingeniería:
  * [`DR-GAR-01_Definicion_Producto.pdf`](Docs/DR-GAR-01_Definicion_Producto.pdf) — Definición de producto, casos de uso, SRD y priorización MoSCoW.
  * [`DR-GAR-02_Sistema_Alimentacion.pdf`](Docs/DR-GAR-02_Sistema_Alimentacion.pdf) — Power Budget, Power Tree, gestión térmica y criterio de batería.
  * [`DR-GAR-03_Resumen_Firmware.pdf`](Docs/DR-GAR-03_Resumen_Firmware.pdf) — Resumen ejecutivo y propuesta actualizada de firmware.
  * [`DR-GAR-04_Arquitectura_Diagramas.pdf`](Docs/DR-GAR-04_Arquitectura_Diagramas.pdf) — Diagrama de contexto, diagrama de bloques y organigrama funcional.
  * [`AN-GAR-01_Adquisicion_IMU_Flash.pdf`](Docs/AN-GAR-01_Adquisicion_IMU_Flash.pdf) — Nota de aplicación: adquisición inercial a 208 Hz y registro NOR Flash en 8 KB de RAM.
  * [`AN-GAR-02_Integracion_Completa_Gargantua_I.pdf`](Docs/AN-GAR-02_Integracion_Completa_Gargantua_I.pdf) — Nota de aplicación maestra (10 págs.): diseño integral, potencia, firmware, PCB 3D, PoC y protocolo de *bring-up*.
  * [`Presentacion_Gargantua_I.pdf`](Docs/Presentacion_Gargantua_I.pdf) — Presentación ejecutiva (6 min).
* **[`Altium/PCB_Rocket/`](Altium/PCB_Rocket/)** — Esquemáticos (`STM_MCU.SchDoc`, `Peripherics.SchDoc`, `Sources.SchDoc`), PCB de 2 capas, BOM (`PCB_Project.xlsx`), modelo 3D STEP y archivos Gerber.
* **[`DataSheets/`](DataSheets/)** — Hojas de datos oficiales de todos los componentes críticos de la BOM.
* **[`Prueba de Concepto/`](Prueba%20de%20Concepto/)** — Código PlatformIO (STM32 + IMU) y visor de orientación 3D en Python.
* **[`Books/`](Books/)** — Bibliografía de referencia en electrónica y propulsión.
