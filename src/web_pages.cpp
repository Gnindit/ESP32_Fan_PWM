#include "web_pages.h"
#include "build_info.h"

const char indexHtml[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Fan control</title>
<style>
:root{color-scheme:dark;font:18px system-ui,sans-serif;background:#101823;color:#edf2f7}
body{max-width:440px;margin:10vh auto;padding:24px}main{background:#1c2938;padding:28px;border-radius:20px}
h1{margin-top:0;font-size:1.8rem}p{line-height:1.5;color:#b9c9dc}label,output{display:block}
output{font-size:3rem;margin:20px 0}input{width:100%;margin:16px 0;accent-color:#69d9b4}
button{font:inherit;border:0;border-radius:10px;padding:14px 20px;background:#69d9b4;color:#10271e;cursor:pointer;width:100%}
button:disabled{opacity:.5;cursor:wait}#status{min-height:3em;font-size:.9rem}
</style>
</head>
<body><main>
<h1>Fan control</h1><p>Set the PWM command for both fans.</p>
<p>Firmware version: <strong>)HTML" FIRMWARE_VERSION R"HTML(</strong></p>
<form id="control" method="post" action="/speed">
<label for="speed">Fan speed</label>
<output id="value" for="speed">0%</output>
<input id="speed" name="percent" type="range" min="0" max="100" value="0" step="1" disabled>
<button id="apply" disabled>Apply speed</button>
</form>
<p id="status" role="status" aria-live="polite">Connecting to controller…</p>
<p>0% is minimum PWM; whether the fan stops depends on the fan. The last fan setting is saved and restored after restart.</p>
<p><a href="/update" style="color:#69d9b4">Update firmware from GitHub</a></p>
</main>
<script>
const slider = document.getElementById('speed');
const value = document.getElementById('value');
const status = document.getElementById('status');
const apply = document.getElementById('apply');
slider.addEventListener('input', () => { value.value = slider.value + '%'; });
async function request(url, options = {}) {
  const response = await fetch(url, {...options, cache: 'no-store', signal: AbortSignal.timeout(6000)});
  if (!response.ok) throw new Error(await response.text());
  return response.json();
}
async function load() {
  try {
    const state = await request('/api/status');
    slider.value = state.percent;
    value.value = state.percent + '%';
    slider.disabled = false;
    apply.disabled = false;
    status.textContent = 'Current command: ' + state.percent + '% (PWM ' + state.duty + '/' + state.maxDuty + ').';
  } catch (error) {
    status.textContent = 'Controller unavailable. Reload this page to reconnect.';
  }
}
document.getElementById('control').addEventListener('submit', async event => {
  event.preventDefault();
  apply.disabled = true;
  const percent = slider.value;
  try {
    const state = await request('/speed', {
      method: 'POST', headers: {'Content-Type': 'application/x-www-form-urlencoded'},
      body: new URLSearchParams({percent})
    });
    status.textContent = 'Applied: ' + state.percent + '% (PWM ' + state.duty + '/' + state.maxDuty + ').';
  } catch (error) {
    status.textContent = 'Could not confirm speed. Reload to check the current command.';
  } finally { apply.disabled = false; }
});
load();
</script></body></html>)HTML";

const char updatePage[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Fan firmware update</title><style>
:root{color-scheme:dark;font:18px system-ui;background:#101823;color:#edf2f7}
body{max-width:480px;margin:8vh auto;padding:24px}p{line-height:1.5}button,input{font:inherit;margin:12px 0;max-width:100%}
button{padding:12px;border:0;border-radius:10px;background:#69d9b4;color:#10271e}a{color:#69d9b4}progress{width:100%}
</style></head><body><h1>Firmware update</h1>
<p>Installed version: <strong>$VERSION$</strong></p>
<p>Get the latest stable version from Gnindit/ESP32_Fan_PWM.</p>
<button id="check">Check GitHub</button>
<button id="github-install" disabled>Install update</button>
<progress id="github-progress" max="100" value="0" aria-label="GitHub download progress"></progress>
<p id="github-message" role="status" aria-live="polite">Ready to check GitHub.</p>
<hr><h2>Upload a file</h2>
<p>You can also select a firmware.bin built for this board.</p>
<p>The fans keep their current command during upload and restore the saved setting after restart.</p>
<form id="upload"><input id="firmware" type="file" accept=".bin" required aria-label="Firmware binary">
<button id="install">Upload and restart</button></form>
<progress id="progress" max="100" value="0" aria-label="Upload progress"></progress>
<p id="message" role="status" aria-live="polite"></p><p><a href="/">Back to fan control</a></p>
<script>
const form = document.getElementById('upload');
const fileInput = document.getElementById('firmware');
const button = document.getElementById('install');
const message = document.getElementById('message');
const progress = document.getElementById('progress');
const check = document.getElementById('check');
const install = document.getElementById('github-install');
const githubMessage = document.getElementById('github-message');
const githubProgress = document.getElementById('github-progress');
let latest = '';
let manualBusy = false;
let waitingForRestart = false;
let polling = false;
async function githubRequest(path) {
  const response = await fetch(path, {method: 'POST', headers: {'X-OTA-Token': '$TOKEN$'}, signal: AbortSignal.timeout(6000)});
  if (!response.ok) throw new Error(await response.text());
}
async function pollGithub() {
  if (polling || manualBusy) return;
  polling = true;
  try {
    const response = await fetch('/api/github/status', {cache: 'no-store', signal: AbortSignal.timeout(5000)});
    if (!response.ok) throw new Error('Could not read update status.');
    const state = await response.json();
    latest = state.latest;
    waitingForRestart = state.phase === 'restarting';
    githubMessage.textContent = state.message + (latest ? ' Latest release: ' + latest + '.' : '');
    if (waitingForRestart) githubMessage.textContent += ' Wait a few seconds, then return to fan control.';
    githubProgress.value = state.progress;
    check.disabled = state.busy;
    install.disabled = state.busy || !state.available;
    install.textContent = state.available ? 'Install ' + latest : 'Install update';
    button.disabled = state.busy;
  } catch (error) {
    githubMessage.textContent = waitingForRestart ? 'Controller restarting. Return to fan control in a few seconds.' : 'Controller unavailable. Reload to reconnect.';
  } finally { polling = false; }
}
async function startGithub(installing) {
  check.disabled = install.disabled = button.disabled = true;
  try {
    await githubRequest(installing ? '/api/github/install?version=' + encodeURIComponent(latest) : '/api/github/check');
    await pollGithub();
  } catch (error) {
    await pollGithub();
    githubMessage.textContent = error.message;
  }
}
check.addEventListener('click', () => startGithub(false));
install.addEventListener('click', () => startGithub(true));
setInterval(pollGithub, 1500);
pollGithub();
form.addEventListener('submit', event => {
  event.preventDefault();
  const file = fileInput.files[0];
  if (!file || !file.name.toLowerCase().endsWith('.bin') || file.size === 0 || file.size > $MAX$) {
    message.textContent = 'Choose a firmware.bin file between 1 and $MAX$ bytes.';
    return;
  }
  manualBusy = true;
  button.disabled = check.disabled = install.disabled = true;
  message.textContent = 'Uploading firmware…';
  const data = new FormData();
  data.append('firmware', file);
  const xhr = new XMLHttpRequest();
  xhr.open('POST', '/update');
  xhr.timeout = 180000;
  xhr.setRequestHeader('X-OTA-Token', '$TOKEN$');
  xhr.setRequestHeader('X-Firmware-Size', String(file.size));
  xhr.upload.onprogress = event => {
    if (event.lengthComputable) progress.value = event.loaded * 100 / event.total;
  };
  xhr.onload = () => {
    message.textContent = xhr.responseText || 'Upload rejected. Reload this page and try again.';
    if (xhr.status === 200) {
      progress.value = 100;
      message.textContent += ' Wait a few seconds, then return to fan control.';
    } else { manualBusy = false; button.disabled = false; pollGithub(); }
  };
  xhr.onerror = xhr.ontimeout = () => {
    message.textContent = 'Connection lost. Reload the controller to check its state before retrying.';
    manualBusy = false;
    button.disabled = false;
    pollGithub();
  };
  xhr.send(data);
});
</script></body></html>)HTML";
