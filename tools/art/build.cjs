'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {raster, tpl, layout, archive, brtex} = require('./wii.cjs');
const {tile,png} = require('./icons.cjs');
const {root, tex, effects, goods} = require('./market.cjs');

const workspace = path.resolve(__dirname, '../..');
const manifest = JSON.parse(fs.readFileSync(path.join(workspace, 'mod/wpmod.json')));
const checking = process.argv.includes('--check');
function output(file, data) {
  const dest = path.join(workspace, file);
  if (checking) assert.ok(data.equals(fs.readFileSync(dest)), 'Stale asset: ' + file);
  else {
    fs.mkdirSync(path.dirname(dest), {recursive:true});
    fs.writeFileSync(dest, data);
  }
  console.log(checking ? 'Verified' : 'Wrote', file, data.length, 'bytes');
}

for (const {label, title} of goods) {
  assert.equal(manifest.messages.en_EU[label], title, 'Host and shop names must agree');
}
function icon(svg) {
  return Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 128 128">' +
    svg + '</svg>\n');
}
output('mod/files/wpx.png', png('coin'));
output('mod/files/theme/shop.png', png('shop'));
output('mod/files/theme/dice.png', png('triple'));
const disc = 'mod/files/disc/';
const mist = `<defs><linearGradient id="ice" x2="0" y2="1">
  <stop stop-color="#78ebff"/><stop offset=".53" stop-color="#457ed5"/>
  <stop offset="1" stop-color="#44389a"/></linearGradient></defs>
  <rect width="128" height="128" fill="#233b83"/>
  <rect x="3" y="3" width="122" height="122" rx="17" fill="url(#ice)"/>
  <path fill="#e3faff" opacity=".44" d="M5 89Q19 68 32 86Q37 78 47 81V97H5ZM123 54Q107 42 99 64Q89 60 85 71H123Z"/>
  <path fill="#fff" d="M21 17L24 25L31 28L24 31L21 39L18 31L11 28L18 25ZM99 83L102 92L111 95L102 98L99 107L96 98L87 95L96 92Z"/>
  <g stroke-linecap="round" fill="none">
  <path d="M41 45C43 13 100 17 86 51C81 62 64 62 64 77M64 103v.1" stroke="#1d387c" stroke-width="26"/>
  <path d="M41 43C43 11 100 15 86 49C81 60 64 60 64 75M64 101v.1" stroke="#fff" stroke-width="16"/></g>`;
output(disc+'mr001/pictures/wpx_mist.brtex', brtex('wpx_mist',raster(mist,128,128)));
output('assets/textures/mist.svg',icon(mist));
for (let n = 1; n <= 6; ++n) {
  const name = 'wpx_times' + n;
  const art = `<defs><linearGradient id="gold" x2="0" y2="1">
    <stop stop-color="#fff99b"/><stop offset=".5" stop-color="#ffda39"/>
    <stop offset="1" stop-color="#ffa611"/></linearGradient></defs>
    <rect width="128" height="128" fill="#dc7805"/>
    <rect x="3" y="3" width="122" height="122" rx="15" fill="url(#gold)"/>
    <g fill="#342052" stroke="#342052" stroke-linecap="round">
    <path d="M17 49L47 79M17 79L47 49" stroke-width="12"/>
    <text x="85" y="97" text-anchor="middle" font-family="Play" font-weight="700"
          font-size="98" stroke-width="3">${n}</text></g>`;
  output(disc + 'mr001/pictures/' + name + '.brtex', brtex(name, raster(art,128,128)));
  output('assets/textures/times' + n + '.svg', icon(art));
}
const timg = {};
for (const [id, entry] of Object.entries(tex)) {
  const {svg, w, h, fmt} = entry;
  timg[id+'.tpl'] = tpl(raster(effects + svg, w, h), fmt);
}
output(disc + 'layout/mod/wpx/market.arc', archive({
  blyt: { 'market.brlyt': layout(root,tex) }, timg
}));
for (const type of ['token','shop','back','meteor']) {
  const art = tile(type);
  const image = raster(art,128,128);
  output(disc + 'mr001/pictures/wpx_' + type + '.brtex', brtex('wpx_' + type,image));
  output('assets/textures/' + type + '.svg', icon(art));
}
