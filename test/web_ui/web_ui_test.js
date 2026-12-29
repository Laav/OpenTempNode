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
  mdns_name: '', firmware_version: 'OTN-1.5.5', ip: '192.168.1.50', uptime_sec: 1000, free_heap: 1, max_alloc: 1, heap_frag: 0,
  sensor_ok: true, sensor_status: 'OK', has_reading: true, temp_c: 21.5, raw_temp_c: 21.5, temp_min: 20, temp_max: 22,
  valid_reads: 3, temp_errors: 0, wifi_connected: true, ip_ok: true, wifi_status: 'Verbonden', wifi_phase: 'connected',
  wifi_mode: 'sta', wifi_dhcp: 'ok', wifi_test: 'none', reached_via: 'network', ap_active: false, ap_reason: 'none',
  ap_ssid: 'OpenTempNode-123456', ap_ip: '-', wifi_last_fail: 'none', ota_supported: true, tx_ok: 1, tx_fail: 0,
  partition: 'app0', logs: [{ up: 5, ep: 0, lvl: 'WRN', msg: 'fout bij Serre op 10.0.0.7 (3x)' }],
};
const baseConfig = {
  device_name: 'Serre', device_id: '1', sensor_type: 'ds18b20', wifi_ssid: 'Thuis', wifi_password_set: true,
  api_host: 'meting.example.org', api_https: true, admin_password_set: true, admin_user: 'admin', interval_sec: 900,
  dns_external: false, dns_server_1: '9.9.9.9', dns_server_2: '149.112.112.112',
};
const courseOf = (temps, more = {}) => ({
  slot_sec: 900, capacity: 96, interval_sec: 900, current_slot_age_sec: 300, second: '', temp_centi: temps, second_deci: [], ...more,
});

async function main() {
  const dev = {};
  const reset = () => Object.assign(dev, {
    status: { ...baseStatus }, config: { ...baseConfig }, history: courseOf([]), setup: false, down: false, hang: false, calls: [], routes: {},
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
      if (key === 'GET /api/setup/status') return send(200, { needs_admin_password: dev.setup, needs_wifi: dev.setup, device_name: 'Serre' });
      if (key === 'GET /api/status') {
        dev.overlap = Math.max(dev.overlap, ++dev.active);
        await new Promise(r => setTimeout(r, 30));
        dev.active--;
        return send(200, dev.status);
      }
      if (key === 'GET /api/history') return send(200, dev.history);
      if (key === 'GET /api/config') return send(200, dev.config);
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
      await page.goto(base);
      await page.click('text=Netwerken scannen >> visible=true');
      await page.click('#setupScanList button');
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
      assert.equal(dev.calls.filter(c => c.key === 'POST /api/setup').length, 1);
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
      await page.waitForFunction(() => document.getElementById('hdrBadge').textContent === 'OK');
      await page.click('nav >> text=Sensor');
      await page.fill('#device_name', 'Nieuwe naam');
      dev.down = true;
      await page.evaluate(() => poll());
      await page.waitForSelector('#offline:not(.hide)', { timeout: 15000 });
      dev.down = false;
      await page.waitForSelector('#offline', { state: 'hidden', timeout: 15000 });
      assert.equal(await page.inputValue('#device_name'), 'Nieuwe naam');
      assert.equal(await page.isVisible('#tab-api'), true);
    },
    async 'header: status and theme in one control'(page) {
      const badge = () => page.evaluate(() => [document.getElementById('hdrBadge').textContent, document.getElementById('hdrBadge').className]);
      await page.goto(base);
      await page.waitForFunction(() => document.getElementById('hdrBadge').textContent === 'OK');
      assert.deepEqual(await badge(), ['OK', 'hdr-stat s-ok']);
      assert.equal(await page.innerText('#hdrMeta'), 'esp32 • OTN-1.5.5 • 192.168.1.50');
      const before = await page.evaluate(() => effectiveTheme());
      await page.click('#btnTheme');
      const after = await page.evaluate(() => effectiveTheme());
      assert.notEqual(after, before);
      assert.equal(await page.getAttribute('#btnTheme', 'aria-label'), `Schakel naar ${after === 'dark' ? 'lichte' : 'donkere'} modus`);
      await page.setViewportSize({ width: 320, height: 640 });
      dev.status.sensor_ok = false;
      await page.evaluate(() => loadStatus());
      assert.deepEqual(await badge(), ['Sensorfout', 'hdr-stat s-bad']);
      assert.ok(await page.evaluate(() => document.querySelector('.hdr-ctl').getBoundingClientRect().right <= innerWidth));
    },
    async 'update status: a failed check is not shown as good'(page) {
      const pill = () => page.evaluate(() => document.querySelector('#mOtaStat span').className);
      await page.goto(base);
      await page.waitForFunction(() => document.querySelector('#mOtaStat span'));
      assert.equal(await pill(), 'pill pill-mut');
      dev.status.ota_message = 'Antwoord onvolledig ontvangen (0 B, code -10)';
      await page.evaluate(() => loadStatus());
      assert.equal(await pill(), 'pill pill-warn');
      Object.assign(dev.status, { ota_message: 'Up-to-date', ota_latest_version: 'OTN-1.5.5' });
      await page.evaluate(() => loadStatus());
      assert.equal(await pill(), 'pill pill-ok');
    },
    async 'polling never overlaps'(page) {
      await page.goto(base);
      await page.evaluate(() => Promise.all([poll(), poll(), loadStatus(), loadStatus()]));
      assert.equal(dev.overlap, 1);
    },
    async 'save: device does not answer'(page) {
      await page.goto(base);
      await page.click('nav >> text=Sensor');
      await page.waitForFunction(() => document.getElementById('api_host').value !== '');
      await page.evaluate(() => { const f = api; api = (u, o) => f(u, o, 500); });
      dev.hang = true;
      await page.click('text=Instellingen opslaan >> visible=true');
      await page.waitForSelector('#msg:has-text("niet op tijd")');
      assert.equal(await page.isEnabled('text=Instellingen opslaan >> visible=true'), true);
    },
    async 'save: cut off answer is not a success'(page) {
      dev.routes['POST /api/config'] = send => send(200, '{"message":"Config');
      await page.goto(base);
      await page.click('nav >> text=Sensor');
      await page.waitForFunction(() => document.getElementById('api_host').value !== '');
      await page.click('text=Instellingen opslaan >> visible=true');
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
      await page.click('nav >> text=Netwerk');
      await page.waitForFunction(() => document.getElementById('wifi_ssid').value === 'Thuis');
      await page.fill('#wifi_ssid', 'Ander');
      await page.fill('#wifi_password', 'wachtwoord1');
      await page.click('text=Testen en opslaan');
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
      await page.click('nav >> text=Netwerk');
      await page.fill('#wifi_ssid', 'é'.repeat(20));
      await page.click('text=Testen en opslaan');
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
      dev.routes['POST /api/config'] = send => { dev.config.dns_external = true; send(200, { message: 'ok', wifi_test: false }); };
      await page.goto(base);
      await page.click('nav >> text=Netwerk');
      await page.waitForFunction(() => document.getElementById('wifi_ssid').value === 'Thuis');
      assert.equal(await page.isChecked('#dns_external'), false);
      await page.check('#dns_external');
      assert.equal(await page.inputValue('#dns_server_1'), '9.9.9.9');
      await page.click('text=DNS opslaan');
      await page.waitForSelector('#msg.ok');
      assert.deepEqual(JSON.parse(dev.calls.find(c => c.key === 'POST /api/config').body),
        { dns_external: true, dns_server_1: '9.9.9.9', dns_server_2: '149.112.112.112' });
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
      assert.equal(await page.isVisible('#sTrend'), false);
      // One missed quarter is bridged, an outage is not
      await reload(courseOf([2000, null, 2000, 2010, 2020, 2030, 2040, 2050, 2060, 2070]));
      assert.equal(await moves(), 1);
      assert.equal(await text('sTrend'), '↗ 0,4 °C per uur');
      await reload(courseOf([2000, 2000, null, null, null, null, -550, -550, -550, -550, -550, -550, -550, -550, -550, -550]));
      assert.equal(await moves(), 2);
      assert.equal(await text('sTrend'), '→ stabiel');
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
    async 'course: a week, second value and CSV'(page) {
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
      const [file] = await Promise.all([page.waitForEvent('download'), page.click('text=Downloaden als CSV')]);
      const lines = fs.readFileSync(await file.path(), 'utf8').split('\r\n');
      assert.equal(lines[0], '\uFEFFBegin kwartier;Temperatuur (°C);Luchtvochtigheid (%)');
      assert.match(lines[1], /^\d{4}-\d\d-\d\d \d\d:\d\d;15,00;45,5$/);
      assert.match(lines[672], /;20,00;$/);
      assert.equal(lines.length, 674);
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
    async 'extras: off by default, limits checked and shown'(page) {
      Object.assign(dev.config, { limits_enabled: false, reading_api_enabled: false, limit_min_c: 5, limit_max_c: 40 });
      dev.routes['POST /api/config'] = (send, { body }) => { Object.assign(dev.config, JSON.parse(body)); send(200, { message: 'ok' }); };
      await page.goto(base);
      await page.click('nav >> text=Sensor');
      await page.waitForFunction(() => document.getElementById('api_host').value !== '');
      assert.equal(await page.isChecked('#limits_enabled'), false);
      assert.equal(await page.isChecked('#reading_api_enabled'), false);
      assert.equal(await page.isVisible('#limit_min_c'), false);
      await page.check('#limits_enabled');
      await page.fill('#limit_max_c', '');
      await page.click("text=Extra's opslaan");
      await page.waitForSelector('#msg.bad:not(.hide)');
      assert.equal(dev.config.limits_enabled, false);
      await page.fill('#limit_max_c', '35.5');
      await page.click("text=Extra's opslaan");
      await page.waitForSelector('#msg.ok:not(.hide)');
      assert.deepEqual([dev.config.limits_enabled, dev.config.limit_min_c, dev.config.limit_max_c, dev.config.reading_api_enabled], [true, 5, 35.5, false]);
      dev.status.limit_state = 'high';
      await page.evaluate(() => loadStatus());
      assert.deepEqual(await page.evaluate(() => [hdrBadge.textContent, hdrBadge.className]), ['Te warm', 'hdr-stat s-warn']);
    },
    async 'spare WiFi: opt-in, checked, and absent from the diagnosis'(page) {
      dev.routes['POST /api/config'] = (send, { body }) => {
        const { wifi2_password, ...rest } = JSON.parse(body);
        Object.assign(dev.config, rest, wifi2_password ? { wifi2_password_set: true } : {});
        send(200, { message: 'ok' });
      };
      await page.goto(base);
      await page.click('nav >> text=Netwerk');
      await page.waitForFunction(() => document.getElementById('wifi_ssid').value === 'Thuis');
      assert.equal(await page.isChecked('#wifi2_enabled'), false);
      assert.equal(await page.isVisible('#wifi2_ssid'), false);
      await page.check('#wifi2_enabled');
      await page.click('text=Reserve-WiFi opslaan');
      await page.waitForSelector('#msg.bad:not(.hide)');
      await page.fill('#wifi2_ssid', 'BuurmanGast');
      await page.fill('#wifi2_password', 'kort');
      await page.click('text=Reserve-WiFi opslaan');
      await page.waitForSelector('#msg:has-text("8 tot 63")');
      assert.equal(dev.config.wifi2_enabled, undefined);
      await page.fill('#wifi2_password', 'reserve-geheim');
      await page.click('text=Reserve-WiFi opslaan');
      await page.waitForSelector('#msg.ok:not(.hide)');
      assert.deepEqual([dev.config.wifi2_enabled, dev.config.wifi2_ssid], [true, 'BuurmanGast']);
      await page.waitForFunction(() => document.getElementById('wifi2_password').value === '');
      assert.match(await page.innerText('#wifi2PwdHint'), /ingesteld/);
      dev.status.wifi_spare = true;
      dev.status.logs = [{ up: 5, ep: 0, lvl: 'INF', msg: 'verbonden met BuurmanGast' }];
      await page.evaluate(() => loadStatus());
      assert.equal(await page.evaluate(() => cmWifi.textContent), 'Reserve-WiFi');
      const [file] = await Promise.all([page.waitForEvent('download'), page.evaluate(() => exportDiag())]);
      const text = fs.readFileSync(await file.path(), 'utf8');
      assert.equal(text.includes('BuurmanGast'), false);
      assert.equal(JSON.parse(text).wifi_spare, true);
    },
    async 'portal options: off by default, warning without rollback'(page) {
      dev.status.hw_rollback = false;
      dev.routes['POST /api/config'] = (send, { body }) => { Object.assign(dev.config, JSON.parse(body)); send(200, { message: 'ok' }); };
      await page.goto(base);
      await page.waitForFunction(() => _last && document.getElementById('api_host').value !== '');
      await page.click('nav >> text=Onderhoud');
      assert.equal(await page.isChecked('#portal_updates_enabled'), false);
      assert.equal(await page.isVisible('#portalUpdRisk'), true);
      await page.check('#portal_updates_enabled');
      await page.click('#tab-maint >> text=Instellingen opslaan');
      await page.waitForSelector('#msg.ok:not(.hide)');
      assert.equal(dev.config.portal_updates_enabled, true);
      Object.assign(dev.status, { hw_rollback: true });
      await page.evaluate(async () => { await loadStatus(); });
      assert.equal(await page.isVisible('#portalUpdRisk'), false);
      dev.status.ota_supported = false;
      await page.evaluate(async () => { await loadStatus(); });
      assert.equal(await page.isVisible('#portal_updates_enabled'), false);
      await page.click('nav >> text=Sensor');
      assert.equal(await page.isChecked('#health_enabled'), false);
      await page.check('#health_enabled');
      await page.click("text=Extra's opslaan");
      await page.waitForFunction(() => !_busy.save);
      assert.equal(dev.config.health_enabled, true);
    },
    async 'name on the network: only where supported'(page) {
      await page.goto(base);
      await page.waitForFunction(() => _last);
      await page.click('nav >> text=Netwerk');
      assert.equal(await page.isVisible('#mdnsCard'), false);
      Object.assign(dev.status, { mdns_supported: true, mdns_name: 'serre.local' });
      dev.config.mdns_enabled = true;
      dev.routes['POST /api/config'] = (send, { body }) => { Object.assign(dev.config, JSON.parse(body)); send(200, { message: 'ok' }); };
      await page.evaluate(async () => { await loadStatus(); await loadCfg(); });
      assert.match(await page.innerText('#mdnsNow'), /http:\/\/serre\.local\//);
      await page.uncheck('#mdns_enabled');
      await page.click('#mdnsCard button');
      await page.waitForSelector('#msg.ok:not(.hide)');
      assert.equal(dev.config.mdns_enabled, false);
      assert.equal(await page.isChecked('#mdns_enabled'), false);
    },
    async 'update check waits while the device is busy'(page) {
      let n = 0;
      dev.routes['GET /api/ota/check'] = send => ++n < 2 ? send(409, { error: 'bezig' })
        : send(200, { current_version: 'OTN-1.5.5', channel: 'stable', latest_version: 'OTN-1.5.5', message: 'Up-to-date' });
      await page.goto(base);
      await page.click('nav >> text=Onderhoud');
      await page.click('text=Nu controleren');
      await page.waitForSelector('#updOut:has-text("Up-to-date")', { timeout: 15000 });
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
      await page.click('nav >> text=Onderhoud');
      await page.waitForFunction(() => window._admSet === true);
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
      assert.equal(await page.isVisible('#tab-maint'), true);
    },
    async 'diagnostics contain no private data'(page) {
      Object.assign(dev.status, { nieuw_veld: 'geheim' });
      await page.goto(base);
      await page.click('nav >> text=Systeem');
      await page.waitForFunction(() => document.getElementById('api_host').value !== '');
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
