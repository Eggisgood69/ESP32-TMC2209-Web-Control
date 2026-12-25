#ifndef INDEX_HTML_H
#define INDEX_HTML_H

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1.0'><title>TMC2209 Control Panel</title>
<style>
:root {
  --bg-dark: #09090b;
  --card-bg: rgba(24, 24, 27, 0.65);
  --border-light: rgba(255, 255, 255, 0.08);
  --accent-cyan: #00f2fe;
  --accent-blue: #4facfe;
  --accent-green: #2ed553;
  --accent-purple: #a855f7;
  --accent-red: #ff453a;
}

body {
  font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
  background: var(--bg-dark);
  background-image: 
    radial-gradient(at 0% 0%, rgba(0, 242, 254, 0.12) 0px, transparent 50%),
    radial-gradient(at 100% 100%, rgba(46, 213, 83, 0.1) 0px, transparent 50%);
  color: #f4f4f5; margin: 0; padding: 20px 15px;
  display: flex; justify-content: center; align-items: center; min-height: 100vh;
  box-sizing: border-box;
}

.card {
  background: var(--card-bg);
  backdrop-filter: blur(30px); -webkit-backdrop-filter: blur(30px);
  width: 100%; max-width: 400px; padding: 24px;
  border-radius: 28px;
  border: 1px solid var(--border-light);
  box-shadow: 0 30px 60px rgba(0, 0, 0, 0.6), inset 0 1px 0 rgba(255, 255, 255, 0.1);
  box-sizing: border-box;
  overflow: hidden; 
}

h2 {
  font-size: 22px; font-weight: 700; margin: 0 0 15px 0; text-align: center;
  letter-spacing: -0.5px;
  background: linear-gradient(135deg, #ffffff 30%, #a1a1aa 100%);
  -webkit-background-clip: text; -webkit-text-fill-color: transparent;
}

.row { display: flex; justify-content: space-between; align-items: center; margin: 10px 0; }
.label-text { font-size: 13px; color: #71717a; font-weight: 600; text-transform: uppercase; letter-spacing: 0.5px; margin-bottom: 8px; display: block;}

.diag-grid {
  display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; margin-bottom: 18px;
}
.diag-item {
  background: rgba(0, 0, 0, 0.3); border: 1px solid var(--border-light);
  padding: 8px 4px; border-radius: 12px; text-align: center;
}
.diag-title { font-size: 10px; color: #71717a; font-weight: 600; text-transform: uppercase; margin-bottom: 4px; }
.diag-val { font-size: 11px; font-weight: 700; }
.status-on { color: var(--accent-green); }
.status-wait { color: #ffb703; }
.live-val { font-size: 14px; font-weight: 600; color: #f4f4f5; }
.status-alarm { color: var(--accent-red); }
.wiring-alert { display: none; padding: 10px 12px; border-radius: 14px; font-size: 14px; font-weight: 600; text-align: center; margin-bottom: 12px; }
.wiring-alert.warn { display: block; background: rgba(255,183,3,0.1); color: #ffb703; border: 1px solid rgba(255,183,3,0.45); }
.wiring-alert.fault { display: block; background: rgba(255,69,58,0.1); color: var(--accent-red); border: 1px solid rgba(255,69,58,0.5); }
.stall-alert { display: none; background: rgba(255,69,58,0.1); color: var(--accent-red); border: 1px solid rgba(255,69,58,0.5); padding: 10px 12px; border-radius: 14px; font-size: 14px; font-weight: 600; text-align: center; margin-bottom: 12px; }
.status-off { color: #52525b; }
.mode-stealth { color: var(--accent-cyan); }
.mode-spread { color: var(--accent-purple); }

button { width: 100%; padding: 16px; margin: 10px 0; font-size: 17px; font-weight: 600; border-radius: 18px; border: none; color: white; cursor: pointer; transition: all 0.25s ease; }
.btn-start { background: linear-gradient(135deg, #2ed553, #10b981); box-shadow: 0 8px 25px rgba(46, 213, 83, 0.25); }
button:disabled { opacity: 0.5; cursor: default; }
/* 斷線時畫面上的數值是舊的，調暗以免誤認為即時狀態 */
.offline .diag-grid, .offline .stat-grid { opacity: 0.3; }
.btn-stop { background: linear-gradient(135deg, #ff453a, #f43f5e); box-shadow: 0 8px 25px rgba(255, 69, 58, 0.25); }

.toggle-group { display: flex; background: rgba(0, 0, 0, 0.4); padding: 4px; border-radius: 16px; border: 1px solid var(--border-light); margin-bottom: 18px; }
.toggle-btn {
  flex: 1; padding: 12px 6px; white-space: nowrap; font-size: 14px; font-weight: 600; color: #a1a1aa; border: none; background: transparent; border-radius: 12px; cursor: pointer; transition: 0.25s; text-align: center; margin: 0;
}
.toggle-btn.active { background: rgba(255, 255, 255, 0.1); color: #ffffff; border: 1px solid rgba(255,255,255,0.1); }

.rpm-display { font-size: 52px; font-weight: 800; text-align: center; margin: 5px 0; background: linear-gradient(135deg, var(--accent-cyan), var(--accent-blue)); -webkit-background-clip: text; -webkit-text-fill-color: transparent; }
.rpm-unit { font-size: 16px; color: #71717a; font-weight: 500; }

.speed-ctrl-row { display: flex; align-items: center; gap: 12px; margin: 20px 0 25px 0; }
.btn-adjust { background: rgba(255,255,255,0.05); border: 1px solid rgba(255,255,255,0.15); color: white; width: 40px; height: 40px; border-radius: 12px; font-size: 22px; font-weight: 400; cursor: pointer; display: flex; justify-content: center; align-items: center; padding: 0; margin: 0; box-shadow: none; transition: 0.15s; }
.btn-adjust:active { background: rgba(0, 242, 254, 0.3); border-color: var(--accent-cyan); transform: scale(0.95); }

.slider { -webkit-appearance: none; flex: 1; height: 6px; border-radius: 3px; background: rgba(255, 255, 255, 0.1); outline: none; margin: 0; }
.slider::-webkit-slider-thumb {
  -webkit-appearance: none; width: 26px; height: 26px; border-radius: 50%; background: #ffffff; cursor: pointer;
  box-shadow: 0 0 15px var(--accent-cyan); border: 2px solid var(--accent-cyan); transition: transform 0.15s ease;
}
.slider:active::-webkit-slider-thumb { transform: scale(1.15); }

.rpm-input-row { display: flex; align-items: center; justify-content: center; gap: 10px; margin: -10px 0 4px 0; }
.rpm-input-row input[type='number'] {
  width: 90px; box-sizing: border-box; padding: 8px 6px; font-size: 16px; font-weight: 600;
  background: rgba(0, 0, 0, 0.3); color: #ffffff; border: 1px solid var(--border-light); border-radius: 12px;
  text-align: center; outline: none; transition: 0.25s;
}
.rpm-input-row input[type='number']:focus { border-color: var(--accent-cyan); background: rgba(0,0,0,0.5); }
.preset-row { display: flex; gap: 8px; }
.preset-btn {
  flex: 1; margin: 0; padding: 10px 0; font-size: 15px; font-weight: 600; border-radius: 12px;
  background: rgba(255,255,255,0.05); border: 1px solid rgba(0,242,254,0.25); color: var(--accent-cyan);
  user-select: none; -webkit-user-select: none; -webkit-touch-callout: none; touch-action: manipulation;
}
.preset-btn:active { background: rgba(0, 242, 254, 0.2); transform: scale(0.97); }
.rpm-input-err { min-height: 18px; font-size: 13px; color: var(--accent-red); text-align: center; margin-bottom: 14px; }
.timer-container { display: flex; gap: 8px; width: 100%; box-sizing: border-box; }
.timer-container input[type='number'] {
  flex: 1 1 0; width: 0; min-width: 0; box-sizing: border-box; padding: 10px 2px;
  font-size: 14px; font-weight: 600; background: rgba(0, 0, 0, 0.3);
  color: #ffffff; border: 1px solid var(--border-light); border-radius: 12px;
  text-align: center; outline: none; transition: 0.25s;
}
.timer-container input[type='number']:focus { border-color: var(--accent-cyan); background: rgba(0,0,0,0.5); }
.status-badge { padding: 4px 12px; border-radius: 20px; font-weight: 600; font-size: 13px; }
.badge-run { background: rgba(46, 213, 83, 0.15); color: var(--accent-green); border: 1px solid rgba(46, 213, 83, 0.3); }
.badge-stop { background: rgba(255, 69, 58, 0.15); color: var(--accent-red); border: 1px solid rgba(255, 69, 58, 0.3); }
.badge-wait { background: rgba(255,183,3,0.12); color: #ffb703; border: 1px solid rgba(255,183,3,0.4); }
.temp-box { background: rgba(255,255,255,0.02); color: var(--accent-green); padding: 12px; border-radius: 16px; font-size: 14px; font-weight: 600; text-align: center; border: 1px solid rgba(46,213,83,0.2); margin-bottom: 15px; }
.temp-box.temp-warn { color: #ffb703; border-color: rgba(255,183,3,0.35); }
.temp-box.temp-fault { color: var(--accent-red); border-color: rgba(255,69,58,0.5); background: rgba(255,69,58,0.08); }
.ms-badge { background: rgba(255,255,255,0.05); color: var(--accent-cyan); border: 1px solid rgba(0,242,254,0.2); padding: 2px 10px; border-radius: 8px; font-size: 13px; }
hr { border: 0; border-top: 1px solid var(--border-light); margin: 20px 0; }
.fw-ver { font-size: 11px; color: #52525b; text-align: center; margin-top: 18px; }

/* 即時數值：手機上 2x2 排列，比一行一項短很多 */
.stat-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin: 12px 0 4px 0; }
.stat { background: rgba(0, 0, 0, 0.3); border: 1px solid var(--border-light); padding: 8px 10px; border-radius: 12px; }
.stat .live-val, .stat .ms-badge { display: inline-block; margin-top: 2px; }

/* 版面 (RWD)：手機單欄、各區塊以分隔線隔開；平板兩欄；電腦三欄 */
.layout { display: grid; grid-template-columns: 1fr; }
.panel + .panel { border-top: 1px solid var(--border-light); margin-top: 20px; padding-top: 20px; }
.settings > summary { cursor: pointer; list-style: none; margin-bottom: 0; }
.settings > summary::-webkit-details-marker { display: none; }
.settings > summary::after { content: ' \25B8'; }
.settings[open] > summary { margin-bottom: 14px; }
.settings[open] > summary::after { content: ' \25BE'; }
.settings-grid { display: grid; grid-template-columns: 1fr; gap: 20px; }

/* 設定欄位：輸入框與單位放在同一個框內，說明文字靠左緊貼在下方 */
.field .label-text { margin-bottom: 6px; }
.field-input {
  display: flex; align-items: center; gap: 8px; padding: 0 14px;
  background: rgba(0, 0, 0, 0.3); border: 1px solid var(--border-light); border-radius: 12px; transition: 0.25s;
}
.field-input:focus-within { border-color: var(--accent-cyan); background: rgba(0, 0, 0, 0.5); }
.field-input input {
  flex: 1; min-width: 0; padding: 11px 0; font-size: 16px; font-weight: 600;
  background: transparent; color: #ffffff; border: none; outline: none;
}
.field-input input:disabled { color: #71717a; }
.field-unit { font-size: 13px; color: #71717a; font-weight: 600; }
.field-hint { font-size: 12px; color: #71717a; line-height: 1.45; margin-top: 6px; }
.field-warn { color: #ffb703; }
.field-err { font-size: 12px; color: var(--accent-red); margin-top: 6px; }
.field-err:empty { display: none; }

@media (min-width: 720px) {
  body { padding: 32px 24px; }
  .card { max-width: 860px; padding: 28px; }
  h2 { font-size: 24px; margin-bottom: 20px; }
  /* 同一列的面板等高，START/STOP 按鈕固定在狀態面板底部 */
  .layout { grid-template-columns: 1fr 1fr; gap: 20px; align-items: stretch; }
  .panel { background: rgba(0, 0, 0, 0.18); border: 1px solid var(--border-light); border-radius: 20px; padding: 20px; display: flex; flex-direction: column; }
  #action_btn_area { margin-top: auto; }
  .panel + .panel { border-top: 1px solid var(--border-light); margin-top: 0; padding-top: 20px; }
  .panel:last-child { grid-column: 1 / -1; }
  .settings-grid { grid-template-columns: 1fr 1fr; gap: 24px; }
  .settings > summary { pointer-events: none; }
  .settings > summary::after, .settings[open] > summary::after { content: none; }
}

@media (min-width: 1100px) {
  .card { max-width: 1180px; }
  .layout { grid-template-columns: 1fr 1fr 0.8fr; }
  .panel:last-child { grid-column: auto; }
  .settings-grid { grid-template-columns: 1fr; }
}
</style>

<script>
var lastState = null;
var currentRpmVal = 60.0;

// 【重點修正】：網頁載入時，自動抓取 ESP32 記憶的當前轉速，並同步更新拉桿位置
document.addEventListener("DOMContentLoaded", function() {
  let savedRpm = parseFloat(document.getElementById("rpm_txt").innerText);
  if(!isNaN(savedRpm)) setRpm(savedRpm, false);

  // 還原 ESP32 記憶的轉向與計時器設定 (由 handleRoot 填入)
  var st = {/*SERVER_STATE*/};
  if (st.dir === 1 || st.dir === -1) showDirection(st.dir);
  ['t_h', 't_m', 't_s'].forEach(function(k) {
    if (st[k] > 0) document.getElementById(k).value = st[k];
    dev[k] = document.getElementById(k).value;
  });
  dev.rpm = currentRpmVal; dev.dir = st.dir;
  if (st.ma > 0) { dev.ma = st.ma; revertField('ma'); }
  if (st.ramp > 0) { dev.ramp = st.ramp; revertField('ramp'); }
  // 按住拉桿期間不讓 /status 的同步把它拉回去 (放開的事件可能發生在拉桿外，所以聽整個視窗)
  document.getElementById('rpm_slider').addEventListener('pointerdown', function(){ sliderHeld = true; });
  ['pointerup', 'pointercancel'].forEach(function(e){ window.addEventListener(e, function(){ sliderHeld = false; }); });
  // 平板/電腦畫面夠大，進階設定直接展開 (CSS 也會讓標題不能點，避免被收合)
  var wide = window.matchMedia('(min-width: 720px)');
  var openIfWide = function(){ if (wide.matches) document.getElementById('settings_box').open = true; };
  openIfWide();
  wide.addEventListener('change', openIfWide);
  if (Array.isArray(st.presets)) st.presets.forEach(function(v, i){ setPresetLabel(i, v); });
  // 用 ESP32 帶來的狀態先畫出按鈕，不必等第一次輪詢
  if (typeof st.run === 'boolean') {
    renderRunState(st.run ? 'run' : st.moving ? 'stopping' : 'stop');
    lastState = st.run;
    document.getElementById('ma_input').disabled = st.run || st.moving === true;
  }
});

// 常用轉速快捷鍵：點一下套用，長按 0.7 秒把目前轉速存進這個按鈕
var presetVals = [30, 60, 150];
var presetTimer = null, presetLongPressed = false;

function setPresetLabel(i, v) {
  presetVals[i] = v;
  document.getElementById('preset_' + i).innerText = (v < 10) ? Number(v).toFixed(1) : Math.round(v);
}

function presetDown(i) {
  presetLongPressed = false;
  presetTimer = setTimeout(function() {
    presetLongPressed = true;
    var v = currentRpmVal;
    var hint = document.getElementById('preset_hint');
    var done = function(text) {
      hint.innerText = text;
      setTimeout(function(){ hint.innerText = 'Tap to apply · Long-press to save current speed'; }, 3000);
    };
    queueSetting('p' + i, 'preset=' + i + '&set=' + v, function() {
      setPresetLabel(i, v);
      done('Saved ' + document.getElementById('preset_' + i).innerText + ' RPM to this button');
    }, done);
  }, 700);
}

function presetUp(i) {
  clearTimeout(presetTimer);
  if (!presetLongPressed) setRpm(presetVals[i], true);
}

function presetCancel() { clearTimeout(presetTimer); presetLongPressed = true; }

// 實測：800 mA 以下可在 1~2 秒內停機；1000 mA 仍會觸發卡住偵測，但要卡得較緊、較久
function showStallHint(ma) {
  document.getElementById('ma_stall_hint').style.display = (ma > 800) ? 'block' : 'none';
}

function handleCurrentInput(el) {
  let v = parseInt(el.value, 10);
  if (isNaN(v) || v < 200 || v > 1200) {
    rejectInput('ma', 'Enter a current between 200 and 1200 mA');
    return;
  }
  sendSetting('ma', v);
}

// 加減速時間 (秒)：運轉中也可修改，ESP32 會立即套用
function handleRampInput(el) {
  let v = parseFloat(el.value);
  if (isNaN(v) || v < 0.2 || v > 10) {
    rejectInput('ramp', 'Enter a ramp time between 0.2 and 10 s');
    return;
  }
  v = Math.round(v * 10) / 10;
  el.value = v;
  sendSetting('ramp', v);
}

// 限制在 0.1~450；10 RPM 以下保留一位小數，以上取整數
function normalizeRpm(rpm) {
  rpm = Math.min(450, Math.max(0.1, rpm));
  return (rpm < 10) ? Math.round(rpm * 10) / 10 : Math.round(rpm);
}

// 同步更新數字、拉桿位置、輸入框，並視需要送出
function setRpm(rpm, doSend) {
  currentRpmVal = normalizeRpm(rpm);
  // 反向推算非線性拉桿的位置 (0~100)
  let x = Math.cbrt((currentRpmVal - 0.1) / 449.9);
  document.getElementById('rpm_slider').value = (x * 100).toFixed(1);
  // 從裝置同步時，不覆蓋使用者正在輸入的內容
  let inputEl = document.getElementById('rpm_input');
  if (doSend || document.activeElement !== inputEl) inputEl.value = currentRpmVal;
  updateRpmUI(currentRpmVal);
  if (doSend) sendSetting('rpm', currentRpmVal);
}

function handleRpmInput(el) {
  let v = parseFloat(el.value);
  if (isNaN(v) || v < 0.1 || v > 450) {  // 超出範圍就拒絕：多打一個 0 (4500) 不能直接變成 450 RPM
    rejectInput('rpm', 'Enter a speed between 0.1 and 450. Speed was not changed.');
    return;
  }
  setRpm(v, true);
}

function handleTimerInput(k, el) {
  if (el.validity && el.validity.badInput) {  // 例如 "5e"：瀏覽器回傳空字串，直接送出會把倒數清掉
    rejectInput(k, 'Timer values must be whole numbers');
    return;
  }
  sendSetting(k, el.value);
}

// 所有請求共用：一定會在逾時內回報結果 (走出 Wi-Fi 範圍時瀏覽器可能很久都不回報失敗)。
// done(ok, 狀態碼, 內容, 是否逾時)；狀態碼 0 = 沒收到回應
function request(url, timeoutMs, done) {
  var x = new XMLHttpRequest();
  x.open('GET', url, true);
  x.timeout = timeoutMs;
  x.onload = function(){ done(x.status === 200, x.status, x.responseText, false); };
  x.onerror = function(){ done(false, 0, '', false); };
  x.ontimeout = function(){ done(false, 0, '', true); };
  x.send();
}

// 裝置目前的設定 (由 /status 同步，含其他分頁的修改)：修改失敗時把畫面改回這些值
var dev = { rpm: 60, dir: 1, t_h: '', t_m: '', t_s: '', ma: 0, ramp: 0 };
var TIMER_KEYS = { t_h: 1, t_m: 1, t_s: 1 };
var FIELD_ERR = { rpm: 'rpm_input_err', dir: 'dir_err', t_h: 't_err', t_m: 't_err', t_s: 't_err', ma: 'ma_err', ramp: 'ramp_err' };
var rpmDragUntil = 0, sliderHeld = false;
var unresolved = {};  // 沒存成功、還沒更正的設定：下一次按 START 時先提醒，不直接用舊設定啟動

function setFieldErr(k, text) { document.getElementById(FIELD_ERR[k]).innerText = text; }

function revertField(k) {
  if (k === 'rpm') {
    setRpm(dev.rpm, false);
    document.getElementById('rpm_input').value = currentRpmVal;
  } else if (k === 'dir') showDirection(dev.dir);
  else if (k === 'ma') { if (dev.ma > 0) { document.getElementById('ma_input').value = dev.ma; showStallHint(dev.ma); } }
  else if (k === 'ramp') { if (dev.ramp > 0) document.getElementById('ramp_input').value = dev.ramp; }
  else document.getElementById(k).value = dev[k];
}

function rejectInput(k, text) {
  unresolved[k] = true;
  revertField(k);
  setFieldErr(k, text);
}

// 設定一次只送一筆，同一項目只留最新值：避免連按時先送的後到，把新設定蓋回舊值
var settingQueue = [], settingBusy = null;
function settingPending(k) {
  if (!k) return settingBusy !== null || settingQueue.length > 0;
  return settingBusy === k || settingQueue.some(function(q){ return q.key === k; });
}
function queueSetting(key, query, ok, fail) {
  settingQueue = settingQueue.filter(function(q){ return q.key !== key; });
  settingQueue.push({ key: key, query: query, ok: ok, fail: fail });
  pumpSettings();
}
function pumpSettings() {
  if (settingBusy !== null || settingQueue.length === 0) return;
  var q = settingQueue.shift();
  settingBusy = q.key;
  // 裝置一次只服務一個連線，被別的連線擋住時最多約 5 秒，逾時要比它長
  request('/api?' + q.query, 6000, function(ok, status, text) {
    settingBusy = null;
    settingEpoch++;  // 這之前送出的 /status 可能帶著舊設定，不採用其中的設定值
    if (ok) q.ok();
    else {
      q.fail(status ? text : 'No reply from the device. This change may not be saved.');
      // 連線中斷時後面排隊的也送不出去，一併回報失敗，不要之後才突然生效
      if (!status) settingQueue.splice(0).forEach(function(r){ r.fail('No reply from the device. This change was not sent.'); });
    }
    pumpSettings();
    refreshStatus();
  });
}
function sendSetting(k, v) {
  setFieldErr(k, '');
  queueSetting(k, k + '=' + encodeURIComponent(v), function() {
    dev[k] = v;
    delete unresolved[k];
    if (k === 'ma') showStallHint(v);
  }, function(text) {
    unresolved[k] = true;
    if (!settingPending(k)) revertField(k);
    setFieldErr(k, text);
  });
}

function showDirection(dir) {
  document.getElementById('btn_cw').classList.toggle('active', dir === 1);
  document.getElementById('btn_ccw').classList.toggle('active', dir === -1);
}

function setDirection(dir) {
  showDirection(dir);
  sendSetting('dir', dir);
}

function handleSlider(sliderVal, isChange) {
  let x = parseFloat(sliderVal) / 100.0;
  currentRpmVal = normalizeRpm(0.1 + 449.9 * Math.pow(x, 3));
  rpmDragUntil = Date.now() + 2000;  // 拖曳中 (尚未放開) 也不要被同步蓋掉
  updateRpmUI(currentRpmVal);
  document.getElementById('rpm_input').value = currentRpmVal;
  if (isChange) {
    sendSetting('rpm', currentRpmVal);
  }
}

function tuneRpm(direction) {
  let step = (currentRpmVal < 10) ? 0.1 : 1.0;
  setRpm(currentRpmVal + direction * step, true);
}

function updateRpmUI(rpm) {
  document.getElementById("rpm_txt").innerText = (rpm < 10) ? rpm.toFixed(1) : Math.round(rpm);
}

function setActionMsg(text) {
  var el = document.getElementById('action_msg');
  el.innerText = text;
  el.className = 'wiring-alert' + (text ? ' fault' : '');
}
function setActionBtn(text, disabled) {
  var btn = document.querySelector('#action_btn_area button');
  if (btn) { btn.innerText = text; btn.disabled = disabled; }
}

// STOP：沒收到確認就明確警告並自動重送 (最多 30 秒)，期間仍可手動再按
// 每次按下用一個新編號，重送沿用同一個：裝置已處理過的編號不會再停一次，
// 所以回覆遺失時，重送不會停掉別人之後重新啟動的馬達
var stopUntil = 0, stopId = 0, stopInFlight = false, stopRetryTimer = null;
function pressStop() {
  stopUntil = Date.now() + 30000;
  stopId = 1 + Math.floor(Math.random() * 4294967294);
  runEpoch++;  // 按下之前送出的 /status 不能當成「已停止」的確認
  // 還在排隊的倒數不再送出，否則會在 STOP 清除倒數之後又寫回去
  settingQueue = settingQueue.filter(function(q){ return !(q.key in TIMER_KEYS); });
  sendStop();
}
function retryStop() {
  if (Date.now() < stopUntil) sendStop();  // 分頁在背景被暫停過久時，不再送出過期的 STOP
  else if (stopUntil) setActionMsg('STOP not confirmed. Press STOP again. If the motor keeps turning, switch off the 24 V supply.');
}
function sendStop() {
  if (stopInFlight) return;
  clearTimeout(stopRetryTimer);
  stopInFlight = true;
  setActionBtn('SENDING STOP...', false);
  request('/stop?id=' + stopId, 3000, function(ok) {
    stopInFlight = false;
    runEpoch++;
    if (ok) {
      stopDone();
      renderRunState('stopping');  // 先不顯示 START，等 /status 確認脈衝已停
    } else if (stopUntil) {
      setActionBtn('\u25A0 STOP MOTOR', false);
      var retry = Date.now() < stopUntil;
      setActionMsg('STOP not confirmed' + (retry ? ', retrying...' : '. Press STOP again.') +
                   ' If the motor keeps turning, switch off the 24 V supply.');
      if (retry) stopRetryTimer = setTimeout(retryStop, 500);
    }
    refreshStatus();
  });
}
function stopDone() {
  if (!stopUntil) return;
  stopUntil = 0;
  clearTimeout(stopRetryTimer);
  setActionMsg('');
}

// START 不帶轉速：裝置使用自己目前的目標轉速。
// 剛改的設定要先確認存進裝置才啟動，否則可能用舊轉速、或沒有倒數就開始轉
var startBusy = false, devStops = 0;
function pressStart() {
  if (startBusy) return;
  startBusy = true;
  var stopsAtPress = devStops;
  var deadline = Date.now() + 4000;  // 設定太久沒存好就放棄，不要隔很久才突然啟動
  // 手機上點按鈕時輸入框不一定會失去焦點，主動觸發，讓還沒送出的輸入先送出
  if (document.activeElement && document.activeElement.blur) document.activeElement.blur();
  setActionMsg('');
  setActionBtn('STARTING...', true);
  (function waitSettings() {
    if (uiMode !== 'stop') { startBusy = false; return; }  // 等待期間斷線或別處已啟動
    if (Date.now() > deadline) {
      startRefused('Motor not started: settings are still being saved. Press START again in a moment.');
      return;
    }
    if (settingPending()) { setTimeout(waitSettings, 50); return; }
    if (Object.keys(unresolved).length) {
      unresolved = {};  // 提醒一次；再按 START 代表確認使用畫面上的值
      startRefused('Motor not started: a setting was not saved. Check the values shown, then press START again to use them.');
      return;
    }
    // 帶上按下 START 時的 STOP 次數：別的手機剛按過 STOP (倒數也被清除) 時，裝置會拒絕這次啟動
    request('/start?stops=' + stopsAtPress, 3000, function(ok, status, text) {
      startBusy = false;
      runEpoch++;
      if (ok) renderRunState('run');
      else if (status) startRefused('Cannot start motor: ' + text);
      else {
        // 裝置可能已收到：當成狀態不明，提供 STOP 而不是 START
        setActionMsg('START not confirmed. Check whether the motor is turning.');
        renderRunState('unknown');
      }
      refreshStatus();
    });
  })();
}
function startRefused(text) {
  startBusy = false;
  setActionMsg(text);
  if (uiMode === 'stop') setActionBtn('\u25B6 START MOTOR', false);
}

// 依狀態切換按鈕與狀態標籤：
// run = 運轉中，stopping = 減速中 (不能按 START)，stop = 已停止，unknown = 斷線 (保留 STOP 可按)
var uiMode = null;
function renderRunState(mode) {
  if (mode === uiMode) return;
  var prev = uiMode;
  uiMode = mode;
  var stopBtn = "<button class='btn-stop' onclick='pressStop()'>&#9632; STOP MOTOR</button>";
  document.getElementById('action_btn_area').innerHTML = {
    run: stopBtn,
    unknown: stopBtn,
    stopping: "<button class='btn-stop' disabled>STOPPING...</button>",
    stop: "<button class='btn-start' onclick='pressStart()'>&#9654; START MOTOR</button>"
  }[mode];
  document.getElementById('status_box').innerHTML = {
    run: "<span class='status-badge badge-run'>&#9654; RUNNING</span>",
    unknown: "<span class='status-badge badge-wait'>UNKNOWN</span>",
    stopping: "<span class='status-badge badge-wait'>STOPPING</span>",
    stop: "<span class='status-badge badge-stop'>&#9632; STOPPED</span>"
  }[mode];
  // START 剛出現在 STOP 原本的位置時先停用 1 秒，避免連點 STOP 變成重新啟動
  if (mode === 'stop' && prev !== null) {
    var btn = document.querySelector('#action_btn_area button');
    btn.disabled = true;
    setTimeout(function(){ if (!startBusy) btn.disabled = false; }, 1000);
  }
}

// 輪詢 /status；上一個請求還沒回來就跳過，避免請求堆積
var statusInFlight = false, runEpoch = 0, settingEpoch = 0, connFails = 0;
function refreshStatus() {
  if (statusInFlight) return;
  statusInFlight = true;
  var runAt = runEpoch, settingAt = settingEpoch;
  request('/status', 3000, function(ok, status, text, timedOut) {
    statusInFlight = false;
    var o = null;
    if (ok) { try { o = JSON.parse(text); } catch (e) {} }
    if (o) {
      connFails = 0;
      if (runAt !== runEpoch) { refreshStatus(); return; }  // 送出後按過 START/STOP，重新讀取
      document.body.classList.remove('offline');
      applyStatus(o, settingAt === settingEpoch);  // 期間改過設定時，只採用運轉狀態
    } else if (++connFails >= 2 || timedOut) showOffline();
  });
}
function showOffline() {
  var tempEl = document.getElementById('temp_disp');
  tempEl.innerText = '⚪ Connection lost, retrying...';
  tempEl.className = 'temp-box temp-fault';
  document.body.classList.add('offline');
  renderRunState('unknown');
}

document.addEventListener("DOMContentLoaded", function() {
  refreshStatus();
  // 運轉與減速中每 250 ms 更新 (卡住偵測、電流等即時數值)，停止時每 1 秒，減少不必要的請求
  (function scheduleStatus() {
    setTimeout(function() { refreshStatus(); scheduleStatus(); }, (uiMode === 'run' || uiMode === 'stopping') ? 250 : 1000);
  })();
});

function applyStatus(o, settingsFresh) {
    if (typeof o.stops === 'number') devStops = o.stops;
    // 同步裝置目前的設定 (其他分頁或手機改過時，本頁也跟著更新)；
    // 還在送出、正在拖拉或輸入中的項目不同步，避免打斷操作
    var idle = function(k, id) { return !settingPending(k) && document.activeElement !== document.getElementById(id); };
    if (settingsFresh) {
    if (typeof o.rpm === 'number') {
      dev.rpm = o.rpm;
      if (!settingPending('rpm') && !sliderHeld && Date.now() > rpmDragUntil) {
        if (Math.abs(o.rpm - currentRpmVal) >= 0.05) setRpm(o.rpm, false);
        // 輸入框在編輯中會跳過同步，離開後要另外補上
        var rpmEl = document.getElementById('rpm_input');
        if (idle('rpm', 'rpm_input') && parseFloat(rpmEl.value) !== currentRpmVal) rpmEl.value = currentRpmVal;
      }
    }
    if (o.dir === 1 || o.dir === -1) {
      dev.dir = o.dir;
      if (!settingPending('dir')) showDirection(o.dir);
    }
    if (o.ma > 0) { dev.ma = o.ma; if (idle('ma', 'ma_input')) revertField('ma'); }
    if (o.ramp > 0) { dev.ramp = o.ramp; if (idle('ramp', 'ramp_input')) revertField('ramp'); }
    if (Array.isArray(o.presets)) o.presets.forEach(function(v, i){ if (!settingPending('p' + i)) setPresetLabel(i, v); });
    ['t_h', 't_m', 't_s'].forEach(function(k) {
      if (o[k] === undefined) return;
      dev[k] = o[k] > 0 ? String(o[k]) : '';
      if (idle(k, k)) revertField(k);
    });
    }

    document.getElementById('t_disp').innerText = o.timer;
    var tempEl = document.getElementById('temp_disp');
    tempEl.innerText = o.temp;
    tempEl.className = 'temp-box' + (o.temp_level === 2 ? ' temp-fault' : o.temp_level === 1 ? ' temp-warn' : '');
    document.getElementById('ms_disp').innerText = "1 / " + o.microstep;
    
    var intpEl = document.getElementById('diag_intp');
    intpEl.innerText = o.intpol ? "256 ON" : "OFF";
    intpEl.className = "diag-val " + (o.intpol ? "status-on" : "status-off");


    var modeEl = document.getElementById('diag_mode');
    modeEl.innerText = o.mode;
    modeEl.className = "diag-val " + (o.mode === "StealthChop" ? "mode-stealth" : "mode-spread");

    // 卡住偵測：監測中顯示目前負載讀值相對正常運轉的百分比 (越低代表越吃力)
    var stallEl = document.getElementById('diag_stall');
    if (o.stall === 'armed') {
      // 用 ESP32 停機判斷同一個值 (最近 6 次中第 3 低)，比單次讀值穩定，可直接對照 35% 門檻
      var pct = (typeof o.sg_pct === 'number' && o.sg_pct >= 0) ? o.sg_pct : Math.round(o.sg * 100 / Math.max(o.sg_base, 1));
      stallEl.innerText = 'ON ' + pct + '%';
      stallEl.className = 'diag-val status-on';
    } else if (o.stall === 'wait') {
      stallEl.innerText = 'CALIBRATING';
      stallEl.className = 'diag-val status-wait';
    } else if (o.stall === 'stall') {
      stallEl.innerText = 'STALLED';
      stallEl.className = 'diag-val status-alarm';
    } else {
      stallEl.innerText = 'OFF';
      stallEl.className = 'diag-val status-off';
    }
    document.getElementById('stall_alert').style.display = (o.stall === 'stall') ? 'block' : 'none';

    // 實際電流 (運轉中才有) 與本次運轉的最小負載餘裕：越接近 35% 代表越接近卡住門檻
    document.getElementById('cur_disp').innerText = (o.running && o.cur_ma > 0) ? (o.cur_ma + ' mA') : '—';
    var mEl = document.getElementById('margin_disp');
    if (o.sg_min >= 0) {
      mEl.innerText = o.sg_min + '%';
      mEl.style.color = o.sg_min < 35 ? 'var(--accent-red)' : o.sg_min < 50 ? '#ffb703' : 'var(--accent-green)';
    } else {
      mEl.innerText = '—';
      mEl.style.color = '';
    }

    // 上次故障停機的原因：故障解除後仍保留，直到下次按 START (和目前的接線警告相同時不重複顯示)
    var fEl = document.getElementById('fault_alert');
    var fault = (o.fault && !o.running && o.fault !== o.wiring) ? o.fault : '';
    fEl.innerText = fault ? '⛔ Stopped by a fault: ' + fault : '';
    fEl.className = 'wiring-alert' + (fault ? ' fault' : '');

    // 接線警告：1 = 疑似線圈開路 (黃)，2 = 短路 (紅，已停機)
    var wEl = document.getElementById('wiring_alert');
    wEl.innerText = o.wiring ? ((o.wiring_level === 2 ? '⛔ ' : '⚠️ ') + o.wiring) : '';
    wEl.className = 'wiring-alert' + (o.wiring_level === 2 ? ' fault' : o.wiring_level === 1 ? ' warn' : '');
    
    if (!o.running) stopDone();
    if (o.running !== lastState) {
      if (o.running) setActionMsg('');
      // 停止時 ESP32 會清除計時器，畫面上的時/分/秒也一起清空 (含游標所在的欄位)
      if (lastState === true && !o.running) {
        ['t_h', 't_m', 't_s'].forEach(function(k){ if (!settingPending(k)) { dev[k] = o[k] > 0 ? String(o[k]) : ''; revertField(k); } });
      }
    }
    lastState = o.running;
    renderRunState(o.running ? 'run' : o.moving === true ? 'stopping' : 'stop');
    // 按 STOP 後馬達還在減速時也不能改電流 (ESP32 會拒絕)
    document.getElementById('ma_input').disabled = o.running || o.moving === true;
}
</script></head><body>

<div class='card'>
  <h2>TMC2209 Control</h2>
  <div class='layout'>
  <!-- 狀態面板：手機在最上方，平板/電腦在左欄 -->
  <section class='panel'>
  <div id='temp_disp' class='temp-box'>🟢 Temp Normal (< 120&deg;C)</div>

  <div class='diag-grid'>
    <div class='diag-item'>
      <div class='diag-title'>Interpolation</div>
      <div id='diag_intp' class='diag-val status-on'>256 ON</div>
    </div>
    <div class='diag-item'>
      <div class='diag-title'>Drive Mode</div>
      <div id='diag_mode' class='diag-val mode-stealth'>StealthChop</div>
    </div>
    <div class='diag-item'>
      <div class='diag-title'>Stall Guard</div>
      <div id='diag_stall' class='diag-val status-off'>OFF</div>
    </div>
  </div>
  <div id='wiring_alert' class='wiring-alert'></div>
  <div id='fault_alert' class='wiring-alert' role='alert'></div>
  <div id='stall_alert' class='stall-alert'>&#9940; Motor stalled and was stopped. Clear the jam, then press START.</div>
  
  <div class='row'><span style='color:#a1a1aa; font-size:14px;'>Motor Status</span><span id='status_box'></span></div>
  <div class='stat-grid'>
    <div class='stat'><div class='diag-title'>Microstep</div><span id='ms_disp' class='ms-badge'>1 / 16</span></div>
    <div class='stat'><div class='diag-title'>Driver Current</div><span id='cur_disp' class='live-val'>&mdash;</span></div>
    <div class='stat'><div class='diag-title'>Min Load Margin</div><span id='margin_disp' class='live-val'>&mdash;</span></div>
    <div class='stat'><div class='diag-title'>Timer Left</div><span id='t_disp' class='live-val' style='color:#ffb703;'>Continuous</span></div>
  </div>

  <div id='action_msg' class='wiring-alert' role='alert'></div>
  <div id='action_btn_area'></div>
  </section>

  <!-- 操作面板：轉速、轉向、計時器 -->
  <section class='panel'>
  <span class='label-text'>Speed Control</span>
  <div class='rpm-display'><span id='rpm_txt'>60</span> <span class='rpm-unit'>RPM</span></div>
  
  <div class='speed-ctrl-row'>
    <button class='btn-adjust' onclick='tuneRpm(-1)'>-</button>
    <input type='range' id='rpm_slider' class='slider' min='0' max='100' step='0.1' value='51.1' 
           oninput='handleSlider(this.value, false)' 
           onchange='handleSlider(this.value, true)'>
    <button class='btn-adjust' onclick='tuneRpm(1)'>+</button>
  </div>

  <div class='rpm-input-row'>
    <span class='rpm-unit'>Set speed</span>
    <input type='number' id='rpm_input' min='0.1' max='450' step='any' inputmode='decimal'
           onchange='handleRpmInput(this)' onkeydown='if(event.key==="Enter") this.blur()'>
    <span class='rpm-unit'>RPM</span>
  </div>
  <div id='rpm_input_err' class='rpm-input-err'></div>

  <div class='preset-row'>
    <button id='preset_0' class='preset-btn' onpointerdown='presetDown(0)' onpointerup='presetUp(0)' onpointerleave='presetCancel()' oncontextmenu='return false'>30</button>
    <button id='preset_1' class='preset-btn' onpointerdown='presetDown(1)' onpointerup='presetUp(1)' onpointerleave='presetCancel()' oncontextmenu='return false'>60</button>
    <button id='preset_2' class='preset-btn' onpointerdown='presetDown(2)' onpointerup='presetUp(2)' onpointerleave='presetCancel()' oncontextmenu='return false'>150</button>
  </div>
  <div id='preset_hint' class='fw-ver' style='margin: 4px 0 18px 0;'>Tap to apply · Long-press to save current speed</div>

  <span class='label-text'>Rotation Direction</span>
  <div class='toggle-group'>
    <button id='btn_cw' class='toggle-btn active' onclick='setDirection(1)'>Clockwise (CW)</button>
    <button id='btn_ccw' class='toggle-btn' onclick='setDirection(-1)'>Counter-CW (CCW)</button>
  </div>
  <div id='dir_err' class='field-err' style='margin: -10px 0 14px 0;'></div>

  <span class='label-text'>Auto Shutdown Timer</span>
  <div class='timer-container'>
    <input type='number' id='t_h' min='0' max='999' placeholder='Hr' onchange='handleTimerInput("t_h",this)'>
    <input type='number' id='t_m' min='0' placeholder='Min' onchange='handleTimerInput("t_m",this)'>
    <input type='number' id='t_s' min='0' placeholder='Sec' onchange='handleTimerInput("t_s",this)'>
  </div>
  <div id='t_err' class='field-err'></div>
  </section>

  <!-- 進階設定：手機預設收合以縮短頁面，平板/電腦預設展開 -->
  <section class='panel'>
  <details id='settings_box' class='settings'>
  <summary class='label-text'>Advanced Settings</summary>
  <div class='settings-grid'>
  <div class='field'>
  <label class='label-text' for='ma_input'>Motor Current</label>
  <div class='field-input'>
    <input type='number' id='ma_input' min='200' max='1200' step='50' inputmode='numeric'
           onchange='handleCurrentInput(this)' onkeydown='if(event.key==="Enter") this.blur()'>
    <span class='field-unit'>mA RMS</span>
  </div>
  <div id='ma_err' class='field-err'></div>
  <div class='field-hint'>About 0.7 &times; motor rated current. Change only while stopped.</div>
  <div id='ma_stall_hint' class='field-hint field-warn' style='display: none;'>Above 800 mA, stall detection is less sensitive (tested to 1000 mA: it needs a firmer jam to stop).</div>
  </div>

  <div class='field'>
  <label class='label-text' for='ramp_input'>Ramp Time</label>
  <div class='field-input'>
    <input type='number' id='ramp_input' min='0.2' max='10' step='0.1' value='5' inputmode='decimal'
           onchange='handleRampInput(this)' onkeydown='if(event.key==="Enter") this.blur()'>
    <span class='field-unit'>sec</span>
  </div>
  <div id='ramp_err' class='field-err'></div>
  <div class='field-hint'>Time to reach full speed from stop, and to stop. Too short may skip steps at high speed.</div>
  </div>
  </div>
  </details>
  </section>
  </div>

  <div id='fw_ver' class='fw-ver'></div>
</div>

</body></html>
)rawliteral";

#endif