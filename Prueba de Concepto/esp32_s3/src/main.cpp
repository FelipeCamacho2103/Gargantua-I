#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>

static const char *AP_SSID  = "Gargantua-I";
static const char *AP_PASS  = "12345678";
static const char *LOG_FILE = "/vuelo.csv";

constexpr int RX_PIN = 18;
constexpr int TX_PIN = 17;

WebServer server(80);

struct Telemetry {
    uint32_t ms = 0;
    uint32_t lastRx = 0;
    String state = "BOOT";
    uint8_t servo = 0;
    float roll = 0, pitch = 0, yaw = 0, amag = 1.0f;
    uint32_t packets = 0;
} tel;

String rxBuf;

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Gargantua I · Mission Control</title>
<style>
*{box-sizing:border-box}
:root{--bg:#060b16;--card:#0f172a;--line:#1e293b;--txt:#e2e8f0;--mut:#94a3b8}
body{font-family:system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--txt);margin:0;padding:12px}
.wrap{max-width:1280px;margin:auto;display:grid;gap:10px}
.hdr{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:10px;background:var(--card);padding:10px 16px;border-radius:12px;border:1px solid var(--line)}
.brand h1{margin:0;font-size:1.1rem;letter-spacing:.8px}
.brand small{color:var(--mut);font-size:.75rem}
.tabs{display:flex;gap:6px;background:#070d19;padding:4px;border-radius:10px;border:1px solid var(--line)}
.tab{padding:6px 14px;border:0;border-radius:7px;background:transparent;color:var(--mut);font-weight:700;cursor:pointer;font-size:.8rem}
.tab.active{background:#0284c7;color:#fff}
.actions{display:flex;gap:8px}
a.btn,button.btn{padding:6px 12px;border:0;border-radius:8px;font-weight:600;cursor:pointer;text-decoration:none;color:#fff;font-size:.8rem}
.dl{background:#0284c7}.clr{background:#334155}

/* Stepper 6 estados */
.mission{display:grid;grid-template-columns:repeat(6,1fr);gap:6px;background:var(--card);padding:8px;border-radius:12px;border:1px solid var(--line)}
.step{text-align:center;padding:8px 4px;border-radius:8px;font-size:.73rem;font-weight:700;background:#1e293b;color:#64748b;border:1px solid transparent}
.step.active{color:#fff;background:#0284c7;border-color:#7dd3fc;box-shadow:0 0 12px #0284c766}
.step.active.ARMED{background:#15803d;border-color:#86efac}
.step.active.DEPLOY{background:#dc2626;border-color:#fca5a5;box-shadow:0 0 14px #dc2626aa}
.step.active.DESCENSO{background:#d97706;border-color:#fde68a}
.step.active.RECUPERACION{background:#7c3aed;border-color:#ddd6fe}

/* Layout principal */
.main{display:grid;grid-template-columns:390px 1fr;gap:10px;align-items:start}
.col{display:grid;gap:10px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:12px}
.ctitle{display:flex;justify-content:space-between;align-items:center;margin:0 0 8px}
.ctitle span{font-size:.75rem;text-transform:uppercase;letter-spacing:.8px;color:var(--mut);font-weight:700}
.views{display:flex;gap:4px}
.vbtn{padding:3px 8px;border:1px solid #334155;background:#070d19;color:var(--mut);border-radius:6px;font-size:.7rem;font-weight:700;cursor:pointer}
.vbtn.active{background:#0284c7;color:#fff;border-color:#38bdf8}
canvas{width:100%;display:block;border-radius:8px;background:#050912;border:1px solid #162033}

/* Tarjetas KPI y sensores */
.grid4{display:grid;grid-template-columns:repeat(4,1fr);gap:8px}
.grid3{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.kpi{background:#070d19;padding:8px;border-radius:8px;text-align:center;border:1px solid #162033}
.kpi small{color:var(--mut);font-size:.68rem;display:block}
.kpi b{font-size:1.02rem;margin-top:2px;display:block}
.cr{color:#f87171}.cg{color:#4ade80}.cb{color:#38bdf8}.cy{color:#fbbf24}.cp{color:#c084fc}
.leg{display:flex;gap:12px;font-size:.72rem;color:var(--mut);margin:4px 0}

/* Servo inline */
.servo-wrap{display:grid;grid-template-columns:150px 1fr;gap:10px;align-items:center}
.pill{display:inline-block;padding:4px 10px;border-radius:999px;font-size:.74rem;font-weight:700}
.p-ok{background:#14532d;color:#86efac}.p-bad{background:#7f1d1d;color:#fecaca}

/* Warnings */
.warns{display:grid;gap:6px;max-height:130px;overflow:auto}
.witem{padding:7px 10px;border-radius:8px;font-size:.78rem;font-weight:600;display:flex;align-items:center;gap:8px;border-left:4px solid}
.w-ok{background:#052e16;border-color:#22c55e;color:#bbf7d0}
.w-warn{background:#451a03;border-color:#f59e0b;color:#fde68a}
.w-crit{background:#450a0a;border-color:#ef4444;color:#fecaca}

.hide{display:none!important}
.logbox{background:#050912;border:1px solid #162033;border-radius:8px;padding:10px;height:280px;overflow:auto;font-family:monospace;font-size:.78rem;color:#cbd5e1}
@media(max-width:920px){.main,.grid2{grid-template-columns:1fr}.grid4{grid-template-columns:repeat(2,1fr)}.mission{grid-template-columns:repeat(3,1fr)}}
</style></head><body><div class="wrap">

  <div class="hdr">
    <div class="brand">
      <h1>GARGANTUA I · MISSION CONTROL</h1>
      <small>UNAL Manizales · Tramas: <b id="pk">0</b> · T+<b id="ms">0</b> ms · Flash: <b id="fkb">0.0</b> KB</small>
    </div>
    <div class="tabs">
      <button class="tab active" id="t1" onclick="showTab(1)">Panel de Vuelo</button>
      <button class="tab" id="t2" onclick="showTab(2)">Bitacora y Sistema</button>
    </div>
    <div class="actions">
      <a class="btn dl" href="/download">Descargar CSV</a>
      <button class="btn clr" onclick="fetch('/clear').then(()=>location.reload())">Limpiar</button>
    </div>
  </div>

  <div class="mission">
    <div class="step" data-s="BOOT">1. BOOT</div>
    <div class="step" data-s="ARMED">2. ARMED</div>
    <div class="step" data-s="ASCENSO">3. ASCENSO</div>
    <div class="step" data-s="DEPLOY">4. DEPLOY</div>
    <div class="step" data-s="DESCENSO">5. DESCENSO</div>
    <div class="step" data-s="RECUPERACION">6. RECUPERACION</div>
  </div>

  <!-- PANTALLA 1: PANEL DE VUELO -->
  <div id="view1" class="main">

    <!-- COLUMNA IZQUIERDA: COHETE 3D + SERVO SG90 + WARNINGS -->
    <div class="col">
      <div class="card">
        <div class="ctitle">
          <span>Cohete 3D en Tiempo Real (XYZ)</span>
          <div class="views">
            <button class="vbtn active" onclick="setCam('3D',this)">3D</button>
            <button class="vbtn" onclick="setCam('XY',this)">XY</button>
            <button class="vbtn" onclick="setCam('XZ',this)">XZ</button>
            <button class="vbtn" onclick="setCam('YZ',this)">YZ</button>
          </div>
        </div>
        <canvas id="cvRocket" width="360" height="310"></canvas>
        <div class="leg" style="justify-content:center;margin-top:6px">
          <span class="cr">■ Eje X</span><span class="cg">■ Eje Y</span><span class="cb">■ Eje Z</span>
        </div>
      </div>

      <div class="card">
        <div class="ctitle"><span>Actuador Paracaidas (SG90)</span><span>PA8 · TIM1_CH1</span></div>
        <div class="servo-wrap">
          <canvas id="cvServo" width="150" height="105"></canvas>
          <div style="display:grid;gap:6px">
            <div><span id="svPill" class="pill p-ok">CERRADO</span></div>
            <div class="grid2" style="gap:6px">
              <div class="kpi"><small>Angulo</small><b id="svAng" class="cb">0°</b></div>
              <div class="kpi"><small>PWM 50Hz</small><b id="svPwm" class="cg">500 us</b></div>
            </div>
            <div style="font-size:.73rem;color:var(--mut)">Corriente 5V: <b id="svCurr" style="color:#e2e8f0">18 mA</b></div>
          </div>
        </div>
      </div>

      <div class="card">
        <div class="ctitle"><span>Warnings y Alertas</span><span id="wCnt">0 activas</span></div>
        <div class="warns" id="warnBox"></div>
      </div>
    </div>

    <!-- COLUMNA DERECHA: BMP + GNSS + GRAFICAS IMU + BATERIA -->
    <div class="col">
      <div class="grid2">
        <div class="card">
          <div class="ctitle"><span>Barometro BMP280 (Simulado)</span><span>Manizales</span></div>
          <div class="grid3">
            <div class="kpi"><small>Altitud AGL</small><b id="alt" class="cb">0.0 m</b></div>
            <div class="kpi"><small>Presion</small><b id="prs" class="cg">785.0 hPa</b></div>
            <div class="kpi"><small>Temp Amb.</small><b id="tmp" class="cy">20.4 °C</b></div>
          </div>
        </div>

        <div class="card">
          <div class="ctitle"><span>Posicion GNSS (Simulado)</span><span class="cg">3D FIX · 9 SAT</span></div>
          <div class="grid3">
            <div class="kpi"><small>Latitud</small><b id="lat" class="cp" style="font-size:.86rem">5.02945°</b></div>
            <div class="kpi"><small>Longitud</small><b id="lon" class="cp" style="font-size:.86rem">-75.47182°</b></div>
            <div class="kpi"><small>Vel. Vert.</small><b id="vz" class="cb">0.0 m/s</b></div>
          </div>
        </div>
      </div>

      <div class="card">
        <div class="grid4" style="margin-bottom:8px">
          <div class="kpi"><small>Roll (X)</small><b id="r" class="cr">0.0°</b></div>
          <div class="kpi"><small>Pitch (Y)</small><b id="p" class="cg">0.0°</b></div>
          <div class="kpi"><small>Yaw (Z)</small><b id="y" class="cb">0.0°</b></div>
          <div class="kpi"><small>|Acel|</small><b id="a" class="cy">1.00 g</b></div>
        </div>
        <div class="ctitle" style="margin-bottom:2px"><span>Orientacion IMU (°)</span></div>
        <div class="leg"><span class="cr">■ Roll</span><span class="cg">■ Pitch</span><span class="cb">■ Yaw</span></div>
        <canvas id="cvAng" width="760" height="115"></canvas>

        <div class="ctitle" style="margin:8px 0 4px"><span>Aceleracion Total |A| (g)</span></div>
        <canvas id="cvAcc" width="760" height="95"></canvas>
      </div>

      <div class="card">
        <div class="ctitle">
          <span>Bateria LiPo 2S 850 mAh (DR-GAR-02 Sim)</span>
          <span>Rieles Buck: <b class="cg">3.30 V</b> · <b class="cb">5.00 V</b></span>
        </div>
        <div class="grid4" style="margin-bottom:8px">
          <div class="kpi"><small>Voltaje LiPo 2S</small><b id="vbat" class="cg">8.20 V</b></div>
          <div class="kpi"><small>Carga (SoC)</small><b id="soc" class="cb">96 %</b></div>
          <div class="kpi"><small>Consumo Est.</small><b id="ibat" class="cy">112 mA</b></div>
          <div class="kpi"><small>Duracion Restante</small><b id="rem" class="cg">5h 48m</b></div>
        </div>
        <canvas id="cvBat" width="760" height="95"></canvas>
      </div>
    </div>
  </div>

  <!-- PANTALLA 2: BITACORA Y SISTEMA -->
  <div id="view2" class="grid2 hide">
    <div class="card">
      <div class="ctitle"><span>Bitacora de Eventos de Mision</span></div>
      <div class="logbox" id="evLog"></div>
    </div>
    <div class="card">
      <div class="ctitle"><span>Especificaciones Gargantua I (Referencia)</span></div>
      <div class="logbox" style="font-family:system-ui;line-height:1.6">
        <b>Computadora de vuelo PoC:</b> NUCLEO-L476RG (emulando STM32F030C8T6TR)<br>
        <b>IMU:</b> MPU-9250/6500 I2C 50 Hz (emulando LSM6DS3TR-C 208 Hz)<br>
        <b>Actuador:</b> Microservo SG90 · PWM 50 Hz · PA8 (TIM1_CH1)<br>
        <b>Enlace / Caja Negra PoC:</b> ESP32-S3 N16R8 (Wi-Fi AP + LittleFS 16 MB)<br>
        <b>Alimentacion final (DR-GAR-02):</b> LiPo 2S 850 mAh + 2x Buck TPS56528<br>
        <b>Alerta critica de bateria:</b> &lt; 6.80 V (3.4 V/celda · margen Buck 5V)<br>
        <b>Secuencia FSM:</b> BOOT --[B1]--&gt; ARMED -&gt; ASCENSO -&gt; DEPLOY (1s) -&gt; DESCENSO (10s) -&gt; RECUPERACION --[B1]--&gt; BOOT
      </div>
    </div>
  </div>

</div>
<script>
const MAX_PTS = 90;
const hist = { r:[], p:[], y:[], a:[], v:[] };
let camMode = '3D', lastState = '';
let simAlt = 0, simVz = 0, simLat = 5.02945, simLon = -75.47182;

function showTab(n){
  document.getElementById('view1').classList.toggle('hide', n!==1);
  document.getElementById('view2').classList.toggle('hide', n!==2);
  document.getElementById('t1').classList.toggle('active', n===1);
  document.getElementById('t2').classList.toggle('active', n===2);
}
function setCam(m, btn){
  camMode = m;
  document.querySelectorAll('.vbtn').forEach(b=>b.classList.remove('active'));
  btn.classList.add('active');
}
function logEvent(msg){
  const box = document.getElementById('evLog');
  box.innerHTML = `[${new Date().toLocaleTimeString()}] ${msg}<br>` + box.innerHTML;
}

function rot3D(v, r, p, y){
  const D = Math.PI/180; r*=D; p*=D; y*=D;
  let [x, yy, z] = v;
  [yy, z] = [yy*Math.cos(r)-z*Math.sin(r), yy*Math.sin(r)+z*Math.cos(r)];
  [x, z]  = [x*Math.cos(p)+z*Math.sin(p), -x*Math.sin(p)+z*Math.cos(p)];
  [x, yy] = [x*Math.cos(y)-yy*Math.sin(y), x*Math.sin(y)+yy*Math.cos(y)];
  return [x, yy, z];
}

function camTransform(v){
  let [x, y, z] = v;
  if(camMode === 'XY') return [x*1.15, -y*1.15, z];
  if(camMode === 'XZ') return [x*1.15, -z*1.15, y];
  if(camMode === 'YZ') return [y*1.15, -z*1.15, x];
  const a = 0.58, b = 0.34;
  const rx = x*Math.cos(a) - y*Math.sin(a);
  const ry = x*Math.sin(a) + y*Math.cos(a);
  const rz = z*Math.cos(b) - ry*Math.sin(b);
  const dep = ry*Math.cos(b) + z*Math.sin(b);
  const s = 320 / (320 + dep);
  return [rx*s, -rz*s, dep];
}

function drawRocket(r, p, y, state){
  const c = document.getElementById('cvRocket'), ctx = c.getContext('2d');
  const W = c.width, H = c.height, cx = W/2, cy = H/2 + 14;
  ctx.clearRect(0, 0, W, H);

  const P = v => { const q=camTransform(v); return [cx+q[0], cy+q[1], q[2]]; };
  const PR = v => P(rot3D(v, r, p, y));
  const seg = (a, b, col, lw=1.5, world=false) => {
    const p1 = world?P(a):PR(a), p2 = world?P(b):PR(b);
    ctx.strokeStyle = col; ctx.lineWidth = lw;
    ctx.beginPath(); ctx.moveTo(p1[0],p1[1]); ctx.lineTo(p2[0],p2[1]); ctx.stroke();
  };

  for(let g=-80; g<=80; g+=40){
    seg([g,-80,-72],[g,80,-72],'#1e293b55',1,true);
    seg([-80,g,-72],[80,g,-72],'#1e293b55',1,true);
  }
  seg([0,0,0],[90,0,0],'#ef4444aa',1.8,true);
  seg([0,0,0],[0,90,0],'#22c55eaa',1.8,true);
  seg([0,0,0],[0,0,108],'#38bdf8aa',1.8,true);
  ctx.font='bold 11px sans-serif';
  let lx=P([98,0,0]); ctx.fillStyle='#f87171'; ctx.fillText('X',lx[0],lx[1]);
  let ly=P([0,98,0]); ctx.fillStyle='#4ade80'; ctx.fillText('Y',ly[0],ly[1]);
  let lz=P([0,0,116]); ctx.fillStyle='#38bdf8'; ctx.fillText('Z',lz[0],lz[1]);

  const faces = [];
  const addFace = (pts, baseRGB, stroke='#0f172a55') => {
    const tpts = pts.map(PR);
    const zAvg = tpts.reduce((s,q)=>s+q[2],0)/tpts.length;
    const ux=tpts[1][0]-tpts[0][0], uy=tpts[1][1]-tpts[0][1];
    const vx=tpts[2][0]-tpts[0][0], vy=tpts[2][1]-tpts[0][1];
    const shade = Math.max(0.55, Math.min(1.1, 0.78 + ((ux*vy - uy*vx)>0 ? 0.18 : -0.1)));
    const col = `rgb(${Math.round(baseRGB[0]*shade)},${Math.round(baseRGB[1]*shade)},${Math.round(baseRGB[2]*shade)})`;
    faces.push({tpts, zAvg, col, stroke});
  };

  const N = 12, R = 14;
  for(let i=0; i<N; i++){
    const a1 = (i/N)*Math.PI*2, a2 = ((i+1)/N)*Math.PI*2;
    const c1=Math.cos(a1), s1=Math.sin(a1), c2=Math.cos(a2), s2=Math.sin(a2);
    addFace([[R*0.6*c1,R*0.6*s1,-68],[R*0.6*c2,R*0.6*s2,-68],[R*0.9*c2,R*0.9*s2,-56],[R*0.9*c1,R*0.9*s1,-56]], [100,116,139]);
    addFace([[R*c1,R*s1,-56],[R*c2,R*s2,-56],[R*c2,R*s2,24],[R*c1,R*s1,24]], [226,232,240]);
    addFace([[R*c1,R*s1,24],[R*c2,R*s2,24],[R*c2,R*s2,38],[R*c1,R*s1,38]], [14,165,233]);
    addFace([[R*c1,R*s1,38],[R*c2,R*s2,38],[0,0,82]], [248,250,252]);
  }

  for(let k=0; k<4; k++){
    const a = k * Math.PI/2, ca = Math.cos(a), sa = Math.sin(a);
    addFace([[R*ca,R*sa,-26],[34*ca,34*sa,-52],[34*ca,34*sa,-64],[R*ca,R*sa,-56]], [220,38,38], '#fca5a588');
  }

  if(state === 'ASCENSO'){
    const fLen = 92 + Math.random()*18;
    addFace([[-8,0,-68],[8,0,-68],[0,0,-fLen]], [56,189,248], '#e0f2fe');
    addFace([[0,-8,-68],[0,8,-68],[0,0,-fLen]], [125,211,252], '#e0f2fe');
  }

  faces.sort((a,b) => b.zAvg - a.zAvg);
  faces.forEach(f => {
    ctx.beginPath();
    f.tpts.forEach((q,i)=> i?ctx.lineTo(q[0],q[1]):ctx.moveTo(q[0],q[1]));
    ctx.closePath();
    ctx.fillStyle = f.col; ctx.fill();
    ctx.strokeStyle = f.stroke; ctx.lineWidth = 0.8; ctx.stroke();
  });

  if(state === 'DEPLOY' || state === 'DESCENSO'){
    [[-24,0,114],[24,0,114],[0,-24,114],[0,24,114]].forEach(pt => seg([0,0,82], pt, '#f8fafccc', 1.1));
    ctx.beginPath();
    const pL=PR([-28,0,114]), pT=PR([0,0,134]), pR=PR([28,0,114]);
    ctx.moveTo(pL[0],pL[1]); ctx.quadraticCurveTo(pT[0],pT[1],pR[0],pR[1]); ctx.closePath();
    ctx.fillStyle='#f97316dd'; ctx.fill(); ctx.strokeStyle='#fed7aa'; ctx.lineWidth=1.4; ctx.stroke();
  }
}

function drawServoGauge(deg){
  const c = document.getElementById('cvServo'), ctx = c.getContext('2d');
  const W = c.width, H = c.height, cx = W/2, cy = H - 16, R = 52;
  ctx.clearRect(0, 0, W, H);
  ctx.strokeStyle = '#1e293b'; ctx.lineWidth = 10;
  ctx.beginPath(); ctx.arc(cx, cy, R, Math.PI, 0); ctx.stroke();

  const rad = Math.PI + (deg / 180) * Math.PI;
  ctx.strokeStyle = deg >= 45 ? '#ef4444' : '#22c55e'; ctx.lineWidth = 10;
  ctx.beginPath(); ctx.arc(cx, cy, R, Math.PI, rad); ctx.stroke();

  ctx.strokeStyle = '#e2e8f0'; ctx.lineWidth = 4; ctx.lineCap = 'round';
  ctx.beginPath(); ctx.moveTo(cx, cy);
  ctx.lineTo(cx + Math.cos(rad)*(R-10), cy + Math.sin(rad)*(R-10)); ctx.stroke();
  ctx.fillStyle = '#38bdf8'; ctx.beginPath(); ctx.arc(cx, cy, 5, 0, Math.PI*2); ctx.fill();
  ctx.fillStyle = '#94a3b8'; ctx.font = 'bold 10px sans-serif';
  ctx.fillText('0°', cx-R-16, cy+3); ctx.fillText('90°', cx-8, cy-R-7); ctx.fillText('180°', cx+R+3, cy+3);
}

function drawChart(id, series, minV, maxV, refLine=null){
  const c = document.getElementById(id), ctx = c.getContext('2d');
  const W = c.width, H = c.height;
  ctx.clearRect(0, 0, W, H);
  ctx.strokeStyle = '#1e293b'; ctx.lineWidth = 1;
  for(let i=1;i<4;i++){ const y=(H/4)*i; ctx.beginPath(); ctx.moveTo(0,y); ctx.lineTo(W,y); ctx.stroke(); }
  if(refLine !== null){
    const ry = H - ((refLine - minV)/(maxV - minV))*(H-12) - 6;
    ctx.setLineDash([5,4]); ctx.strokeStyle='#ef4444aa';
    ctx.beginPath(); ctx.moveTo(0,ry); ctx.lineTo(W,ry); ctx.stroke();
    ctx.setLineDash([]);
    ctx.fillStyle='#fca5a5'; ctx.font='10px sans-serif';
    ctx.fillText(`Min ${refLine}V`, 6, ry-3);
  }
  series.forEach(s => {
    if(s.data.length < 2) return;
    ctx.strokeStyle = s.color; ctx.lineWidth = 2; ctx.beginPath();
    s.data.forEach((v, i) => {
      const x = (i / (MAX_PTS - 1)) * W;
      const cl = Math.max(minV, Math.min(maxV, v));
      const y = H - ((cl - minV) / (maxV - minV)) * (H - 12) - 6;
      i ? ctx.lineTo(x, y) : ctx.moveTo(x, y);
    });
    ctx.stroke();
  });
}

function updateWarnings(d, vbat){
  const w = [];
  if(d.staleMs > 2000) w.push(['crit', 'Sin enlace UART con STM32 (> 2 s)']);
  if(d.state === 'BOOT') w.push(['warn', 'Sistema en BOOT: presiona boton B1 para armar']);
  if(d.state === 'DEPLOY') w.push(['crit', 'DEPLOY ACTIVO: pico de corriente 5V (SG90 90°)']);
  if(Math.abs(d.roll) > 45 || Math.abs(d.pitch) > 45) w.push(['warn', `Inclinacion elevada (R:${d.roll.toFixed(0)}° P:${d.pitch.toFixed(0)}°)`]);
  if(d.amag < 0.45) w.push(['warn', `Condicion de caida libre detectada (|A|=${d.amag.toFixed(2)} g)`]);
  if(d.amag > 2.5) w.push(['warn', `Sobrecarga inercial (|A|=${d.amag.toFixed(2)} g)`]);
  if(vbat < 6.85) w.push(['crit', `Bateria critica (${vbat.toFixed(2)} V < 6.80 V · riesgo Buck 5V)`]);
  else if(vbat < 7.20) w.push(['warn', `Bateria baja (${vbat.toFixed(2)} V)`]);
  if(w.length === 0) w.push(['ok', 'Todos los subsistemas nominales · Sin alertas']);

  document.getElementById('wCnt').textContent = (w[0][0]==='ok' ? '0 activas' : `${w.length} activa(s)`);
  document.getElementById('warnBox').innerHTML = w.map(x => `<div class="witem w-${x[0]}">${x[1]}</div>`).join('');
}

setInterval(async () => {
  try {
    const d = await (await fetch('/api')).json();
    document.getElementById('pk').textContent = d.packets;
    document.getElementById('ms').textContent = d.ms;
    document.getElementById('fkb').textContent = (d.logBytes/1024).toFixed(1);
    document.getElementById('r').textContent = d.roll.toFixed(1) + '°';
    document.getElementById('p').textContent = d.pitch.toFixed(1) + '°';
    document.getElementById('y').textContent = d.yaw.toFixed(1) + '°';
    document.getElementById('a').textContent = d.amag.toFixed(2) + ' g';

    if(d.state !== lastState){
      logEvent(`Transicion -> ${d.state} (SG90: ${d.servo}°, Alt: ${simAlt.toFixed(1)} m)`);
      if(d.state === 'BOOT'){ simAlt = 0; simVz = 0; simLat = 5.02945; simLon = -75.47182; }
      lastState = d.state;
    }

    document.querySelectorAll('.step').forEach(el => {
      const act = el.dataset.s === d.state;
      el.className = 'step' + (act ? ' active ' + d.state : '');
    });

    const dt = 0.12;
    if(d.state === 'ASCENSO'){ simVz = 18.0; simAlt = Math.min(62, simAlt + simVz*dt); simLat += 0.000012; simLon -= 0.000008; }
    else if(d.state === 'DEPLOY'){ if(simAlt < 10) simAlt = 54.0; simVz = 0.0; }
    else if(d.state === 'DESCENSO'){ simVz = -5.4; simAlt = Math.max(0, simAlt + simVz*dt); simLat += 0.000006; simLon += 0.000004; }
    else { simVz = 0; if(d.state !== 'RECUPERACION') simAlt = 0; }

    const press = 785.2 - (simAlt * 0.095) + (Math.random()-0.5)*0.04;
    const temp  = 20.4 - (simAlt * 0.0065) + (Math.random()-0.5)*0.05;
    document.getElementById('alt').textContent = simAlt.toFixed(1) + ' m';
    document.getElementById('prs').textContent = press.toFixed(1) + ' hPa';
    document.getElementById('tmp').textContent = temp.toFixed(1) + ' °C';
    document.getElementById('lat').textContent = simLat.toFixed(5) + '°';
    document.getElementById('lon').textContent = simLon.toFixed(5) + '°';
    document.getElementById('vz').textContent  = (simVz>=0?'+':'') + simVz.toFixed(1) + ' m/s';

    const isOpen = d.servo >= 45;
    const pill = document.getElementById('svPill');
    pill.textContent = isOpen ? 'ABIERTO · LIBERADO' : 'CERRADO · SEGURO';
    pill.className = 'pill ' + (isOpen ? 'p-bad' : 'p-ok');
    document.getElementById('svAng').textContent = d.servo + '°';
    document.getElementById('svPwm').textContent = Math.round(500 + (d.servo*2000)/180) + ' us';
    document.getElementById('svCurr').textContent = (d.state === 'DEPLOY') ? '620 mA (pico)' : '18 mA (reposo)';

    const currMa = (d.state === 'DEPLOY') ? 732 : 112;
    const sag = (d.state === 'DEPLOY') ? 0.22 : 0.0;
    const vbat = Math.max(6.65, 8.24 - (d.ms / 420000.0) - sag + (Math.random()-0.5)*0.01);
    const soc  = Math.max(0, Math.min(100, Math.round((vbat - 6.8) / (8.4 - 6.8) * 100)));
    const remMin = Math.round(((850 * 0.80 * (soc / 100.0)) / currMa) * 60);
    const remH = Math.floor(remMin / 60), remM = remMin % 60;

    const vbEl = document.getElementById('vbat');
    vbEl.textContent = vbat.toFixed(2) + ' V';
    vbEl.className = vbat < 6.85 ? 'cr' : (vbat < 7.25 ? 'cy' : 'cg');
    document.getElementById('soc').textContent = soc + ' %';
    document.getElementById('ibat').textContent = currMa + ' mA';
    document.getElementById('rem').textContent = `${remH}h ${String(remM).padStart(2,'0')}m`;

    updateWarnings(d, vbat);

    hist.r.push(d.roll); hist.p.push(d.pitch); hist.y.push(d.yaw); hist.a.push(d.amag); hist.v.push(vbat);
    if(hist.r.length > MAX_PTS){ hist.r.shift(); hist.p.shift(); hist.y.shift(); hist.a.shift(); hist.v.shift(); }

    drawRocket(d.roll, d.pitch, d.yaw, d.state);
    drawServoGauge(d.servo);
    drawChart('cvAng', [{data:hist.r,color:'#f87171'},{data:hist.p,color:'#34d399'},{data:hist.y,color:'#60a5fa'}], -180, 180);
    drawChart('cvAcc', [{data:hist.a,color:'#fbbf24'}], 0, 4);
    drawChart('cvBat', [{data:hist.v,color:'#4ade80'}], 6.4, 8.5, 6.8);
  } catch (e) {}
}, 120);
</script></body></html>
)rawliteral";

void initLogFile() {
    if (!LittleFS.exists(LOG_FILE)) {
        File f = LittleFS.open(LOG_FILE, "w");
        if (f) { f.println("ms,state,servo_deg,roll_deg,pitch_deg,yaw_deg,amag_g"); f.close(); }
    }
}

void parseLine(const String &line) {
    if (!line.startsWith("TEL,")) return;
    int p1 = line.indexOf(',', 4);
    int p2 = line.indexOf(',', p1 + 1);
    int p3 = line.indexOf(',', p2 + 1);
    int p4 = line.indexOf(',', p3 + 1);
    int p5 = line.indexOf(',', p4 + 1);
    int p6 = line.indexOf(',', p5 + 1);
    if (p6 < 0) return;

    tel.ms     = line.substring(4, p1).toInt();
    tel.state  = line.substring(p1 + 1, p2);
    tel.servo  = (uint8_t)line.substring(p2 + 1, p3).toInt();
    tel.roll   = line.substring(p3 + 1, p4).toInt() / 10.0f;
    tel.pitch  = line.substring(p4 + 1, p5).toInt() / 10.0f;
    tel.yaw    = line.substring(p5 + 1, p6).toInt() / 10.0f;
    tel.amag   = line.substring(p6 + 1).toInt() / 1000.0f;
    tel.lastRx = millis();
    tel.packets++;

    File f = LittleFS.open(LOG_FILE, "a");
    if (f) {
        f.printf("%lu,%s,%u,%.1f,%.1f,%.1f,%.3f\n",
                 (unsigned long)tel.ms, tel.state.c_str(), tel.servo,
                 tel.roll, tel.pitch, tel.yaw, tel.amag);
        f.close();
    }
}

void setup() {
    Serial.begin(115200);
    Serial1.begin(115200, SERIAL_8N1, RX_PIN, TX_PIN);
    LittleFS.begin(true);
    initLogFile();
    WiFi.softAP(AP_SSID, AP_PASS);

    server.on("/", []() { server.send_P(200, "text/html", INDEX_HTML); });
    server.on("/api", []() {
        size_t sz = 0;
        if (LittleFS.exists(LOG_FILE)) { File f = LittleFS.open(LOG_FILE, "r"); sz = f.size(); f.close(); }
        uint32_t stale = (tel.packets == 0) ? 9999 : (millis() - tel.lastRx);
        char json[256];
        snprintf(json, sizeof(json),
                 "{\"ms\":%lu,\"state\":\"%s\",\"servo\":%u,\"roll\":%.1f,\"pitch\":%.1f,\"yaw\":%.1f,\"amag\":%.3f,\"packets\":%lu,\"logBytes\":%lu,\"staleMs\":%lu}",
                 (unsigned long)tel.ms, tel.state.c_str(), tel.servo,
                 tel.roll, tel.pitch, tel.yaw, tel.amag,
                 (unsigned long)tel.packets, (unsigned long)sz, (unsigned long)stale);
        server.send(200, "application/json", json);
    });
    server.on("/download", []() {
        File f = LittleFS.open(LOG_FILE, "r");
        if (!f) { server.send(404, "text/plain", "Sin log"); return; }
        server.sendHeader("Content-Disposition", "attachment; filename=vuelo.csv");
        server.streamFile(f, "text/csv");
        f.close();
    });
    server.on("/clear", []() {
        LittleFS.remove(LOG_FILE);
        initLogFile();
        tel.packets = 0;
        server.send(200, "text/plain", "OK");
    });
    server.begin();
}

void loop() {
    while (Serial1.available()) {
        char c = (char)Serial1.read();
        if (c == '\n') { rxBuf.trim(); parseLine(rxBuf); rxBuf = ""; }
        else if (rxBuf.length() < 120) { rxBuf += c; }
    }
    server.handleClient();
}
