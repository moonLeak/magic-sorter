/*
 * candy_sorter_v3.ino
 * ─────────────────────────────────────────────────────────────
 * 糖果分拣机 — 合并版
 *   · 参考代码的按钮 + OLED 状态机（MENU / RUNNING / PAUSED / STATS）
 *   · main_v2 的真实硬件（步进电机、舵机、AS7341 颜色传感器、GNB 分类器）
 *   · 菜单切换模式时蜂鸣器反馈：Skittles = 1 声，M&M = 2 声
 * ─────────────────────────────────────────────────────────────
 * 引脚说明
 *   OLED    SDA→18   SCL→19   (Wire,  I2C addr 0x3C)
 *   AS7341  SDA→14   SCL→13   (Wire1, I2C addr 0x39)
 *   步进    STEP→26  DIR→25   EN→27   LIMIT→33
 *   舵机    →32
 *   按钮    A→16  B→17  (INPUT_PULLUP, 另一端接 GND)
 *   蜂鸣器  →2  (另一端接 GND)
 * ─────────────────────────────────────────────────────────────
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_AS7341.h>
#include <ESP32Servo.h>
#include <math.h>
#include <WiFi.h>
#include <WebServer.h>

// ═══════════════════════════════════════════════════════════════
//  WIFI — Access Point 配置
// ═══════════════════════════════════════════════════════════════
#include "config.h"  // AP_SSID / AP_PASS live here — 热点名称与密码在 config.h 中修改
static_assert(sizeof(CFG_AP_PASS) - 1 >= 8 && sizeof(CFG_AP_PASS) - 1 <= 63,
              "CFG_AP_PASS must be 8-63 characters (WPA2)");
const char*      AP_SSID = CFG_AP_SSID;
const char*      AP_PASS = CFG_AP_PASS;
const IPAddress  AP_IP(1, 2, 3, 4);
const IPAddress  AP_GW(1, 2, 3, 4);
const IPAddress  AP_SN(255, 255, 255, 0);

WebServer server(80);

volatile bool wifiConnectEvent = false;  // 事件回调置位，loop() 消费
char wifiClientMAC[18] = "";             // 最近连入设备的 MAC

// WIFI_NOTIFY 退出后回到哪个状态
// （定义放在 MachineState 枚举之后，先用前向声明绕过）
// ─── 快照变量 ─────────────────────────────────────────────────
int   wifiSnapCount[8]  = {};    // colorCount 快照
float wifiSnapSpeed     = 0.0f; // avgSpeed 快照
int   wifiSnapType      = 0;    // candyType 快照（0=Skittles,1=M&M）
int   wifiSnapTotal     = 0;    // getTotalCandy() 快照
int   wifiDataVersion   = 0;    // 每次快照递增，浏览器据此决定是否刷新
bool  wifiSnapFinished  = false; // true=已完成(STATS)，false=暂停中

// ═══════════════════════════════════════════════════════════════
//  OLED
// ═══════════════════════════════════════════════════════════════
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDR 0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ═══════════════════════════════════════════════════════════════
//  BUTTONS
// ═══════════════════════════════════════════════════════════════
#define BUTTON_A 16
#define BUTTON_B 17
const unsigned long DEBOUNCE_DELAY = 200;
bool lastA = HIGH, lastB = HIGH;
unsigned long lastDebounceA = 0, lastDebounceB = 0;

// ═══════════════════════════════════════════════════════════════
//  STATE MACHINE
// ═══════════════════════════════════════════════════════════════
enum MachineState { MENU,
                    RUNNING,
                    PAUSED,
                    STATS,
                    WIFI_INFO,    // 菜单选 WiFi 后进入，显示 SSID/PASS/IP
                    WIFI_NOTIFY   // 设备连上后的 3 秒通知
                  };
MachineState state = MENU;

// WIFI_NOTIFY 结束后回到的状态
MachineState wifiReturnState = MENU;
unsigned long wifiNotifyStart = 0;

int candyType = 0;  // 0 = Skittles, 1 = M&M（仅排序时使用）
int menuSel   = 0;  // 菜单光标：0 = Skittles, 1 = M&M, 2 = WiFi

// ═══════════════════════════════════════════════════════════════
//  TIMING (for STATS screen elapsed time & pause tracking)
// ═══════════════════════════════════════════════════════════════
unsigned long startTime = 0;
unsigned long pauseStartTime = 0;
unsigned long totalPausedTime = 0;

// 进入 PAUSED 时置 true，防止"按 B 暂停"瞬间误触长按倒计时
// 在 PAUSED 内检测到 B 松开后清除
bool pausedWaitRelease = false;

// ═══════════════════════════════════════════════════════════════
//  STEPPER MOTOR
// ═══════════════════════════════════════════════════════════════
#define PIN_STEP 26
#define PIN_DIR 25
#define PIN_EN 27
#define PIN_LIMIT 33

#define SPEED_START 1500
#define SPEED_MAX 2000
#define ACCEL 4000
#define IGNORE_TIME_MS 100
#define INIT_SPEED_SPS 500

// Jam protection
#define JAM_TIMEOUT_MS 500
#define JAM_MAX_COUNT 2

bool motorEnabled = false;

// ═══════════════════════════════════════════════════════════════
//  BUZZER
// ═══════════════════════════════════════════════════════════════
#define PIN_BUZZER 2

// ═══════════════════════════════════════════════════════════════
//  SERVO MOTOR
// ═══════════════════════════════════════════════════════════════
#define SERVO_PIN 32
#define MS_PER_UNIT 80  // ms per outlet-gap (26°)
#define SERVO_BUFFER_MS 20
#define SETTLE_MS 20

// Physical slot angles — same hardware for both candy modes
// [0] Red  [1] Orange  [2] Yellow  [3] Green  [4] Brown  [5] Blue
int positions[6] = {
  18,   // [0] Red
  43,   // [1] Orange
  66,   // [2] Yellow
  91,   // [3] Green
  117,  // [4] Brown
  145,  // [5] Blue
};

Servo myServo;
int servoCurrentAngle = 0;

// ═══════════════════════════════════════════════════════════════
//  COLOR SENSOR (AS7341 + Gaussian Naive Bayes)
// ═══════════════════════════════════════════════════════════════
#define SDA_PIN 14
#define SCL_PIN 13

#define EMPTY_STOP_COUNT 10  // consecutive empties → auto-stop
#define N_CHAN 10
#define AVG_SAMPLES 1
#define VOTE_WINDOW 1

struct ColorLib {
  int n_class;
  const float* mu;
  const float* var;
  const char** names;
};

struct ColorResult {
  int colorIdx;
  const char* colorName;
  float confidence;
};

// ── Skittle (6 色: Brown / Empty / Green / Orange / Red / Yellow) ─
static const char* _SK_NAMES[] = {
  "Brown", "Empty", "Green", "Orange", "Red", "Yellow"
};
static const float _SK_MU[] = {
  // Brown
  0.01369922f,
  0.07797405f,
  0.09767298f,
  0.08109776f,
  0.31154045f,
  0.01925379f,
  0.10279017f,
  0.11023894f,
  0.10989396f,
  0.07583868f,
  // Empty
  0.01251100f,
  0.07390805f,
  0.11717963f,
  0.08608896f,
  0.34805866f,
  0.02099000f,
  0.10424367f,
  0.10255436f,
  0.09017992f,
  0.04428576f,
  // Green
  0.01101101f,
  0.04235799f,
  0.06514932f,
  0.13913635f,
  0.31454869f,
  0.01902870f,
  0.17054853f,
  0.10284115f,
  0.06832934f,
  0.06704891f,
  // Orange
  0.01062132f,
  0.04078842f,
  0.04948980f,
  0.04971203f,
  0.29962062f,
  0.01952506f,
  0.11373700f,
  0.18884229f,
  0.15496970f,
  0.07269375f,
  // Red
  0.01189059f,
  0.05679916f,
  0.07295001f,
  0.06078527f,
  0.30812088f,
  0.02015220f,
  0.08095695f,
  0.11622765f,
  0.16520256f,
  0.10691474f,
  // Yellow
  0.00993315f,
  0.03175180f,
  0.04671493f,
  0.10058151f,
  0.29436302f,
  0.01761822f,
  0.16289721f,
  0.15901649f,
  0.12072237f,
  0.05640130f,
};
static const float _SK_VAR[] = {
  // Brown
  4.68e-07f,
  4.27e-05f,
  5.88e-05f,
  2.37e-05f,
  7.76e-04f,
  4.51e-06f,
  3.73e-05f,
  1.65e-05f,
  1.59e-05f,
  1.84e-05f,
  // Empty
  2.03e-06f,
  1.47e-05f,
  1.40e-04f,
  3.20e-05f,
  2.35e-03f,
  5.42e-06f,
  8.03e-05f,
  6.44e-05f,
  8.37e-05f,
  1.57e-05f,
  // Green
  1.57e-07f,
  9.80e-06f,
  2.11e-05f,
  2.27e-05f,
  2.74e-04f,
  1.40e-06f,
  4.34e-05f,
  1.09e-05f,
  8.14e-06f,
  1.20e-05f,
  // Orange
  1.62e-07f,
  2.09e-05f,
  2.07e-05f,
  1.10e-05f,
  1.30e-04f,
  6.45e-07f,
  3.05e-05f,
  4.32e-05f,
  2.63e-05f,
  4.41e-06f,
  // Red
  5.45e-07f,
  4.06e-05f,
  5.67e-05f,
  2.60e-05f,
  6.52e-04f,
  2.24e-06f,
  3.10e-05f,
  3.37e-05f,
  1.78e-04f,
  7.65e-05f,
  // Yellow
  9.51e-08f,
  1.25e-05f,
  1.65e-05f,
  9.43e-06f,
  1.25e-04f,
  5.93e-07f,
  2.18e-05f,
  1.75e-05f,
  1.20e-05f,
  1.44e-06f,
};
static const ColorLib LIB_SKITTLE = { 6, _SK_MU, _SK_VAR, _SK_NAMES };

// ── M&M (7 色: Blue / Brown / Empty / Green / Orange / Red / Yellow) ─
static const char* _MNM_NAMES[] = {
  "Blue", "Brown", "Empty", "Green", "Orange", "Red", "Yellow"
};
static const float _MNM_MU[] = {
  // Blue
  0.01257291f,
  0.18332227f,
  0.15523823f,
  0.10171722f,
  0.36390743f,
  0.01402795f,
  0.06708195f,
  0.03765276f,
  0.03156167f,
  0.03291763f,
  // Brown
  0.01254679f,
  0.06434464f,
  0.06280241f,
  0.05994072f,
  0.38244382f,
  0.03122069f,
  0.08524246f,
  0.09111679f,
  0.07913019f,
  0.13121150f,
  // Empty
  0.01335272f,
  0.07261051f,
  0.10074427f,
  0.07411817f,
  0.41397971f,
  0.03507623f,
  0.09416456f,
  0.08310284f,
  0.07670147f,
  0.03614951f,
  // Green
  0.01012761f,
  0.04866713f,
  0.05952151f,
  0.16247517f,
  0.35357522f,
  0.02191278f,
  0.16064434f,
  0.07424612f,
  0.04518990f,
  0.06364021f,
  // Orange
  0.00939743f,
  0.03477984f,
  0.03507355f,
  0.03318642f,
  0.33169131f,
  0.02374922f,
  0.07893537f,
  0.19587042f,
  0.17334796f,
  0.08396847f,
  // Red
  0.01043710f,
  0.05225977f,
  0.04889731f,
  0.04449334f,
  0.35116423f,
  0.02476089f,
  0.06547837f,
  0.11673764f,
  0.17622758f,
  0.10954377f,
  // Yellow
  0.00851639f,
  0.02605024f,
  0.03084744f,
  0.09290253f,
  0.34090961f,
  0.02135516f,
  0.16050892f,
  0.15088080f,
  0.11252949f,
  0.05549943f,
};
static const float _MNM_VAR[] = {
  // Blue
  2.78e-07f,
  1.56e-04f,
  1.13e-04f,
  2.06e-05f,
  6.24e-04f,
  2.40e-06f,
  1.29e-05f,
  1.38e-05f,
  6.82e-06f,
  1.18e-06f,
  // Brown
  1.92e-07f,
  5.22e-05f,
  2.74e-05f,
  1.41e-05f,
  1.16e-04f,
  2.46e-06f,
  4.73e-06f,
  7.38e-06f,
  9.68e-06f,
  2.28e-04f,
  // Empty
  2.48e-07f,
  1.04e-05f,
  2.20e-05f,
  6.63e-06f,
  4.11e-04f,
  1.96e-06f,
  2.09e-05f,
  4.85e-06f,
  1.74e-05f,
  1.27e-06f,
  // Green
  3.47e-07f,
  1.21e-04f,
  3.47e-05f,
  1.51e-04f,
  4.43e-04f,
  3.55e-06f,
  1.05e-04f,
  9.40e-06f,
  5.12e-06f,
  2.26e-05f,
  // Orange
  1.33e-07f,
  6.61e-05f,
  2.46e-05f,
  2.40e-05f,
  7.03e-05f,
  1.18e-06f,
  9.54e-06f,
  9.48e-05f,
  1.11e-04f,
  2.75e-05f,
  // Red
  4.59e-07f,
  1.42e-04f,
  6.10e-05f,
  3.67e-05f,
  2.84e-04f,
  3.83e-06f,
  1.27e-05f,
  1.40e-04f,
  3.18e-04f,
  9.67e-05f,
  // Yellow
  1.03e-07f,
  2.52e-05f,
  2.43e-05f,
  2.42e-05f,
  3.74e-04f,
  2.69e-06f,
  7.36e-05f,
  4.78e-05f,
  2.87e-05f,
  6.53e-06f,
};
static const ColorLib LIB_MNM = { 7, _MNM_MU, _MNM_VAR, _MNM_NAMES };

// ── Servo index maps ──────────────────────────────────────────
// Skittle (字母序: Brown=0 Empty=1 Green=2 Orange=3 Red=4 Yellow=5)
//   Brown→positions[4], Empty→positions[0](dummy,不实际触发),
//   Green→positions[3], Orange→positions[1], Red→positions[0], Yellow→positions[2]
const int COLOR_TO_SERVO_SK[6] = { 4, 0, 3, 1, 0, 2 };

// M&M (字母序: Blue=0 Brown=1 Empty=2 Green=3 Orange=4 Red=5 Yellow=6)
//   Blue→positions[5], Brown→positions[4], Empty→positions[0](dummy,不实际触发),
//   Green→positions[3], Orange→positions[1], Red→positions[0], Yellow→positions[2]
const int COLOR_TO_SERVO_MNM[7] = { 5, 4, 0, 3, 1, 0, 2 };

const ColorLib* activeLib = nullptr;
const int* activeServoMap = nullptr;

// ═══════════════════════════════════════════════════════════════
//  WORKFLOW STATE
// ═══════════════════════════════════════════════════════════════
int colorCount[8] = {};  // 最多 7 色（M&M），第 8 槽备用
int emptyCount = 0;
bool workflowDone = false;
int cycleCount = 0;
int jamCount = 0;
bool jamRecoveryPending = false;
bool firstCycle = true;

// ═══════════════════════════════════════════════════════════════
//  COLOR SENSOR CLASS  (Wire1 = GPIO14/13)
// ═══════════════════════════════════════════════════════════════
class ColorSensor {
public:
  bool begin(const ColorLib& lib,
             as7341_gain_t gain = AS7341_GAIN_16X,
             uint8_t atime = 4,
             uint16_t astep = 999) {
    _lib = &lib;
    _resetVote();
    Wire1.begin(SDA_PIN, SCL_PIN);  // 独立 I2C 总线给传感器
    if (!_as7341.begin(0x39, &Wire1)) return false;
    _as7341.setATIME(atime);
    _as7341.setASTEP(astep);
    _as7341.setGain(gain);
    _as7341.enableLED(true);
    return true;
  }

  void setLib(const ColorLib& lib) {
    _lib = &lib;
    _resetVote();
  }

  bool read(ColorResult& result) {
    if (!_lib) return false;

    float acc[N_CHAN] = {};
    int ok = 0;
    for (int s = 0; s < AVG_SAMPLES; s++) {
      uint16_t buf[12];
      if (_as7341.readAllChannels(buf)) {
        for (int i = 0; i < N_CHAN; i++) acc[i] += buf[i];
        ok++;
      }
    }
    if (!ok) return false;

    float sum = 0;
    for (int i = 0; i < N_CHAN; i++) {
      acc[i] /= ok;
      if (acc[i] >= 65000.f) return false;  // 饱和
      sum += acc[i];
    }
    if (sum < 1.f) return false;

    float x[N_CHAN];
    for (int i = 0; i < N_CHAN; i++) x[i] = acc[i] / sum;

    // DEBUG: 打印归一化通道值到串口
    Serial.print("[DBG] ");
    for (int i = 0; i < N_CHAN; i++) {
      Serial.print(x[i], 5);
      if (i < N_CHAN - 1) Serial.print(" ");
    }
    Serial.println();

    int bestC = _gnb(x);
    float conf = _confidence(x, bestC);
    _votePush(bestC);
    int finalIdx = (_voteCnt >= VOTE_WINDOW) ? _voteMajority() : bestC;

    result = { finalIdx, _lib->names[finalIdx], conf };
    return true;
  }

private:
  Adafruit_AS7341 _as7341;
  const ColorLib* _lib = nullptr;
  int _voteBuf[VOTE_WINDOW];
  int _votePos = 0;
  int _voteCnt = 0;

  void _resetVote() {
    _votePos = 0;
    _voteCnt = 0;
  }

  void _votePush(int c) {
    _voteBuf[_votePos] = c;
    _votePos = (_votePos + 1) % VOTE_WINDOW;
    if (_voteCnt < VOTE_WINDOW) _voteCnt++;
  }

  int _voteMajority() {
    int cnt[16] = {};
    for (int i = 0; i < _voteCnt; i++) cnt[_voteBuf[i]]++;
    int best = 0;
    for (int i = 1; i < _lib->n_class; i++)
      if (cnt[i] > cnt[best]) best = i;
    return best;
  }

  int _gnb(const float x[N_CHAN]) {
    float best = -1e30f;
    int bestC = 0;
    for (int c = 0; c < _lib->n_class; c++) {
      float ll = _loglik(x, c);
      if (ll > best) {
        best = ll;
        bestC = c;
      }
    }
    return bestC;
  }

  float _confidence(const float x[N_CHAN], int bestC) {
    float best = _loglik(x, bestC);
    float second = -1e30f;
    for (int c = 0; c < _lib->n_class; c++) {
      if (c == bestC) continue;
      float ll = _loglik(x, c);
      if (ll > second) second = ll;
    }
    return constrain(1.f - expf(second - best), 0.f, 1.f);
  }

  float _loglik(const float x[N_CHAN], int c) {
    const float* mu = _lib->mu + c * N_CHAN;
    const float* var = _lib->var + c * N_CHAN;
    float ll = 0.f;
    for (int i = 0; i < N_CHAN; i++) {
      float d = x[i] - mu[i];
      ll -= 0.5f * (d * d / var[i] + logf(var[i]));
    }
    return ll;
  }
};

ColorSensor sensor;

// ═══════════════════════════════════════════════════════════════
//  BUZZER — 非阻塞音效播放器
//  原理：tone() 用硬件定时器发声（不阻塞），millis() 状态机推进音符
//  在 loop() 顶部每帧调用 updateSound() 即可
// ═══════════════════════════════════════════════════════════════

// ── 音符频率 ─────────────────────────────────────────────────
#define E4 330
#define G4 392
#define A4 440
#define B4 494
#define C5 523
#define D5 587
#define E5 659
#define G5 784
#define A5 880
#define B5 988
#define C6 1047
#define E6 1319

// ── Note 结构体 ───────────────────────────────────────────────
struct Note {
  int freq;
  int dur;
  int gap;
};
// freq=0 表示休止符（silence），dur=发声时长ms，gap=音符后静默ms

// ── 音效序列定义 ──────────────────────────────────────────────
static const Note SND_STARTUP[] = { { G4, 130, 40 }, { B4, 130, 40 }, { E5, 450, 0 } };
static const Note SND_START_WORK[] = { { C5, 80, 20 }, { E5, 80, 20 }, { G5, 80, 20 }, { C6, 220, 0 } };
static const Note SND_WORK_DONE[] = { { C5, 80, 20 }, { E5, 80, 20 }, { G5, 80, 20 }, { A5, 100, 20 }, { C6, 100, 20 }, { E6, 450, 0 } };
static const Note SND_SKITTLES[] = { { A5, 110, 20 }, { E5, 160, 0 } };
static const Note SND_MNM[] = { { G5, 150, 0 }, { 0, 0, 0 }, { D5, 95, 0 }, { 0, 0, 0 }, { G5, 210, 0 } };
static const Note SND_PAUSE[] = { { G5, 90, 20 }, { D5, 160, 0 } };   // 下行两音 — "停"
static const Note SND_RESUME[] = { { D5, 90, 20 }, { G5, 160, 0 } };  // 上行两音 — "继续"
static const Note SND_JAM[] = { { B5, 150, 20 }, { E4, 150, 20 },     // 双音交替，循环报警
                                { B5, 150, 20 },
                                { E4, 150, 20 },
                                { B5, 150, 20 },
                                { E4, 150, 20 },
                                { B5, 150, 20 },
                                { E4, 150, 20 } };
static const Note SND_TICK[]  = { { A5, 60, 0 } };                                    // 倒计时每滴一声
static const Note SND_CLICK[] = { { C6, 30, 0 } };                                    // 通用按键音
// WiFi 专属音效
static const Note SND_WIFI[]      = { { D5,55,18 },{ E5,90,0 } };             // "Re Mi" 两音节：短促科技感，短信提醒风格
static const Note SND_CONNECTED[] = { { G5,80,20 },{ B5,80,20 },{ E6,320,0 } }; // 连接成功：三音欢快上行

// ── 播放器状态 ────────────────────────────────────────────────
const Note* _sndPtr = nullptr;
int _sndLen = 0;
int _sndIdx = 0;
unsigned long _sndUntil = 0;
bool _sndGapPhase = false;
bool _sndLoop = false;

// 启动播放。loop=true 时循环（用于报警）
void startSound(const Note* notes, int len, bool loop = false) {
  _sndPtr = notes;
  _sndLen = len;
  _sndIdx = 0;
  _sndLoop = loop;
  _sndGapPhase = false;
  if (notes[0].freq > 0)
    tone(PIN_BUZZER, notes[0].freq, notes[0].dur);
  else
    noTone(PIN_BUZZER);
  _sndUntil = millis() + notes[0].dur;
}

// 每帧推进音符序列 — 在 loop() 顶部调用
void updateSound() {
  if (!_sndPtr) return;
  unsigned long now = millis();
  if (now < _sndUntil) return;

  if (!_sndGapPhase) {
    noTone(PIN_BUZZER);
    if (_sndPtr[_sndIdx].gap > 0) {
      _sndGapPhase = true;
      _sndUntil = now + _sndPtr[_sndIdx].gap;
      return;
    }
  }
  // 进入下一音符
  _sndGapPhase = false;
  _sndIdx++;
  if (_sndIdx >= _sndLen) {
    if (_sndLoop) _sndIdx = 0;
    else {
      _sndPtr = nullptr;
      noTone(PIN_BUZZER);
      return;
    }
  }
  if (_sndPtr[_sndIdx].freq > 0)
    tone(PIN_BUZZER, _sndPtr[_sndIdx].freq, _sndPtr[_sndIdx].dur);
  else
    noTone(PIN_BUZZER);
  _sndUntil = now + _sndPtr[_sndIdx].dur;
}

// ═══════════════════════════════════════════════════════════════
//  BUTTON HELPER
// ═══════════════════════════════════════════════════════════════
bool buttonPressed(bool currentState, bool previousState,
                   unsigned long& lastDebounceTime) {
  if (previousState == HIGH && currentState == LOW) {
    if (millis() - lastDebounceTime > DEBOUNCE_DELAY) {
      lastDebounceTime = millis();
      return true;
    }
  }
  return false;
}

// ═══════════════════════════════════════════════════════════════
//  STEPPER FUNCTIONS
// ═══════════════════════════════════════════════════════════════
void enableMotor() {
  if (!motorEnabled) {
    digitalWrite(PIN_EN, LOW);
    motorEnabled = true;
    delayMicroseconds(200);
  }
}

void disableMotor() {
  digitalWrite(PIN_EN, HIGH);
  motorEnabled = false;
}

// 低速反转归零（setup 调用）
void moveUntilTriggerReverse() {
  enableMotor();
  digitalWrite(PIN_DIR, HIGH);
  delayMicroseconds(2);

  const int delayUs = (1000000 / INIT_SPEED_SPS) - 2;
  unsigned long ignoreUntil = millis() + IGNORE_TIME_MS;
  int referenceState = digitalRead(PIN_LIMIT);
  bool armed = false;

  while (true) {
    updateSound();
    int cur = digitalRead(PIN_LIMIT);
    unsigned long now = millis();
    if (now < ignoreUntil) {
      referenceState = cur;
    } else if (!armed) {
      referenceState = cur;
      armed = true;
    } else {
      if (cur != referenceState) {
        Serial.println("[Stepper] home triggered");
        break;
      }
    }
    digitalWrite(PIN_STEP, HIGH);
    delayMicroseconds(2);
    digitalWrite(PIN_STEP, LOW);
    delayMicroseconds(delayUs);
  }
  digitalWrite(PIN_DIR, LOW);
  delayMicroseconds(200);
}

// 加速正转到限位，返回 true=成功，false=卡糖
bool moveUntilTrigger() {
  enableMotor();
  digitalWrite(PIN_DIR, LOW);
  delayMicroseconds(2);

  float currentSPS = SPEED_START;
  unsigned long startT = millis();
  unsigned long ignoreUntilL = startT + IGNORE_TIME_MS;
  unsigned long jamDeadline = startT + JAM_TIMEOUT_MS;
  int referenceState = digitalRead(PIN_LIMIT);
  bool armed = false;

  while (true) {
    updateSound();
    int cur = digitalRead(PIN_LIMIT);
    unsigned long now = millis();

    if (armed && now > jamDeadline) {
      Serial.println("[Stepper] JAM TIMEOUT");
      return false;
    }
    if (now < ignoreUntilL) {
      referenceState = cur;
    } else if (!armed) {
      referenceState = cur;
      armed = true;
      Serial.println("[Stepper] ARMED");
    } else {
      if (cur != referenceState) return true;
    }

    if (currentSPS < SPEED_MAX) {
      currentSPS += ACCEL / currentSPS;
      if (currentSPS > SPEED_MAX) currentSPS = SPEED_MAX;
    }
    digitalWrite(PIN_STEP, HIGH);
    delayMicroseconds(2);
    digitalWrite(PIN_STEP, LOW);
    int delayUs = (int)(1000000.0f / currentSPS) - 2;
    if (delayUs < 2) delayUs = 2;
    delayMicroseconds(delayUs);
  }
}

// 卡糖后加速反转到限位（JAM 恢复）
void moveUntilTriggerReverseAccel() {
  enableMotor();
  digitalWrite(PIN_DIR, HIGH);
  delayMicroseconds(2);

  float currentSPS = SPEED_START;
  unsigned long ignoreUntilL = millis() + IGNORE_TIME_MS;
  int referenceState = digitalRead(PIN_LIMIT);
  bool armed = false;

  while (true) {
    updateSound();
    int cur = digitalRead(PIN_LIMIT);
    unsigned long now = millis();
    if (now < ignoreUntilL) {
      referenceState = cur;
    } else if (!armed) {
      referenceState = cur;
      armed = true;
    } else {
      if (cur != referenceState) {
        Serial.println("[Stepper] JAM RECOVERY done");
        break;
      }
    }
    if (currentSPS < SPEED_MAX) {
      currentSPS += ACCEL / currentSPS;
      if (currentSPS > SPEED_MAX) currentSPS = SPEED_MAX;
    }
    digitalWrite(PIN_STEP, HIGH);
    delayMicroseconds(2);
    digitalWrite(PIN_STEP, LOW);
    int delayUs = (int)(1000000.0f / currentSPS) - 2;
    if (delayUs < 2) delayUs = 2;
    delayMicroseconds(delayUs);
  }
  digitalWrite(PIN_DIR, LOW);
  delayMicroseconds(200);
}

// 二级卡糖警报 — 持续报警，需手动重启
void triggerAlarm() {
  Serial.println("[JAM] LEVEL 2 — HALTING. Reboot to restart.");
  startSound(SND_JAM, sizeof(SND_JAM) / sizeof(Note), true);  // 循环报警
  while (true) {
    updateSound();  // 非阻塞推进音符
    delay(1);
  }
}

// ═══════════════════════════════════════════════════════════════
//  SERVO FUNCTIONS
// ═══════════════════════════════════════════════════════════════
int servoWaitMs(int fromAngle, int toAngle) {
  int unitAngle = positions[1] - positions[0];
  int distance = abs(toAngle - fromAngle);
  return (int)((float)distance / unitAngle * MS_PER_UNIT) + SERVO_BUFFER_MS;
}

void servoMoveTo(int targetAngle) {
  int waitMs = servoWaitMs(servoCurrentAngle, targetAngle);
  myServo.write(targetAngle);
  Serial.print("[Servo] ");
  Serial.print(servoCurrentAngle);
  Serial.print(" -> ");
  Serial.print(targetAngle);
  Serial.print("deg  wait=");
  Serial.print(waitMs);
  Serial.println("ms");
  // 直接 delay，避免 updateSound() 调用 tone() 与 servo LEDC 通道冲突导致抖动
  delay(waitMs);
  servoCurrentAngle = targetAngle;
}

// ═══════════════════════════════════════════════════════════════
//  DISPLAY HELPER — 计算非 Empty 糖果总数
// ═══════════════════════════════════════════════════════════════
int getTotalCandy() {
  if (!activeLib) return 0;
  int total = 0;
  for (int i = 0; i < activeLib->n_class; i++) {
    if (strcmp(activeLib->names[i], "Empty") != 0)
      total += colorCount[i];
  }
  return total;
}

// ─────────────────────────────────────────────────────────────
// WiFi 数据快照（Pause / STATS 进入时调用，不影响实时循环）
// ─────────────────────────────────────────────────────────────
// finished=true：完整跑完/手动终止显示 Result；false：仅暂停
void takeWifiSnapshot(bool finished) {
  memcpy(wifiSnapCount, colorCount, sizeof(colorCount));
  wifiSnapType     = candyType;
  wifiSnapTotal    = getTotalCandy();
  wifiSnapFinished = finished;
  unsigned long elapsed = millis() - startTime - totalPausedTime;
  wifiSnapSpeed = (cycleCount > 0) ? (elapsed / 1000.0f / cycleCount) : 0.0f;
  wifiDataVersion++;
  Serial.print("[WiFi] snapshot v");
  Serial.print(wifiDataVersion);
  Serial.println(finished ? " [FINISHED]" : " [PAUSED]");
}

// ═══════════════════════════════════════════════════════════════
//  WIFI — 事件回调
// ═══════════════════════════════════════════════════════════════
void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) {
    snprintf(wifiClientMAC, sizeof(wifiClientMAC),
      "%02X:%02X:%02X:%02X:%02X:%02X",
      info.wifi_ap_staconnected.mac[0],
      info.wifi_ap_staconnected.mac[1],
      info.wifi_ap_staconnected.mac[2],
      info.wifi_ap_staconnected.mac[3],
      info.wifi_ap_staconnected.mac[4],
      info.wifi_ap_staconnected.mac[5]);
    wifiConnectEvent = true;  // 由 loop() 主线程消费，避免中断里操作 OLED
  }
}

// ─────────────────────────────────────────────────────────────
// WiFi OLED 界面：信息页
// ─────────────────────────────────────────────────────────────
void showWifiInfo() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(46, 3);
  display.print("WIFI");
  display.drawLine(0, 13, 128, 13, SSD1306_WHITE);

  display.setCursor(5, 19);
  display.print("SSID: ");
  display.print(AP_SSID);

  display.setCursor(5, 33);
  display.print("PASS: ");
  display.print(AP_PASS);

  display.setCursor(5, 47);
  display.print("IP:   ");
  display.print(AP_IP.toString());

  display.display();
}

// ─────────────────────────────────────────────────────────────
// WiFi OLED 界面：连接通知页（含倒计时）
// ─────────────────────────────────────────────────────────────
void showWifiNotify(int secsLeft) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(25, 3);
  display.print("Connected!");
  display.drawLine(0, 13, 128, 13, SSD1306_WHITE);

  // MAC 地址（居中显示：6对hex共17字符×6px=102px，偏移=(128-102)/2=13）
  display.setCursor(13, 22);
  display.print(wifiClientMAC);

  display.drawLine(0, 54, 128, 54, SSD1306_WHITE);
  display.setCursor(20, 56);
  display.print("Back in ");
  display.print(secsLeft);
  display.print("...");

  display.display();
}

// ─────────────────────────────────────────────────────────────
// /version 接口：返回当前数据版本号（浏览器据此决定是否刷新）
// ─────────────────────────────────────────────────────────────
void handleVersion() {
  server.send(200, "application/json",
    "{\"v\":" + String(wifiDataVersion) + "}");
}

// ─────────────────────────────────────────────────────────────
// 网页 Dashboard
// ─────────────────────────────────────────────────────────────
void handleRoot() {
  // ── 颜色行 HTML（新格式：div / span）─────────────────────────
  // Skittles(0) 字母序: Brown=0 Green=2 Orange=3 Red=4 Yellow=5
  // M&M    (1) 字母序: Blue=0 Brown=1 Green=3 Orange=4 Red=5 Yellow=6
  String rows = "";
  String speech = "";
  String title  = (wifiSnapType == 0) ? "Skittle" : "M &amp; M";

  auto ci = [](const char* name, const char* cls, int n) -> String {
    return String("<div class=\"color-item\"><span class=\"c-name\">") + name +
           "</span><span class=\"c-dot " + cls + "\"></span><span class=\"c-num\">" +
           String(n) + "</span></div>";
  };

  if (wifiSnapType == 0) {
    rows  = ci("Red",    "dot-red",    wifiSnapCount[4]);
    rows += ci("Orange", "dot-orange", wifiSnapCount[3]);
    rows += ci("Yellow", "dot-yellow", wifiSnapCount[5]);
    rows += ci("Green",  "dot-green",  wifiSnapCount[2]);
    rows += ci("Brown",  "dot-brown",  wifiSnapCount[0]);
    speech = "Red "    + String(wifiSnapCount[4]) + ". Orange " + String(wifiSnapCount[3]) +
             ". Yellow " + String(wifiSnapCount[5]) + ". Green " + String(wifiSnapCount[2]) +
             ". Brown "  + String(wifiSnapCount[0]) + ". ";
  } else {
    rows  = ci("Red",    "dot-red",    wifiSnapCount[5]);
    rows += ci("Orange", "dot-orange", wifiSnapCount[4]);
    rows += ci("Yellow", "dot-yellow", wifiSnapCount[6]);
    rows += ci("Green",  "dot-green",  wifiSnapCount[3]);
    rows += ci("Brown",  "dot-brown",  wifiSnapCount[1]);
    rows += ci("Blue",   "dot-blue",   wifiSnapCount[0]);
    speech = "Red "    + String(wifiSnapCount[5]) + ". Orange " + String(wifiSnapCount[4]) +
             ". Yellow " + String(wifiSnapCount[6]) + ". Green " + String(wifiSnapCount[3]) +
             ". Brown "  + String(wifiSnapCount[1]) + ". Blue "  + String(wifiSnapCount[0]) + ". ";
  }

  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Skittle Sorter</title>
<style>
body{margin:0;background-color:#f8f8f8;font-family:"Courier New",Courier,monospace;color:#000;display:flex;justify-content:center;align-items:center;min-height:100vh;}
.dashboard-container{display:grid;grid-template-areas:"title" "total" "colors" "speed" "button" "footer";justify-items:center;width:90%;max-width:800px;padding:17px;row-gap:17px;}
.title      {grid-area:title;margin:0 0 8px 0;font-size:40px;font-weight:bold;letter-spacing:2px;}
.stat-total {grid-area:total;}
.color-list {grid-area:colors;}
.stat-speed {grid-area:speed;}
.btn-area   {grid-area:button;width:100%;display:flex;justify-content:center;margin-top:8px;}
.footer-text{grid-area:footer;color:#d0d0d0;font-size:16px;margin-top:8px;}
.stat-text  {font-size:32px;letter-spacing:1px;}
.stat-text strong{font-weight:bold;}
.color-list {display:grid;grid-template-columns:1fr;row-gap:14px;width:100%;max-width:300px;margin:8px 0;}
.color-item {display:grid;grid-template-columns:1fr 60px 1fr;align-items:center;font-size:28px;}
.c-name{text-align:right;padding-right:10px;}
.c-dot {width:32px;height:32px;border-radius:50%;margin:0 auto;}
.c-num {text-align:left;padding-left:10px;}
.dot-red   {background-color:#e32227;}
.dot-orange{background-color:#f26b23;}
.dot-yellow{background-color:#f7ca38;}
.dot-green {background-color:#05b55a;}
.dot-brown {background-color:#853724;}
.dot-blue  {background-color:#126cd2;}
.sound-button{background-color:#dcdcdc;border:none;border-radius:40px;width:100%;max-width:320px;height:70px;cursor:pointer;display:flex;justify-content:center;align-items:center;transition:background-color 0.3s ease;}
.sound-button.btn-finished{background-color:#05b55a;}
.sound-icon{width:45px;height:45px;fill:none;stroke:#000;stroke-width:2.5;stroke-linecap:round;stroke-linejoin:round;}
@media(min-width:600px){
  .dashboard-container{grid-template-columns:1fr 1fr;grid-template-areas:"title title" "total speed" "colors colors" "button button" "footer footer";column-gap:20px;max-width:650px;row-gap:14px;padding:13px 17px;}
  .title{font-size:34px;margin:0;}
  .stat-total{justify-self:end;padding-right:20px;}
  .stat-speed{justify-self:start;padding-left:20px;}
  .color-list{grid-template-rows:repeat(3,auto);grid-auto-flow:column;column-gap:60px;max-width:none;margin:10px 0;row-gap:12px;}
  .sound-button{max-width:500px;height:60px;}
  .footer-text{margin-top:0;}
}
</style>
</head>
<body>
<div class="dashboard-container">
  <h1 class="title">TITLE_VAL</h1>
  <div class="stat-text stat-total">Total <strong>TOTAL_VAL</strong></div>
  <div class="stat-text stat-speed">Speed <strong>SPEED_VAL</strong></div>
  <div class="color-list">ROWS_VAL</div>
  <div class="btn-area">
    <button class="sound-button" id="statusBtn">
      <svg class="sound-icon" viewBox="0 0 24 24">
        <polygon points="11 5 6 9 2 9 2 15 6 15 11 19 11 5"></polygon>
        <path d="M15.54 8.46a5 5 0 0 1 0 7.07"></path>
        <path d="M19.07 4.93a10 10 0 0 1 0 14.14"></path>
      </svg>
    </button>
  </div>
  <div class="footer-text">EK210 Group3 MagicSorter</div>
</div>
<script>
var isFinished = IS_FINISHED_VAL;
var statusBtn  = document.getElementById('statusBtn');
function updateUIStatus(){
  if(isFinished) statusBtn.classList.add('btn-finished');
  else           statusBtn.classList.remove('btn-finished');
}
updateUIStatus();
statusBtn.addEventListener('click', function(){ speak(); });
function speak(){
  var t = "TITLE_SPEECH_VAL. Total TOTAL_VAL. SPEECH_VAL Average speed SPEED_VAL seconds per unit.";
  var u = new SpeechSynthesisUtterance(t);
  u.lang="en-US"; u.rate=0.95; u.pitch=1.0; u.volume=1.0;
  speechSynthesis.cancel(); speechSynthesis.speak(u);
}
// 版本轮询：每 2 秒查一次，版本变则刷新
var _pv = VERSION_VAL;
setInterval(function(){
  var x = new XMLHttpRequest();
  x.timeout = 1500;
  x.onload = function(){
    try{ var d=JSON.parse(x.responseText); if(d.v!==_pv) location.reload(); }catch(e){}
  };
  x.open("GET","/version"); x.send();
}, 2000);
</script>
</body>
</html>
)rawliteral";

  String titleSpeech = (wifiSnapType == 0) ? "Skittle" : "M and M";
  html.replace("TITLE_VAL",        title);
  html.replace("TITLE_SPEECH_VAL", titleSpeech);
  html.replace("TOTAL_VAL",        String(wifiSnapTotal));
  html.replace("ROWS_VAL",         rows);
  html.replace("SPEED_VAL",        String(wifiSnapSpeed, 2));
  html.replace("SPEECH_VAL",       speech);
  html.replace("IS_FINISHED_VAL",  wifiSnapFinished ? "true" : "false");
  html.replace("VERSION_VAL",      String(wifiDataVersion));

  server.send(200, "text/html", html);
}

// ═══════════════════════════════════════════════════════════════
//  DISPLAY SCREENS
// ═══════════════════════════════════════════════════════════════

void showMenu() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);
  display.drawLine(64, 0, 64, 64, SSD1306_WHITE);

  display.setTextSize(1);

  // 左半：实心右箭头固定在 y=26（选中项始终在此行）
  display.fillTriangle(5, 26, 5, 32, 11, 29, SSD1306_WHITE);

  // 三个选项标签（与 menuSel 对应：0=Skittle, 1=M&M, 2=WiFi）
  const char* labels[3] = { "Skittle", "M&M", "WiFi" };

  // 选中项上方：若存在则显示在 y=12
  if (menuSel > 0) {
    display.setCursor(18, 12);
    display.print(labels[menuSel - 1]);
  }
  // 选中项：固定在 y=26（箭头行）
  display.setCursor(18, 26);
  display.print(labels[menuSel]);
  // 选中项下方：若存在则显示在 y=40
  if (menuSel < 2) {
    display.setCursor(18, 40);
    display.print(labels[menuSel + 1]);
  }

  // 右半：B 键功能标签（WiFi 时显示 Config，其余显示 Start）+ 实心右箭头
  if (menuSel == 2) {
    display.setCursor(70, 26);
    display.print("Config");
  } else {
    display.setCursor(76, 26);
    display.print("Start");
  }
  display.fillTriangle(112, 26, 112, 32, 118, 29, SSD1306_WHITE);

  display.display();
}

void showRunning() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(4, 3);
  display.print("RUN ");
  display.print(candyType == 0 ? "SKITTLES" : "M&M");
  display.drawLine(0, 13, 128, 13, SSD1306_WHITE);

  if (candyType == 0) {
    // Skittle: Red(4) Orange(3) Yellow(5) Green(2) Brown(0)
    display.setCursor(5, 18);
    display.print("R:");
    display.print(colorCount[4]);
    display.setCursor(48, 18);
    display.print("O:");
    display.print(colorCount[3]);
    display.setCursor(90, 18);
    display.print("Y:");
    display.print(colorCount[5]);
    display.setCursor(5, 31);
    display.print("G:");
    display.print(colorCount[2]);
    display.setCursor(48, 31);
    display.print("Br:");
    display.print(colorCount[0]);
  } else {
    // M&M: Red(5) Orange(4) Yellow(6) Green(3) Blue(0) Brown(1)
    display.setCursor(5, 18);
    display.print("R:");
    display.print(colorCount[5]);
    display.setCursor(48, 18);
    display.print("O:");
    display.print(colorCount[4]);
    display.setCursor(90, 18);
    display.print("Y:");
    display.print(colorCount[6]);
    display.setCursor(5, 31);
    display.print("G:");
    display.print(colorCount[3]);
    display.setCursor(48, 31);
    display.print("B:");
    display.print(colorCount[0]);
    display.setCursor(90, 31);
    display.print("Br:");
    display.print(colorCount[1]);
  }

  display.drawLine(0, 45, 128, 45, SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(6, 48);
  display.print("Total:");
  display.print(getTotalCandy());
  display.display();
}

void showPaused() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);
  display.drawLine(64, 0, 64, 64, SSD1306_WHITE);

  display.setTextSize(1);

  // 左半 (按钮 A)：实心左箭头 + CONT.
  display.fillTriangle(14, 27, 14, 33, 8, 30, SSD1306_WHITE);
  display.setCursor(19, 27);
  display.print("CONT.");

  // 右半 (按钮 B)：STOP + 实心右箭头
  display.setCursor(72, 27);
  display.print("STOP");
  display.fillTriangle(104, 27, 104, 33, 110, 30, SSD1306_WHITE);

  display.display();
}

void showStats() {
  unsigned long elapsed = millis() - startTime - totalPausedTime;
  float elapsedSec = elapsed / 1000.0f;
  float avgSpeed = (cycleCount > 0) ? (elapsedSec / cycleCount) : 0.0f;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);

  display.setTextSize(1);
  // "RESULT" = 6字符 × 6px = 36px，居中 x = (128-36)/2 = 46
  display.setCursor(46, 3);
  display.println("RESULT");
  display.drawLine(0, 13, 128, 13, SSD1306_WHITE);

  display.setCursor(5, 18);
  display.print("Total:");
  display.print(getTotalCandy());

  if (candyType == 0) {
    // Skittle: Red(4) Orange(3) Yellow(5) Green(2) Brown(0)
    display.setCursor(5, 30);
    display.print("R:");
    display.print(colorCount[4]);
    display.setCursor(45, 30);
    display.print("O:");
    display.print(colorCount[3]);
    display.setCursor(85, 30);
    display.print("Y:");
    display.print(colorCount[5]);
    display.setCursor(5, 43);
    display.print("G:");
    display.print(colorCount[2]);
    display.setCursor(45, 43);
    display.print("Br:");
    display.print(colorCount[0]);
  } else {
    // M&M: Red(5) Orange(4) Yellow(6) Green(3) Blue(0) Brown(1)
    display.setCursor(5, 30);
    display.print("R:");
    display.print(colorCount[5]);
    display.setCursor(45, 30);
    display.print("O:");
    display.print(colorCount[4]);
    display.setCursor(85, 30);
    display.print("Y:");
    display.print(colorCount[6]);
    display.setCursor(5, 43);
    display.print("G:");
    display.print(colorCount[3]);
    display.setCursor(45, 43);
    display.print("B:");
    display.print(colorCount[0]);
    display.setCursor(85, 43);
    display.print("Br:");
    display.print(colorCount[1]);
  }

  display.drawLine(0, 54, 128, 54, SSD1306_WHITE);
  display.setCursor(5, 56);
  display.print("Speed:");
  display.print(avgSpeed, 2);
  display.print(" s/unit");
  display.display();
}

// 长按 STOP 倒计时画面
void showStopCountdown(int secsLeft) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);
  display.drawLine(64, 0, 64, 64, SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(9, 27);
  display.print("< CONT.");

  // 右半：STOP + 大倒计时数字
  display.setCursor(72, 10);
  display.print("STOP");
  display.setTextSize(3);
  display.setCursor(82, 25);
  display.print(secsLeft);
  display.display();
}

// 过渡画面：归零中
void showHoming() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(25, 20);
  display.println("HOMING...");
  display.setCursor(12, 38);
  display.println("Please wait");
  display.display();
}

// ═══════════════════════════════════════════════════════════════
//  STATS RESET（开始新一轮时调用）
// ═══════════════════════════════════════════════════════════════
void resetStats() {
  memset(colorCount, 0, sizeof(colorCount));
  emptyCount = 0;
  workflowDone = false;
  cycleCount = 0;
  jamCount = 0;
  jamRecoveryPending = false;
  firstCycle = true;
  totalPausedTime = 0;
}

// ═══════════════════════════════════════════════════════════════
//  WORKFLOW — 每循环执行一颗糖的完整周期
// ═══════════════════════════════════════════════════════════════
ColorResult performColorSensing() {
  ColorResult result = { -1, "READ_ERROR", 0.f };
  int attempts = 0;
  while (!sensor.read(result)) {
    Serial.print("[ERROR] sensor read failed, retry ");
    Serial.println(++attempts);
    delay(50);
    if (attempts > 20) break;  // 防止死循环
  }
  Serial.print("[Color] ");
  Serial.print(result.colorName);
  Serial.print("  conf=");
  Serial.println(result.confidence, 3);
  return result;
}

bool checkTermination(const ColorResult& result) {
  if (result.colorIdx < 0) return false;
  if (strcmp(result.colorName, "Empty") == 0) {
    emptyCount++;
    Serial.print("[Term] empty ");
    Serial.print(emptyCount);
    Serial.print("/");
    Serial.println(EMPTY_STOP_COUNT);
    if (emptyCount >= EMPTY_STOP_COUNT) return true;
  } else {
    if (emptyCount > 0) {
      Serial.println("[Term] non-empty — reset empty count");
      emptyCount = 0;
    }
  }
  return false;
}

void printStatisticsSerial() {
  Serial.println("\n══════════════════════════════");
  Serial.println("          Statistics          ");
  Serial.println("══════════════════════════════");
  for (int i = 0; i < activeLib->n_class; i++) {
    if (strcmp(activeLib->names[i], "Empty") == 0) continue;
    Serial.print("  ");
    Serial.print(activeLib->names[i]);
    Serial.print(": ");
    Serial.println(colorCount[i]);
  }
  Serial.print("  Total candy : ");
  Serial.println(getTotalCandy());
  Serial.println("══════════════════════════════\n");
}

// 在 RUNNING 状态下每次 loop() 调用一次
void runWorkflowCycle() {
  if (workflowDone) return;

  // 第一颗糖：先推进到感应位
  if (firstCycle) {
    Serial.println("[Workflow] first cycle: advance to first candy");
    moveUntilTrigger();
    delay(SETTLE_MS);
    firstCycle = false;
  }

  // ── Step 1: 颜色感应 ──────────────────────────────────────
  ColorResult result = performColorSensing();

  // ── Step 2: 舵机转到对应出口 ──────────────────────────────
  bool isEmptyOrError = (result.colorIdx < 0) || (strcmp(result.colorName, "Empty") == 0);
  if (!isEmptyOrError) {
    int targetAngle = positions[activeServoMap[result.colorIdx]];
    Serial.print("[Workflow] servo -> ");
    Serial.print(result.colorName);
    Serial.print(" (");
    Serial.print(targetAngle);
    Serial.println("deg)");
    servoMoveTo(targetAngle);
  } else {
    Serial.println("[Workflow] servo stay (Empty/Error)");
  }

  // ── Step 3: 步进推进下一颗 ───────────────────────────────
  bool stepOk = moveUntilTrigger();
  if (!stepOk) {
    jamCount++;
    Serial.print("[JAM] Level 1  #");
    Serial.print(jamCount);
    Serial.print("/");
    Serial.println(JAM_MAX_COUNT);
    if (jamCount >= JAM_MAX_COUNT) {
      workflowDone = true;
      triggerAlarm();  // 不会返回
      return;
    }
    jamRecoveryPending = true;
    moveUntilTriggerReverseAccel();
    delay(SETTLE_MS);
    return;
  }

  if (jamRecoveryPending) {
    jamRecoveryPending = false;
    Serial.println("[JAM] recovered");
  } else {
    jamCount = 0;
  }

  // ── Step 4: 等待稳定 + 计数 ──────────────────────────────
  delay(SETTLE_MS);
  cycleCount++;
  // 只对非 Empty 颜色计数，避免 colorCount 里出现 Empty 的累积值
  if (result.colorIdx >= 0 && strcmp(result.colorName, "Empty") != 0)
    colorCount[result.colorIdx]++;

  // ── Step 5: 更新 OLED ────────────────────────────────────
  showRunning();

  // ── Step 6: 终止判断 ─────────────────────────────────────
  if (checkTermination(result)) {
    workflowDone = true;
    disableMotor();
    printStatisticsSerial();
    startSound(SND_WORK_DONE, sizeof(SND_WORK_DONE) / sizeof(Note));

    // ── WiFi 数据快照（Result 时冻结，网页读快照不读实时变量）──
    takeWifiSnapshot(true);   // 自然终止，finished=true

    state = STATS;
    showStats();
  }
}

// ═══════════════════════════════════════════════════════════════
//  SETUP
// ═══════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(500);

  // ── 步进引脚 ──────────────────────────────────────────────
  pinMode(PIN_STEP, OUTPUT);
  digitalWrite(PIN_STEP, LOW);
  pinMode(PIN_DIR, OUTPUT);
  digitalWrite(PIN_DIR, LOW);
  pinMode(PIN_EN, OUTPUT);
  digitalWrite(PIN_EN, HIGH);  // 初始关闭
  pinMode(PIN_LIMIT, INPUT_PULLUP);
  Serial.println("[Init] stepper pins ready");

  // ── 蜂鸣器 ───────────────────────────────────────────────
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  // ── 按钮 ─────────────────────────────────────────────────
  pinMode(BUTTON_A, INPUT_PULLUP);
  pinMode(BUTTON_B, INPUT_PULLUP);

  // ── 舵机 ─────────────────────────────────────────────────
  myServo.attach(SERVO_PIN, 500, 2500);
  servoCurrentAngle = positions[0];
  myServo.write(servoCurrentAngle);
  delay(400);
  Serial.print("[Init] servo init = ");
  Serial.print(servoCurrentAngle);
  Serial.println("deg");

  // ── OLED (Wire, GPIO18/19) ────────────────────────────────
  Wire.begin(18, 19);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("[ERROR] OLED not found");
    while (true)
      ;
  }
  display.clearDisplay();
  display.display();
  Serial.println("[Init] OLED ready");

  // ── 颜色传感器 (Wire1, GPIO14/13) ─────────────────────────
  // 先用 Skittle 库初始化硬件；选完模式后 setLib() 切换
  if (!sensor.begin(LIB_SKITTLE)) {
    Serial.println("[ERROR] AS7341 not found — check wiring");
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(8, 20);
    display.println("AS7341 NOT FOUND");
    display.setCursor(8, 36);
    display.println("Check wiring!");
    display.display();
    while (true) delay(100);
  }
  activeLib = &LIB_SKITTLE;
  activeServoMap = COLOR_TO_SERVO_SK;
  Serial.println("[Init] color sensor ready");

  // ── 确保上电初始值干净（全局变量虽然默认零初始化，显式清一次更安全）──
  resetStats();

  // ── WiFi Access Point ─────────────────────────────────────
  WiFi.onEvent(onWiFiEvent);
  WiFi.softAPConfig(AP_IP, AP_GW, AP_SN);
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print("[WiFi] AP IP: ");
  Serial.println(WiFi.softAPIP());
  server.on("/", handleRoot);
  server.on("/version", handleVersion);
  server.begin();
  Serial.println("[WiFi] server started");

  // ── 开机音效 + 显示菜单 ───────────────────────────────────
  startSound(SND_STARTUP, sizeof(SND_STARTUP) / sizeof(Note));
  showMenu();
  Serial.println("[Init] system ready\n");
}

// ═══════════════════════════════════════════════════════════════
//  LOOP
// ═══════════════════════════════════════════════════════════════
void loop() {
  updateSound();  // 每帧推进非阻塞音效

  bool currentA = digitalRead(BUTTON_A);
  bool currentB = digitalRead(BUTTON_B);

  // ── 单键检测 ──────────────────────────────────────────────
  bool pressedA = buttonPressed(currentA, lastA, lastDebounceA);
  bool pressedB = buttonPressed(currentB, lastB, lastDebounceB);
  lastA = currentA;
  lastB = currentB;

  // ── WiFi 连接事件消费（仅在非关键状态处理）─────────────────
  if (wifiConnectEvent) {
    wifiConnectEvent = false;
    if (state == MENU || state == STATS || state == WIFI_INFO) {
      wifiReturnState  = (state == WIFI_INFO) ? MENU : state;
      wifiNotifyStart  = millis();
      state = WIFI_NOTIFY;
      startSound(SND_CONNECTED, sizeof(SND_CONNECTED) / sizeof(Note));
      showWifiNotify(3);
    }
    // RUNNING / PAUSED 时忽略，不中断分拣
  }

  // ── server.handleClient()：非关键状态调用（RUNNING 绝不调用）──
  if (state == MENU || state == PAUSED || state == STATS ||
      state == WIFI_INFO || state == WIFI_NOTIFY) {
    server.handleClient();
  }

  // ────────────────────────────────────── MENU ──────────────
  if (state == MENU) {
    if (pressedA) {
      // A 键：向下滚动菜单（循环）
      menuSel = (menuSel + 1) % 3;
      if (menuSel == 0)      startSound(SND_SKITTLES, sizeof(SND_SKITTLES) / sizeof(Note));
      else if (menuSel == 1) startSound(SND_MNM,      sizeof(SND_MNM)      / sizeof(Note));
      else                   startSound(SND_WIFI,     sizeof(SND_WIFI)     / sizeof(Note));
      showMenu();
    } else if (pressedB) {
      if (menuSel == 2) {
        // B 键确认 WiFi 选项 → 进入 WiFi 信息界面
        startSound(SND_WIFI, sizeof(SND_WIFI) / sizeof(Note));
        state = WIFI_INFO;
        showWifiInfo();
      } else {
        // B 键确认 Skittles / M&M → 开始分拣
        candyType = menuSel;  // 0 or 1
        if (candyType == 0) {
          activeLib = &LIB_SKITTLE;
          activeServoMap = COLOR_TO_SERVO_SK;
          sensor.setLib(LIB_SKITTLE);
          Serial.println("[Mode] Skittles");
        } else {
          activeLib = &LIB_MNM;
          activeServoMap = COLOR_TO_SERVO_MNM;
          sensor.setLib(LIB_MNM);
          Serial.println("[Mode] M&M");
        }
        startSound(SND_START_WORK, sizeof(SND_START_WORK) / sizeof(Note));
        showHoming();
        moveUntilTriggerReverse();
        disableMotor();   // Homing 完成后立即 disable，等第一颗糖推进时再 enable
        delay(200);

        resetStats();
        startTime = millis();
        state = RUNNING;
        showRunning();
      }
    }
  }
  // ─────────────────────────────────── RUNNING ──────────────
  else if (state == RUNNING) {
    if (pressedA || pressedB) {
      disableMotor();             // 暂停期间电机 disable，省电防热
      takeWifiSnapshot(false);    // 暂停时快照当前数据，网页随后可刷新
      startSound(SND_PAUSE, sizeof(SND_PAUSE) / sizeof(Note));
      pauseStartTime = millis();
      pausedWaitRelease = true;  // 必须先松开按键才允许长按计时
      state = PAUSED;
      showPaused();
    } else {
      runWorkflowCycle();
    }
  }
  // ──────────────────────────────────── PAUSED ──────────────
  else if (state == PAUSED) {
    static unsigned long bHoldStart = 0;
    static bool bHolding = false;
    static int lastShownSec = -1;

    bool holdingB = (digitalRead(BUTTON_B) == LOW);

    // ── 防抖：从 RUNNING 按键进入 PAUSED 时，B 可能仍处于按压状态
    //    必须先检测到 B 松开，才允许进入长按倒计时逻辑 ──────────
    if (pausedWaitRelease) {
      if (!holdingB) pausedWaitRelease = false;
      // B 还没松手：不做任何操作，仅等待
    } else if (pressedA) {
      // 继续：重置长按状态，播放继续音效
      bHolding = false;
      lastShownSec = -1;
      startSound(SND_RESUME, sizeof(SND_RESUME) / sizeof(Note));
      totalPausedTime += millis() - pauseStartTime;
      state = RUNNING;
      showRunning();
    } else if (holdingB) {
      if (!bHolding) {
        // 开始长按：显示 3 并播放第一声 tick
        bHoldStart = millis();
        bHolding = true;
        lastShownSec = 3;
        startSound(SND_TICK, sizeof(SND_TICK) / sizeof(Note));
        showStopCountdown(3);
      } else {
        unsigned long held = millis() - bHoldStart;
        int secsLeft = 3 - (int)(held / 1000);
        if (secsLeft <= 0) {
          // 满 3 秒 → STOP
          bHolding = false;
          lastShownSec = -1;
          disableMotor();              // 手动终止：确保电机 disable
          workflowDone = true;
          takeWifiSnapshot(true);      // 更新最终结果到网页（finished）
          startSound(SND_WORK_DONE, sizeof(SND_WORK_DONE) / sizeof(Note));
          state = STATS;
          showStats();
        } else if (secsLeft != lastShownSec) {
          // 倒计时数字变化时刷新屏幕 + 滴一声（2 和 1）
          lastShownSec = secsLeft;
          startSound(SND_TICK, sizeof(SND_TICK) / sizeof(Note));
          showStopCountdown(secsLeft);
        }
      }
    } else {
      // B 松开（未满 3 秒）→ 取消，恢复暂停画面
      if (bHolding) {
        bHolding = false;
        lastShownSec = -1;
        showPaused();
      }
    }
  }
  // ───────────────────────────────────── STATS ──────────────
  else if (state == STATS) {
    if (pressedA || pressedB) {
      startSound(SND_CLICK, sizeof(SND_CLICK) / sizeof(Note));
      resetStats();
      state = MENU;
      showMenu();
    }
  }
  // ──────────────────────────────── WIFI_INFO ───────────────
  else if (state == WIFI_INFO) {
    // 任意键返回主菜单
    if (pressedA || pressedB) {
      startSound(SND_CLICK, sizeof(SND_CLICK) / sizeof(Note));
      state = MENU;
      showMenu();
    }
  }
  // ─────────────────────────────── WIFI_NOTIFY ──────────────
  else if (state == WIFI_NOTIFY) {
    static int lastNotifySec = -1;
    unsigned long elapsed = millis() - wifiNotifyStart;
    int secsLeft = 3 - (int)(elapsed / 1000);
    if (secsLeft <= 0) {
      lastNotifySec = -1;
      state = wifiReturnState;
      if (wifiReturnState == STATS) showStats();
      else { showMenu(); }
    } else if (secsLeft != lastNotifySec) {
      lastNotifySec = secsLeft;
      showWifiNotify(secsLeft);
    }
  }
}