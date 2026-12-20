const fs = require('fs');
const vm = require('vm');
const assert = require('assert');
const source = fs.readFileSync('src/web_pages.cpp', 'utf8');
const html = source.split('const char updatePage[]')[1];
const script = html.split('<script>')[1].split('</script>')[0]
  .replaceAll('$MAX$', '1310720').replaceAll('$TOKEN$', 'test-token');
(async () => {
  const elements = Object.fromEntries(['upload', 'firmware', 'install', 'message', 'progress', 'check', 'github-install', 'github-message', 'github-progress'].map(id => [id, {
    disabled: false, textContent: '', value: 0, files: [], addEventListener(event, callback) { this[event] = callback; }
  }]));
  let phase = 'ready', available = true, busy = false;
  let failure = false;
  const calls = [];
  const context = vm.createContext({document: {getElementById: id => elements[id]}, AbortSignal,
    encodeURIComponent, FormData: class {}, XMLHttpRequest: class {}, setInterval() {},
    fetch: async (url, options) => {
      calls.push({url, options});
      if (options.method === 'POST') {
        if (failure) return {ok:false, text:async () => 'Release not ready'};
        phase = url.includes('/install') ? 'downloading' : 'checking'; busy = true;
        return {ok:true};
      }
      return {ok:true, json:async () => ({phase, message:'Test status', latest:'v1.2.3', available, busy, progress:42})};
    }
  });
  vm.runInContext(script, context);
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(elements['github-install'].disabled, false);
  assert.equal(elements['github-install'].textContent, 'Install v1.2.3');
  await vm.runInContext('startGithub(true)', context);
  assert.equal(calls.find(call => call.options.method === 'POST').url, '/api/github/install?version=v1.2.3');
  assert.equal(calls.find(call => call.options.method === 'POST').options.headers['X-OTA-Token'], 'test-token');
  assert.equal(elements['github-install'].disabled, true);
  assert.equal(elements.install.disabled, true);
  assert.equal(elements['github-progress'].value, 42);
  phase='ready';busy=false;available=false;failure=true;
  await vm.runInContext('startGithub(false)',context);
  assert.equal(elements['github-message'].textContent,'Release not ready');
  assert.equal(elements.check.disabled,false);
  phase='restarting';busy=true;
  await vm.runInContext('pollGithub()',context);
  assert.match(elements['github-message'].textContent,/return to fan control/);
  console.log('Update page tests passed');
})().catch(error => {console.error(error);process.exit(1);});
