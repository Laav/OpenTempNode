// Runs the embedded web page in a real browser against a simulated device.
// Usage: node test/web_ui/web_ui_test.js   (needs playwright or playwright-core and Chrome/Chromium)
const fs = require('fs');
const http = require('http');
const path = require('path');
const assert = require('assert');
let playwright;
try { playwright = require('playwright'); } catch { playwright = require('playwright-core'); }

const source = fs.readFileSync(path.join(__dirname, '../../src/web/web_assets.h'), 'utf8');
const html = source.split('R"HTML(')[1].split(')HTML"')[0];

const baseStatus = {
  device_name: 'Serre', device_id: '1', chip_id: '123456', mac: '00:11:22:33:44:55', hardware_type: 'esp32',
  mdns_name: '', firmware_version: 'OTN-1.5.5', server_epoch: 1798455600, last_send_epoch: 1798455500, ntp_synced: true, rssi: -60, hw_rollback: true, ip: '192.168.1.50', uptime_sec: 1000, free_heap: 1, max_alloc: 1, heap_frag: 0,
  sensor_ok: true, sensor_status: 'OK', has_reading: true, temp_c: 21.5, raw_temp_c: 21.5, temp_min: 20, temp_max: 22,
  valid_reads: 3, temp_errors: 0, wifi_connected: true, ip_ok: true, wifi_status: 'Verbonden', wifi_phase: 'connected',
  wifi_mode: 'sta', wifi_dhcp: 'ok', wifi_test: 'none', reached_via: 'network', ap_active: false, ap_reason: 'none',
  ap_ssid: 'OpenTempNode-123456', ap_ip: '-', wifi_last_fail: 'none', ota_supported: true, tx_ok: 1, tx_fail: 0,
  partition: 'app0', logs: [{ up: 5, ep: 0, lvl: 'WRN', msg: 'fout bij Serre op 10.0.0.7 (3x)' }],
};
const baseConfig = {
  device_name: 'Serre', device_id: '1', sensor_type: 'ds18b20', wifi_ssid: 'Thuis', wifi_password_set: true,
  api_host: 'meting.example.org', api_https: true, admin_password_set: true, admin_user: 'admin', interval_sec: 900,
  dns_external: false, dns_server_1: '9.9.9.9', dns_server_2: '149.112.112.112', api_enabled: true, api_port: 443,
  api_path: '/meting', timeout_sec: 15, wifi2_enabled: false, wifi2_ssid: '', health_enabled: false, sensor2_id: '',
  portal_updates_enabled: false, portal_config_enabled: false,
  onewire_pin: 4, temp_offset_c: 0, led_enabled: false, led_pin: 2,
};
const courseOf = (temps, more = {}) => ({
  slot_sec: 900, capacity: 96, interval_sec: 900, current_slot_age_sec: 300, second: '', temp_centi: temps, second_deci: [], ...more,
});

async function main() {
  const dev = {};
  const reset = () => Object.assign(dev, {
    status: { ...baseStatus }, config: { ...baseConfig }, history: courseOf([]), setup: false, setupInfo: {}, down: false, hang: false, calls: [], saved: [], routes: {},
    overlap: 0, active: 0,
  });
  reset();
  const server = http.createServer((req, res) => {
    let body = '';
    req.on('error', () => {});
    req.on('data', c => { body += c.toString('latin1'); });
    req.on('end', async () => {
      const url = new URL(req.url, 'http://x');
      if (dev.down) return req.socket.destroy();
      if (url.pathname === '/') return res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' }).end(html);
      if (dev.hang) return undefined;
      const key = `${req.method} ${url.pathname}`;
      dev.calls.push({ key, query: url.search, body });
      const send = (code, obj) => res.writeHead(code, { 'Content-Type': 'application/json' }).end(typeof obj === 'string' ? obj : JSON.stringify(obj));
      if (dev.routes[key]) return dev.routes[key](send, { url, body, req, res });
      if (key === 'GET /api/setup/status') return send(200, { needs_admin_password: dev.setup, needs_wifi: dev.setup, device_name: dev.setup ? 'OpenTempNode-123456' : 'Serre', ...dev.setupInfo });
      if (key === 'GET /api/status') {
        dev.overlap = Math.max(dev.overlap, ++dev.active);
        await new Promise(r => setTimeout(r, 30));
        dev.active--;
        return send(200, dev.status);
      }
      if (key === 'GET /api/history') return send(200, dev.history);
      if (key === 'GET /api/config') return send(200, dev.config);
      if (key === 'POST /api/config') {
        const sent = JSON.parse(body);
        dev.saved.push(sent);
        Object.assign(dev.config, sent);
        return send(200, { message: 'Opgeslagen' });
      }
      return send(404, { error: 'Niet gevonden' });
    });
  });
  await new Promise(r => server.listen(0, '127.0.0.1', r));
  const base = `http://127.0.0.1:${server.address().port}/`;
  const chrome = process.env.CHROME_PATH;
  const browser = await playwright.chromium.launch(chrome ? { executablePath: chrome } : {});

  const tests = {
    async 'setup: scan, checks, one submit, clear end'(page) {
      dev.setup = true;
      let polls = 0;
      dev.routes['GET /api/wifi/scan'] = (send, { url }) => send(200, url.searchParams.get('refresh') || ++polls < 2
        ? { status: 'running', networks: [] }
        : { status: 'done', networks: [{ ssid: 'Net <b>1</b>', rssi: -50, encrypted: true, security: 'WPA2', channel: 6 }] });
      dev.routes['POST /api/setup'] = send => setTimeout(() => send(200, { message: 'ok', wifi_test: true }), 300);
      dev.setupInfo = { sensor_type: 'ds18b20', sensor_ok: true, temp_c: 19.6 };
      await page.goto(base);
      assert.match(await page.innerText('#setupSensor'), /19,6/);
      assert.equal(await page.inputValue('#setup_name'), '');
      await page.fill('#setup_name', 'AED Dorpshuis');
      await page.click('#p-setup >> text=Netwerken zoeken');
      await page.click('#setupNets button');
      assert.equal(await page.inputValue('#setup_ssid'), 'Net <b>1</b>');
      await page.fill('#setup_pwd', 'geheim123');
      await page.fill('#setup_pwd2', 'geheim123');
      await page.fill('#setup_wifi_pwd', 'kort');
      await page.click('#btnSetup');
      await page.waitForSelector('#msg:has-text("8 tot 63")');
      assert.equal(dev.calls.filter(c => c.key === 'POST /api/setup').length, 0);
      await page.fill('#setup_wifi_pwd', 'lang genoeg');
      await page.evaluate(() => { const b = document.getElementById('btnSetup'); b.click(); b.click(); });
      await page.waitForSelector('#setupDone:not(.hide)');
      const sent = dev.calls.filter(c => c.key === 'POST /api/setup');
      assert.equal(sent.length, 1);
      assert.deepEqual(JSON.parse(sent[0].body), { admin_password: 'geheim123', device_name: 'AED Dorpshuis', wifi_ssid: 'Net <b>1</b>', wifi_password: 'lang genoeg' });
      // The button opens the page with the installation check
      dev.setup = false;
      dev.routes = { 'POST /api/sensor/read': send => send(200, { message: 'ok' }), 'POST /api/test-send': send => send(200, {}), 'GET /api/test-send/status': send => send(200, { done: true, ok: true }) };
      await page.click('#btnSetupNext');
      await page.waitForSelector('#checkEnd:has-text("Alles werkt")');
    },
    async 'setup: refused save shows the reason and keeps the input'(page) {
      dev.setup = true;
      dev.routes['POST /api/setup'] = send => send(500, { error: 'Opslaan in het flashgeheugen mislukt' });
      await page.goto(base);
      await page.fill('#setup_pwd', 'geheim123');
      await page.fill('#setup_pwd2', 'geheim123');
      await page.click('#btnSetup');
      await page.waitForSelector('#msg:has-text("flashgeheugen")');
      assert.equal(await page.inputValue('#setup_pwd'), 'geheim123');
      assert.equal(await page.isEnabled('#btnSetup'), true);
    },
    async 'outage: banner, automatic recovery, tab and input stay'(page) {
      await page.goto(base);
      await page.waitForSelector('#hdrMeta.ok');
      await page.click('nav >> text=Instellingen');
      await page.fill('#device_name', 'Nieuwe naam');
      dev.down = true;
      await page.evaluate(() => poll());
      await page.waitForSelector('#offline:not(.hide)', { timeout: 15000 });
      dev.down = false;
      await page.waitForSelector('#offline', { state: 'hidden', timeout: 15000 });
      assert.equal(await page.inputValue('#device_name'), 'Nieuwe naam');
      assert.equal(await page.isVisible('#s-bordje'), true);
    },
    async 'navigation: every page has its own address, back works on a phone'(page) {
      await page.setViewportSize({ width: 320, height: 640 });
      await page.goto(base);
      await page.waitForSelector('#hdrMeta.ok');
      await page.click('nav >> text=Instellingen');
      await page.waitForSelector('#menu');
      assert.equal(await page.isVisible('#s-bordje'), false);
      for (const name of ['bordje', 'sensor', 'wifi', 'server', 'toegang']) {
        await page.click(`#menu [href$=${name}]`);
        await page.waitForSelector(`#s-${name}`);
        assert.equal(await page.isVisible('#menu'), false);
        await page.evaluate(() => document.querySelectorAll('details').forEach(d => { d.open = true; }));
        assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), name);
        await page.goBack();
        await page.waitForSelector('#menu');
      }
      await page.goto(`${base}#onderhoud`);
      await page.waitForSelector('#p-onderhoud');
      await page.evaluate(() => document.querySelectorAll('details').forEach(d => { d.open = true; }));
      assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
      // The unsaved mark only appears after a change, and goes away with it
      await page.goto(`${base}#instellingen/server`);
      await page.waitForSelector('#s-server');
      assert.equal(await page.locator('#menu .dirty').count(), 0);
      await page.fill('#api_host', 'anders.example.org');
      assert.equal(await page.locator('#menu .dirty').count(), 1);
      await page.fill('#api_host', 'meting.example.org');
      assert.equal(await page.locator('#menu .dirty').count(), 0);
    },
    async 'overview: says what is wrong and where to fix it'(page) {
      await page.goto(base);
      await page.waitForSelector('#hdrMeta.ok');
      assert.equal(await page.innerText('#hdrMeta'), 'Alles werkt');
      assert.equal(await page.innerText('#sTemp'), '21,5 °C');
      const before = await page.evaluate(() => document.documentElement.dataset.theme);
      await page.click('#btnTheme');
      assert.notEqual(await page.evaluate(() => document.documentElement.dataset.theme), before);
      Object.assign(dev.status, { sensor_ok: false, sensor_status: 'Sensor niet gevonden' });
      await page.evaluate(() => loadStatus());
      assert.equal(await page.innerText('#hdrMeta'), 'Sensor: Geen meting: Sensor niet gevonden');
      await page.click('#chain >> text=Instellen');
      await page.waitForSelector('#s-sensor');
      Object.assign(dev.status, { sensor_ok: true, last_tx_error: 'HTTP 403' });
      await page.evaluate(() => loadStatus());
      assert.equal(await page.innerText('#hdrMeta'), 'Server: HTTP 403');
      Object.assign(dev.status, { last_tx_error: '', rssi: -85 });
      await page.evaluate(() => loadStatus());
      assert.equal(await page.getAttribute('#hdrMeta', 'class'), 'warn');
      Object.assign(dev.status, { rssi: -60 });
      dev.config.api_enabled = false;
      await page.evaluate(async () => { await loadCfg(); await loadStatus(); });
      assert.equal(await page.innerText('#hdrMeta'), 'Nog niet volledig ingesteld');
    },
    async 'installation check: every link gets its own verdict'(page) {
      const marks = () => page.evaluate(() => [...document.querySelectorAll('#checks .mark')].map(m => m.className.slice(5)));
      let result = { done: true, ok: false, message: 'De server weigert de sleutel (HTTP 401)' };
      dev.routes['POST /api/sensor/read'] = send => send(200, { message: 'ok' });
      dev.routes['POST /api/test-send'] = send => send(200, {});
      dev.routes['GET /api/test-send/status'] = send => send(200, result);
      await page.goto(`${base}#controle`);
      await page.waitForSelector('#checkEnd:has-text("Nog niet klaar")');
      assert.deepEqual(await marks(), ['ok', 'ok', 'bad']);
      assert.match(await page.innerText('#checks'), /HTTP 401/);
      result = { done: true, ok: true };
      await page.click('#btnCheck');
      await page.waitForSelector('#checkEnd:has-text("Alles werkt")');
      assert.deepEqual(await marks(), ['ok', 'ok', 'ok']);
      dev.config.api_enabled = false;
      dev.status.sensor_ok = false;
      const sent = dev.calls.filter(c => c.key === 'POST /api/test-send').length;
      await page.evaluate(() => loadCfg());
      await page.click('#btnCheck');
      await page.waitForSelector('#checkEnd:has-text("Nog niet klaar")');
      assert.deepEqual(await marks(), ['bad', 'ok', 'off']);
      assert.equal(dev.calls.filter(c => c.key === 'POST /api/test-send').length, sent);
    },
    async 'board: LED and second sensor are optional'(page) {
      dev.status.sensors_found = '28AA000000000001 28AA000000000002';
      dev.routes['POST /api/find'] = send => send(200, { message: 'Het lampje knippert' });
      await page.goto(`${base}#instellingen/bordje`);
      await page.waitForSelector('#s-bordje');
      assert.equal(await page.isChecked('#led_enabled'), false);
      assert.equal(await page.isVisible('#led_pin'), false);
      await page.check('#led_enabled');
      await page.fill('#led_pin', '');
      await page.click('#s-bordje [type=submit]');
      await page.waitForSelector('#msg.bad:has-text("van 0 tot en met 48")');
      await page.fill('#led_pin', '5');
      await page.click('#s-bordje [type=submit]');
      await page.waitForFunction(() => _cfg.led_enabled);
      assert.deepEqual(dev.saved, [{ led_enabled: true, led_pin: 5 }]);
      await page.click('#s-bordje summary');
      await page.click('#s-bordje >> text=Zoek dit bordje');
      await page.waitForSelector('#msg.ok:has-text("knippert")');
      await page.evaluate(() => { location.hash = 'instellingen/sensor'; });
      // Sensor 1 is named, and follows the choice, so that the same one is never used twice
      const options = () => page.evaluate(() => [...sensor2_id.options].map(o => `${o.text}${o.disabled ? ' x' : ''}`));
      assert.equal(await page.innerText('#sensor1Id'), '28AA000000000001');
      assert.deepEqual(await options(), ['Geen', '28AA000000000001 (nu sensor 1, wisselt om)', '28AA000000000002']);
      await page.selectOption('#sensor2_id', '28AA000000000001');
      assert.equal(await page.innerText('#sensor1Id'), '28AA000000000002');
      dev.status.sensors_found = '28AA000000000001';
      await page.evaluate(() => { sensor2_id.value = ''; return loadStatus(); });
      assert.deepEqual(await options(), ['Geen', '28AA000000000001 (is sensor 1) x']);
      dev.status.sensors_found = '28AA000000000001 28AA000000000002';
      await page.evaluate(() => loadStatus());
      await page.selectOption('#sensor2_id', '28AA000000000002');
      await page.click('#s-sensor [type=submit]');
      await page.waitForFunction(() => _cfg.sensor2_id);
      assert.deepEqual(dev.saved[1], { sensor2_id: '28AA000000000002' });
      Object.assign(dev.status, { temp2_c: 6.75, sensor2_status: 'OK' });
      await page.evaluate(() => loadStatus());
      assert.equal(await page.evaluate(() => sSecond.textContent), '6,8 °C');
      delete dev.status.temp2_c;
      dev.status.sensor2_status = 'niet gevonden';
      await page.evaluate(() => loadStatus());
      assert.match(await page.innerText('#hdrMeta'), /Tweede sensor/);
      await page.selectOption('#sensor_type', 'dht22');
      assert.equal(await page.isVisible('#sensor2_id'), false);
    },
    async 'server: a pasted address fills in everything, interval in minutes'(page) {
      await page.goto(`${base}#instellingen/server`);
      await page.waitForSelector('#s-server');
      await page.fill('#api_host', 'http://10.0.0.9:8080/in.php?x=1');
      await page.press('#api_host', 'Tab');
      await page.waitForSelector('text=Zonder HTTPS');
      await page.click('#s-server [type=submit]');
      await page.waitForFunction(() => _cfg.api_port === 8080);
      assert.deepEqual(dev.saved[0], { api_host: '10.0.0.9', api_path: '/in.php?x=1', api_https: false, api_port: 8080 });
      await page.evaluate(() => { location.hash = 'instellingen/sensor'; });
      assert.equal(await page.inputValue('#interval_sec'), '15');
      await page.fill('#interval_sec', '10');
      await page.click('#s-sensor [type=submit]');
      await page.waitForFunction(() => _cfg.interval_sec === 600);
      assert.deepEqual(dev.saved[1], { interval_sec: 600 });
      await page.click('#s-sensor [type=submit]');
      await page.waitForSelector('#msg:has-text("niets gewijzigd")');
      assert.equal(dev.saved.length, 2);
    },
    async 'polling never overlaps'(page) {
      await page.goto(base);
      await page.evaluate(() => Promise.all([poll(), poll(), loadStatus(), loadStatus()]));
      assert.equal(dev.overlap, 1);
    },
    async 'save: device does not answer'(page) {
      await page.goto(`${base}#instellingen/sensor`);
      await page.waitForSelector('#s-sensor');
      await page.fill('#interval_sec', '5');
      await page.evaluate(() => { const f = api; api = (u, o) => f(u, o, 500); });
      dev.hang = true;
      await page.click('#s-sensor [type=submit]');
      await page.waitForSelector('#msg:has-text("niet op tijd")');
      assert.equal(await page.isEnabled('#s-sensor [type=submit]'), true);
    },
    async 'save: cut off answer is not a success'(page) {
      dev.routes['POST /api/config'] = send => send(200, '{"message":"Config');
      await page.goto(`${base}#instellingen/sensor`);
      await page.waitForSelector('#s-sensor');
      await page.fill('#interval_sec', '5');
      await page.click('#s-sensor [type=submit]');
      await page.waitForSelector('#msg.bad:has-text("niet compleet")');
    },
    async 'wifi: failed test is explained and can be forced'(page) {
      page.on('dialog', d => d.accept());
      dev.routes['POST /api/config'] = (send, { url }) => {
        const force = url.searchParams.get('wifi_force') === '1';
        if (!force) {
          Object.assign(dev.status, { wifi_test: 'running', wifi_test_id: 1, wifi_connected: false });
          setTimeout(() => Object.assign(dev.status, { wifi_test: 'failed', wifi_test_fail: 'auth_failed', wifi_test_restored: true, wifi_connected: true }), 1500);
        }
        send(200, { message: 'Opgeslagen.', wifi_test: !force });
      };
      await page.goto(base);
      await page.evaluate(() => { location.hash = 'instellingen/wifi'; });
      await page.waitForFunction(() => document.getElementById('wifi_ssid').value === 'Thuis');
      await page.fill('#wifi_ssid', 'Ander');
      await page.fill('#wifi_password', 'wachtwoord1');
      await page.click('#s-wifi [type=submit]');
      await page.waitForSelector('#netInfo:has-text("wachtwoord geweigerd")', { timeout: 15000 });
      assert.equal(await page.inputValue('#wifi_ssid'), 'Ander');
      await page.click('#btnCloseTest');
      await page.waitForSelector('#netInfo', { state: 'hidden' });
      await page.evaluate(() => { closeTest(''); renderNet(_last); });
      await page.click('#btnForceWifi');
      await page.waitForFunction(() => document.getElementById('wifi_password').value === '');
      const forced = dev.calls.filter(c => c.key === 'POST /api/config').pop();
      assert.equal(forced.query, '?wifi_force=1');
      assert.equal(JSON.parse(forced.body).wifi_ssid, 'Ander');
    },
    async 'wifi: too long name in bytes is stopped in the page'(page) {
      await page.goto(base);
      await page.waitForSelector('#hdrMeta.ok');
      await page.evaluate(() => { location.hash = 'instellingen/wifi'; });
      await page.fill('#wifi_ssid', 'é'.repeat(20));
      await page.click('#s-wifi [type=submit]');
      await page.waitForSelector('#msg:has-text("te lang")');
      assert.equal(dev.calls.some(c => c.key === 'POST /api/config'), false);
    },
    async 'hotspot: page says how the device is reached'(page) {
      Object.assign(dev.status, { reached_via: 'hotspot', ap_active: true, ap_reason: 'fallback', ap_ip: '192.168.4.1', wifi_connected: false, wifi_last_fail: 'not_found', wifi_next_retry_sec: 42 });
      await page.goto(base);
      await page.waitForSelector('#netInfo:has-text("nood-hotspot")');
      Object.assign(dev.status, { wifi_connected: true, ap_closing_sec: 90 });
      await page.evaluate(() => loadStatus());
      await page.waitForSelector('#netInfo:has-text("http://192.168.1.50/")');
    },
    async 'dns: opt-in with Quad9 filled in'(page) {
      await page.goto(base);
      await page.evaluate(() => { location.hash = 'instellingen/wifi'; });
      await page.waitForFunction(() => document.getElementById('wifi_ssid').value === 'Thuis');
      await page.click('#s-wifi summary');
      assert.equal(await page.isChecked('#dns_external'), false);
      await page.check('#dns_external');
      assert.equal(await page.inputValue('#dns_server_1'), '9.9.9.9');
      await page.click('#s-wifi [type=submit]');
      await page.waitForSelector('#msg.ok');
      assert.deepEqual(dev.saved, [{ dns_external: true }]);
    },
    async 'course: empty, one point, line, gap and trend'(page) {
      const text = id => page.evaluate(i => document.getElementById(i).textContent.trim(), id);
      const reload = async temps => { dev.history = temps; await page.evaluate(async () => { _histAt = 0; _histKey = ''; await loadHist(); }); };
      const moves = () => page.evaluate(() => document.querySelector('#hPlot path').getAttribute('d').split('M').length - 1);
      await page.goto(base);
      await page.waitForFunction(() => _hist);
      assert.equal(await page.isVisible('#hEmpty'), true);
      assert.equal(await page.isVisible('#hPlot'), false);
      assert.equal(await page.isVisible('#hSpan'), false);
      await reload(courseOf([2150]));
      assert.equal(await page.isVisible('#hEmpty'), false);
      assert.equal(await text('hStat'), 'Laagste 21,5 °C Gemiddeld 21,5 °C Hoogste 21,5 °C');
      assert.equal(await text('sWhen').then(t => /graad|gelijk|stijgt/.test(t)), false);
      // One missed quarter is bridged, an outage is not
      await reload(courseOf([2000, null, 2000, 2010, 2020, 2030, 2040, 2050, 2060, 2070]));
      assert.equal(await moves(), 1);
      assert.match(await text('sWhen'), /stijgt 0,4 °C per uur/);
      await reload(courseOf([2000, 2000, null, null, null, null, -550, -550, -550, -550, -550, -550, -550, -550, -550, -550]));
      assert.equal(await moves(), 2);
      assert.match(await text('sWhen'), /blijft gelijk/);
      assert.match(await text('hStat'), /^Laagste -5,5 °C/);
      // Keyboard and pointer show one point
      await page.focus('#hPlot');
      await page.keyboard.press('Home');
      assert.equal(await page.innerText('.h-tip strong'), '20,0 °C');
      await page.keyboard.press('End');
      assert.equal(await page.innerText('.h-tip strong'), '-5,5 °C');
      await page.keyboard.press('Escape');
      assert.equal(await page.isVisible('.h-tip'), false);
      await page.hover('#hPlot', { position: { x: 40, y: 60 } });
      assert.equal(await page.innerText('.h-tip strong'), '20,0 °C');
      await page.setViewportSize({ width: 320, height: 640 });
      await page.waitForFunction(() => +document.querySelector('#hPlot svg').getAttribute('viewBox').split(' ')[2] < 320);
      assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
    },
    async 'BME280: humidity and pressure on the overview'(page) {
      Object.assign(dev.status, { sensor_type: 'bmp280', has_humidity: true, humidity_pct: 48.2, has_pressure: true, pressure_hpa: 1013.2 });
      dev.config.sensor_type = 'bmp280';
      await page.setViewportSize({ width: 320, height: 640 });
      await page.goto(base);
      await page.waitForFunction(() => document.querySelector('#sSecond').textContent);
      assert.equal(await page.innerText('#sSecondLbl'), 'Vocht en luchtdruk');
      assert.match(await page.innerText('#sSecond'), /^48 %, 1\.?013 hPa$/);
      assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
    },
    async 'course: a week, second value'(page) {
      const temps = Array.from({ length: 672 }, (_, i) => (i < 560 ? 1500 : 2000));
      dev.history = courseOf(temps, { capacity: 672, second: 'humidity', second_deci: temps.map((_, i) => (i === 671 ? null : 455)) });
      dev.status.sensor_type = 'dht22';
      await page.goto(base);
      await page.waitForSelector('#hPlot path', { state: 'attached' });
      assert.match(await page.innerText('#hStat'), /Laagste 20,0/);
      await page.click('text=7 dagen');
      assert.equal(await page.innerText('#hTitle'), 'Temperatuur, laatste 7 dagen');
      assert.match(await page.innerText('#hStat'), /Laagste 15,0/);
      await page.click('#hSecond');
      assert.equal(await page.innerText('#hTitle'), 'Luchtvochtigheid, laatste 7 dagen');
      assert.match(await page.innerText('#hStat'), /Laagste 46 %/);
    },
    async 'course: is not asked for with every status, and a failure keeps the graph'(page) {
      const asked = () => dev.calls.filter(c => c.key === 'GET /api/history').length;
      dev.history = courseOf([2000, 2010, 2020]);
      await page.goto(base);
      await page.waitForSelector('#hPlot path', { state: 'attached' });
      await page.evaluate(async () => { await poll(); await poll(); });
      assert.equal(asked(), 1);
      dev.routes['GET /api/history'] = send => send(503, { error: 'bezig' });
      dev.status.uptime_sec = 5;  // Restarted
      await page.evaluate(() => poll());
      assert.equal(asked(), 2);
      assert.equal(await page.isVisible('#hPlot'), true);
    },
    async 'spare WiFi: opt-in, checked, and absent from the diagnosis'(page) {
      dev.routes['POST /api/config'] = (send, { body }) => {
        const { wifi2_password, ...rest } = JSON.parse(body);
        Object.assign(dev.config, rest, wifi2_password ? { wifi2_password_set: true } : {});
        send(200, { message: 'ok' });
      };
      await page.goto(base);
      await page.evaluate(() => { location.hash = 'instellingen/wifi'; });
      await page.waitForFunction(() => document.getElementById('wifi_ssid').value === 'Thuis');
      assert.equal(await page.isChecked('#wifi2_enabled'), false);
      assert.equal(await page.isVisible('#wifi2_ssid'), false);
      await page.check('#wifi2_enabled');
      await page.click('#s-wifi [type=submit]');
      await page.waitForSelector('#msg.bad:not(.hide)');
      await page.fill('#wifi2_ssid', 'BuurmanGast');
      await page.fill('#wifi2_password', 'kort');
      await page.click('#s-wifi [type=submit]');
      await page.waitForSelector('#msg:has-text("8 tot 63")');
      assert.equal(dev.config.wifi2_enabled, false);
      await page.fill('#wifi2_password', 'reserve-geheim');
      await page.click('#s-wifi [type=submit]');
      await page.waitForSelector('#msg.ok:not(.hide)');
      assert.deepEqual([dev.config.wifi2_enabled, dev.config.wifi2_ssid], [true, 'BuurmanGast']);
      await page.waitForFunction(() => document.getElementById('wifi2_password').value === '');
      assert.match(await page.innerText('[data-secret=wifi2_password]'), /Ingesteld/);
      dev.status.wifi_spare = true;
      dev.status.logs = [{ up: 5, ep: 0, lvl: 'INF', msg: 'verbonden met BuurmanGast' }];
      await page.evaluate(() => loadStatus());
      assert.match(await page.evaluate(() => chain.textContent), /reservenetwerk BuurmanGast/);
      const [file] = await Promise.all([page.waitForEvent('download'), page.evaluate(() => exportDiag())]);
      const text = fs.readFileSync(await file.path(), 'utf8');
      assert.equal(text.includes('BuurmanGast'), false);
      assert.equal(JSON.parse(text).wifi_spare, true);
    },
    async 'portal options: updates only on a board that can go back'(page) {
      dev.status.hw_rollback = false;
      delete dev.config.portal_updates_enabled;
      await page.goto(`${base}#instellingen/server`);
      await page.waitForSelector('#s-server');
      await page.waitForFunction(() => _last);
      assert.equal(await page.isVisible('#portal_updates_enabled'), false);
      for (const id of ['health_enabled', 'portal_config_enabled']) await page.check(`#${id}`);
      await page.click('#s-server [type=submit]');
      await page.waitForSelector('#msg.ok');
      assert.deepEqual(dev.saved, [{ health_enabled: true, portal_config_enabled: true }]);
      assert.match(await page.innerText('[data-acc="1"]'), /wacht tot je server/);
      Object.assign(dev.status, { hw_rollback: true, server_accepts: 3 });
      dev.config.portal_updates_enabled = true;
      await page.evaluate(async () => { await loadStatus(); await loadCfg(); });
      assert.equal(await page.isChecked('#portal_updates_enabled'), true);
      assert.match(await page.innerText('[data-acc="2"]'), /verwerkt dit/);
      assert.match(await page.innerText('[data-acc="4"]'), /wacht tot je server/);
    },
    async 'wifi: one search serves both networks'(page) {
      dev.routes['GET /api/wifi/scan'] = send => send(200, { status: 'done', networks: [
        { ssid: 'Net "1"', rssi: -50, encrypted: true, security: 'WPA2', channel: 6 }, { ssid: 'Buren', rssi: -85, encrypted: true, security: 'WPA2', channel: 1 }] });
      await page.goto(`${base}#instellingen/wifi`);
      await page.waitForFunction(() => document.getElementById('wifi_ssid').value === 'Thuis');
      await page.click('#s-wifi >> text=Netwerken zoeken');
      await page.click('#nets button:has-text("Buren (zwak)")');
      assert.match(await page.innerText('#netPick'), /"Buren" gebruiken als:/);
      await page.click('#netPick >> text=Reserve');
      assert.equal(await page.isVisible('#netPick'), false);
      assert.deepEqual(await page.evaluate(() => [wifi_ssid.value, wifi2_ssid.value, wifi2_enabled.checked, document.activeElement.id]),
        ['Thuis', 'Buren', true, 'wifi2_password']);
      await page.fill('#wifi2_password', ' reserve geheim ');
      // Showing the password changes nothing about what is saved, and it is hidden again afterwards
      await page.check('[data-show=wifi2_password]');
      assert.equal(await page.getAttribute('#wifi2_password', 'type'), 'text');
      assert.equal(await page.getAttribute('#wifi_password', 'type'), 'password');
      await page.click('#s-wifi [type=submit]');
      await page.waitForSelector('#msg.ok');
      assert.deepEqual(dev.saved, [{ wifi2_enabled: true, wifi2_ssid: 'Buren', wifi2_password: ' reserve geheim ' }]);
      await page.waitForFunction(() => wifi2_password.type === 'password' && !wifi2_password.value);
      await page.click('#nets button:has-text("Net")');
      await page.click('#netPick >> text=Gewone WiFi');
      assert.deepEqual(await page.evaluate(() => [wifi_ssid.value, wifi2_ssid.value, document.activeElement.id]), ['Net "1"', 'Buren', 'wifi_password']);
    },
    async 'overview: next measurement and signal in plain words'(page) {
      Object.assign(dev.status, { next_measurement_sec: 425, rssi: -84 });
      await page.goto(base);
      await page.waitForSelector('#hdrMeta.warn');
      assert.equal(await page.innerText('#sNext'), 'Volgende meting over 7 min');
      assert.match(await page.innerText('#chain'), /Zwak signaal, 192\.168\.1\.50\. Hang het bordje dichter bij de router\./);
      assert.equal(/dBm/.test(await page.innerText('#p-overzicht')), false);
      assert.equal(await page.getAttribute('#chain abbr', 'title'), '-84 dBm, 32%');
      assert.match(await page.evaluate(() => facts.name && document.getElementById('facts').textContent), /WiFi-signaal-84 dBm, 32%/);
      assert.equal(await page.isVisible('#p-overzicht >> text=Zoek dit bordje'), false);
    },
    async 'name on the network: only where supported'(page) {
      await page.goto(`${base}#instellingen/bordje`);
      await page.waitForFunction(() => _last);
      assert.equal(await page.isVisible('#mdns_enabled'), false);
      Object.assign(dev.status, { mdns_supported: true, mdns_name: 'serre.local' });
      dev.config.mdns_enabled = true;
      await page.evaluate(async () => { await loadStatus(); await loadCfg(); });
      assert.match(await page.innerText('#mdnsNow'), /http:\/\/serre\.local\//);
      await page.uncheck('#mdns_enabled');
      await page.click('#s-bordje [type=submit]');
      await page.waitForSelector('#msg.ok');
      assert.equal(dev.config.mdns_enabled, false);
    },
    async 'update check waits while the device is busy'(page) {
      let n = 0;
      dev.routes['GET /api/ota/check'] = send => ++n < 2 ? send(409, { error: 'bezig' })
        : send(200, { current_version: 'OTN-1.5.5', channel: 'stable', latest_version: 'OTN-1.5.5', message: 'Up-to-date' }, Object.assign(dev.status, { ota_message: 'Up-to-date' }));
      await page.goto(`${base}#onderhoud`);
      await page.click('text=Nu controleren');
      await page.waitForSelector('#mOta:has-text("Up-to-date")', { timeout: 15000 });
    },
    async 'upload: refused, lost and successful'(page) {
      const file = { name: 'opentempnode-esp32dev.bin', mimeType: 'application/octet-stream', buffer: Buffer.alloc(100000, 1) };
      let mode = 'refuse';
      dev.routes['POST /api/ota/upload'] = (send, { req }) => {
        if (mode === 'refuse') return send(500, { error: 'Firmware geweigerd: handtekening ongeldig' });
        if (mode === 'lost') return req.socket.destroy();
        send(200, { message: 'ok' });
        dev.down = true;
        setTimeout(() => { dev.down = false; Object.assign(dev.status, { uptime_sec: 3, firmware_version: 'OTN-1.5.6' }); }, 1500);
        return undefined;
      };
      await page.goto(base);
      await page.waitForFunction(() => _last);
      await page.click('nav >> text=Onderhoud');
      await page.click('text=Zelf een bestand installeren');
      await page.setInputFiles('#otaFile', file);
      await page.click('#btnUploadOta');
      await page.waitForSelector('#msg.bad:has-text("handtekening ongeldig")');
      mode = 'lost';
      await page.click('#btnUploadOta');
      await page.waitForSelector('#msg.bad:has-text("viel weg")');
      mode = 'ok';
      await page.click('#btnUploadOta');
      await page.waitForSelector('#offline:has-text("herstart")');
      await page.waitForSelector('#msg.ok:has-text("naar OTN-1.5.6")', { timeout: 20000 });
      assert.equal(await page.isVisible('#p-onderhoud'), true);
    },
    async 'diagnostics contain no private data'(page) {
      Object.assign(dev.status, { nieuw_veld: 'geheim' });
      await page.goto(base);
      await page.waitForFunction(() => _last);
      await page.click('nav >> text=Onderhoud');
      const [download] = await Promise.all([page.waitForEvent('download'), page.click('text=Diagnose downloaden')]);
      const text = fs.readFileSync(await download.path(), 'utf8');
      for (const secret of ['Serre', '10.0.0.7', '192.168', '123456', '00:11:22', 'geheim', 'Thuis', 'example.org']) {
        assert.equal(text.includes(secret), false, secret);
      }
      assert.ok(text.includes('wifi_phase'));
    },
  };

  let failed = 0;
  for (const [name, test] of Object.entries(tests)) {
    reset();
    const page = await browser.newPage({ acceptDownloads: true });
    const errors = [];
    page.on('pageerror', e => errors.push(e.message));
    page.setDefaultTimeout(10000);
    try {
      await test(page);
      assert.deepEqual(errors, []);
      console.log(`PASS ${name}`);
    } catch (e) {
      failed++;
      console.log(`FAIL ${name}\n${e.stack}\n${errors.join('\n')}`);
    }
    await page.close();
  }
  await browser.close();
  server.closeAllConnections();
  server.close();
  console.log(`${Object.keys(tests).length} tests, ${failed} failed`);
  process.exit(failed ? 1 : 0);
}
main();
