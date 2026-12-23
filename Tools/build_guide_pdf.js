// Requires Node.js and Playwright (npm install playwright). Creates the PDF next to a build guide (HTML): node build_guide_pdf.js <Build_Guide.html>
const {chromium} = require('playwright');
const html = require('path').resolve(process.argv[2]);
(async () => {
  const b = await chromium.launch();
  const p = await b.newPage({viewport: {width: 900, height: 1200}});
  await p.goto('file://' + html, {waitUntil: 'load'});
  await p.waitForTimeout(1500); // web fonts
  const [PAGE, OF] = await p.evaluate(() => document.documentElement.lang) === 'de' ? ['Seite', 'von'] : ['Page', 'of'];
  await p.evaluate(() => document.querySelectorAll('details').forEach(d => d.open = true));
  await p.pdf({path: html.replace(/\.html$/, '.pdf'), preferCSSPageSize: true, printBackground: true,
    displayHeaderFooter: true, headerTemplate: '<span></span>',
    footerTemplate: '<div style="width:100%;text-align:center;font-size:7px;color:#4D6278;font-family:sans-serif"><span class="title"></span> · ' + PAGE + ' <span class="pageNumber"></span> ' + OF + ' <span class="totalPages"></span></div>'});
  await b.close();
})();
