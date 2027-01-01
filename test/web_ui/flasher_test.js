// Runs the flasher page in a real browser against a simulated serial port.
// Usage: node test/web_ui/flasher_test.js   (needs playwright or playwright-core and Chrome/Chromium)
const fs = require('fs');
const path = require('path');
const assert = require('assert');
let playwright;
try { playwright = require('playwright'); } catch { playwright = require('playwright-core'); }

const html = fs.readFileSync(path.join(__dirname, '../../flasher/index.html'), 'utf8');
const banner = mode => `ESP-ROM:esp32s3-20210327\r\nrst:0x15 (USB_UART_CHIP_RESET),boot:${mode}\r\n`;
const download = banner('0x0 (DOWNLOAD(USB/UART0))') + 'waiting for download\r\n';
const normal = banner('0x8 (SPI_FAST_FLASH_BOOT)');
const answer = 'OTN:AP {"ssid":"OpenTempNode-1","password":"geheim123","url":"http://192.168.4.1/","fw":"OTN-2.0.1"}\r\n';

async function main() {
  const browser = await playwright.chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : {});

  // chunks: [ms after opening, text]. onRestart: text the board writes 1 s after a restart by the page.
  // deaf: the board never accepts data, as OTN-2.0.1 on an ESP32-S3 after data during its start.
  async function query(chunks, { deaf = false, onRestart = '' } = {}) {
    const page = await browser.newPage();
    await page.route('**/*', r => (new URL(r.request().url()).hostname === 'localhost'
      ? r.fulfill({ contentType: 'text/html; charset=utf-8', body: html }) : r.abort()));
    await page.addInitScript(({ list, deaf, onRestart }) => {
      let opened = 0, rts = false, send = () => {};
      window.firstWriteMs = null;
      const port = {
        getInfo: () => ({ usbVendorId: 0x303A, usbProductId: 0x1001 }),
        setSignals: async s => {
          if (rts && !s.requestToSend) setTimeout(() => send(onRestart), 1000);
          rts = !!s.requestToSend;
        },
        open: async () => {
          opened = Date.now();
          port.writable = new WritableStream({
            write(_, controller) {
              if (window.firstWriteMs === null) window.firstWriteMs = Date.now() - opened;
              if (deaf) return new Promise((_, no) => controller.signal.addEventListener('abort', () => no(new Error('aborted'))));
            },
          });
          port.readable = new ReadableStream({
            start(c) {
              send = text => { try { c.enqueue(new TextEncoder().encode(text)); } catch {} };
              for (const [ms, text] of list) setTimeout(() => send(text), ms);
            },
          });
        },
        close: async () => { port.readable = port.writable = null; window.portClosed = true; },
      };
      Object.defineProperty(navigator, 'serial', { value: { requestPort: async () => port } });
    }, { list: chunks, deaf, onRestart });
    await page.goto('http://localhost/');
    const start = Date.now();
    await page.click('#btnShowAp');
    await page.waitForSelector('#btnShowAp:not([disabled])', { timeout: 40000 });
    const result = {
      sec: (Date.now() - start) / 1000,
      status: await page.textContent('#apStatus'),
      password: await page.textContent('#apPwd'),
      closed: await page.evaluate(() => window.portClosed === true),
      firstWriteMs: await page.evaluate(() => window.firstWriteMs),
    };
    await page.close();
    return result;
  }

  // The test version: hidden unless it is newer than the stable version, off by default, and only installed with the box ticked
  for (const [version, stable, offered] of [
    [null, 'OTN-2.0.2', false],
    ['OTN-2.0.2-beta.1', 'OTN-2.0.1', true],
    ['OTN-2.0.10-beta.1', 'OTN-2.0.9', true],
    ['OTN-2.0.2-beta.1', 'OTN-2.0.2', false],
    ['OTN-2.0.2-beta.1', 'OTN-2.1.0', false],
    ['OTN-2.0.2-beta.1', null, false],
  ]) {
    const page = await browser.newPage();
    await page.route('**/*', r => {
      const url = new URL(r.request().url());
      if (url.hostname !== 'localhost') return r.abort();
      const served = { '/beta/manifest.json': version, '/manifest.json': stable };
      if (url.pathname in served) {
        const value = served[url.pathname];
        return value ? r.fulfill({ json: { version: value } }) : r.fulfill({ status: 404 });
      }
      return r.fulfill({ contentType: 'text/html; charset=utf-8', body: html });
    });
    const answered = Promise.all(['/beta/manifest.json', '/manifest.json'].map(p => page.waitForResponse(res => new URL(res.url()).pathname === p)));
    await page.goto('http://localhost/');
    await answered;
    const manifest = () => page.getAttribute('esp-web-install-button', 'manifest');
    if (offered) {
      await page.waitForSelector('#betaRow', { state: 'visible' });
      assert.strictEqual(await page.textContent('#betaVersion'), version);
      assert.strictEqual(await manifest(), 'manifest.json');
      await page.check('#chkBeta');
      assert.strictEqual(await manifest(), 'beta/manifest.json');
      await page.uncheck('#chkBeta');
    } else {
      await page.waitForTimeout(300);
      assert(!(await page.isVisible('#betaRow')));
    }
    assert.strictEqual(await manifest(), 'manifest.json');
    if (offered && process.env.SHOT) await page.screenshot({ path: process.env.SHOT, clip: { x: 0, y: 0, width: 1000, height: 420 } });
    await page.close();
  }

  const bootLine = '[AP] Beveiligd setup-netwerk gestart: SSID=OpenTempNode-2  WPA2-wachtwoord=start456  URL=http://192.168.4.1/\n';
  const [stuck, restarted, silent, starting, deafBoard] = await Promise.all([
    query([[100, download]]),
    query([[100, download], [2000, normal], [6500, answer]]),
    query([]),
    query([[1000, normal + bootLine]]),
    query([], { deaf: true, onRestart: normal + bootLine }),
  ]);

  // Stuck in download mode: says so quickly instead of waiting for the full 30 seconds
  assert.match(stuck.status, /downloadstand.*RST/);
  assert(stuck.sec < 10, `took ${stuck.sec} s`);
  assert(stuck.closed);
  // A normal start after the download banner: keep waiting for the password
  assert.strictEqual(restarted.password, 'geheim123');
  assert.match(restarted.status, /opgehaald/);
  // No output at all on the built-in USB port
  assert.match(silent.status, /Geen antwoord.*RST/);
  assert(silent.closed);

  // The board writes the password itself while starting; nothing may be sent to it during the start
  assert.strictEqual(starting.password, 'start456');
  assert.strictEqual(starting.firstWriteMs, null);
  // A board that no longer receives is restarted once and the port is released afterwards
  assert(deafBoard.firstWriteMs >= 3000, `first write after ${deafBoard.firstWriteMs} ms`);
  assert.strictEqual(deafBoard.password, 'start456');
  assert(deafBoard.closed);

  await browser.close();
  console.log('flasher page: ok');
}

main().catch(err => { console.error(err); process.exit(1); });
