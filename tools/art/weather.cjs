'use strict';
const {rect,circle,line,shape,meteor}=require('./icons.cjs');
const white='#ffffff',gold='#ffdb33';
const row=(n,f)=>Array.from({length:n},(_,i)=>f(i));
const group=(x,y,s,art)=>'<g transform="translate('+x+' '+y+') scale('+s+')">'+art+'</g>';
const cloud=circle(17,21,8,white)+circle(26,17,11,white)+circle(36,21,8,white)+rect(16,21,20,8,0,white);
const drops=row(3,i=>line('M'+(18+10*i)+' 33l-3 6','#67eeff',4)).join('');
const wind=line('M7 21H32a6 6 0 1 0-6-6M11 28H38a5 5 0 1 1-5 5M8 35H22',white,3);
const mist=row(3,i=>rect(8+4*(i%2),14+9*i,31,5,3,white)).join('');
const arc=['#ff5451','#ff9f36',gold,'#4cfb8b','#5bcfff'].map((c,i)=>
  line('M'+(7+3*i)+' 32a'+(18-3*i)+' '+(18-3*i)+' 0 0 1 '+(36-6*i)+' 0',c,3.5)).join('');
const sun=row(8,i=>'<g transform="rotate('+i*45+' 25 24)">'+line('M25 6V10',gold,3.5)+'</g>').join('')+circle(25,24,11,gold);
const icons=[sun,cloud+drops,cloud+shape('M26 20L15 33H24L20 44L35 28H27L33 20Z',gold),wind,mist,group(2,2,.36,meteor()),arc];
const names=['Sunny','Rain','Storm','Tailwind','Fog','Meteors','Rainbow'];
const hues=['#0775b9','#235299','#473577','#087f77','#556279','#a5273b','#833486'];
const badge=names.map((name,i)=>group(0,i*48,1,
  rect(2,2,148,44,22,hues[i],'stroke="white" stroke-width="3"')+
  rect(13,6,126,13,7,'#ffffff','opacity=".13"')+icons[i]+
  '<text x="94" y="31" text-anchor="middle" font-family="Play" font-size="20" font-weight="700" fill="white">'+name+'</text>')).join('');
const spark=shape('M24 4Q26 22 43 24Q26 26 24 44Q22 26 5 24Q22 22 24 4',white);
const particles=[spark,drops,drops,wind,mist,icons[5],spark].map((svg,i)=>group(i*48,0,1,svg)).join('');
const tex={badge:{w:152,h:336,svg:badge},bits:{w:336,h:48,svg:particles}};
const root={key:'RootPane',w:640,h:480,children:[
  ...row(18,i=>({key:'drop'+i,tex:'bits',x:0,y:0,w:48,h:48})),
  {key:'forecast',tex:'badge',x:-214,y:-109,w:144,h:45}
]};
module.exports={root,tex};
