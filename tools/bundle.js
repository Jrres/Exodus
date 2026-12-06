// Inlines every script into one self-contained HTML file (solo mode only): dist/exodus-solo.html
'use strict';
const fs = require('fs');
const path = require('path');
const root = path.join(__dirname, '..');
let html = fs.readFileSync(path.join(root, 'client/index.html'), 'utf8');
html = html.replace(/<script src="\/(shared|client)\/([\w.]+)"><\/script>/g, (_, dir, file) => {
  const src = fs.readFileSync(path.join(root, dir, file), 'utf8').replace(/<\/script/gi, '<\\/script');
  return '<script>\n' + src + '\n</script>';
});
fs.mkdirSync(path.join(root, 'dist'), { recursive: true });
fs.writeFileSync(path.join(root, 'dist/exodus-solo.html'), html);
console.log('wrote dist/exodus-solo.html', (html.length / 1024).toFixed(0) + ' KB');
