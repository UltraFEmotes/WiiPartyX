// Render the same GX geometry as the Wii using the desktop rasterizer.
'use strict';
const {execFileSync}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path');
const temp=fs.mkdtempSync(path.join(os.tmpdir(),'wpx-art-'));
const exe=path.join(temp,'preview.exe');
const out=path.join(__dirname,'preview');
const opts={cwd:temp,windowsHide:true,stdio:'inherit'};
try {
  fs.mkdirSync(out,{recursive:true});
  const clang=path.join(process.env.ProgramFiles,'LLVM/bin/clang++.exe');
  execFileSync(fs.existsSync(clang)?clang:'clang++',
    ['-std=c++17','-O2',path.join(__dirname,'cavern.cpp'),'-o',exe],opts);
  for(const [key,...args] of [['figures','figures'],['crane','figures','1','2.9'],
                               ['figuresLeft','figures','0','2.6','-.44'],
                               ['figuresRight','figures','1','3.3','.44'],
                               ['cavern','0','580','.52'],['gate','9'],['exit','99'],
                               ['crystal','49','510','.47'],['rim','73','720','.54'],
                               ['mist','sky','4','.6','.3'],['arc','sky','6','.95','.5'],
                               ['flash','sky','2','1.61'],
                               ...Array.from({length:7},(_,i)=>['sky'+i,'sky',String(i)])]) {
    const bmp=path.join(temp,key+'.bmp');
    execFileSync(exe,[bmp,...args],opts);
    execFileSync('powershell.exe',['-NoProfile','-Command',
      'Add-Type -AssemblyName System.Drawing; $p=[Drawing.Image]::FromFile($env:WPX_BMP); '+
      'try {$p.Save($env:WPX_PNG,[Drawing.Imaging.ImageFormat]::Png)} finally {$p.Dispose()}'],
      {...opts,env:{...process.env,WPX_BMP:bmp,WPX_PNG:path.join(out,key+'.png')}});
  }
} finally {
  for(const entry of fs.readdirSync(temp)) fs.unlinkSync(path.join(temp,entry));
  fs.rmdirSync(temp);
}
