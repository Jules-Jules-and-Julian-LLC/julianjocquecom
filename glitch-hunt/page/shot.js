// screenshots of the built page at laptop and phone width, light and dark; prints overflow and errors
const { chromium } = require('playwright');
const out = process.argv[2] || '/tmp/claude-0/s/758334020455/scratchpad/gh';
(async () => {
  const b = await chromium.launch();
  await Promise.all([[1280, 900, 'wide', 'light'], [390, 844, 'phone', 'dark']].map(async ([w, h, n, scheme]) => {
    const p = await b.newPage({ viewport: { width: w, height: h }, colorScheme: scheme }); p.setDefaultTimeout(5000);
    const errs = []; p.on('pageerror', e => errs.push(String(e)));
    await p.goto('file://' + __dirname + '/dist/index.html'); await p.waitForTimeout(300);
    await p.screenshot({ path: `${out}-${n}.png` }); await p.screenshot({ path: `${out}-${n}-full.png`, fullPage: true });
    const of = await p.evaluate(() => document.documentElement.scrollWidth - innerWidth);
    let dlg = 'no doc button'; const d = await p.$('[data-doc]'); if (d) { await d.click(); dlg = await p.evaluate(() => document.getElementById('dlg').open); await p.screenshot({ path: `${out}-${n}-dlg.png` }); }
    console.log(n, scheme, 'overflow', of, 'errors', errs.length, errs.slice(0, 2).join(' '), '|', await p.textContent('#count'), '| dialog', dlg);
  }));
  await b.close();
})().catch(e => { console.error(String(e).slice(0, 300)); process.exit(1); });
