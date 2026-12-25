// 网页里的解析和算法，对照固件核心输出。用法: node web.js < dump.txt
const fs=require('fs'),vm=require('vm'),path=require('path');
const src=fs.readFileSync(path.join(__dirname,'../docs/index.html'),'utf8').match(/<script>([\s\S]*)<\/script>/)[1].split('/* ---- 电脑校时')[0].replace("'use strict';",'');
const box={document:{getElementById:()=>({})},URLSearchParams,console}; vm.createContext(box); vm.runInContext(src+';lang="zh";globalThis.__x={parse,hexName,dayName,KW,HE,TRI,L};',box); const {parse,hexName,dayName,KW,HE,TRI,L}=box.__x;
const G=['下下签','下签','中签','中上签','上签','上上签']; let n=0,bad=0; const t=(c,m)=>{ if(!c){bad++; console.log('失败',m);} };
for(const l of fs.readFileSync(0,'utf8').split(/\r?\n/)) if(l[0]==='C'){ const [y,m,d,h,a,b,c,up,lo,mv,ben,hu,bian,g]=l.split(' ').slice(1).map(Number),r=parse(`#k=${up}${lo}${mv}&t=${y}.${m}.${d}.${h}&r=${a}.${b}.${c}`); n++;
  t(r&&r.ben===ben&&r.hu===hu&&r.bian===bian&&r.g===G[g],l); if(n<20) t(!parse(`#k=${up}${lo}${mv%6+1}&t=${y}.${m}.${d}.${h}&r=${a}.${b}.${c}`),'改过的链接应拒绝'); }
t(n===384,'数量'); t(hexName(parse('#k=542&t=8.1.1.5&r=3.13.5').ben)==='风雷益','卦名');
for(const s of ['','#','#k=','#k=900&r=1.1.1','#k=542','#k=542&t=8.1.1&r=3.13.5','#k=542&t=8.1.1.5&r=3.13.x','#k=542&t=8.1.31.5&r=3.13.5']) t(!parse(s),'应拒绝 '+s);
t([1,10,11,20,21,30].map(dayName).join()==='初一,初十,十一,二十,廿一,三十','日名'); // 英文卦名：64 个各一次；通行本卦序两两相邻的卦必为上下颠倒（颠倒后不变的则全变）
const by={}; KW.forEach((r,u)=>r.forEach((k,l)=>{by[k]=TRI[l+1]|TRI[u+1]<<3;})); const rev=b=>[0,1,2,3,4,5].reduce((a,i)=>a|(b>>i&1)<<5-i,0);
t(HE.length===64&&Object.keys(by).length===64,'卦序'); for(let k=1;k<64;k+=2) t(by[k+1]===(rev(by[k])===by[k]?by[k]^63:rev(by[k])),'卦序 '+k);
t(Object.keys(L.zh).concat('gen').sort().join()===Object.keys(L.en).sort().join(),'中英文条目不齐');
console.log(`网页对照 ${n} 种，失败 ${bad}`); process.exit(bad?1:0);
