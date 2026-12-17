// Renders the generated layout textures to tools/art/preview/*.png so they can
// be looked at without building a package or launching the game.
// Also composes one layout panel over a 640 x 480 board-coloured background.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const {raster} = require('./wii.cjs');
const {tex, effects, root, goods} = require('./market.cjs');
const out = path.join(__dirname, 'preview');
fs.mkdirSync(out, {recursive:true});
for (const [key, {w, h, svg}] of Object.entries(tex))
  fs.writeFileSync(path.join(out, key + '.png'), raster(effects + svg, w, h).asPng());


// Sample visible states only. Runtime cell and digit offsets follow x_ui.cpp.
const {tile}=require('./icons.cjs');
for(const name of ['token','shop','back','meteor'])
  fs.writeFileSync(path.join(out,name+'.png'),raster(tile(name),128,128).asPng());
function compose(panelKey,pick=0,amount=47,bag=[1,2,3],gate='gateGo') {
  let svg = '';
  function walk(node,px,py) {
    const key=node.key;
    let x=px+(node.x||0),y=py+(node.y||0),uv=node.uv||[0,0,1,1];
    if(['paid','auto','fly','pointer','owned','spin','halo'].includes(key)||key.startsWith('star'))return;
    if(key==='Gate'&&!gate || gate&&/^(depthBg|climb)$/.test(key)) return;
    if(/^gate(Go|Miss|OK)$/.test(key)&&key!==gate)return;
    const status=!bag.includes(0)?'full':amount<goods[pick].price?'short':'limit';
    if(['full','short','limit'].includes(key)&&key!==status)return;
    if(key.startsWith('no')&&bag.includes(0)&&amount>=goods[+key.at(-1)].price)return;
    if(key.startsWith('effect')&&key!=='effect'+pick)return;
    if(key.startsWith('bagHint')&&key!=='bagHint'+(bag[pick]-1))return;
    if(key==='cursor'||key==='bagRingP')x+=130*pick;
    if(key==='cursor'||key==='card'+pick)y-=3;
    if(key==='receipt')y+=166;
    if(key==='gain')y-=104;
    if(key==='max'&&amount!==999)return;
    const slot=/^(bagSlot|slot)([0-2])$/.exec(key);
    if(slot){
      const id=bag[+slot[2]];
      if(!id)return;
      uv=[(id-1)/4,0,id/4,1];
    }
    const counter=/^(money|totalN|climb|add)([0-2])$/.exec(key);
    if(counter){
      const gain=counter[1]==='add',i=+counter[2],n=gain?11:10;
      const chars=gain?(amount===999?'':'+10'):String(amount);
      if(i>=chars.length)return;
      const glyph=chars[i]==='+'?10:+chars[i];
      uv=[glyph/n,0,(glyph+1)/n,1];
      x=px+(2*i+1-chars.length)*(gain?17:9.5);
    }
    if(key==='from')uv=[0,.5,1,1];
    if(node.children){for(const child of node.children) walk(child,x,y);return;}
    const {w,h,svg:art}=tex[node.tex],pw=node.w||w,ph=node.h||h;
    const [l,t,r,b]=uv;
    svg+='<svg x="'+(320+x-pw/2)+'" y="'+(240+y-ph/2)+'" width="'+pw+'" height="'+ph+'" viewBox="'+
      [l*w,t*h,(r-l)*w,(b-t)*h].join(' ')+'" preserveAspectRatio="none" overflow="hidden">'+art+'</svg>';
  }
  walk(root.children.find(child=>child.key===panelKey),0,0);
  return effects+'<rect width="640" height="480" fill="#729f99"/>'+svg;
}
const samples={
  Shop:['Shop',0,15,[2,3,0]], Poor:['Shop',3,7,[1,0,0]], Full:['Shop',2,999],
  Bag:['Bag'], Snail:['Bag',2,47,[3,0,4]], Lucky:['Bag',1,9,[2,3,0]],
  Reward:['Reward'], Max:['Reward',0,999], Depth:['Depth'], Meter:['Depth',0,100,[],null],
  Miss:['Depth',0,70,[],'gateMiss'], Clear:['Depth',0,0,[],'gateOK']
};
for(const [key,args] of Object.entries(samples))
  fs.writeFileSync(path.join(out,'screen'+key+'.png'),raster(compose(...args),640,480).asPng());
