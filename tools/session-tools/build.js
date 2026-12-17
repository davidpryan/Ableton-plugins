// Inlines the sources into one self-contained page: dist/session-tools.html.
'use strict';
const fs = require('fs');
const path = require('path');
const read = (p) => fs.readFileSync(path.join(__dirname, p), 'utf8');
const sample = require('./test/fixture.js').build();
const safe = (js) => js.replace(/<\/script/gi, '<\\/script');
const scripts = [
  `<script>${safe(read('src/als.js'))}</script>`,
  `<script id="loudness-src">${safe(read('src/loudness.js'))}</script>`,
  `<script>window.SessionTools.sampleSet = ${JSON.stringify(sample).replace(/</g, '\\u003c')};</script>`,
  `<script>${safe(read('src/app.js'))}</script>`,
].join('\n');
const html = read('src/index.html').replace('<!--INLINE-->', () => scripts);
fs.mkdirSync(path.join(__dirname, 'dist'), { recursive: true });
fs.writeFileSync(path.join(__dirname, 'dist/session-tools.html'), html);
console.log(`dist/session-tools.html ${(html.length / 1024).toFixed(0)} KB`);
