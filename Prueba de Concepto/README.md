# Gargantua - GY-521 + NUCLEO-L476RG + PlatformIO

## Cableado

GY-521 VCC -> Nucleo 3V3; GND -> GND; SDA -> PB9/D14; SCL -> PB8/D15.
AD0 debe permanecer a nivel bajo para direccion I2C 0x68 (normal en muchos GY-521).
Solo esta IMU se conecta, NO servo ni LoRa.

## Compilar y cargar

1. Instalar VS Code + extension PlatformIO IDE.
2. Abrir **esta carpeta** desde PlatformIO: Open Project.
3. Conectar ST-LINK USB de la Nucleo al PC.
4. Build (check) y Upload (flecha) o ejecutar: `pio run -t upload`.
5. Mantener IMU quieta al encender o al resetear durante al menos 2.5 segundos.

## Visualizador

En PowerShell desde esta carpeta:

```powershell
py -m pip install -r visor/requirements.txt
py visor/visor_imu.py --demo
py visor/visor_imu.py --list
py visor/visor_imu.py --port COM5
```

Cambiar COM5 por el COM del `STMicroelectronics STLink Virtual COM Port`.
Cerrar el monitor serie de PlatformIO antes de abrir el visualizador; un puerto COM
solo puede tener una aplicacion conectada al mismo tiempo.
Para ver mensajes de diagnostico primero se puede usar monitor serie 115200.

## Notas

El visor muestra orientacion estimada (roll/pitch/yaw), no posicion XYZ.
Yaw acumula deriva y roll/pitch pueden contaminarse con aceleraciones lineales.
La telemetria serial sale por PA2/PA3 conectados al ST-LINK VCP en la Nucleo.
Formato: `IMU,ms,roll_mdeg,pitch_mdeg,yaw_mdeg,ax_mg,ay_mg,az_mg,gx_mdps,gy_mdps,gz_mdps`.
No se requiere libreria MPU6050 externa. Se utiliza Wire + registros del sensor.
