"""Gargantua IMU attitude viewer: pygame + pyserial.
Usage: python visor_imu.py --list | --port COM5 | --demo
Orientation only, NOT 3D position. X=roll, Y=pitch, Z=yaw.
"""
import argparse
import math
import queue
import threading
import time
import pygame

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    serial = None
    list_ports = None

W, H = 1060, 700
BG = (16, 22, 34)
FG = (225, 236, 250)
MUTED = (144, 164, 187)
COLORS = [(235, 98, 96), (84, 202, 155), (104, 170, 250)]


def stream_worker(port, baud, outq, stop):
    while not stop.is_set():
        try:
            with serial.Serial(port, baud, timeout=0.3) as ser:
                outq.put(('status', 'Conectado a ' + port))
                while not stop.is_set():
                    line = ser.readline().decode('ascii', errors='ignore').strip()
                    if not line.startswith('IMU,'):
                        continue
                    parts = line.split(',')
                    if len(parts) != 11:
                        continue
                    try:
                        values = [float(v) for v in parts[1:]]
                        sample = [values[0]] + [v / 1000 for v in values[1:]]
                        outq.put(('sample', sample))
                    except ValueError:
                        pass
        except Exception as exc:
            outq.put(('status', 'Sin conexion: ' + str(exc)))
            stop.wait(2)


def rotation(v, r, p, y):
    # Rz(yaw)*Ry(pitch)*Rx(roll), right-handed body axes
    r, p, y = [math.radians(z) for z in (r, p, y)]
    x, yy, z = v
    yy, z = yy*math.cos(r)-z*math.sin(r), yy*math.sin(r)+z*math.cos(r)
    x, z = x*math.cos(p)+z*math.sin(p), -x*math.sin(p)+z*math.cos(p)
    x, yy = x*math.cos(y)-yy*math.sin(y), x*math.sin(y)+yy*math.cos(y)
    return x, yy, z


def project(v):
    x, y, z = v
    # Camera looks diagonally at the world with z up.
    az, elev = 0.65, 0.45
    horiz = x*math.cos(az) - y*math.sin(az)
    depth = x*math.sin(az) + y*math.cos(az)
    vert = z*math.cos(elev) - depth*math.sin(elev)
    camera_dist = 7.0
    scale = 280.0 / max(2.0, camera_dist - (z*math.sin(elev)+depth*math.cos(elev)))
    return int(550 + horiz*scale*3.5), int(350 - vert*scale*3.5)


def draw_body(screen, r, p, y):
    # Rectangular cuboid: long side marks vehicle longitudinal +X axis.
    verts = [(x, yy, z) for x in (-1.45, 1.45) for yy in (-0.45, 0.45) for z in (-0.2, 0.2)]
    pts = [project(rotation(v, r, p, y)) for v in verts]
    faces = [(0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4), (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5)]
    for face in faces:
        pygame.draw.polygon(screen, (45, 77, 111), [pts[i] for i in face])
        pygame.draw.lines(screen, (146, 193, 243), True, [pts[i] for i in face], 2)
    for i, col in enumerate(COLORS):
        basis = [(2.25, 0, 0), (0, 1.5, 0), (0, 0, 1.5)][i]
        pygame.draw.line(screen, col, project(rotation((0,0,0),r,p,y)), project(rotation(basis,r,p,y)), 4)
    font = pygame.font.SysFont('consolas', 17, bold=True)
    for label, v, color in zip(('X', 'Y', 'Z'), ((2.25,0,0), (0,1.5,0), (0,0,1.5)), COLORS):
        screen.blit(font.render(label, True, color), project(rotation(v,r,p,y)))


def run(args):
    pygame.init()
    screen = pygame.display.set_mode((W,H))
    pygame.display.set_caption('GARGANTUA | IMU en tiempo real')
    title = pygame.font.SysFont('consolas', 29, bold=True)
    mono = pygame.font.SysFont('consolas', 21)
    small = pygame.font.SysFont('consolas', 16)
    data = [0.0] * 10  # timestamp, roll, pitch, yaw, ax,ay,az,gx,gy,gz
    status = 'SIMULACION' if args.demo else 'Esperando datos...'
    inbox = queue.Queue()
    stop = threading.Event()
    if not args.demo:
        if serial is None:
            raise SystemExit('Instala dependencias: pip install -r requirements.txt')
        threading.Thread(target=stream_worker, args=(args.port, args.baud, inbox, stop), daemon=True).start()
    t0 = time.monotonic()
    clock = pygame.time.Clock()
    try:
        running = True
        while running:
            for event in pygame.event.get():
                if event.type == pygame.QUIT or (event.type == pygame.KEYDOWN and event.key == pygame.K_ESCAPE):
                    running = False
            for _ in range(150):
                try: kind, value = inbox.get_nowait()
                except queue.Empty: break
                if kind == 'sample': data = value
                else: status = value
            if args.demo:
                t = time.monotonic() - t0
                data = [t*1000, 25*math.sin(t*.7), 20*math.sin(t*.41), (t*12)%360,
                        .08*math.sin(t), .04*math.cos(t), 1, 0, 0, 12]
            screen.fill(BG)
            screen.blit(title.render('GARGANTUA / GY-521', True, FG), (28, 20))
            screen.blit(small.render(status[:90], True, MUTED), (30, 59))
            pygame.draw.rect(screen, (26, 35, 51), (20, 100, 1018, 565), border_radius=16)
            draw_body(screen, data[1], data[2], data[3])
            labels = [('ROLL (X)',data[1],'deg'), ('PITCH (Y)',data[2],'deg'), ('YAW* (Z)',data[3],'deg'),
                      ('AX',data[4],'g'), ('AY',data[5],'g'), ('AZ',data[6],'g'),
                      ('GX',data[7],'deg/s'), ('GY',data[8],'deg/s'), ('GZ',data[9],'deg/s')]
            for idx,(label,value,unit) in enumerate(labels):
                xpos = 30 if idx < 3 else 825
                ypos = (140 + idx*90) if idx < 3 else (140 + (idx-3)*75)
                screen.blit(small.render(label, True, MUTED), (xpos,ypos))
                screen.blit(mono.render(f'{value:+8.2f} {unit}', True, FG), (xpos,ypos+20))
            screen.blit(small.render('X rojo / Y verde / Z azul  |  ESC: cerrar', True, MUTED), (35, 610))
            screen.blit(small.render('* Yaw integra el giroscopio: deriva con el tiempo. No mide posicion XYZ.', True, MUTED), (35, 637))
            pygame.display.flip()
            clock.tick(50)
    finally:
        stop.set()
        pygame.quit()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Visor de orientacion MPU6050 por ST-LINK VCP')
    parser.add_argument('--port', help='COM5 en Windows o /dev/ttyACM0 en Linux')
    parser.add_argument('--baud', type=int, default=115200)
    parser.add_argument('--list', action='store_true', help='Listar puertos')
    parser.add_argument('--demo', action='store_true', help='Probar interfaz sin hardware')
    args = parser.parse_args()
    if args.list:
        if list_ports is None: raise SystemExit('Instala pyserial primero')
        for item in list_ports.comports(): print(item.device, '-', item.description)
    elif args.demo or args.port:
        run(args)
    else:
        parser.error('Usa --port COMx o --demo; --list encuentra puertos')
