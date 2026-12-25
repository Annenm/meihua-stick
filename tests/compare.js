// 用 点阵模拟.html 里的算法和动画，对照固件核心的输出。用法: node compare.js < dump.txt
const fs=require('fs'),vm=require('vm');
const src=fs.readFileSync(require('path').join(__dirname,'点阵模拟.html'),'utf8').match(/<script>([\s\S]*)<\/script>/)[1].trim().replace(/^\{/,'').replace(/\}$/,'')
  .replace('Math.cos(t/1000','Math.cos((t-3900)/1000'); // 固件里动爻从全亮开始闪，避免切换时跳变
const val={lay:'1',gap:'2',lamp:'1',grade:'',pitch:'2.5',room:'day',size:'big'};
const mk=i=>new Proxy({value:val[i]??'',hidden:false,textContent:'',style:{},dataset:{},children:[],getContext:()=>new Proxy({},{get:()=>()=>({width:0,addColorStop(){}}),set:()=>true})},{get:(o,k)=>k in o?o[k]:()=>{},set:(o,k,v)=>(o[k]=v,true)});
const els={}, doc={getElementById:i=>els[i]??=mk(i),documentElement:mk('d')};
const box={document:doc,window:{},location:{search:''},URLSearchParams,Intl,Date,Math,console,crypto:globalThis.crypto,requestAnimationFrame(){},performance,Uint32Array,Array,devicePixelRatio:1,matchMedia:()=>({matches:false}),addEventListener(){}};
vm.createContext(box); vm.runInContext(src+`;globalThis.__x={cast,frame,set:r=>{res=r}};`,box);
const {cast,frame,set}=box.__x, G=['下下签','下签','中签','中上签','上签','上上签'], bits=l=>l.reduce((a,v,i)=>a|v<<i,0);
let nc=0,nf=0,bad=0,maxd=0,seen=new Set(),cnt={};
for(const l of fs.readFileSync(0,'utf8').trim().split(/\r?\n/)){ const p=l.split(' ').slice(1).map(Number);
  if(l[0]==='C'){ const [y,m,d,h,a,b,c,up,lo,mv,ben,hu,bian,g]=p, r=cast({y,m,d,h},[a,b,c]); set(r); nc++; seen.add(up*100+lo*10+mv); cnt[r.v]=(cnt[r.v]||0)+1;
    if(r.up!==up||r.lo!==lo||r.mv!==mv||bits(r.ben)!==ben||bits(r.hu)!==hu||bits(r.bian)!==bian||r.v!==G[g]) {bad++; console.log('卦不一致',l,r);} }
  else { const f=frame(p[0]+1500).flat(); nf++; for(let i=0;i<128;i++){ const e=Math.abs(f[i]*255-p[i+1]); if(e>maxd) maxd=e; if(e>4){ if(bad++<5) console.log('帧不一致 t=',p[0],'行',i>>3,'列',i&7,(f[i]*255).toFixed(1),p[i+1]); } } } }
console.log(`起卦对照 ${nc} 种（不重复 ${seen.size}），动画 ${nf} 帧，最大亮度差 ${maxd.toFixed(1)}/255，不一致 ${bad}`); console.log(cnt); process.exit(bad||seen.size!==384?1:0);
