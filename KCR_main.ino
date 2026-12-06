//Kids Robot v0.2
//built by tasauBD(Md. Tasauf Islam) with AI assistance in firmware development.
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <Wire.h>
#include <U8g2lib.h>

// ------------------------------ Pins -----------------
#define PIN_OLED_SDA  21
#define PIN_OLED_SCL  47
#define PIN_SERVO     14
#define PIN_LED_RED    2
#define PIN_LED_YEL   41
#define PIN_LED_GRN   42
#define PIN_BUZZER     1
#define PIN_HEADLIGHT 17
#define PIN_BT_PLAY   18
#define PIN_ENA        4
#define PIN_IN1        5
#define PIN_IN2        6
#define PIN_ENB        7
#define PIN_IN3       15
#define PIN_IN4       16
#define PIN_BUTTON     0     // BOOT button

// ----------------------------- Settings -------------------
#define BUZZER_PASSIVE 1                 // 1 = passive buzzer (melodies), 0 = active buzzer (beeps)
static const char *WIFI_SSID = "KidsBot";
static const char *WIFI_PASS = "robot1234";   // at least 8 characters

const bool  LEFT_INVERT   = false;       // flip if a side drives backwards
const bool  RIGHT_INVERT  = false;
const int   SPEED_DEFAULT = 50;          // percent, kid-friendly start
const int   MIN_PWM       = 90;          
const float RAMP_UP       = 3.0f;        // full speed reached in ~0.33 s
const float RAMP_DOWN     = 5.0f;        // stops in ~0.2 s
const uint32_t DRIVE_TIMEOUT_MS = 500;   // no drive command for this long = stop
const uint32_t PWM_FREQ   = 10000;       // LEDs + motor enables share one timer
const uint16_t HORN_FREQ  = 440;
const uint32_t BT_PULSE_MS   = 150;      // length of the simulated button press
const uint32_t BT_MIN_GAP_MS = 400;      // minimum time between presses

const float    HEAD_CENTER    = 90.0f;   // servo angle that faces forward
const float    HEAD_LIMIT     = 40.0f;   // max degrees either side
const float    HEAD_SPEED     = 60.0f;   // deg/sec for slow idle turns
const int      SERVO_MIN_US   = 500;
const int      SERVO_MAX_US   = 2400;
const uint32_t FRAME_MS       = 33;      // ~30 fps face

// ------------------------------ Types --------------
enum Expr { EXPR_NEUTRAL, EXPR_HAPPY, EXPR_SAD, EXPR_ANGRY, EXPR_SURPRISED, EXPR_SLEEPY, EXPR_COUNT };

struct FaceParams {
  float eyeH;       // eye height in px
  float lid;        // upper lid: >0 angry, <0 sad (depth in px)
  float lidBot;     // lower lid / cheek push-up (makes happy "^ ^" eyes)
  float curve;      // mouth curve: >0 smile, <0 frown
  float mouthW;     // mouth half-width
  float mouthOpen;  // open mouth height (0 = closed line)
};

enum Gesture { G_NONE, G_SHAKE, G_WIGGLE, G_SNAP, G_SWEEP };

struct Note  { uint16_t freq; uint16_t ms; };            // freq 0 = pause
struct Sound { const Note *notes; uint8_t count; };

// ------------------------------ Data -------------------------------
const FaceParams PRESETS[EXPR_COUNT] = {
  //  eyeH  lid  lidBot curve  mW  open
  {   26,    0,    0,     3,   14,   0 },   // neutral
  {   24,    0,   13,     9,   18,   0 },   // happy
  {   22,  -11,    0,    -6,   12,   0 },   // sad
  {   26,   13,    0,    -3,   14,   0 },   // angry
  {   34,    0,    0,     0,    8,   8 },   // surprised
  {    5,    0,    0,     1,    8,   0 },   // sleepy
};

const Note SND_NEUTRAL[]   = { {880, 70} };
const Note SND_HAPPY[]     = { {523, 90}, {659, 90}, {784, 90}, {1047, 160} };
const Note SND_SAD[]       = { {392, 170}, {330, 170}, {262, 320} };
const Note SND_ANGRY[]     = { {200, 140}, {0, 50}, {200, 140}, {0, 50}, {200, 220} };
const Note SND_SURPRISED[] = { {600, 50}, {900, 50}, {1300, 120} };
const Note SND_SLEEPY[]    = { {440, 200}, {0, 60}, {330, 360} };

#define SND(a) { a, (uint8_t)(sizeof(a) / sizeof(a[0])) }
const Sound SOUNDS[EXPR_COUNT] = {
  SND(SND_NEUTRAL), SND(SND_HAPPY), SND(SND_SAD), SND(SND_ANGRY), SND(SND_SURPRISED), SND(SND_SLEEPY)
};

// ------------------------------ Web page -------
const char PAGE[] = R"rawliteral(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>KidsBot</title>
<style>
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent;-webkit-user-select:none;user-select:none}
body{margin:0;min-height:100vh;background:#10151c;color:#e8eef5;font:16px system-ui,sans-serif;display:flex;flex-direction:column;touch-action:manipulation}
header{display:flex;justify-content:space-between;align-items:center;padding:8px 12px;background:#0b0f14;font-size:13px;color:#9fb0c3}
#dot{display:inline-block;width:10px;height:10px;border-radius:50%;background:#e55;margin-right:6px}
main{flex:1;display:flex;flex-wrap:wrap;align-items:center;justify-content:space-around;gap:14px;padding:10px}
#pad{width:min(70vw,44vh,280px);aspect-ratio:1;border-radius:50%;background:#1b2430;border:2px solid #2b3848;position:relative;touch-action:none}
#knob{position:absolute;left:30%;top:30%;width:40%;height:40%;border-radius:50%;background:#3fb5ff;opacity:.9;pointer-events:none}
.panel{display:flex;flex-direction:column;gap:10px;width:min(92vw,330px)}
.row{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
button{border:0;border-radius:12px;padding:14px 4px;background:#1f2a37;color:#e8eef5;font:inherit;touch-action:none}
button.on{background:#3fb5ff;color:#06121c}
button:active{filter:brightness(1.3)}
.ex{font-size:26px;line-height:1;padding:10px 0}
label{font-size:13px;color:#9fb0c3;display:flex;gap:8px;align-items:center}
input[type=range]{flex:1}
</style></head><body>
<header><span><i id="dot"></i><span id="st">connecting</span></span><span>KidsBot</span></header>
<main>
<div id="pad"><div id="knob"></div></div>
<div class="panel">
<div class="row">
<button class="ex">&#128528;</button><button class="ex">&#128578;</button><button class="ex">&#128546;</button>
<button class="ex">&#128544;</button><button class="ex">&#128558;</button><button class="ex">&#128564;</button>
</div>
<div class="row"><button id="horn">Horn</button><button id="lt">Light</button><button id="pp">Music</button></div>
<label>Speed <input id="spd" type="range" min="10" max="100" step="5" value="50"><b id="sv">50</b></label>
</div>
</main>
<script>
const $=id=>document.getElementById(id);
const ex=[...document.querySelectorAll('.ex')];
let ws,act=false,jx=0,jy=0;
function send(m){if(ws&&ws.readyState===1)ws.send(m)}
function conn(){
 ws=new WebSocket('ws://'+location.hostname+':81/');
 ws.onopen=()=>{$('dot').style.background='#4c4';$('st').textContent='connected'};
 ws.onclose=()=>{$('dot').style.background='#e55';$('st').textContent='offline';setTimeout(conn,1000)};
 ws.onmessage=e=>{const p=e.data.split(',');if(p[0]==='ST'){$('spd').value=p[1];$('sv').textContent=p[1];
  $('lt').classList.toggle('on',p[2]==='1');ex.forEach((b,i)=>b.classList.toggle('on',i==p[3]))}};
}
conn();
const pad=$('pad'),kn=$('knob');
function mv(e){const r=pad.getBoundingClientRect(),R=r.width/2;
 let x=(e.clientX-r.left-R)/R,y=(R-(e.clientY-r.top))/R,m=Math.hypot(x,y);
 if(m>1){x/=m;y/=m}
 jx=Math.round(x*100);jy=Math.round(y*100);
 kn.style.transform='translate('+(x*R*.6)+'px,'+(-y*R*.6)+'px)'}
function rel(){act=false;jx=jy=0;kn.style.transform='';send('J,0,0')}
pad.onpointerdown=e=>{pad.setPointerCapture(e.pointerId);act=true;mv(e);send('J,'+jx+','+jy)};
pad.onpointermove=e=>{if(act)mv(e)};
pad.onpointerup=pad.onpointercancel=rel;
setInterval(()=>{if(act)send('J,'+jx+','+jy)},70);
const hn=$('horn');
hn.onpointerdown=e=>{hn.setPointerCapture(e.pointerId);hn.classList.add('on');send('H,1')};
hn.onpointerup=hn.onpointercancel=()=>{hn.classList.remove('on');send('H,0')};
$('lt').onclick=()=>send('L,'+($('lt').classList.contains('on')?0:1));
$('pp').onclick=()=>send('P');
ex.forEach((b,i)=>b.onclick=()=>send('E,'+i));
$('spd').oninput=e=>{$('sv').textContent=e.target.value;send('S,'+e.target.value)};
document.onvisibilitychange=()=>{if(document.hidden){rel();hn.classList.remove('on');send('H,0')}};
</script></body></html>)rawliteral";

// ----------------------------- Globals -----------------------------
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
WebServer server(80);
WebSocketsServer ws(81);

// robot state
int      speedPct   = SPEED_DEFAULT;
bool     headlight  = false;
bool     hornOn     = false;
bool     stateDirty = true;
float    tgtL = 0, tgtR = 0, curL = 0, curR = 0;
uint32_t lastDriveMs = 0;
uint32_t btPulseEnd = 0, btLastPress = 0;

// sound sequencer
const Note *seq = nullptr;
uint8_t  seqLen = 0, seqIdx = 0;
uint32_t noteEnd = 0;

// face state
FaceParams cur = PRESETS[EXPR_SLEEPY];       // start asleep, then "wake up"
FaceParams tgt = PRESETS[EXPR_SLEEPY];
Expr     curExpr   = EXPR_SLEEPY;
uint32_t exprSince = 0;
float    lookX = 0, lookY = 0, lookTX = 0, lookTY = 0;
uint32_t nextLookAt = 0;
bool     blinking = false;
uint32_t blinkStart = 0, nextBlinkAt = 2000;
uint8_t  sendPage = 8;                       // 8 = nothing left to send to the OLED

// head state
Gesture  gesture = G_NONE;
uint32_t gestureStart = 0;
float    headBase = HEAD_CENTER, headBaseTarget = HEAD_CENTER;
uint32_t nextTurnAt = 3000;

// ------------------------------ Helpers ----------------------------
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

static int breathe(float periodMs, int lo, int hi) {
  float p = 0.5f - 0.5f * cosf(TWO_PI * (float)millis() / periodMs);
  return lo + (int)((float)(hi - lo) * p);
}

// ------------------------------ Buzzer -----------------------------
void buzzerOut(uint16_t f) {
  static int32_t last = -1;
  if ((int32_t)f == last) return;                         // only touch the hardware on change
  last = f;
#if BUZZER_PASSIVE
  ledcWriteTone(PIN_BUZZER, f);                           // 0 = silence
#else
  digitalWrite(PIN_BUZZER, f ? HIGH : LOW);
#endif
}

void playSound(const Sound &s) {
  seq = s.notes;
  seqLen = s.count;
  seqIdx = 0;
  noteEnd = millis() + seq[0].ms;
  buzzerOut(seq[0].freq);
}

void updateBuzzer() {
  if (hornOn) { buzzerOut(HORN_FREQ); return; }           // horn overrides everything
  if (seq) {
    uint32_t now = millis();
    if ((int32_t)(now - noteEnd) >= 0) {
      seqIdx++;
      if (seqIdx >= seqLen) {
        seq = nullptr;
        buzzerOut(0);
      } else {
        buzzerOut(seq[seqIdx].freq);
        noteEnd = now + seq[seqIdx].ms;
      }
    }
  } else {
    buzzerOut(0);
  }
}

// ------------------------------ Face -------------------------------
const int EYE_W = 28, EYE_CY = 22, EYE_LX = 34, EYE_RX = 94;

void stepFace() {
  const float k = 0.3f;
  cur.eyeH      = lerpf(cur.eyeH,      tgt.eyeH,      k);
  cur.lid       = lerpf(cur.lid,       tgt.lid,       k);
  cur.lidBot    = lerpf(cur.lidBot,    tgt.lidBot,    k);
  cur.curve     = lerpf(cur.curve,     tgt.curve,     k);
  cur.mouthW    = lerpf(cur.mouthW,    tgt.mouthW,    k);
  cur.mouthOpen = lerpf(cur.mouthOpen, tgt.mouthOpen, k);
}

void updateLook() {
  uint32_t now = millis();
  if (curExpr == EXPR_SLEEPY) {
    lookTX = 0; lookTY = 0;
  } else if (now >= nextLookAt) {
    lookTX = (float)random(-5, 6);
    lookTY = (float)random(-3, 4);
    nextLookAt = now + random(1500, 4000);
  }
  lookX = lerpf(lookX, lookTX, 0.2f);
  lookY = lerpf(lookY, lookTY, 0.2f);
}

float blinkAmount() {
  uint32_t now = millis();
  if (!blinking && now >= nextBlinkAt && curExpr != EXPR_SLEEPY) {
    blinking = true;
    blinkStart = now;
  }
  if (!blinking) return 0.0f;
  float t = (float)(now - blinkStart) / 160.0f;           // 160 ms blink
  if (t >= 1.0f) {
    blinking = false;
    nextBlinkAt = now + random(2000, 5500);
    return 0.0f;
  }
  return 1.0f - fabsf(2.0f * t - 1.0f);                   // 0 -> 1 -> 0
}

void drawEye(int cx, int cy, int h, bool left) {
  if (h < 2) h = 2;
  int x = cx - EYE_W / 2;
  int y = cy - h / 2;
  int r = (h / 2 < 8) ? (h / 2) : 8;
  u8g2.drawRBox(x, y, EYE_W, h, r);

  u8g2.setDrawColor(0);                                   // erase with black
  int t = (int)cur.lid;
  if (t != 0) {
    int d = abs(t);
    int x0 = x - 1, x1 = x + EYE_W, yt = y - 1;
    bool apexInner = (t > 0);                             // angry: inner corner down
    bool apexRight = (left == apexInner);                 // left eye's inner side is its right
    u8g2.drawTriangle(x0, yt, x1, yt, apexRight ? x1 : x0, yt + d);
  }
  int lb = (int)cur.lidBot;
  if (lb > 0) {
    const int R = 18;
    u8g2.drawDisc(cx, y + h + R - lb, R);
  }
  u8g2.setDrawColor(1);
}

void drawMouth(float openAmt) {
  const int mx = 64, my = 50;
  int w = (int)cur.mouthW;
  if (w < 4) w = 4;
  if (openAmt > 1.5f) {
    int ry = (int)openAmt;
    int rx = (int)(cur.mouthW * 0.6f) + 3;
    u8g2.drawFilledEllipse(mx, my + 2, rx, ry);
    return;
  }
  int px = mx - w, py = my;
  for (int dx = -w + 2; dx <= w; dx += 2) {
    float u = (float)dx / (float)w;
    int ny = my + (int)(cur.curve * (1.0f - u * u));
    int nx = mx + dx;
    u8g2.drawLine(px, py, nx, ny);
    u8g2.drawLine(px, py + 1, nx, ny + 1);
    px = nx; py = ny;
  }
}

// Draws the face into the buffer only. The buffer is pushed to the OLED one 8-pixel row
// at a time from loop(), so the web server and motors keep getting serviced in between.
void renderFace(float talkOpen) {
  u8g2.clearBuffer();
  int h  = (int)(cur.eyeH * (1.0f - blinkAmount()));
  int cy = EYE_CY + (int)lookY;
  drawEye(EYE_LX + (int)lookX, cy, h, true);
  drawEye(EYE_RX + (int)lookX, cy, h, false);
  drawMouth(cur.mouthOpen > talkOpen ? cur.mouthOpen : talkOpen);
}

// ------------------------------ Head -------------------------------
void servoWriteAngle(float deg) {
  if (deg < 0) deg = 0;
  if (deg > 180) deg = 180;
  uint32_t us = SERVO_MIN_US + (uint32_t)((float)(SERVO_MAX_US - SERVO_MIN_US) * deg / 180.0f);
  ledcWrite(PIN_SERVO, us * 16384UL / 20000UL);           // 14-bit duty @ 50 Hz (20 ms)
}

void startGesture(Gesture g) { gesture = g; gestureStart = millis(); }

float gestureOffset() {
  if (gesture == G_NONE) return 0.0f;
  float t = (float)(millis() - gestureStart) / 1000.0f;
  float off = 0.0f;
  bool done = false;
  switch (gesture) {
    case G_SHAKE:  if (t > 1.2f) done = true; else off = 18.0f * sinf(t * TWO_PI * 2.5f) * (1.0f - t / 1.2f); break;
    case G_WIGGLE: if (t > 1.0f) done = true; else off = 10.0f * sinf(t * TWO_PI * 3.0f) * (1.0f - t);        break;
    case G_SNAP:   if (t > 1.2f) done = true; else off = 16.0f * expf(-t * 3.5f);                             break;
    case G_SWEEP:  if (t > 3.0f) done = true; else off = 28.0f * sinf(t * TWO_PI / 3.0f);                     break;
    default: break;
  }
  if (done) { gesture = G_NONE; return 0.0f; }
  return off;
}

void updateHead(float dt) {
  uint32_t now = millis();
  if (curExpr == EXPR_SLEEPY) {
    headBaseTarget = HEAD_CENTER;
  } else if (now >= nextTurnAt) {
    headBaseTarget = HEAD_CENTER + (float)random(-15, 16);
    nextTurnAt = now + random(3000, 7000);
  }
  float maxStep = HEAD_SPEED * dt;
  float diff = headBaseTarget - headBase;
  if (diff >  maxStep) diff =  maxStep;
  if (diff < -maxStep) diff = -maxStep;
  headBase += diff;

  float a = headBase + gestureOffset();
  float lo = HEAD_CENTER - HEAD_LIMIT, hi = HEAD_CENTER + HEAD_LIMIT;
  if (a < lo) a = lo;
  if (a > hi) a = hi;
  servoWriteAngle(a);
}

// --------------------------- Expressions -------------
void setExpression(Expr e, bool withSound) {
  curExpr = e;
  tgt = PRESETS[e];
  exprSince = millis();
  switch (e) {
    case EXPR_HAPPY:     startGesture(G_WIGGLE); break;
    case EXPR_ANGRY:     startGesture(G_SHAKE);  break;
    case EXPR_SURPRISED: startGesture(G_SNAP);   break;
    case EXPR_SAD:       headBaseTarget = HEAD_CENTER + (random(2) ? 20.0f : -20.0f); break;
    default: break;
  }
  if (withSound) playSound(SOUNDS[e]);
  stateDirty = true;
}

// ------------------------------ LEDs ----------
void updateLeds(float talk) {
  uint32_t now = millis();
  int r = 0, y = 0, g = 0;
  switch (curExpr) {
    case EXPR_NEUTRAL: g = breathe(3000, 5, 60); break;
    case EXPR_HAPPY:   g = breathe(900, 40, 255); y = breathe(1300, 0, 160); break;
    case EXPR_SAD:     y = breathe(4000, 5, 70); break;
    case EXPR_ANGRY:   r = ((now / 150) & 1) ? 255 : 15; break;
    case EXPR_SURPRISED:
      if (now - exprSince < 1200) { int v = ((now / 120) & 1) ? 255 : 0; r = v; g = v; y = v; }
      else { y = 120; }
      break;
    case EXPR_SLEEPY:  g = breathe(6000, 0, 25); break;
    default: break;
  }
  int t = (int)(talk * 255.0f);
  if (t > y) y = t;                                       // yellow flickers while a sound plays
  ledcWrite(PIN_LED_RED, constrain(r, 0, 255));
  ledcWrite(PIN_LED_YEL, constrain(y, 0, 255));
  ledcWrite(PIN_LED_GRN, constrain(g, 0, 255));
}

// ------------------------------ Drive ------------------------------
void setDrive(float x, float y) {                         // x: right +, y: forward +, both -1..1
  lastDriveMs = millis();
  if (fabsf(x) < 0.08f) x = 0;
  if (fabsf(y) < 0.08f) y = 0;
  float l = y + x, r = y - x;                             // differential mixer
  float m = (fabsf(l) > fabsf(r)) ? fabsf(l) : fabsf(r);
  if (m > 1.0f) { l /= m; r /= m; }
  float k = (float)speedPct / 100.0f;
  tgtL = l * k;
  tgtR = r * k;
}

void stopDrive() { tgtL = 0; tgtR = 0; }

static float slew(float c, float t, float dt) {
  float rate = (fabsf(t) > fabsf(c)) ? RAMP_UP : RAMP_DOWN;
  float d = t - c, s = rate * dt;
  if (d >  s) d =  s;
  if (d < -s) d = -s;
  return c + d;
}

void driveMotor(uint8_t en, uint8_t inA, uint8_t inB, float v, bool invert) {
  if (invert) v = -v;
  float a = fabsf(v);
  uint32_t duty = (a < 0.02f) ? 0 : (uint32_t)((float)MIN_PWM + (float)(255 - MIN_PWM) * a);
  if (duty > 255) duty = 255;
  bool fwd = (v >= 0);
  digitalWrite(inA, (duty && fwd)  ? HIGH : LOW);
  digitalWrite(inB, (duty && !fwd) ? HIGH : LOW);
  ledcWrite(en, duty);
}

void updateMotors(float dt) {
  curL = slew(curL, tgtL, dt);
  curR = slew(curR, tgtR, dt);
  driveMotor(PIN_ENA, PIN_IN1, PIN_IN2, curL, LEFT_INVERT);
  driveMotor(PIN_ENB, PIN_IN3, PIN_IN4, curR, RIGHT_INVERT);
}

// --------------------- Headlight and BT speaker --------------------
void setHeadlight(bool on) {
  headlight = on;
  digitalWrite(PIN_HEADLIGHT, on ? HIGH : LOW);
  stateDirty = true;
}

void btPressPlayPause() {
  uint32_t now = millis();
  if (now - btLastPress < BT_MIN_GAP_MS) return;
  btLastPress = now;
  btPulseEnd = now + BT_PULSE_MS;
  digitalWrite(PIN_BT_PLAY, HIGH);
}

void updateBt() {
  if (btPulseEnd && (int32_t)(millis() - btPulseEnd) >= 0) {
    digitalWrite(PIN_BT_PLAY, LOW);
    btPulseEnd = 0;
  }
}

// ----------------------------- Network -----------------------------
void broadcastState() {
  char b[32];
  snprintf(b, sizeof(b), "ST,%d,%d,%d", speedPct, headlight ? 1 : 0, (int)curExpr);
  ws.broadcastTXT(b);
}

static bool flagArg(const char *s) { return s[1] == ',' && s[2] == '1'; }

void handleCommand(const uint8_t *p, size_t len) {
  char b[32];
  size_t n = (len < sizeof(b) - 1) ? len : sizeof(b) - 1;
  memcpy(b, p, n);
  b[n] = 0;
  int a = 0, c = 0;
  switch (b[0]) {
    case 'J': if (sscanf(b, "J,%d,%d", &a, &c) == 2) setDrive((float)a / 100.0f, (float)c / 100.0f); break;
    case 'S': if (sscanf(b, "S,%d", &a) == 1) { speedPct = constrain(a, 10, 100); stateDirty = true; } break;
    case 'E': if (sscanf(b, "E,%d", &a) == 1 && a >= 0 && a < EXPR_COUNT) setExpression((Expr)a, true); break;
    case 'H': hornOn = flagArg(b); break;
    case 'L': setHeadlight(flagArg(b)); break;
    case 'P': btPressPlayPause(); break;
    default: break;
  }
}

void onWsEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:    stateDirty = true; break;
    case WStype_DISCONNECTED: stopDrive(); hornOn = false; break;     // phone disconnects: stop safely
    case WStype_TEXT:         handleCommand(payload, length); break;
    default: break;
  }
}

void handleRoot() { server.send_P(200, "text/html", PAGE); }
void handleNotFound() { server.send(404, "text/plain", ""); }

// ------------------------------ Input ------------------------------
void handleSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    switch (c) {
      case 'n': setExpression(EXPR_NEUTRAL, true);   break;
      case 'h': setExpression(EXPR_HAPPY, true);     break;
      case 's': setExpression(EXPR_SAD, true);       break;
      case 'a': setExpression(EXPR_ANGRY, true);     break;
      case 'u': setExpression(EXPR_SURPRISED, true); break;
      case 'z': setExpression(EXPR_SLEEPY, true);    break;
      case 'f': setHeadlight(!headlight);            break;
      case 'p': btPressPlayPause();                  break;
      case 'i': Serial.println(WiFi.softAPIP());     break;
      default: break;
    }
  }
}

void handleButton() {
  static bool lastState = true;
  static uint32_t lastPress = 0;
  bool state = digitalRead(PIN_BUTTON);
  if (!state && lastState && millis() - lastPress > 250) {
    lastPress = millis();
    setExpression((Expr)(((int)curExpr + 1) % EXPR_COUNT), true);
  }
  lastState = state;
}

// ------------------------------ Setup/Loop -------------------------
void setup() {
  Serial.begin(115200);
  delay(300);
  randomSeed(esp_random());

  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_HEADLIGHT, OUTPUT);   digitalWrite(PIN_HEADLIGHT, LOW);
  pinMode(PIN_BT_PLAY, OUTPUT);     digitalWrite(PIN_BT_PLAY, LOW);
  pinMode(PIN_IN1, OUTPUT);         digitalWrite(PIN_IN1, LOW);
  pinMode(PIN_IN2, OUTPUT);         digitalWrite(PIN_IN2, LOW);
  pinMode(PIN_IN3, OUTPUT);         digitalWrite(PIN_IN3, LOW);
  pinMode(PIN_IN4, OUTPUT);         digitalWrite(PIN_IN4, LOW);

  // PWM: LEDs and motor enables share one timer (same freq/resolution), servo and buzzer get their own
  ledcAttach(PIN_ENA, PWM_FREQ, 8);
  ledcAttach(PIN_ENB, PWM_FREQ, 8);
  ledcAttach(PIN_LED_RED, PWM_FREQ, 8);
  ledcAttach(PIN_LED_YEL, PWM_FREQ, 8);
  ledcAttach(PIN_LED_GRN, PWM_FREQ, 8);
  ledcAttach(PIN_SERVO, 50, 14);
#if BUZZER_PASSIVE
  ledcAttach(PIN_BUZZER, 2000, 10);
#else
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
#endif
  ledcWrite(PIN_ENA, 0);
  ledcWrite(PIN_ENB, 0);
  servoWriteAngle(HEAD_CENTER);

  Wire.setPins(PIN_OLED_SDA, PIN_OLED_SCL);
  u8g2.begin();
  u8g2.setBusClock(400000);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_SSID, WIFI_PASS, 6, 0, 3);             // channel 6, visible, max 3 phones
  WiFi.setSleep(false);
  server.on("/", handleRoot);
  server.onNotFound(handleNotFound);
  server.begin();
  ws.begin();
  ws.onEvent(onWsEvent);
  ws.enableHeartbeat(10000, 3000, 2);                     // drop dead connections (phone out of range)

  Serial.print("Join WiFi '"); Serial.print(WIFI_SSID); Serial.print("' then open http://");
  Serial.println(WiFi.softAPIP());
  Serial.println("Serial: n h s a u z = expressions, f = headlight, p = play/pause, i = IP");

  setExpression(EXPR_NEUTRAL, false);                     // wake up
  playSound(SOUNDS[EXPR_HAPPY]);                          // power-on chirp
}

void loop() {
  server.handleClient();
  ws.loop();
  handleSerial();
  handleButton();

  uint32_t now = millis();

  // safety + actuators (every pass)
  static uint32_t lastMotor = 0;
  if (now - lastDriveMs > DRIVE_TIMEOUT_MS) stopDrive();  // failsafe: no command = stop
  if (now - lastMotor >= 10) {
    float dtm = (float)(now - lastMotor) / 1000.0f;
    lastMotor = now;
    if (dtm > 0.1f) dtm = 0.1f;
    updateMotors(dtm);
  }
  updateBt();
  updateBuzzer();

  if (stateDirty && ws.connectedClients() > 0) {
    broadcastState();
    stateDirty = false;
  }

  // face: push one OLED row per pass, or start a new frame when the last one is out
  static uint32_t lastAnim = 0;
  static float talk = 0.0f;
  if (sendPage < 8) {
    u8g2.updateDisplayArea(0, sendPage, 16, 1);
    sendPage++;
  } else if (now - lastAnim >= FRAME_MS) {
    float dta = (float)(now - lastAnim) / 1000.0f;
    lastAnim = now;
    if (dta > 0.2f) dta = 0.2f;
    bool voice = (seq != nullptr) || hornOn;
    float talkT = voice ? (0.5f + 0.5f * sinf((float)now * 0.03f)) : 0.0f;
    talk = lerpf(talk, talkT, 0.5f);
    updateLook();
    stepFace();
    updateHead(dta);
    updateLeds(talk);
    renderFace(talk * 10.0f);
    sendPage = 0;
  }
}
