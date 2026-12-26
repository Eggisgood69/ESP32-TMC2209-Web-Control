#include <WiFi.h>
#include <WebServer.h>
#include <TMCStepper.h>
#include <FastAccelStepper.h>
#include "index_html.h" // 引用獨立的網頁檔案
#include <ArduinoOTA.h>
#include "secrets.h"     // Wi-Fi / OTA 密碼 (不進 Git，範本見 secrets.example.h)
#include <algorithm>
#include <Preferences.h> // 轉速、轉向、電流存在 Flash (NVS)，斷電後保留

// =================【 韌體版本 】=================
const char* FW_VERSION = "v1.17.4";       // 每次更新韌體時請遞增
const char* FW_BUILD   = __DATE__ " " __TIME__; // 編譯時間 (自動產生)

// =================【 自發 Wi-Fi 熱點與硬體常數設定 】=================
const char* ap_ssid     = "TMC2209_Motor_Ctrl"; 
const char* ap_password = SECRET_AP_PASSWORD;   // 定義於 secrets.h

const float RSENSE_VALUE = 0.11f;        // 驅動器感測電阻值 (TMC2209 通常為 0.11)
const uint8_t DRIVER_ADDRESS = 0;        // UART 設備位址 (MS1, MS2 皆接地或浮空為 0)
// 預設運轉電流 (mA)，可在網頁上修改並儲存。
// 設得保守：從未存過設定的舊機無法和全新燒錄區分，舊版實際約 455 mA (800 × 1.423V ÷ 2.5V)，升級後不會突然變大
const uint16_t DEFAULT_CURRENT_MA = 450;
const uint16_t MIN_CURRENT_MA = 200;     // 網頁可設定的電流範圍 (RMS)
const uint16_t MAX_CURRENT_MA = 1200;    // 小型 TMC2209 模組散熱有限，長時間超過約 1.2A 容易過熱
const int MOTOR_STEPS_PER_REV = 200;     // 馬達每圈步數 (1.8度)
const float MIN_ALLOWED_RPM = 0.1;       // 最低轉速 (與網頁拉桿下限一致)
const float MAX_ALLOWED_RPM = 450.0;     // 最高安全轉速限制
// 加減速時間：從靜止加速到目標轉速 (或從目標轉速減速到停止) 所需的秒數，可在網頁上修改並儲存。
// 太短在高轉速時容易失步；太長時故障停機也要等這麼久才停下，所以上限設 10 秒
const float DEFAULT_RAMP_SEC = 5.0;
const float MIN_RAMP_SEC = 0.2;
const float MAX_RAMP_SEC = 10.0;
// 超過此轉速改用 1/16 微步 + SpreadCycle (在停止時切換)。
// 早期 (外部參考電壓、驅動器設定未確認寫入) 在約 150 RPM 會失步，界線曾設 130。
// v1.15.0 重新實測 (24V, 內部參考電壓)：450 / 800 mA 在 130~180 RPM 都穩定安靜，170 RPM 各跑 3 分鐘無失步，
// 所以界線改為 170，與測到的最高 180 RPM 保留 10 RPM 餘裕
const float SPREADCYCLE_RPM_THRESHOLD = 170.0;
// 卡住偵測 (StallGuard4)：只在 StealthChop 且轉速足夠時有效，低速時馬達反電動勢太小、讀值不可靠
const float STALL_MIN_RPM = 30.0;
const float STALL_RATIO = 0.35;          // 負載讀值掉到基準值的 35% 以下視為卡住 (數值越大越敏感)
// 最近 6 次取樣 (約 300 ms) 中有 3 次低於門檻才判定：
// 單次雜訊不會誤判；馬達被卡住跳步時讀值會高低交錯，「連續 3 次」可能永遠不成立，所以不用連續
const uint8_t STALL_WINDOW = 6;
const uint8_t STALL_CONFIRM_SAMPLES = 3;
// StealthChop 電流調節速度 (PWM_REG, 1~15)，使用出廠值 1。
// 曾試過 8 想改善 150 RPM 以上的失步，實測無效，所以改回出廠值。
// 仍明確寫入：OTA 重開時驅動器不斷電，會保留上一版韌體寫入的值
const uint8_t STEALTH_PWM_REG = 1;
// =====================================================================

WebServer server(80);
const int stepPin = 14, dirPin = 12, enPin = 13;   
// TMCStepper 的 read() 會把 CRC 剛好為 0 的回覆當成錯誤，但 CRC 0 是合法值：
// 每 256 種回覆就有一種讀不到。實際踩到的例子：450 mA 運轉時 DRV_STATUS = 0x400D0000，
// 回覆的 CRC 正好是 0，每次讀取都失敗，3 秒後就誤判成 UART 斷線而停機。
// 改用自己的 read()：檢查回覆開頭 (0x05 0xFF + 暫存器位址) 與 CRC，不再排除 CRC 0。
// 沒有回覆時會讀到全 0，開頭檢查不會通過，仍然判定為錯誤
class SafeTMC2209 : public TMC2209Stepper {
  public:
    SafeTMC2209(Stream *serial, float rsense, uint8_t addr) : TMC2209Stepper(serial, rsense, addr) {}
    // 只清除 GSTAT 指定的位元 (寫 1 清除)。TMCStepper 的 GSTAT(value) 會忽略參數、固定寫 0b111，
    // 連還沒看過的 reset 旗標也一起清掉，就會漏掉剛發生的斷電
    void clearGstat(uint8_t mask) { write(0x01, mask); }
  protected:
    uint32_t read(uint8_t addr) override {
      uint8_t request[4] = { TMC2208_SYNC, slave_address, (uint8_t)(addr | TMC_READ), 0x00 };
      request[3] = calcCRC(request, 3);
      for (uint8_t attempt = 0; attempt < max_retries; attempt++) {
        preReadCommunication();
        uint64_t out = _sendDatagram(request, 3, abort_window);
        postReadCommunication();
        delay(replyDelay);
        uint8_t reply[8];
        for (uint8_t i = 0; i < 8; i++) reply[i] = (uint8_t)(out >> (56 - 8 * i));
        bool header = reply[0] == TMC2208_SYNC && reply[1] == 0xFF && reply[2] == (addr & 0x7F);
        if (header && calcCRC(reply, 7) == reply[7]) {
          CRCerror = false;
          return (uint32_t)(out >> 8);
        }
      }
      CRCerror = true;
      return 0;
    }
};

SafeTMC2209 driver(&Serial2, RSENSE_VALUE, DRIVER_ADDRESS);
FastAccelStepperEngine engine = FastAccelStepperEngine();
FastAccelStepper *stepper = NULL;

int currentMicrostep = 16, targetDirection = 1, tempHour = 0, tempMin = 0, tempSec = 0; 
float targetRPM = 60.0;     
unsigned long timerDuration = 0, timerStartHour = 0;
bool isRunning = false;
bool isInterpolationEnabled = true; 
String plainTempStatus = "🟢 Temp Normal (< 120 deg C)";
int tempLevel = 0;           // 0 = 正常, 1 = 過熱預警, 2 = 故障 (過熱關斷 / UART 斷線)
bool isDriverFault = false;  // 故障時強制停止並禁止啟動，降溫或通訊恢復後自動解除
String faultMessage = "";    // 故障原因 (啟動被拒時回傳給網頁)
String lastFault = "";       // 上次故障停機的原因：故障解除後仍保留給網頁顯示，直到下次成功按 START
String wiringAlert = "";     // 接線警告文字，空字串代表正常
int wiringLevel = 0;         // 0 = 正常, 1 = 疑似開路 (只警告), 2 = 短路 (停機)
uint16_t actualCurrentMA = 0; // 驅動器回報的實際電流 (運轉中才有值)
uint8_t uartFailCount = 0;   // 連續 UART 失敗次數，避免單次雜訊誤判
// 驅動器設定 (微步、模式、電流等) 已寫入並讀回確認。驅動器的 VM (12~24V) 比 ESP32 晚通電、
// 或中途斷電再恢復時，TMC2209 會回到出廠設定 (1/8 微步、Vref 電流)，實際轉速會和畫面不符，
// 所以確認前禁止啟動
bool isDriverConfigured = false;
uint8_t configGstat = 0;     // 最近一次寫設定時看到的 GSTAT (清除 reset 之前與寫完之後)
bool isSafetyTaskRunning = false;   // 安全監控任務建立成功；失敗時禁止啟動 (沒有卡住偵測與故障停機)
const char* SAFETY_TASK_FAILED_MSG = "Safety monitor failed to start. Restart the device.";
const char* STEPPER_FAILED_MSG = "Step generator failed to start. Restart the device.";
// 倒數上限 999 時 59 分 59 秒：換成毫秒 (約 36 億) 仍在 32 位元範圍內 (約 1193 小時)
const uint32_t MAX_TIMER_SEC = 999UL * 3600 + 59 * 60 + 59;
const char* DRIVER_POWER_LOST_MSG = "Driver power was lost, so the motor was stopped.";
const char* DRIVER_COMM_LOST_MSG = "Lost communication with the driver, so the motor was stopped.";
const char* DRIVER_SHUTDOWN_MSG = "The driver shut itself off (overheating or short circuit).";
const char* DRIVER_NOT_CONFIGURED_MSG = "Driver settings not confirmed (driver power lost or UART error). Retrying...";
bool isStealthActive = true; // 驅動器實際模式 (DRV_STATUS bit30)，由溫度檢查一併更新

bool isMicrostepChangePending = false;
int pendingMicrostep = 16;
bool isSpreadCycle = false;   // 目前設定給驅動器的模式 (en_spreadCycle)
bool pendingSpread = false;

// 卡住偵測狀態：OFF (轉速範圍外) → WAIT (加速中/取基準) → ARMED (監測中) → STALL (已觸發)
enum StallState { STALL_OFF, STALL_WAIT, STALL_ARMED, STALL_TRIPPED };
StallState stallState = STALL_OFF;
uint16_t sgValue = 0;          // 最新的 SG_RESULT (越小代表負載越重)
uint16_t sgBaseline = 0;       // 正常運轉時的平均值
uint32_t sgSum = 0;
uint8_t sgSamples = 0;
int sgPct = -1;                // 網頁顯示的負載百分比：和停機判斷同一個值 (最近 6 次中第 3 低)，-1 = 未監測
int sgMinPct = -1;             // 本次運轉中負載讀值的最低百分比 (最小餘裕)，-1 = 尚未開始監測
int sgRecentPct[STALL_WINDOW];  // 最近幾次取樣的百分比，用來排除單次突波
uint8_t sgRecentCount = 0;      // 視窗內已有幾筆 (最多 STALL_WINDOW)
uint8_t sgRecentIdx = 0;        // 下一筆要寫入的位置 (環狀，0 ~ STALL_WINDOW-1)
// 除錯用：最近 40 次原始 SG_RESULT (約 2 秒)，由 /sg 提供，方便調整門檻
const uint8_t SG_HIST_LEN = 40;
uint16_t sgHist[SG_HIST_LEN];
uint32_t sgSeq = 0;
unsigned long stallSettleAt = 0;

Preferences prefs;
uint16_t currentMA = DEFAULT_CURRENT_MA;
float rampSec = DEFAULT_RAMP_SEC;
const int PRESET_COUNT = 3;
float presetRpm[PRESET_COUNT] = { 30.0, 60.0, 150.0 };  // 常用轉速快捷鍵 (網頁長按可改)
bool isSettingsDirty = false;       // 設定有變更、尚未寫入 Flash
unsigned long settingsChangedAt = 0;

// 安全監控 (卡住偵測、故障檢查、計時停機) 跑在獨立的任務裡，不受網頁連線影響：
// WebServer 讀取請求時會等待資料，慢速或斷斷續續的連線可能讓 loop() 卡住好幾秒，
// 這段時間如果放在 loop() 裡，卡住偵測與故障停機都會延誤。
// 兩邊會共用 UART 與馬達狀態，所以用互斥鎖確保同一時間只有一方在操作
SemaphoreHandle_t ctrlMutex = NULL;
struct CtrlLock {
  CtrlLock()  { xSemaphoreTakeRecursive(ctrlMutex, portMAX_DELAY); }
  ~CtrlLock() { xSemaphoreGiveRecursive(ctrlMutex); }
};

// 開機時讀回上次儲存的設定；讀到異常值時改用預設值
void loadSettings() {
  prefs.begin("motor", true);
  float rpm = prefs.getFloat("rpm", targetRPM);
  int dir = prefs.getInt("dir", targetDirection);
  float ramp = prefs.getFloat("ramp", DEFAULT_RAMP_SEC);
  for (int i = 0; i < PRESET_COUNT; i++) {
    float p = prefs.getFloat(("p" + String(i)).c_str(), presetRpm[i]);
    if (p > 0.0f) presetRpm[i] = constrain(p, MIN_ALLOWED_RPM, MAX_ALLOWED_RPM);
  }
  prefs.end();

  if (rpm > 0.0f) targetRPM = constrain(rpm, MIN_ALLOWED_RPM, MAX_ALLOWED_RPM);
  targetDirection = (dir == -1) ? -1 : 1;
  if (ramp > 0.0f) rampSec = constrain(ramp, MIN_RAMP_SEC, MAX_RAMP_SEC);
  Serial.printf("Settings loaded: %.1f RPM, dir %d, ramp %.1f s\n", targetRPM, targetDirection, rampSec);
}

// 電流改用晶片內部參考電壓 (I_scale_analog = 0)，不再受模組 VREF 旋鈕影響：網頁設定多少，實際就是多少。
// 電流存在新鍵 "mai"；舊版的 "ma" 是「受旋鈕縮放前」的設定值，永遠不改寫。
// 升級時只在 "mai" 不存在時換算一次，且一律從原始的 "ma" 算，中途斷電重來也不會重複縮小。
//  - v1.14.0 ~ v1.14.3 (有 "intref" 標記)："ma" 已經是內部參考下的值，直接沿用
//  - 更舊的版本 (曾存過任何設定)：舊版實際電流 = 設定值 × (VREF ÷ 2.5V)。
//    VREF 依模組旋鈕而不同，這裡用本機實測的 1.423V 估算；其他模組升級後請自行確認電流
//  - 全新燒錄 (沒有任何設定)：使用預設值
// 換算結果直接使用，不從 Flash 讀回：寫入失敗時也不會退回預設值，下次開機會再換算並重寫一次
uint16_t loadCurrentSetting(const char* ns) {
  prefs.begin(ns, false);
  uint16_t ma = DEFAULT_CURRENT_MA;
  if (prefs.isKey("mai")) {
    ma = prefs.getUShort("mai", DEFAULT_CURRENT_MA);
  } else {
    if (prefs.getBool("intref", false)) {
      ma = prefs.getUShort("ma", DEFAULT_CURRENT_MA);
    } else if (prefs.isKey("ma") || prefs.isKey("rpm") || prefs.isKey("dir") || prefs.isKey("ramp")) {
      const float OLD_VREF_SCALE = 1.423f / 2.5f;
      uint16_t oldMa = prefs.getUShort("ma", DEFAULT_CURRENT_MA);
      ma = (uint16_t)(round(oldMa * OLD_VREF_SCALE / 50.0f) * 50);
      Serial.printf("Upgraded to internal current reference: %u mA (VREF-scaled) -> %u mA\n", oldMa, ma);
    }
    ma = constrain(ma, MIN_CURRENT_MA, MAX_CURRENT_MA);
    if (prefs.putUShort("mai", ma) == 0) Serial.println("WARNING: failed to save migrated current, will retry next boot");
  }
  prefs.end();
  return constrain(ma, MIN_CURRENT_MA, MAX_CURRENT_MA);
}

void markSettingsDirty() {
  isSettingsDirty = true;
  settingsChangedAt = millis();
}

// 最後一次變更後 3 秒才寫入，避免拖拉桿或連按 +/- 時頻繁寫 Flash。
// 只在馬達停止時寫入：寫 Flash 期間程式會短暫停住，運轉中寫入可能讓馬達頓一下
void saveSettingsIfDue() {
  if (!isSettingsDirty || millis() - settingsChangedAt < 3000) return;
  if (stepper && stepper->isRunning()) return;
  prefs.begin("motor", false);
  prefs.putFloat("rpm", targetRPM);
  prefs.putInt("dir", targetDirection);
  prefs.putUShort("mai", currentMA);  // 內部參考電壓下的電流 (舊鍵 "ma" 保持不動，見 setup())
  prefs.putFloat("ramp", rampSec);
  for (int i = 0; i < PRESET_COUNT; i++) prefs.putFloat(("p" + String(i)).c_str(), presetRpm[i]);
  prefs.end();
  isSettingsDirty = false;
}

void convertStepsToTimeStr(long totalSeconds, String &outStr) {
  int h = totalSeconds / 3600;
  int m = (totalSeconds % 3600) / 60;
  int s = totalSeconds % 60;
  char buffer[32];
  snprintf(buffer, sizeof(buffer), "%dh %dm %ds", h, m, s);
  outStr = buffer; 
}

// 設定微步與驅動模式。只能在馬達停止時呼叫：
// 高速運轉中由 SpreadCycle 切回 StealthChop 時，StealthChop 的電流調節尚未適應該轉速，馬達會卡住
void applyDriverMode(int microstep, bool spread) {
  currentMicrostep = microstep;
  isSpreadCycle = spread;
  driver.microsteps(microstep);
  driver.en_spreadCycle(spread);
  delay(10);
  // 讀回確認；失敗時禁止啟動，由安全監控任務每秒的檢查重新寫入
  configGstat = 0;
  if (isDriverConfigured) isDriverConfigured = configureDriver();
  // 所有運轉中的模式切換都經過這裡，所以在這裡把關：停下的空檔如果斷電過、晶片關閉過輸出，
  // 或設定沒寫進去，就不再啟動
  if (isRunning) {
    if (configGstat & 0x01) faultStop(DRIVER_POWER_LOST_MSG);
    else if (!isDriverConfigured) faultStop(DRIVER_NOT_CONFIGURED_MSG);
    else if (configGstat & 0x02) faultStop(DRIVER_SHUTDOWN_MSG);
  }
}

// 依程式保存的副本重寫驅動器全部設定，並確認晶片確實收到。
// TMCStepper 每次寫入都是修改程式內的副本再整筆送出，副本一直是正確設定，
// 所以驅動器重新上電後用 push() 就能完整還原。
// 確認分兩步：
//  1. IFCNT (晶片收到正確寫入的次數，8 位元、255 後回到 0) 的增量要等於這次寫入的筆數。
//     電流 (IHOLD_IRUN) 等暫存器只能寫不能讀，只有這個方法能確認它們有收到
//  2. 讀回 GCONF / CHOPCONF，確認微步、模式等內容正確
const uint8_t CONFIG_WRITE_COUNT = 12;  // push() 寫 11 個暫存器 + 清除 GSTAT 1 筆
uint8_t lastConfigWrites = 0;           // 最近一次設定時晶片收到的筆數 (顯示在 /diag)

// 讀 IFCNT；讀失敗時 (例如通訊雜訊) 送一筆無害的寫入 (TPWMTHRS = 0，和現行設定相同)
// 讓計數器前進後再讀一次，bumps 回報多寫了幾筆。
// (原本是為了避開 CRC 為 0 的值；SafeTMC2209 已能讀取 CRC 0 的回覆，這裡保留當作備援)
bool readIfcnt(uint8_t &value, uint8_t &bumps) {
  for (uint8_t i = 0; i < 2; i++) {
    value = driver.IFCNT();
    if (!driver.CRCerror) return true;
    driver.TPWMTHRS(0);
    bumps++;
  }
  return false;
}

bool configureDriver() {
  uint8_t before, after, bumps = 0;
  if (!readIfcnt(before, bumps)) return false;
  bumps = 0;  // 讀 before 之前多寫的筆數不影響增量
  // 先記下並清除 reset 旗標再寫設定，寫完再確認一次：寫到一半又重新上電也看得出來。
  // drv_err (bit1) 留著不清，由 handleStart() 清除
  if (!readGstat(configGstat)) return false;
  // 沒看到 reset 就寫 0 (不清任何位元，只維持寫入筆數)：讀取之後才發生的 reset 不會被抹掉，
  // 寫完設定後的第二次讀取一定看得到
  driver.clearGstat(configGstat & 0x01);
  driver.push();
  if (!readIfcnt(after, bumps)) return false;
  // uint8_t 相減自動處理 255 → 0 的回繞；扣掉讀 after 時為了避開 CRC=0 多寫的筆數
  lastConfigWrites = (uint8_t)(after - before - bumps);
  if (lastConfigWrites != CONFIG_WRITE_COUNT) {
    Serial.printf("Driver config: only %u of %u writes received\n", lastConfigWrites, CONFIG_WRITE_COUNT);
    return false;
  }
  uint32_t g = driver.GCONF();
  bool gOk = !driver.CRCerror;
  uint32_t c = driver.CHOPCONF();
  bool cOk = !driver.CRCerror;
  if (!gOk || !cOk) return false;

  uint8_t expMres = 0;  // MRES：0 = 1/256 ... 8 = 全步
  for (int m = 256; m > currentMicrostep && expMres < 8; m >>= 1) expMres++;
  bool ok = ((c >> 24) & 0x0F) == expMres     // 微步
         && (c & 0x0F) != 0                     // toff (0 = 輸出關閉)
         && ((g >> 2) & 1) == isSpreadCycle     // 驅動模式
         && ((g >> 6) & 1) && ((g >> 7) & 1)    // pdn_disable、mstep_reg_select (微步由 UART 決定)
         && !(g & 1);                           // I_scale_analog = 0：電流用內部參考，不受 VREF 旋鈕影響
  uint8_t gstatAfter;
  if (!readGstat(gstatAfter)) return false;
  configGstat |= gstatAfter;
  if (gstatAfter & 0x01) return false;     // 寫設定期間又重新上電，設定已遺失
  Serial.printf("Driver config %s (GCONF=0x%08lX CHOPCONF=0x%08lX)\n", ok ? "verified" : "MISMATCH",
                (unsigned long)g, (unsigned long)c);
  return ok;
}

// 實際速度是否在目標速度的 ±tolerance 之內 (雙向)。
// 只看「≥ 95%」不夠：降速時一開始速度就高於目標，會被當成已到速
bool isAtTargetSpeed(float tolerance) {
  if (!stepper) return false;
  float targetHz = (targetRPM / 60.0f) * MOTOR_STEPS_PER_REV * currentMicrostep;
  float actualHz = abs(stepper->getCurrentSpeedInMilliHz()) / 1000.0f;
  return fabsf(actualHz - targetHz) <= targetHz * tolerance;
}

// 讀 GSTAT (bit0 reset：驅動器重新上電過；bit1 drv_err：因過熱或短路關閉過輸出)，讀取失敗回傳 false
bool readGstat(uint8_t &value) {
  value = driver.GSTAT();
  return !driver.CRCerror;
}

void checkTMC2209Temperature() {
  // UART 讀不到時 DRV_STATUS 會回傳 0 (看起來像「正常」)，所以先確認通訊：
  // IOIN 的版本欄位 (bit 31..24) 在 TMC2209 固定為 0x21
  // DRV_STATUS 也要讀成功才採用：讀失敗時可能回傳 0，看起來像「溫度正常、接線正常」，
  // 會把過熱或短路故障誤解除。任一個讀失敗就保留上一次的狀態，連續失敗才判定 UART 故障
  uint32_t ioin = driver.IOIN();
  bool ioinOk = !driver.CRCerror && (ioin >> 24) == 0x21;
  uint32_t s = ioinOk ? driver.DRV_STATUS() : 0;
  if (!ioinOk || driver.CRCerror) {
    if (uartFailCount < 255) uartFailCount++;
    if (uartFailCount >= 3) {
      plainTempStatus = "⚪ Driver UART Error (temp unknown)";
      tempLevel = 2;
      isDriverFault = true;
      faultMessage = plainTempStatus;
    }
    return;
  }
  bool uartRecovered = uartFailCount >= 3;  // 剛從 UART 斷線恢復 (例如 VM 斷電後恢復)
  uartFailCount = 0;

  // GSTAT bit0 reset：驅動器重新上電過，所有設定已回到出廠值
  uint8_t gstat;
  bool driverWasReset = readGstat(gstat) && (gstat & 0x01);
  if (driverWasReset || uartRecovered || !isDriverConfigured) {
    if (isDriverConfigured) Serial.println("⚠️ Driver power was lost -> re-applying settings");
    isDriverConfigured = false;  // 重新寫入並確認前禁止啟動
    if (isRunning || (stepper && stepper->isRunning())) {
      // 設定已遺失：驅動器回到腳位決定的微步 (1/8)，同樣的脈衝會讓馬達快好幾倍，
      // 所以不減速、立即停止脈衝 (含按 STOP 後的減速途中)，並取消待切換的模式與計時器。
      // 設定重新確認後由使用者再按 START
      faultStop(DRIVER_POWER_LOST_MSG);
    }
    // 等步進脈衝完全停止才重寫：減速途中改微步，轉速會突然跳動。
    // 還在減速時先跳過，下一秒的檢查會再試 (isDriverConfigured 仍為 false)
    if (!stepper || !stepper->isRunning()) isDriverConfigured = configureDriver();
  }

  // TMC2209 DRV_STATUS: bit0 otpw, bit1 ot, bit8 t120, bit9 t143, bit10 t150, bit11 t157
  bool otpw = s & (1UL << 0);
  bool ot   = s & (1UL << 1);
  bool t120 = s & (1UL << 8);
  bool t143 = s & (1UL << 9);
  bool t150 = s & (1UL << 10);
  bool t157 = s & (1UL << 11);
  isStealthActive = s & (1UL << 30);

  // bit16..20 CS_ACTUAL：驅動器實際使用的電流級數 (0~31)，換算成 mA；停止時驅動器關閉，不顯示。
  // 已改用內部參考電壓 (I_scale_analog = 0)，換算結果就是實際電流 (誤差主要來自感測電阻)
  actualCurrentMA = isRunning ? driver.cs2rms((s >> 16) & 0x1F) : 0;

  bool thermalFault = false;
  if (ot || t150) {
    plainTempStatus = t157 ? "🔴 Thermal Shutdown (> 157 deg C)" : "🔴 Thermal Shutdown (> 150 deg C)";
    tempLevel = 2;
    thermalFault = true;
  } else if (otpw || t120) {
    plainTempStatus = t143 ? "🟡 Driver Overheat (> 143 deg C)" : "🟡 Driver Overheat (> 120 deg C)";
    tempLevel = 1;
  } else {
    plainTempStatus = "🟢 Temp Normal (< 120 deg C)";
    tempLevel = 0;
  }

  // 接線檢查 — bit2/3 s2ga/s2gb：線圈對地短路，bit4/5 s2vsa/s2vsb：線圈對電源短路 (低側)，
  // bit6/7 ola/olb：線圈開路。短路時驅動器會自行關閉輸出，旗標在下次重新致能 (按 START) 時清除
  bool shortA = s & ((1UL << 2) | (1UL << 4));
  bool shortB = s & ((1UL << 3) | (1UL << 5));
  bool openA = s & (1UL << 6);
  bool openB = s & (1UL << 7);

  // 開路旗標在高速與靜止時可能誤報 (datasheet 建議只在慢速運轉時參考)，
  // 所以只在等速運轉、StealthChop 區間內判斷，並需連續 3 秒才警告
  static uint8_t openCount = 0;
  bool atSpeed = false;
  if (stepper && isRunning && !isMicrostepChangePending && !isSpreadCycle) {
    atSpeed = isAtTargetSpeed(0.05f);
  }
  if (atSpeed && (openA || openB)) {
    if (openCount < 255) openCount++;
  } else if (!isRunning || atSpeed) {
    openCount = 0;
  }

  if (shortA || shortB) {
    wiringAlert = String("Short circuit on motor coil ") + (shortA && shortB ? "A and B" : shortA ? "A" : "B") +
                  ". Power off and check the motor wiring.";
    wiringLevel = 2;
  } else if (openCount >= 3) {
    wiringAlert = String("Motor coil ") + (openA && openB ? "A and B" : openA ? "A" : "B") +
                  " seems disconnected. Power off and check the motor cable.";
    wiringLevel = 1;
  } else if (!isRunning || atSpeed) {
    wiringAlert = "";
    wiringLevel = 0;
  }

  isDriverFault = thermalFault || wiringLevel == 2 || !isDriverConfigured;
  faultMessage = thermalFault ? plainTempStatus : (wiringLevel == 2) ? wiringAlert : DRIVER_NOT_CONFIGURED_MSG;
}

// 轉速或運轉狀態改變時重新取基準 (卡住後保留 STALL 狀態，直到下次按 START)
void resetStallMonitor() {
  if (stallState != STALL_TRIPPED) stallState = STALL_OFF;
  sgBaseline = 0;
  sgSum = 0;
  sgSamples = 0;
  stallSettleAt = 0;
  sgRecentCount = 0;
  sgRecentIdx = 0;
  if (stallState != STALL_TRIPPED) sgMinPct = -1;  // 卡住時保留最低值，方便查看
  sgPct = -1;
}

// 每 50 ms 讀一次 SG_RESULT：到達目標轉速並穩定 1 秒後，取 1 秒平均為基準，之後讀值過低就停機
void monitorStall() {
  static unsigned long lastSample = 0;
  if (millis() - lastSample < 50) return;
  lastSample = millis();

  if (!stepper || !isRunning || isMicrostepChangePending || stallState == STALL_TRIPPED) return;
  if (isSpreadCycle || targetRPM < STALL_MIN_RPM) {
    stallState = STALL_OFF;
    return;
  }

  // 等速度穩定在目標的 ±5% 內 1 秒後才取基準 (加速、降速都適用)。
  // 取樣途中速度離開範圍，就丟掉已取的樣本重新等待，避免基準混到加減速中的讀值
  if (stallState == STALL_OFF) stallState = STALL_WAIT;
  if (stallState == STALL_WAIT && sgBaseline == 0) {
    if (!isAtTargetSpeed(0.05f)) { stallSettleAt = 0; sgSum = 0; sgSamples = 0; return; }
    if (stallSettleAt == 0) { stallSettleAt = millis() + 1000; return; }
    if (millis() < stallSettleAt) return;
  }

  sgValue = driver.SG_RESULT();
  if (driver.CRCerror) return;
  sgHist[sgSeq % SG_HIST_LEN] = sgValue;
  sgSeq++;

  if (stallState == STALL_WAIT) {
    sgSum += sgValue;
    if (++sgSamples >= 20) {
      sgBaseline = max<uint32_t>(sgSum / sgSamples, 1);
      stallState = STALL_ARMED;
      Serial.printf("StallGuard armed: baseline %u at %.1f RPM\n", sgBaseline, targetRPM);
    }
    return;
  }

  // ARMED
  int pct = (int)((uint32_t)sgValue * 100 / sgBaseline);
  // 環狀寫入：索引獨立循環。不可用「計數 % 視窗」，計數停在上限後會一直寫同一格，
  // 其他格停在舊的正常值，長時間運轉後就永遠湊不到 3 次低值 (v1.12.1 以前的錯誤)
  sgRecentPct[sgRecentIdx] = pct;
  sgRecentIdx = (sgRecentIdx + 1) % STALL_WINDOW;
  if (sgRecentCount < STALL_WINDOW) sgRecentCount++;
  if (sgRecentCount < STALL_WINDOW) { sgPct = pct; return; }  // 視窗還沒滿：先顯示單次值

  // 取視窗內第 STALL_CONFIRM_SAMPLES 小的值：它低於門檻，就代表至少有 3 次低於門檻。
  // 最小餘裕也用同一個值，畫面上的數字可直接對照門檻
  int sorted[STALL_WINDOW];
  memcpy(sorted, sgRecentPct, sizeof(sorted));
  std::sort(sorted, sorted + STALL_WINDOW);
  int sustained = sorted[STALL_CONFIRM_SAMPLES - 1];
  sgPct = sustained;  // 顯示判斷用的值：比單次讀值穩定，也能直接對照 35% 門檻
  if (sgMinPct < 0 || sustained < sgMinPct) sgMinPct = sustained;

  if (sustained < STALL_RATIO * 100) {
    stepper->forceStop();
    isRunning = false;
    clearTimer();
    stallState = STALL_TRIPPED;
    Serial.printf("⛔ Stall detected: SG %u (baseline %u) -> motor stopped\n", sgValue, sgBaseline);
  }
}

// 網頁回應先存起來，解鎖後才送出：網路慢時 server.send() 可能要等，
// 若在互斥鎖內送出，安全監控任務 (卡住偵測、故障、計時) 也得跟著等
struct Reply {
  int code = 0;
  const char* type = "text/plain";
  String body;
  bool noStore = false;
};
Reply pendingReply;

void reply(int code, const char* type, const String& body) {
  pendingReply.code = code;
  pendingReply.type = type;
  pendingReply.body = body;
}

// 在鎖內執行處理函式 (只操作狀態、準備回應)，解鎖後再送出
void handleLocked(void (*fn)()) {
  Reply r;
  {
    CtrlLock lock;
    pendingReply = Reply();
    fn();
    r = pendingReply;
    pendingReply = Reply();
  }
  if (r.noStore) server.sendHeader("Cache-Control", "no-store");
  if (r.code == 0) { r.code = 500; r.body = "No response"; }
  server.send(r.code, r.type, r.body);
}

void handleSgHistory() {
  String json = "{\"seq\":" + String(sgSeq) + ",\"base\":" + String(sgBaseline) + ",\"v\":[";
  uint8_t n = min<uint32_t>(sgSeq, SG_HIST_LEN);
  for (uint8_t i = 0; i < n; i++) {
    if (i) json += ",";
    json += String(sgHist[(sgSeq - n + i) % SG_HIST_LEN]);
  }
  json += "]}";
  pendingReply.noStore = true;
  reply(200, "application/json", json);
}

// 確認驅動器讀得到、沒有重新上電、沒有自行關閉輸出；有問題就停機並記錄原因，回傳 false
bool confirmDriverBeforeRun() {
  uint8_t g;
  bool readOk = readGstat(g);
  if (readOk && !(g & 0x03)) return true;
  if (!readOk || (g & 0x01)) isDriverConfigured = false;  // 由完整檢查重寫設定
  faultStop(!readOk ? DRIVER_COMM_LOST_MSG : (g & 0x01) ? DRIVER_POWER_LOST_MSG : DRIVER_SHUTDOWN_MSG);
  return false;
}

void applySpeedAndRun() {
  if (!stepper) return;
  // 切換模式期間倒數已到期：不要再啟動
  if (isTimerExpired()) { stopMotor(); return; }
  // 從靜止起轉前最後確認一次驅動器。START、切換模式、切換途中又調回原轉速都會經過這裡：
  // 停著的空檔可能剛斷電過，而快速檢查只在轉動中執行，等它發現時馬達已經用錯的微步起轉了
  if (isRunning && !stepper->isRunning() && !confirmDriverBeforeRun()) return;
  resetStallMonitor();
  
  // 計算每秒需要的脈衝數 (浮點數)
  float stepsPerSec = (targetRPM / 60.0) * (float)MOTOR_STEPS_PER_REV * (float)currentMicrostep;
  
  // 轉為整數 Hz，若大於 0 但算出來是 0，則強制補上最低 1 Hz
  uint32_t speedHz = (uint32_t)round(stepsPerSec);
  if (speedHz == 0 && targetRPM > 0.0f) speedHz = 1;
  
  // 依加減速時間計算加速度 (rampSec 秒內從 0 到目標轉速)，並確保加速度最低為 1。
  // 取目前轉速與目標轉速的較大者：只用目標轉速算時，從高速調到極低轉速 (例如 45 → 0.1 RPM)
  // 加速度會變得非常小，馬達要減速好幾十分鐘才到新轉速
  float currentHz = abs(stepper->getCurrentSpeedInMilliHz()) / 1000.0f;
  uint32_t accel = (uint32_t)round(max(stepsPerSec, currentHz) / rampSec);
  if (accel == 0) accel = 1;
  
  stepper->setSpeedInHz(speedHz);
  stepper->setAcceleration(accel); 
  
  // 上面確認驅動器要花幾毫秒，倒數可能剛好在這期間到期，下令起轉前再看一次
  if (isTimerExpired()) { stopMotor(); return; }

  if (isRunning) {
    if (targetDirection == 1) stepper->runForward();
    else stepper->runBackward();
  }
}

// 依目前轉速重新計算減速度後停止，讓停止也花 rampSec 秒
// (加速度可能是在更高轉速時算的，直接 stopMove() 會停得比設定快)
void rampStop() {
  if (!stepper) return;
  float currentHz = abs(stepper->getCurrentSpeedInMilliHz()) / 1000.0f;
  uint32_t accel = (uint32_t)round(currentHz / rampSec);
  if (accel > 0) {
    stepper->setAcceleration(accel);
    // setAcceleration() 只是記下新值，要 applySpeedAcceleration() 才會生效；
    // 少了這行，stopMove() 會沿用舊的減速度 (v1.12.2 以前的錯誤)
    stepper->applySpeedAcceleration();
  }
  stepper->stopMove();
}

void updateMotorParameters() {
  if (!stepper) return;
  targetRPM = constrain(targetRPM, MIN_ALLOWED_RPM, MAX_ALLOWED_RPM);

  int optimalMicrostep = 16;
  if (targetRPM <= 45.0) {
    optimalMicrostep = 64; 
  } else if (targetRPM <= SPREADCYCLE_RPM_THRESHOLD) {
    optimalMicrostep = 32; 
  } else {
    optimalMicrostep = 16; 
  }

  bool wantSpread = targetRPM > SPREADCYCLE_RPM_THRESHOLD;

  if (optimalMicrostep != currentMicrostep || wantSpread != isSpreadCycle) {
    // 以「步進脈衝是否還在送」判斷，而不是 isRunning：按 STOP 後 isRunning 立刻變 false，
    // 但馬達還在減速，這時切換微步或由 SpreadCycle 切回 StealthChop 會讓馬達卡住、異音
    if (stepper->isRunning()) {
      // 運轉中先減速停止 (按 STOP 後的減速中則已在停止，不必再下令)，
      // 由 loop() 在完全停止後套用新設定，若仍需運轉再重新啟動
      if (isRunning) rampStop();
      pendingMicrostep = optimalMicrostep;
      pendingSpread = wantSpread;
      isMicrostepChangePending = true;
      return;
    }
    applyDriverMode(optimalMicrostep, wantSpread);
  }
  // 減速途中又調回原本的區間：取消待切換，直接恢復運轉。
  // 還沒停妥時也先確認驅動器，否則剛斷電過的話，會用錯的微步重新加速
  bool wasPending = isMicrostepChangePending;
  isMicrostepChangePending = false;
  if (wasPending && isRunning && stepper->isRunning() && !confirmDriverBeforeRun()) return;

  applySpeedAndRun();
}

bool isTimerExpired() {
  return isRunning && timerDuration > 0 && millis() - timerStartHour >= timerDuration;
}

// 停止或計時結束時清除計時器，連同時/分/秒一起歸零，避免下次只改一欄時混入舊值
void clearTimer() {
  timerDuration = 0;
  timerStartHour = 0;
  tempHour = tempMin = tempSec = 0;
}

// 故障停機 (過熱、短路、UART 斷線、驅動器重置、設定失敗)：不減速，直接停止步進脈衝 (約 20 ms 內)。
// 已經按了 STOP、正在減速時發生故障也一樣。
// 只記錄第一個原因：後續檢查可能換成較籠統的訊息 (例如「設定未確認」)
void faultStop(const String &reason) {
  isRunning = false;
  isMicrostepChangePending = false;
  clearTimer();
  if (stepper && stepper->isRunning()) stepper->forceStop();
  if (lastFault.length() == 0) lastFault = reason;
}

// 正常停機路徑共用 (STOP、計時結束)，依加減速時間減速：
// 一律取消待切換的模式並清除計時器，和網頁停止時清空時/分/秒的行為一致，
// 避免故障解除後再按 START 時，舊的倒數又重新開始
void stopMotor() {
  isRunning = false;
  isMicrostepChangePending = false;
  clearTimer();
  rampStop();
}

void handleRoot() {
  String page = String(INDEX_HTML);
  
  page.replace("<div id='fw_ver' class='fw-ver'></div>", "<div id='fw_ver' class='fw-ver'>FW " + String(FW_VERSION) + " &middot; " + String(FW_BUILD) + "</div>");
  
  // 讓 RPM 顯示支援小數點
  String rpmStr = (targetRPM < 10.0) ? String(targetRPM, 1) : String((int)round(targetRPM));  // 與網頁 JS 的 Math.round 一致
  page.replace("id='rpm_txt'>60", "id='rpm_txt'>" + rpmStr);

  // 把目前的轉向、計時器、電流與運轉狀態帶給網頁，開啟頁面時直接顯示正確狀態
  char stateJson[224];
  snprintf(stateJson, sizeof(stateJson),
           "{\"dir\":%d,\"t_h\":%d,\"t_m\":%d,\"t_s\":%d,\"ma\":%u,\"ramp\":%.1f,\"run\":%s,\"moving\":%s,\"presets\":[%g,%g,%g]}",
           targetDirection, tempHour, tempMin, tempSec, currentMA, rampSec, isRunning ? "true" : "false",
           (stepper && stepper->isRunning()) ? "true" : "false",
           presetRpm[0], presetRpm[1], presetRpm[2]);
  page.replace("{/*SERVER_STATE*/}", stateJson);
  
  server.sendHeader("Cache-Control", "no-store");  // 更新韌體後不要沿用瀏覽器快取的舊頁面
  server.send(200, "text/html", page); 
}

// STOP 的紀錄 (都在互斥鎖內存取)
uint32_t stopCount = 0;          // 收到 STOP 的次數：START 帶著舊次數，代表按下之後有別人按過 STOP
uint32_t recentStopIds[4] = {};  // 最近處理過的 STOP 編號：網頁重送同一次 STOP 時不重複執行
uint8_t recentStopIdx = 0;

// 即時狀態 (網頁每秒輪詢一次)。
// 取代原本的 SSE：WebServer 一次只能處理一個連線，SSE 每次送完就斷線重連，瀏覽器會一直出現連線錯誤
void handleStatus() {
  String t_str = "Continuous";
  if (timerDuration > 0) {
    unsigned long remainMs = timerDuration;
    if (isRunning) {
      unsigned long elapsed = millis() - timerStartHour;
      remainMs = (elapsed >= timerDuration) ? 0 : timerDuration - elapsed;
    }
    long r = remainMs / 1000;
    convertStepsToTimeStr(r, t_str);
  }

  String json = "{";
  json += "\"timer\":\"" + t_str + "\",";
  json += "\"temp\":\"" + plainTempStatus + "\",";
  json += "\"temp_level\":" + String(tempLevel) + ",";
  json += "\"running\":" + String(isRunning ? "true" : "false") + ",";
  json += "\"rpm\":" + String(targetRPM, 1) + ",";      // 讓所有分頁同步顯示目前轉速與轉向
  json += "\"dir\":" + String(targetDirection) + ",";
  json += "\"moving\":" + String((stepper && stepper->isRunning()) ? "true" : "false") + ",";  // 含按 STOP 後的減速
  json += "\"microstep\":" + String(currentMicrostep) + ",";
  json += "\"intpol\":" + String(isInterpolationEnabled ? "true" : "false") + ",";
  json += "\"mode\":\"" + String(isStealthActive ? "StealthChop" : "SpreadCycle") + "\",";
  const char* stallNames[] = { "off", "wait", "armed", "stall" };
  json += "\"stall\":\"" + String(stallNames[stallState]) + "\",";
  json += "\"sg\":" + String(sgValue) + ",";
  json += "\"sg_base\":" + String(sgBaseline) + ",";
  json += "\"sg_pct\":" + String(sgPct) + ",";
  // 目前的倒數設定：讓所有分頁同步，網頁輸入被拒絕時也還原成這個值
  json += "\"t_h\":" + String(tempHour) + ",\"t_m\":" + String(tempMin) + ",\"t_s\":" + String(tempSec) + ",";
  // 其他設定也一起回報，讓所有分頁同步
  char cfg[96];
  snprintf(cfg, sizeof(cfg), "\"ma\":%u,\"ramp\":%.1f,\"presets\":[%g,%g,%g],",
           currentMA, rampSec, presetRpm[0], presetRpm[1], presetRpm[2]);
  json += cfg;
  json += "\"stops\":" + String(stopCount) + ",";
  json += "\"fault\":\"" + lastFault + "\",";
  // 接線警告欄也用來顯示「驅動器設定未確認」(短路警告優先)
  // 優先順序：安全監控未啟動 > 短路 > 設定未確認
  String alert = wiringAlert;
  int alertLevel = wiringLevel;
  if (!isSafetyTaskRunning) { alert = SAFETY_TASK_FAILED_MSG; alertLevel = 2; }
  else if (!stepper) { alert = STEPPER_FAILED_MSG; alertLevel = 2; }
  else if (!isDriverConfigured && wiringLevel != 2) { alert = DRIVER_NOT_CONFIGURED_MSG; alertLevel = 2; }
  json += "\"wiring\":\"" + alert + "\",";
  json += "\"wiring_level\":" + String(alertLevel) + ",";
  json += "\"cur_ma\":" + String(actualCurrentMA) + ",";
  json += "\"sg_min\":" + String(sgMinPct);
  json += "}";
  pendingReply.noStore = true;
  reply(200, "application/json", json);
}

// 診斷頁：顯示 TMC2209 原始暫存器值，用來確認 UART 接線
// 讀取診斷資料 (需在互斥鎖內呼叫：會使用 UART)
String collectDiag(bool fullScan) {
  uint32_t ioin = driver.IOIN();
  bool ioinCrc = driver.CRCerror;
  uint32_t drv = driver.DRV_STATUS();
  bool drvCrc = driver.CRCerror;
  uint32_t gconf = driver.GCONF();
  uint32_t pwmconf = driver.PWMCONF();
  char buf[256];
  snprintf(buf, sizeof(buf),
    "IOIN=0x%08lX (version=0x%02lX, expect 0x21) crc_err=%d\n"
    "DRV_STATUS=0x%08lX crc_err=%d\n"
    "GCONF=0x%08lX\n"
    "PWMCONF=0x%08lX (pwm_reg=%lu)\n"
    "uart_fail_count=%u\n"
    "last config writes received=%u/%u\n",
    (unsigned long)ioin, (unsigned long)(ioin >> 24), ioinCrc,
    (unsigned long)drv, drvCrc, (unsigned long)gconf,
    (unsigned long)pwmconf, (unsigned long)((pwmconf >> 24) & 0x0F), uartFailCount,
    lastConfigWrites, CONFIG_WRITE_COUNT);
  String out = buf;

  // 運轉中或按 STOP 後仍在減速時，不做位址掃描與回音測試：
  // 沒回應的位址要等逾時，期間會佔住互斥鎖，延誤安全監控
  if (!fullScan) {
    out += "Motor is running or decelerating: address scan and echo test skipped.\n"
           "Open /diag again after the motor has fully stopped for the full diagnostics.\n";
    return out;
  }

  // 掃描 UART 位址 0~3 (由 MS1/MS2 決定)，只用文件指定的接線 (RX=16, TX=17)。
  // 不再測試 RX/TX 對調：對調時 GPIO16 會變成輸出，且沒有經過 1k 電阻直接接在 UART 線上，
  // 可能和驅動器的輸出互相衝突
  for (uint8_t a = 0; a < 4; a++) {
    SafeTMC2209 probe(&Serial2, RSENSE_VALUE, a);
    uint32_t v = probe.IOIN();
    snprintf(buf, sizeof(buf), "scan rx=16 tx=17 addr=%u: IOIN=0x%08lX crc_err=%d%s\n",
      a, (unsigned long)v, probe.CRCerror,
      (!probe.CRCerror && (v >> 24) == 0x21) ? "  <-- FOUND" : "");
    out += buf;
  }

  // 回音測試：單線 UART 時，TX 送出的位元組會經 1k 電阻回到 RX
  while (Serial2.available()) Serial2.read();
  const uint8_t pattern[4] = { 0xA5, 0x5A, 0x0F, 0xF0 };
  Serial2.write(pattern, sizeof(pattern));
  Serial2.flush();
  delay(10);
  int echoCount = 0;
  while (Serial2.available()) { Serial2.read(); echoCount++; }
  snprintf(buf, sizeof(buf), "echo test: sent 4 bytes, received %d\n", echoCount);
  out += buf;
  return out;
}

// 只在讀 UART 時持有鎖；送出網頁 (可能因連線慢而等待) 時已解鎖，不影響安全監控
void handleDiag() {
  String out;
  {
    CtrlLock lock;
    bool moving = isRunning || (stepper && stepper->isRunning());  // 含按 STOP 後的減速
    out = collectDiag(!moving);
  }
  server.send(200, "text/plain", out);
}

// 讀取浮點數參數：整段都必須是有效的有限數值。
// toFloat() 會接受 "nan" 與 "12abc"，而 NaN 和上下限比大小都不成立，會通過一般的範圍檢查
bool parseFloatArg(const char* name, float &out) {
  String v = server.arg(name);
  v.trim();
  if (v.length() == 0) return false;
  char* end = nullptr;
  float f = strtof(v.c_str(), &end);
  if (*end != '\0' || !isfinite(f)) return false;
  out = f;
  return true;
}

// 讀取整數參數 (倒數、電流)：沒有這個參數時保留原值；空白視為 0；其他只接受 1 ~ 7 位數字
bool parseUintArg(const char* name, long &out) {
  if (!server.hasArg(name)) return true;
  String v = server.arg(name);
  v.trim();
  if (v.length() == 0) { out = 0; return true; }
  if (v.length() > 7) return false;
  for (unsigned int i = 0; i < v.length(); i++) {
    if (!isDigit(v[i])) return false;
  }
  out = v.toInt();
  return true;
}

void handleAPI() {
  // 儲存快捷鍵：/api?preset=0&set=150
  if (server.hasArg("preset")) {
    // 快捷鍵單獨處理：不能和其他設定一起送，否則其他參數會被忽略卻回報成功
    for (const char* other : { "rpm", "dir", "ramp", "ma", "t_h", "t_m", "t_s" }) {
      if (server.hasArg(other)) {
        reply(400, "text/plain", "Preset must be sent alone");
        return;
      }
    }
    String idx = server.arg("preset");
    int i = (idx.length() == 1) ? idx[0] - '0' : -1;
    float v = 0.0f;
    if (i < 0 || i >= PRESET_COUNT || !parseFloatArg("set", v) || !(v > 0.0f)) {
      reply(400, "text/plain", "Invalid preset");
      return;
    }
    presetRpm[i] = constrain(v, MIN_ALLOWED_RPM, MAX_ALLOWED_RPM);
    markSettingsDirty();
    reply(200, "text/plain", String(presetRpm[i], 1));
    return;
  }

  // 倒數計時：先用 64 位元檢查總長度，避免換算成毫秒時溢位 (例如 1200 小時會變成約 7 小時)
  bool timerArg = server.hasArg("t_h") || server.hasArg("t_m") || server.hasArg("t_s");
  long newH = tempHour, newM = tempMin, newS = tempSec;
  if (timerArg) {
    // 只接受空白 (= 0) 或 0 ~ 7 位數的正整數：toInt() 會把 "0.5" 當成 0、"1e2" 當成 1 卻回報成功
    if (!parseUintArg("t_h", newH) || !parseUintArg("t_m", newM) || !parseUintArg("t_s", newS)) {
      reply(400, "text/plain", "Timer values must be whole numbers");
      return;
    }
    uint64_t totalSec = (uint64_t)newH * 3600 + (uint64_t)newM * 60 + (uint64_t)newS;
    if (totalSec > MAX_TIMER_SEC) {
      reply(400, "text/plain", "Timer must be at most 999 h 59 m 59 s");
      return;
    }
  }

  // 先檢查全部參數，都有效才開始套用：避免前面的已生效、後面的卻被拒絕
  long newMA = currentMA;
  if (server.hasArg("ma")) {
    if (!parseUintArg("ma", newMA) || newMA < MIN_CURRENT_MA || newMA > MAX_CURRENT_MA) {
      reply(400, "text/plain", "Current must be " + String(MIN_CURRENT_MA) + "-" + String(MAX_CURRENT_MA) + " mA");
      return;
    }
  }
  float newRamp = rampSec;
  if (server.hasArg("ramp") && (!parseFloatArg("ramp", newRamp) || newRamp < MIN_RAMP_SEC || newRamp > MAX_RAMP_SEC)) {
    reply(400, "text/plain", "Ramp time must be " + String(MIN_RAMP_SEC, 1) + "-" + String(MAX_RAMP_SEC, 0) + " s");
    return;
  }
  float newRpm = targetRPM;
  if (server.hasArg("rpm") && (!parseFloatArg("rpm", newRpm) || !(newRpm > 0.0f))) {
    reply(400, "text/plain", "Invalid rpm");
    return;
  }
  String dirArg = server.arg("dir");
  if (server.hasArg("dir") && dirArg != "1" && dirArg != "-1") {
    reply(400, "text/plain", "Invalid dir");
    return;
  }

  if (server.hasArg("ma")) {
    // 運轉中突然改變電流可能失步，只允許完全停止時修改 (按 STOP 後的減速期間也不行)
    if (isRunning || (stepper && stepper->isRunning())) {
      reply(409, "text/plain", "Wait until the motor has fully stopped before changing current");
      return;
    }
    currentMA = newMA;
    driver.rms_current(currentMA);
    markSettingsDirty();
    // 電流暫存器無法讀回，用整批重寫 + 寫入計數確認晶片收到，確認後才回報成功
    isDriverConfigured = configureDriver();
    if (!isDriverConfigured) {
      reply(503, "text/plain", "The driver did not confirm the new current. Retrying...");
      return;
    }
  }
  // 加減速時間運轉中也可修改，下方 updateMotorParameters() 會立即套用
  if (server.hasArg("ramp")) rampSec = newRamp;
  if (server.hasArg("rpm")) targetRPM = constrain(newRpm, MIN_ALLOWED_RPM, MAX_ALLOWED_RPM);
  if (server.hasArg("dir")) targetDirection = (dirArg == "-1") ? -1 : 1;
  if (server.hasArg("ramp") || server.hasArg("rpm") || server.hasArg("dir")) markSettingsDirty();
  if (timerArg) {
    tempHour = newH; tempMin = newM; tempSec = newS;
    timerDuration = ((unsigned long)tempHour * 3600 + (unsigned long)tempMin * 60 + (unsigned long)tempSec) * 1000UL;
    if (isRunning && timerDuration > 0) timerStartHour = millis();
  }
  // 只有轉速、轉向、加減速時間改變時才重新套用馬達參數：
  // 套用時會重設卡住偵測的基準，只改倒數時不該讓監測中斷
  if (server.hasArg("rpm") || server.hasArg("dir") || server.hasArg("ramp")) updateMotorParameters();
  reply(200, "text/plain", "OK");
}

void handleStart() {
  if (!isSafetyTaskRunning) {
    reply(503, "text/plain", SAFETY_TASK_FAILED_MSG);
    return;
  }
  if (!stepper) {  // 步進引擎沒建立：無法輸出 STEP 脈衝，不能顯示成運轉中
    reply(503, "text/plain", STEPPER_FAILED_MSG);
    return;
  }
  if (isDriverFault || !isDriverConfigured) {
    reply(503, "text/plain", isDriverConfigured ? faultMessage : String(DRIVER_NOT_CONFIGURED_MSG));
    return;
  }
  // 已在運轉中：不重設倒數起點 (否則會延後停機) 也不重新校準卡住偵測
  if (isRunning) {
    reply(200, "text/plain", "Already running");
    return;
  }
  // 按 STOP 後還在減速：不接受 START，避免連點 STOP (或其他手機的舊畫面) 讓馬達又轉起來
  if (stepper->isRunning()) {
    reply(409, "text/plain", "Motor is still stopping. Wait until it has fully stopped.");
    return;
  }
  // 網頁按下 START 後，別的手機按了 STOP (倒數也已清除)：不要用已經改變的設定啟動
  if (server.hasArg("stops") && strtoul(server.arg("stops").c_str(), nullptr, 10) != stopCount) {
    reply(409, "text/plain", "STOP was pressed on another page. Check the settings, then press START again.");
    return;
  }
  // 停止期間驅動器可能斷電又恢復，而每秒的檢查還沒發現：啟動前先確認，設定已遺失就立即重寫
  uint8_t gstat;
  if (!readGstat(gstat) || (gstat & 0x01)) {
    isDriverConfigured = configureDriver();
    if (!isDriverConfigured) {
      reply(503, "text/plain", DRIVER_NOT_CONFIGURED_MSG);
      return;
    }
    gstat = configGstat;
  }
  // 清除上次留下的 drv_err。故障還在時會清不掉，起轉前的確認會擋下來
  if (gstat & 0x02) driver.clearGstat(0x02);
  // START 一律使用裝置目前的目標轉速，不接受網頁帶來的 rpm：
  // 很久沒重新整理的舊分頁 (或其他手機) 會帶著舊轉速，把別處剛調低的轉速改回高速。
  // 網頁調整轉速時已即時送出 /api?rpm=，所以這裡不需要
  stallState = STALL_OFF;  // 清除上次的卡住狀態與故障原因
  lastFault = "";
  isRunning = true;
  timerStartHour = millis();  // 要在啟動前設定：applySpeedAndRun() 會檢查倒數是否到期
  if (stepper) stepper->setCurrentPosition(0);
  
  updateMotorParameters();
  if (!isRunning) {  // 切換微步/模式時設定沒寫進驅動器，或驅動器剛好斷電
    reply(503, "text/plain", lastFault);
    return;
  }
  
  reply(200, "text/plain", "OK");
}

void handleStop() {
  // 同一次 STOP 的重送 (網頁沒收到回覆)：已經執行過就只回報成功，
  // 否則會停掉別人在這之後重新啟動的馬達
  uint32_t id = strtoul(server.arg("id").c_str(), nullptr, 10);
  if (id != 0) {
    for (uint32_t done : recentStopIds) {
      if (done == id) { reply(200, "text/plain", "OK"); return; }
    }
    recentStopIds[recentStopIdx] = id;
    recentStopIdx = (recentStopIdx + 1) % 4;
  }
  stopCount++;
  stallState = STALL_OFF;
  // 已經在減速停止中：只清除倒數，不重算減速度，否則每按一次就從當下轉速重新花 rampSec 秒
  if (!isRunning && stepper && stepper->isRunning()) clearTimer();
  else stopMotor();
  reply(200, "text/plain", "OK");
}

void setup() {
  ctrlMutex = xSemaphoreCreateRecursiveMutex();
  Serial.begin(115200);
  Serial.printf("TMC2209 Motor Ctrl %s (build %s)\n", FW_VERSION, FW_BUILD);
  pinMode(enPin, OUTPUT); digitalWrite(enPin, HIGH); 
  
  Serial2.begin(115200, SERIAL_8N1, 16, 17); 
  delay(200);

  loadSettings();

  currentMA = loadCurrentSetting("motor");  // 必要時從舊版設定換算一次，見 loadCurrentSetting()
  Serial.printf("Motor current: %u mA\n", currentMA);

  driver.begin();
  driver.I_scale_analog(false);
  driver.toff(4);
  driver.rms_current(currentMA);
  driver.microsteps(currentMicrostep); 

  driver.intpol(true); 
  isInterpolationEnabled = true;

  // 不使用 CoolStep：明確關閉 (OTA 重開時驅動器不斷電，會保留上一版韌體寫入的設定)
  driver.semin(0);

  driver.pwm_reg(STEALTH_PWM_REG);
  driver.en_spreadCycle(false);
  driver.TPWMTHRS(0);  // 關閉晶片依速度自動切換，模式改由 applyDriverMode() 在停止時切換

  engine.init();
  stepper = engine.stepperConnectToPin(stepPin);
  if (stepper != NULL) {
    stepper->setDirectionPin(dirPin);
    stepper->setEnablePin(enPin);
    stepper->setAutoEnable(true);
    Serial.println("✅ HardDrive engine initialized!");
    updateMotorParameters();  // 依讀回的轉速先設好微步與模式 (停止狀態，不會啟動)
  }

  // 寫入並讀回確認全部設定。失敗 (例如 VM 尚未通電) 時，loop() 每秒的檢查會自動重試
  isDriverConfigured = configureDriver();
  Serial.println(isDriverConfigured ? "✅ TMC2209 設定完成" : "⚠️ TMC2209 設定未確認 (VM 未通電或 UART 接線問題)，稍後自動重試");

  // 優先權 2 高於 loop() (1)，loop() 忙碌時也能準時執行
  isSafetyTaskRunning = xTaskCreatePinnedToCore(safetyTask, "safety", 6144, NULL, 2, NULL, 1) == pdPASS;
  if (!isSafetyTaskRunning) Serial.println("⛔ Safety task could not be created -> START disabled");

  WiFi.softAP(ap_ssid, ap_password);
  server.on("/", handleRoot);
  // 除了主頁 (只讀取數值) 與 /diag (自行上鎖) 以外，都在鎖內處理、解鎖後才送出回應
  server.on("/api",    [] { handleLocked(handleAPI); });
  server.on("/status", [] { handleLocked(handleStatus); });
  server.on("/sg",     [] { handleLocked(handleSgHistory); });
  server.on("/start",  [] { handleLocked(handleStart); });
  server.on("/stop",   [] { handleLocked(handleStop); });
  server.on("/diag",   handleDiag);  // 自行在讀 UART 時上鎖
  server.begin();

  ArduinoOTA.setHostname("ESP32-TMC2209-Control"); 
  ArduinoOTA.setPassword(SECRET_OTA_PASSWORD);              

  ArduinoOTA.onStart([]() {
    CtrlLock l;
    isRunning = false;                 // 避免安全監控任務在更新期間又重新啟動馬達
    isMicrostepChangePending = false;
    clearTimer();
    if (stepper) stepper->stopMove();
    Serial.println("Start updating firmware...");
  });

  ArduinoOTA.begin(); 
}

// 安全監控任務：每 10 ms 執行一次
void safetyTick() {
  static unsigned long lastCheck = 0;
  static unsigned long lastFastCheck = 0;
  static uint8_t gstatFailCount = 0;  // 轉動中連續讀不到 GSTAT 的次數

  // 轉動中每 100 ms 只讀 GSTAT：驅動器斷電又恢復時，馬達會突然加速，不能等每秒的完整檢查
  if (!stepper || !stepper->isRunning()) {
    gstatFailCount = 0;
  } else if (millis() - lastFastCheck >= 100) {
    lastFastCheck = millis();
    uint8_t g;
    if (!readGstat(g)) {
      // 讀不到就無法知道驅動器是否重新上電過，連續 5 次 (約 0.5 秒) 就停機；單次雜訊不算
      if (++gstatFailCount >= 5) {
        isDriverConfigured = false;  // 通訊恢復後由完整檢查重寫設定
        faultStop(DRIVER_COMM_LOST_MSG);
      }
    } else {
      gstatFailCount = 0;
      if (g & 0x01) {
        // 設定已回到出廠值 (微步變成 1/8，同樣的脈衝會快 2 ~ 8 倍)：立即停止，之後由完整檢查重寫設定
        isDriverConfigured = false;
        faultStop(DRIVER_POWER_LOST_MSG);
      } else if (g & 0x02) {
        // 晶片已因過熱或短路自行關閉輸出：先讀細項 (馬達停止、驅動器停用後旗標可能消失)，
        // 讀不到細項也一樣停機。旗標留到下次 START 才清除
        checkTMC2209Temperature();
        lastCheck = millis();  // 同一輪不再重複做完整檢查，否則 UART 失敗次數會多算
        faultStop(isDriverFault ? faultMessage : String(DRIVER_SHUTDOWN_MSG));
      }
    }
  }

  monitorStall();

  if (isMicrostepChangePending && stepper != NULL && !stepper->isRunning()) {
    isMicrostepChangePending = false;
    applyDriverMode(pendingMicrostep, pendingSpread);  // 發現斷電或設定失敗時會取消運轉
    if (isRunning) applySpeedAndRun();
  }

  if (millis() - lastCheck >= 1000) {
    lastCheck = millis();
    checkTMC2209Temperature();
    if (isDriverFault && (isRunning || (stepper && stepper->isRunning()))) {
      faultStop(faultMessage);
      Serial.println("⛔ " + faultMessage + " -> motor stopped");
    }
  }

  if (isTimerExpired()) stopMotor();
}

void safetyTask(void *) {
  for (;;) {
    {
      CtrlLock lock;
      safetyTick();
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void loop() {
  ArduinoOTA.handle();
  server.handleClient();  // 可能因慢速連線卡住，所以安全監控不放在這裡
  CtrlLock lock;
  saveSettingsIfDue();
}
