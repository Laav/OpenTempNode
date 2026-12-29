// Regenerates docs/screenshots from the embedded web page with made-up device data.
// Usage: node tools/web_screenshots.js [output directory]   (needs Playwright, see test/web_ui/web_ui_test.js)
const fs = require('fs');
const path = require('path');
let playwright;
try { playwright = require('playwright'); } catch { playwright = require('playwright-core'); }

const root = path.join(__dirname, '..');
const read = file => fs.readFileSync(path.join(root, file), 'utf8');
const out = process.argv[2] || path.join(root, 'docs/screenshots');
const html = read('src/web/web_assets.h').split('R"HTML(')[1].split(')HTML"')[0];
const version = read('platformio.ini').match(/^fw_version\s*=\s*(\S+)/m)[1];
const now = 1798455600;  // 28-12-2026 12:00 in Amsterdam

const status = {
  device_name: 'AED Dorpshuis', device_id: '12345678', chip_id: '12345678', mac: 'AA:BB:CC:DD:EE:FF',
  hardware_type: 'esp8266-nodemcu', firmware_version: version, partition: 'esp8266-single-ota', hw_rollback: false,
  ip: '192.168.1.42', ip_ok: true, server_epoch: now, uptime_sec: 94235, reset_reason: 'Software/System restart',
  free_heap: 27264, min_free_heap: 25400, max_alloc: 21232, min_max_alloc: 17776, heap_frag: 20,
  has_reading: true, temp_c: 20, raw_temp_c: 20.4, temp_offset_c: -0.4, temp_min: 17.2, temp_max: 21.5,
  valid_reads: 142, temp_errors: 0, sensor_ok: true, sensor_status: 'OK', sensor_type: 'ds18b20',
  sensor_addr: '28FF1234567890AB', sensors_found: '28FF1234567890AB 28FF1234567890CD',
  server_accepts: 3, sensor2_status: 'OK', temp2_c: 6.8, onewire_pin: 13, last_read_epoch: now - 240, last_send_epoch: now - 238,
  next_measurement_sec: 660, missed_measurements: 0, last_http_status: 200, last_tls: true, last_mfln: true,
  api_reachability: 'reachable', tls_status: 'ok', tx_ok: 142, tx_fail: 0, last_tx_error: '',
  wifi_connected: true, wifi_status: 'Verbonden', wifi_phase: 'connected', wifi_mode: 'sta', wifi_dhcp: 'ok',
  wifi_test: 'none', wifi_last_fail: 'none', wifi_attempts: 0, wifi_disconnects: 0, rssi: -64,
  last_wifi_connect_epoch: now - 94200, reached_via: 'network', ap_active: false, ap_reason: 'none', ap_ip: '-',
  ntp_status: 'synced', ntp_synced: true, ota_supported: true, ota_channel: 'stable', ota_message: 'Up-to-date',
  ota_latest_version: version,
  logs: [
    { up: 0, ep: 0, lvl: 'INF', msg: `Start ${version} (esp8266-nodemcu, reset=Software/System restart)` },
    { up: 18, ep: 0, lvl: 'INF', msg: 'Sensor OK: DS18B20 (GPIO13)' },
    { up: 93997, ep: now - 238, lvl: 'INF', msg: 'API OK (HTTP 200)' },
  ],
};
const config = {
  device_name: status.device_name, device_id: status.device_id, sensor_type: 'ds18b20', onewire_pin: 13, i2c_sda_pin: 4,
  i2c_scl_pin: 5, temp_offset_c: -0.4, hum_offset_pct: 0, pres_offset_hpa: 0, wifi_ssid: 'MijnWiFi', wifi_password_set: true,
  api_enabled: true, api_https: true, api_host: 'meting.example.org', api_path: '/includes/public/meting.inc.php',
  api_port: 443, api_key_set: true, hmac_secret_set: false, auth_mode: 'bearer', interval_sec: 900, timeout_sec: 15,
  admin_user: 'admin', admin_password_set: true, ota_manifest_url: 'https://laav.github.io/OpenTempNode/ota',
  ota_check_enabled: true, ota_check_days: 21, ota_channel: 'stable', ntp_server_1: 'pool.ntp.org',
  ntp_server_2: 'time.cloudflare.com', dns_external: false, dns_server_1: '9.9.9.9', dns_server_2: '149.112.112.112',
  sensor2_id: '28FF1234567890CD', led_enabled: true, led_pin: 2, buffer_enabled: true, portal_config_enabled: true,
  wifi2_enabled: false, wifi2_ssid: '', health_enabled: true, portal_updates_enabled: false,
};

// A day in a living room: cool night, heating at seven and at five, a window open for a while
const course = [[0, 18.1], [3, 17.5], [6.5, 17.2], [7, 17.4], [9, 19.8], [12, 20], [14.5, 19.7], [15, 18.6], [16, 19.2],
  [17, 19.4], [19, 21.3], [21, 21.5], [22.5, 20.6], [24, 18.1]];
function demoTemp(hour) {
  const i = course.findIndex(([h]) => h > hour), [h0, t0] = course[i - 1], [h1, t1] = course[i];
  const x = (hour - h0) / (h1 - h0);
  return t0 + (t1 - t0) * x * x * (3 - 2 * x) + 0.04 * Math.sin(hour * 9) * Math.sin(hour * 2.3);
}
const history = {
  slot_sec: 900, capacity: 96, interval_sec: 900, current_slot_age_sec: 235, second: 'temperature_2',
  temp_centi: Array.from({ length: 96 }, (_, i) => Math.round(demoTemp((((12 - (95 - i) / 4) % 24) + 24) % 24) * 100)),
  second_deci: Array.from({ length: 96 }, (_, i) => Math.round(68 + 14 * Math.sin((i - 20) / 15.3))),
};

async function main() {
  const browser = await playwright.chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : {});

  async function open(width, height, { theme = 'light', setup = false } = {}) {
    const context = await browser.newContext({
      viewport: { width, height }, deviceScaleFactor: 2, locale: 'nl-NL', timezoneId: 'Europe/Amsterdam', colorScheme: theme,
    });
    const page = await context.newPage();
    await page.clock.setFixedTime(now * 1000);
    await page.route('**/*', route => {
      const url = new URL(route.request().url());
      const answers = {
        '/api/status': status, '/api/history': history, '/api/config': config,
        '/api/setup/status': {
          needs_admin_password: setup, needs_wifi: setup, device_name: status.device_name,
          hardware_type: status.hardware_type, firmware_version: version,
          ...(setup && { sensor_type: 'ds18b20', sensor_ok: true, temp_c: 19.6, device_name: 'OpenTempNode-12345678' }),
        },
        '/api/wifi/scan': { status: 'done', networks: [
          { ssid: 'MijnWiFi', rssi: -64, encrypted: true, security: 'WPA2', channel: 6 },
          { ssid: 'Gasten', rssi: -71, encrypted: true, security: 'WPA2', channel: 11 }] },
        '/api/sensor/read': { message: 'ok' }, '/api/test-send': { message: 'ok' },
        '/api/test-send/status': { pending: false, done: true, ok: true, message: 'ok' },
      };
      if (url.hostname !== 'otn.test') return route.abort();
      if (url.pathname === '/') return route.fulfill({ contentType: 'text/html; charset=utf-8', body: html });
      if (url.pathname === '/flasher') return route.fulfill({ contentType: 'text/html; charset=utf-8', body: read('flasher/index.html') });
      return answers[url.pathname] ? route.fulfill({ json: answers[url.pathname] }) : route.fulfill({ status: 404, json: {} });
    });
    return page;
  }
  const save = (page, name) => page.screenshot({ path: path.join(out, name) });

  const ready = page => page.waitForFunction(() => document.querySelector('#hdrMeta.ok') && document.querySelector('#hPlot path'));
  for (const [name, height, hash, theme] of [
    ['01-overzicht', 880, 'overzicht', 'light'], ['02-instellingen', 760, 'instellingen/bordje', 'light'],
    ['03-sensor', 1080, 'instellingen/sensor', 'light'], ['04-server', 1040, 'instellingen/server', 'light'],
    ['11-wifi', 900, 'instellingen/wifi', 'light'],
    ['05-onderhoud', 1360, 'onderhoud', 'light'], ['07-controle', 480, 'controle', 'light'],
    ['09-overzicht-donker', 880, 'overzicht', 'dark'],
  ]) {
    const page = await open(1080, height, { theme });
    await page.goto('http://otn.test/');
    await ready(page);
    await page.evaluate(h => { location.hash = h; }, hash);
    if (hash === 'controle') await page.waitForSelector('#checkEnd:not(.hide)');
    if (hash === 'instellingen/wifi') {
      await page.click('#nets button, #s-wifi >> text=Netwerken zoeken');
      await page.click('#nets button:has-text("Gasten")');
    }
    await page.mouse.move(0, 0);
    await page.waitForTimeout(400);
    await save(page, `${name}.png`);
    await page.context().close();
  }

  const setup = await open(1080, 1010, { setup: true });
  await setup.goto('http://otn.test/');
  await setup.waitForSelector('#p-setup:not(.hide)');
  await save(setup, '08-eerste-setup.png');

  const flasher = await open(960, 1340);
  await flasher.goto('http://otn.test/flasher', { waitUntil: 'domcontentloaded' });
  // The installer comes from a CDN; without it the messages for other browsers would show
  await flasher.addStyleTag({ content: 'esp-web-install-button [slot=unsupported],esp-web-install-button [slot=not-allowed]{display:none}' });
  await save(flasher, '06-flasher.png');

  const shots = [];
  for (const theme of ['light', 'dark']) {
    const page = await open(390, 844, { theme });
    await page.goto('http://otn.test/');
    await ready(page);
    shots.push(`data:image/png;base64,${(await page.screenshot()).toString('base64')}`);
  }
  const frame = await open(860, 900);
  await frame.setContent(`<body style="margin:0;height:900px;display:flex;gap:32px;align-items:center;justify-content:center;background:#e4e6e1">
    ${shots.map(src => `<img src="${src}" width="380" style="border-radius:22px;box-shadow:0 10px 30px rgba(16,24,40,.18)">`).join('')}`);
  await frame.waitForFunction(() => [...document.images].every(i => i.complete));
  await save(frame, '10-mobiel.png');
  await browser.close();
}
main().catch(e => { console.error(e); process.exit(1); });
