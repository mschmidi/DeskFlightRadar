// Braucht Node.js und Playwright (npm install playwright). Erzeugt aus einer Bauanleitung (HTML) das PDF daneben: node bauanleitung_pdf.js <Bauanleitung.html>
const {chromium} = require('playwright');
const html = require('path').resolve(process.argv[2]);
(async () => {
  const b = await chromium.launch();
  const p = await b.newPage({viewport: {width: 900, height: 1200}});
  await p.goto('file://' + html, {waitUntil: 'load'});
  await p.waitForTimeout(1500); // eingebettete Schriften
  await p.evaluate(() => document.querySelectorAll('details').forEach(d => d.open = true));
  await p.pdf({path: html.replace(/\.html$/, '.pdf'), preferCSSPageSize: true, printBackground: true,
    displayHeaderFooter: true, headerTemplate: '<span></span>',
    footerTemplate: '<div style="width:100%;text-align:center;font-size:7px;color:#4D6278;font-family:sans-serif"><span class="title"></span> · Seite <span class="pageNumber"></span> von <span class="totalPages"></span></div>'});
  await b.close();
})();
