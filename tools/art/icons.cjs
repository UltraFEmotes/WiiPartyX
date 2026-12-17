// The icons are original Blender renders. Embed them directly so the SVGs and
// the Wii textures use identical silhouettes without any system image libraries.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const pieces = new Map();
function png(name) {
  if (!pieces.has(name))
    pieces.set(name,fs.readFileSync(path.join(__dirname,'../../assets/models',name+'.png')));
  return pieces.get(name);
}
function model(name, x, y, size) {
  return `<image x="${x-size/2}" y="${y-size/2}" width="${size}" height="${size}" href="data:image/png;base64,${png(name).toString('base64')}"/>`;
}
const rect = (x,y,w,h,r,fill,extra='') => `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${fill}" ${extra}/>`;
const circle = (x,y,r,fill,extra='') => `<circle cx="${x}" cy="${y}" r="${r}" fill="${fill}" ${extra}/>`;
const line = (d,stroke,width,extra='') => `<path d="${d}" fill="none" stroke="${stroke}" stroke-width="${width}" stroke-linejoin="round" stroke-linecap="round" ${extra}/>`;
const shape = (d,fill,extra='') => `<path d="${d}" fill="${fill}" ${extra}/>`;
const ref = id => `url(#${id})`;
const gradient = (id,colors) => `<linearGradient id="${id}" x1="0" y1="0" x2="0" y2="1">${colors.map((c,i)=>`<stop offset="${i/(colors.length-1)}" stop-color="${c}"/>`).join('')}</linearGradient>`;
const shadow = (x,y,w,h) => `<ellipse cx="${x}" cy="${y}" rx="${w}" ry="${h}" fill="url(#shadow)"/>`;
const shadowDef = '<radialGradient id="shadow"><stop stop-color="#1a1824" stop-opacity=".42"/><stop offset="1" stop-color="#1a1824" stop-opacity="0"/></radialGradient>';

// The route maps each space to a complete square, including the outer edge.
// Keep the icon back from adjoining spaces and align the border with the road.
function tile(kind) {
  const shop = kind === 'shop', back = kind === 'back';
  const edge = kind==='meteor' ? ['#fd4921','#ffba2e','#e13e2f'] : shop ? ['#ed5691','#ff87b4','#f94a86'] : back ? ['#3e6bdc','#7ba6ff','#3557c8'] : ['#eca512','#ffd64a','#efa614'];
  const wash = shop ? '#ffe0e8' : back ? '#dfe8ff' : '#fff1bd';
  const plate = 'M17 10 H111 Q111 17 118 17 V111 Q111 111 111 118 H17 Q17 111 10 111 V17 Q17 17 17 10Z';
  const rim = 'M21 15 H107 L113 21 V107 L107 113 H21 L15 107 V21Z';
  const art = kind==='meteor' ? meteor() : shop ? model('shop',64,61,96) : back ? returnArrow() :
    model('coin',64,63,92);
  return `<defs>${shadowDef}${gradient('edge',edge)}${gradient('pearl',[wash,'#fff','#fffff5',wash])}</defs>` +
    rect(0,0,128,128,0,ref('edge')) +
    shape(plate,ref('pearl'),'stroke="#ffffff" stroke-width="1.8"') +
    line(rim,edge[0],1.4,'opacity=".63"') +
    line('M26 20H102','#ffffff',2,'opacity=".9"')+
    line('M22 108H106',edge[0],3,'opacity=".45"')+
    shadow(65,103,45,7) +
    art;
}
// Back to Start: a return arrow, tail at the bottom right, head pointing left.
function returnArrow() {
  const arrow='M25 55L58 24V42H75Q103 42 103 71V93H82V73Q82 62 71 62H58V80Z';
  return '<defs>'+gradient('arrow',['#56caff','#2376f5','#4342bb'])+'</defs>'+
    shape(arrow,'#253484','transform="translate(0 4)"')+
    shape(arrow,ref('arrow'),'stroke="#2847aa" stroke-width="3" stroke-linejoin="round"')+
    line('M33 54L53 35M64 47H77Q93 48 97 62','#a0ecff',4)+
    rect(28,87,40,12,2,'#26376d')+rect(28,87,10,6,0,'white')+
    rect(48,87,10,6,0,'white')+rect(38,93,10,6,0,'white')+rect(58,93,10,6,0,'white');
}
function meteor() {
  return shape('M29 62Q41 46 85 24L76 42L108 19L96 64L91 53L80 91Z','#ec391e')+
    shape('M38 61L90 41L69 85Z','#ffb429')+circle(54,76,30,'#ffec65')+
    circle(54,76,24,'#713649')+circle(47,68,7,'#401e38')+circle(64,81,5,'#bc6554');
}
module.exports = { png, model, shadow, shadowDef, rect, circle, line, shape, gradient, ref, tile, meteor };
