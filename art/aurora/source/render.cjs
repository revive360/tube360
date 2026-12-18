// Renderiza gc, bk, icone e banner (HTML desta pasta) em PNG nos tamanhos exatos que tools/aurora-art.py espera.
// Uso: PLAYWRIGHT_CORE=<pasta do playwright-core> CHROME=<executavel do Chrome> node render.cjs [pasta-de-saida]
// A saida padrao e ./out; copie para art/aurora so o que quiser trocar (depois: tools/aurora-art.py build).
const path = require('path');
const fs = require('fs');
const { chromium } = require(process.env.PLAYWRIGHT_CORE || 'playwright-core');
const out = path.resolve(process.argv[2] || 'out');
fs.mkdirSync(out, { recursive: true });
(async () => {
  const browser = await chromium.launch({ executablePath: process.env.CHROME || '/usr/bin/google-chrome', args: ['--allow-file-access-from-files'] });
  for (const [name, width, height] of [['gc', 900, 600], ['bk', 1280, 720], ['icone', 256, 256], ['banner', 420, 95]]) {
    const page = await browser.newPage({ viewport: { width, height } });
    await page.goto('file://' + path.join(__dirname, name + '.html'));
    await page.evaluate(() => document.fonts.ready);
    await page.waitForTimeout(300);
    await page.screenshot({ path: path.join(out, name + '.png') });
    await page.close();
  }
  await browser.close();
})();
