'use strict';
const fs = require('node:fs');
const path = require('node:path');
const {model, shadow, shadowDef, rect, circle, line, shape, gradient, ref} = require('./icons.cjs');
const catalog = fs.readFileSync(path.join(__dirname, '../../mod/include/x_catalog.inc'), 'utf8');
const goods = Array.from(catalog.matchAll(/^X_ITEM\(\w+, "([^"]+)", (\d+), "([^"]+)", "([^"]+)"\)/gm),
  ([_, label, price, title, effect]) => ({label, price: Number(price), title, effect}));
const pieces = ['double','triple','lucky','snail'];
if (goods.length !== pieces.length) throw new Error('Expected four items in x_catalog.inc');

const ink='#292b31', white='#ffffff', berry='#a90043';
const series = (n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('');
const group = (x,y,body)=>`<g transform="translate(${x} ${y})">${body}</g>`;
const stroke = (color,width)=>`stroke="${color}" stroke-width="${width}" stroke-linejoin="round"`;
const text = (x,y,s,size,fill=ink,sx=1.1,extra='',weight=700)=>
  `<text transform="translate(${x},${y}) scale(${sx},1)" font-family="Play" font-weight="${weight}" text-anchor="middle" font-size="${size}" fill="${fill}" ${extra}>${s}</text>`;
const outlined = (x,y,s,size,fill,edge,width,sx=1.12)=>
  text(x,y,s,size,edge,sx,stroke(edge,width)) + text(x,y,s,size,fill,sx);

const effects = `<defs>
${shadowDef}
${gradient('glass',['#fafafa','#acafb4','#767980','#ffffff'])}
${gradient('face',['#ffffff','#fefefe','#e9e9eb','#c4c7cd'])}
${gradient('enamel',['#c4e6ff','#f9fdff','#ffffff','#ffffff','#ddf0ff'])}
${gradient('button',['#fff','#fff','#ededee','#c2c4cd'])}
${gradient('focus',['#fffddd','#fff32c','#ffe100','#ff9304'])}
${gradient('price',['#2a86d0','#1352a4','#07347c'])}
${gradient('black',['#191a23','#020206','#424553'])}
${gradient('numbers',['#fff422','#ffcb06','#ff7800'])}
${gradient('pointer',['#fff','#fff','#d3ecff','#6bcaff'])}
${gradient('steel',['#f2f4f7','#c3c8d0','#8a9099','#e6e9ee'])}
${gradient('steelDark',['#cfd4da','#7d838c','#4a4f57','#9aa0a8'])}
${gradient('bagBand',['#ff6a9c','#ed1268','#c50d55'])}
${gradient('slime',['#d6ff8a','#7ed957','#3f9e2f'])}
${gradient('ball0',['#0073c0','#009ae9','#49c8ff'])}
${gradient('ball1',['#bf1231','#f13339','#ff8b82'])}
${gradient('ball2',['#098003','#14b839','#7be857'])}
${gradient('ball3',['#de8205','#eda600','#ffde4d'])}
<linearGradient id="ribbon"><stop stop-color="#ff6699"/><stop offset=".64" stop-color="#ed1268"/><stop offset="1" stop-color="#ef2873" stop-opacity="0"/></linearGradient>
<linearGradient id="rule"><stop stop-color="#fff"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></linearGradient>
<radialGradient id="light"><stop stop-color="#fff"/><stop offset=".26" stop-color="#fffceb"/><stop offset=".51" stop-color="#ffe35b" stop-opacity=".63"/><stop offset="1" stop-color="#ff9900" stop-opacity="0"/></radialGradient>
<pattern id="lines" width="4" height="3" patternUnits="userSpaceOnUse"><rect width="4" height="1" fill="url(#rule)" opacity=".17"/></pattern>
</defs>`;

function capsule(x,y,w,h) {
  return rect(x,y+4,w,h,h/2,'#000','opacity=".4"') +
    rect(x,y,w,h,h/2,ref('black'),'opacity=".78"') +
    rect(x+1.5,y+1.5,w-3,h-3,h/2-1.5,'none',stroke(white,3)) +
    rect(x+4,y+4,w-8,h-8,h/2-4,'none',stroke(ref('glass'),2)+' opacity=".75"');
}
function ribbon() {
  return rect(0,6,448,54,0,ref('ribbon')) + rect(0,6,380,54,0,ref('lines')) +
    rect(0,5,448,2,0,ref('rule')) + rect(0,59,448,2,0,ref('rule')) +
    model('shop',195,31,59) + outlined(330,44,'Island Shop',32,berry,white,4,1.15);
}
function card(i) {
  const {title,price} = goods[i];
  const n = [98,90,85,97][i];
  return rect(2,7,116,147,18,'#10132c','opacity=".48"') +
    rect(1,1,118,148,18,white) + rect(3,3,114,144,16,ref('glass')) +
    rect(5,5,110,139,14,ref('enamel')) +
    line('M9 27 Q9 9 23 9 H97 Q111 9 111 27',white,3.2,'opacity=".9"') +
    shadow(60,84,48,7) + model(pieces[i],60,48,n) +
    (i===2 ? rect(66,59,46,25,12,'#4d276d',stroke(white,2))+text(89,77,'x1-6',16,white,1) : '') +
    text(60,107,title,16,ink,1.055) +
    model('coin',44,126,25) + text(75,134,price,24,ref('price'),1.14);
}
function focus() {
  return rect(6,22,124,154,21,'none',stroke('#c16000',7)) +
    rect(6,21,124,154,21,'none',stroke(ref('focus'),6)) +
    rect(7,22,122,152,20,'none',stroke('#ffffdb',2)) +
    shape('M53 4 Q52 2 55 2 H81 Q84 2 83 4 L70 20 Q68 22 66 20Z','#ffb500',stroke(white,3)) +
    line('M57 5 H79','#fff076',3);
}
function details() {
  let s = rect(2,6,536,96,17,'#000','opacity=".4"') +
    rect(2,2,536,96,17,white,stroke(white,2)+' fill-opacity=".86"') +
    rect(3,3,534,94,16,'none',stroke('#c5c5c7',1)) +
    line('M18 46 H522','#adadb6',1.4,'stroke-dasharray="2 4"') +
    text(60,78,'Bag',19,ink);
  for (let i=0;i<3;i++) {
    const x=123+i*45;
    s += rect(x-20,52,40,38,8,ref('glass')) +
      rect(x-18.5,53.5,37,35,7,'#e5e9ed') + line(`M${x-5} 71 h10`,'#a5abb0',2.5);
  }
  return s;
}
function controls() {
  const button = (x,s)=>circle(x,22,17,'#191927','opacity=".42"') + circle(x,19,16.5,white) +
    circle(x,19,13.4,ref('button'),stroke('#666872',1.7)) + text(x,25,s,18,ink,1);
  const label = (x,s)=>outlined(x,26,s,19,ink,white,3.6);
  return shape('M22 4 H33 V13 H42 V24 H33 V33 H22 V24 H13 V13 H22Z',ref('button'),stroke('#fff',5)) +
    line('M22 4 H33 V13 H42 V24 H33 V33 H22 V24 H13 V13 H22Z','#414452',1.8) +
    label(97,'Choose') + button(198,'A') + label(247,'Buy') + button(322,'B') + label(384,'Leave');
}
function pointer() {
  // Rounded pointing hand with a blue cuff. The raised finger marks the hit position.
  const hand='M12 30 V9 Q12 3 16 3 Q20 3 20 9 V19 Q24 16 27 20 Q31 18 34 22 Q40 21 40 27 V34 Q40 40 35 44 H15 L4 32 C0 26 5 23 9 27Z';
  return shape(hand,'#111','transform="translate(1 2)" opacity=".38"') +
    shape(hand,ref('pointer'),stroke('#1e456c',2.4)) +
    line('M20 19 V25 M27 20 V26 M34 22 V27','#214361',1.7) +
    rect(14,41,23,7,3,'#00aeef',stroke('#16436d',2));
}
function bagKeys() {
  const button = (x,s)=>circle(x,18,16,'#191927','opacity=".42"') + circle(x,16,15.5,white) +
    circle(x,16,12.6,ref('button'),stroke('#666872',1.7)) + text(x,22,s,16,ink,1);
  const label = (x,s)=>outlined(x,22,s,17,ink,white,3.4);
  return circle(26,17,15,white,stroke('#707584',2)) +
    shape('M22 7 H30 V13 H36 V21 H30 V27 H22 V21 H16 V13 H22Z',ink) +
    label(82,'Choose') + button(164,'A') + label(202,'Use') + button(275,'B') + label(324,'Close');
}
function bagRing() {
  return rect(5,5,98,98,17,'none',stroke('#da8200',9)) +
    rect(5,5,98,98,17,'none',stroke('#ffe138',6)) +
    rect(8,8,92,92,15,'none',stroke(white,2));
}
function bagHint(i) {
  // The item's name over its effect, on a white pill for the bag's lower band.
  const {title,effect} = goods[i];
  return rect(2,4,456,46,23,'#000','opacity=".22"') +
    rect(1,1,458,46,23,white,stroke('#e6d4dc',1.5)) +
    rect(4,4,452,40,19,ref('enamel')) +
    text(230,21,title,20,berry,1.05) +
    text(230,41,effect,17,ink,1,'',400);
}
function bagPanel() {
  // A rounded card with a berry header and three slot wells. The wells are at
  // x 130, 260, 390 and y 150: the item panes sit on those centres.
  const well = x=>rect(x-62,88,124,124,20,'#a3abb5') +
    rect(x-60,90,120,120,18,'#f7f9fb',stroke(white,2.5)) +
    rect(x-53,97,106,106,15,'#e7edf3') +
    rect(x-53,97,106,22,11,'#d3dbe4','opacity=".85"') +
    line(`M${x-42} 104 H${x+42}`,'#ffffff',2,'opacity=".8"');
  return rect(4,8,512,344,30,'#000','opacity=".28"') +
    rect(2,2,516,348,30,'#e9d9e1',stroke(white,3)) +
    rect(5,5,510,342,27,ref('enamel')) +
    shape('M36 4 H484 Q512 4 512 34 V72 H8 V34 Q8 4 36 4 Z',ref('bagBand')) +
    shape('M36 4 H484 Q512 4 512 34 V44 H8 V34 Q8 4 36 4 Z','#ffffff','opacity=".22"') +
    rect(0,10,520,54,0,ref('lines')) +
    well(130) + well(260) + well(390) +
    rect(62,292,396,46,23,'#454c5d');
}
const tex = {};
function art(key,w,h,svg,fmt=6) { tex[key]={w,h,svg,fmt}; }
art('white',4,4,rect(0,0,4,4,0,white));
art('ribbon',448,64,ribbon());
art('wallet',176,60,capsule(2,1,172,54)+model('coin',80,28,36));
art('details',540,104,details());
art('focus',136,184,focus());
art('controls',432,40,controls());
art('cpu',236,40,outlined(118,26,'CPU shopping',19,ink,white,3.5));
art('paid',896,40,series(4,i=>group(i*224,0,
  model('coin',24,19,33) + outlined(126,26,`Paid ${goods[i].price} tokens`,20,ink,white,3.5))));
art('pointer',44,52,pointer());
art('bagTitle',320,46,outlined(160,33,'Items',33,white,berry,4.4));
art('bagKeys',368,40,bagKeys());
art('bagRing',108,108,bagRing());
art('bagPanel',520,352,bagPanel());
for (let i=0;i<4;i++) {
  art('goods'+i,120,156,card(i));
  art('hint'+i,512,40,text(256,27,goods[i].effect,20,ink,1.02,'',400));
  art('bagHint'+i,460,50,bagHint(i));
}
art('owned',260,36,text(130,25,'Added to your items!',19,'#045eb6'));
art('full',260,36,text(130,25,'Your bag is full!',19,berry));
art('short',260,36,text(130,25,'Not enough tokens!',19,berry));
art('limit',260,36,text(130,25,'Choose one item.',19,'#25415d'));
art('no',28,28,circle(14,14,12,'#ed2447',stroke(white,2))+line('M8 14 H20',white,4));
art('bag',448,112,series(4,i=>model(pieces[i],56+i*112,56,110))+
  rect(278,73,52,26,13,'#4d276d',stroke(white,2))+text(304,92,'x1-6',17,white,1));
art('who',192,48,series(4,i=>group(48*i,0,
  circle(24,24,22,ref('ball'+i),stroke(white,1.8)) +
  text(24,31,'P'+(i+1),20,white,1))));
art('digits',240,40,series(10,i=>text(12+24*i,31,i,32,white,1.13)));
art('value',528,64,series(11,i=>{
  const s=i===10?'+':i, x=i*48+24;
  return text(x,54,s,53,'#281b09',1.05,stroke('#281b09',6)) +
    outlined(x,49,s,53,ref('numbers'),white,5,1.05);
}));
art('coin',384,384,series(16,i=>model('turn'+String(i).padStart(2,'0'),(i%4)*96+48,(i>>2)*96+48,96)));
art('spark',48,48,circle(24,24,24,ref('light')) +
  shape('M24 1 Q26 22 45 24 Q26 26 24 47 Q22 26 3 24 Q22 22 24 1Z',white));
art('burst',96,96,circle(48,48,48,ref('light'))+circle(48,48,36,'none',stroke(white,2)));
art('balance',304,60,capsule(2,1,300,54)+model('coin',205,28,36));
art('depth',208,56,capsule(2,1,204,50)+
  '<path d="M15 36L27 17H38L50 36Z" fill="#a282ce" stroke="white" stroke-width="2"/>'+
  '<path d="M25 18H40L43 27L36 24L32 32L30 24L22 28Z" fill="#ff6526"/>'+
  '<path d="M30 13L28 10M36 13L39 10" stroke="#ffce45" stroke-width="3" stroke-linecap="round"/>'+
  text(92,33,'Depth',22,white,1.04));
art('gateBar',448,104,capsule(2,3,444,96)+
  rect(42,58,364,26,13,'#162035',stroke(white,3))+
  rect(46,62,356,18,9,'#f86a48'));
art('gateZone',80,32,rect(2,3,76,26,6,'#55ea76',stroke(white,2))+
  shape('M32 16L38 22L49 10','none',stroke('#18663d',4)));
art('gatePin',28,54,shape('M3 20H25L17 30V47H11V30Z','#ffde28',stroke('#312348',5))+
  shape('M3 20H25L17 30V47H11V30Z','#ffde28',stroke(white,2)));
art('gateHint',416,40,text(72,28,'Press',23,white)+
  circle(140,20,17,ref('button'),stroke(white,2))+text(140,28,'A',21,ink,1)+
  text(270,28,'in the green zone!',22,white,1.02));
art('gateRetry',416,40,text(208,28,'Miss! Try again.',25,'#ffcc71'));
art('gateWin',416,40,text(208,28,'Gate cleared!',25,'#86ff99'));
art('max',216,52,outlined(108,37,'Wallet full!',29,berry,white,4));
art('origin',136,64,series(2,i=>text(68,i*32+23,i?'Minigame':'Token space',19,white,1.03)));

// BRLYT centres the layout in a 640 x 480 viewport. The horizontal scale
// correction at runtime keeps every die, button and coin round in 16:9 too.
const pic = (key,tx,x,y,w=tex[tx].w,h=tex[tx].h,extra={})=>({key,tex:tx,x,y,w,h,...extra});
const panel = (key,x,y,children)=>({key,x,y,children});
const row = (count,fn)=>Array.from({length:count},(_,i)=>fn(i));
const slice = (n,i=0)=>({uv:[i/n,0,(i+1)/n,1]});
const digits = (id,x,y)=>panel(id,x,y,row(3,i=>pic(id+i,'digits',i*19-19,0,24,40,slice(10))));
const cards = row(4,i=>panel('card'+i,130*i-195,-38,[
  pic('art'+i,'goods'+i,0,0), pic('no'+i,'no',43,-60,24,24)
]));
const menu = panel('Shop',0,0,[
  pic('title','ribbon',-220,-180),
  pic('cash','wallet',184,-178), pic('shopP','who',125,-180,43,43,slice(4)),
  digits('money',222,-180), ...cards, pic('cursor','focus',-195,-47),
  pic('details','details',0,98),
  ...row(4,i=>pic('effect'+i,'hint'+i,0,70)),
  ...row(3,i=>pic('slot'+i,'bag',-147+45*i,117,36,36,slice(4))),
  ...['owned','short','full','limit'].map(key=>pic(key,key,108,117)),
  pic('keys','controls',0,179), pic('auto','cpu',0,179),
  pic('paid','paid',0,179,224,40,slice(4)), pic('pointer','pointer',0,0),
  pic('fly','bag',0,0,64,64,slice(4))
]);
const win = panel('Reward',0,0,[
  pic('halo','burst',0,0),
  ...row(10,i=>pic('star'+i,'spark',0,0,34,34)),
  pic('spin','coin',0,0,76,76,{uv:[0,0,.25,.25]}),
  panel('receipt',0,0,[
    pic('total','balance',0,0), pic('from','origin',-31,-2,136,32,{uv:[0,0,1,.5]}),
    pic('earnP','who',-123,-2,43,43,slice(4)),digits('totalN',98,-2)
  ]),
  panel('gain',0,0,[
    ...row(3,i=>pic('add'+i,'value',i*35-35,0,48,64,slice(11))),pic('max','max',0,0)
  ])
]);
// Layout coordinates increase downward. The serializer converts them to NW4R Y.
const bag = panel('Bag',0,0,[
  pic('bagPanelP','bagPanel',0,0),
  pic('bagTitleP','bagTitle',0,-138),
  ...row(3,i=>pic('bagSlot'+i,'bag',130*i-130,-26,100,100,slice(4))),
  ...row(4,i=>pic('bagHint'+i,'bagHint'+i,0,76)),
  pic('bagRingP','bagRing',-130,-26,118,118),
  pic('bagKeysP','bagKeys',0,141)
]);
const root = {key:'RootPane',w:640,h:480,children:[
  panel('Depth',-186,130,[pic('depthBg','depth',0,0),digits('climb',57,-2),
    panel('Gate',186,29,[pic('gateBase','gateBar',0,0),
      pic('gateSafe','gateZone',0,19),pic('gateHand','gatePin',-84,12),
      pic('gateGo','gateHint',0,-20),pic('gateMiss','gateRetry',0,-20),pic('gateOK','gateWin',0,-20)])]),
  pic('shade','white',0,0,1024,540,{color:0x00091d80}),menu,win,bag
]};
module.exports = {tex, root, goods, effects};
