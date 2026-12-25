// 网页里的解析、算法、农历、经文和在线起卦，对照固件核心输出。用法: node web.js days.txt < dump.txt
const fs=require('fs'),vm=require('vm'),path=require('path'),rd=f=>fs.readFileSync(path.join(__dirname,'../docs',f),'utf8');
const common=rd('common.js'),inline=f=>rd(f).match(/<script>([\s\S]*)<\/script>/)[1];
const box={document:{getElementById:()=>({})},URLSearchParams,console,Date,navigator:{},localStorage:{}}; box.self=box; vm.createContext(box);
vm.runInContext(common+inline('index.html').split('/* ---- 电脑校时')[0].replace("'use strict';",'')+rd('yi-zh.js')+rd('yi-en.js')+';lang="zh";globalThis.__x={parse,hexName,dayName,KW,HE,TRI,L,rev,kw,lunarOf,castOf,solve,YI:self.YI};',box);
const {parse,hexName,dayName,KW,HE,TRI,L,rev,kw,lunarOf,castOf,solve,YI}=box.__x;
const G=['下下签','下签','中签','中上签','上签','上上签']; let n=0,bad=0; const t=(c,m)=>{ if(!c&&bad++<20) console.log('失败',m); };
const F=[]; let r0=null; for(const l of fs.readFileSync(0,'utf8').split(/\r?\n/)) if(l[0]==='C'){ const v=l.split(' ').slice(1).map(Number),[y,m,d,h,a,b,c,up,lo,mv,ben,hu,bian,g]=v,r=parse(`#k=${up}${lo}${mv}&t=${y}.${m}.${d}.${h}&r=${a}.${b}.${c}`); n++; r0=r;
  t(r&&r.ben===ben&&r.hu===hu&&r.bian===bian&&r.g===G[g]&&!r.web,l); t(castOf([y,m,d,h],[a,b,c]).join()===[up,lo,mv].join(),'castOf '+l); if(n<20) t(!parse(`#k=${up}${lo}${mv%6+1}&t=${y}.${m}.${d}.${h}&r=${a}.${b}.${c}`),'改过的链接应拒绝'); }
  else if(l[0]==='F') F.push([r0,...l.split(' ').slice(1).map(Number)]);
t(n===384,'数量'); t(hexName(parse('#k=542&t=8.1.1.5&r=3.13.5').ben)==='风雷益','卦名'); t(parse('#k=542&t=8.1.1.5&r=3.13.5&w=1').web,'在线标记');
for(const s of ['','#','#k=','#k=900&r=1.1.1','#k=542','#k=542&t=8.1.1&r=3.13.5','#k=542&t=8.1.1.5&r=3.13.x','#k=542&t=8.1.31.5&r=3.13.5']) t(!parse(s),'应拒绝 '+s);
t([1,10,11,20,21,30].map(dayName).join()==='初一,初十,十一,二十,廿一,三十','日名'); // 英文卦名：64 个各一次；通行本卦序两两相邻的卦必为上下颠倒（颠倒后不变的则全变）
const by={}; KW.forEach((r,u)=>r.forEach((k,l)=>{by[k]=TRI[l+1]|TRI[u+1]<<3;}));
t(HE.length===64&&Object.keys(by).length===64,'卦序'); for(let k=1;k<64;k+=2) t(by[k+1]===(rev(by[k])===by[k]?by[k]^63:rev(by[k])),'卦序 '+k);
t(Object.keys(L.zh).concat('gen').sort().join()===Object.keys(L.en).sort().join(),'中英文条目不齐');
// 经文：每卦七条都有字；抽查几条不会错的；英文每条自己写明了第几爻、断还是不断，正好逐条对出卦画
t(YI.zh.length===64&&YI.en.length===64&&[...YI.zh,...YI.en].every(a=>a.length===7&&a.every(s=>s.trim())),'经文条数');
for(const [k,i,s] of [[1,1,'潜龙勿用'],[2,1,'履霜'],[4,0,'再三渎'],[42,2,'十朋之龟'],[64,6,'饮酒'],[63,0,'初吉终乱'],[16,4,'朋盍簪']]) t(YI.zh[k-1][i].includes(s),`经文 ${k}.${i}`);
const OR=['first','second','third','fourth','fifth','sixth|topmost']; let named=0;
for(let k=1;k<=64;k++) for(let i=1;i<=6;i++){ const m=/\b(first|second|third|fourth|fifth|sixth|topmost)\b[^.]{0,30}?line[^.]{0,40}?\b(undivided|divided)\b/i.exec(YI.en[k-1][i].slice(0,110)); if(m){ named++; t(OR[i-1].split('|').includes(m[1].toLowerCase())&&(m[2].toLowerCase()==='undivided')===!!(by[k]>>i-1&1),`英文爻辞 ${k}.${i} ${YI.en[k-1][i].slice(0,60)}`); } }
t(named>370,'英文爻辞能识别的只有 '+named);
// 农历：和 gen_lunar.py 生成的逐日表比
let days=0; if(process.argv[2]) for(const l of fs.readFileSync(process.argv[2],'utf8').split(/\r?\n/)){ if(!l||+l.slice(0,4)>2060) continue; // 表只到 2060 年，固件也一样
  const [g,y,m,d]=l.split(' '),[Y,M,D]=g.split('-').map(Number),r=lunarOf(Y,M,D,12); days++; t(r&&r[0]===(+y+8)%12+1&&r[1]===+m&&r[2]===+d&&r[3]===7,'农历 '+l+' '+r); }
t(!process.argv[2]||days>13000,'农历天数'); t(lunarOf(2027,2,5,23).join()==='8,1,1,1'&&lunarOf(2027,2,6,9).join()==='8,1,1,6'&&lunarOf(2026,12,31,23).join()===lunarOf(2027,1,1,0).join()&&!lunarOf(2024,5,1,1)&&!lunarOf(2062,1,1,1),'农历边界');
// 在线起卦页：画面对照固件逐帧输出；摇动识别
const src=inline('cast.html'),el=()=>new Proxy({},{get:()=>()=>({}),set:()=>true}),b2={document:{getElementById:el},self:{},console,Date,performance,Math}; vm.createContext(b2);
vm.runInContext(common.replace("'use strict';",'')+src.split('const cv=')[0].replace("'use strict';",'')+src.slice(src.indexOf('function shaker'),src.indexOf('/* ---- 流程'))+';globalThis.__y={castFrame,waitFrame,shaker,L};',b2);
const {castFrame,waitFrame,shaker,L:L2}=b2.__y; t(Object.keys(L2.zh).join()===Object.keys(L2.en).join(),'起卦页中英文条目不齐');
let maxd=0; for(const [c,ms,...p] of F) if(ms<11800){ const f=castFrame(c,ms); p.forEach((v,i)=>{ maxd=Math.max(maxd,Math.abs(f[i]*255-v)); }); } // 最后的淡出网页里没有
t(F.length>1000&&maxd<4,`在线动画与固件最大差 ${maxd}，帧数 ${F.length}`);
const wv=(f,amp,ms,grav)=>{ const s=shaker(); let on=0,end=0; for(let i=0;i<ms+1500;i+=16){ const a=i<ms?amp*Math.sin(2*Math.PI*f*i/1000):0,k=grav?s(i,null,{x:a,y:9.8,z:0}):s(i,{x:a,y:0,z:0},null); if(k===1) on++; if(k===2) end++; } return on+','+end; };
for(const g of [0,1]) for(const [f,a] of [[3,16],[4,20],[5,30],[6,25]]) t(wv(f,a,1200,g)==='1,1',`摇动没认出 ${f} Hz ${a} ${g} ${wv(f,a,1200,g)}`);
for(const g of [0,1]) for(const [f,a,ms] of [[2,5,5000],[1,8,5000],[.3,9,6000],[5,30,90]]) t(wv(f,a,ms,g)==='0,0',`误认成摇动 ${f} Hz ${a} ${wv(f,a,ms,g)}`);
for(let i=0;i<9500;i+=50){ const k=waitFrame(i).filter(v=>v>0).length; t(k>=20&&k<50,'等待画面 '+i+' '+k); }
console.log(`网页对照 ${n} 种，农历 ${days} 天，动画 ${F.length} 帧，失败 ${bad}`); process.exit(bad?1:0);
