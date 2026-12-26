// 结果页（index.html）和在线起卦页（cast.html）共用：卦表、算法、农历、语言、背景
'use strict';
const $=i=>document.getElementById(i);
const TN=['','乾','兑','离','震','巽','坎','艮','坤'],XX=['','天','泽','火','雷','风','水','山','地'],EL=['','金','金','火','木','木','水','土','土'];
const TRI=[0,7,3,5,1,6,2,4,0],NUM=[8,4,6,2,7,3,5,1],ELE=[0,3,3,1,0,0,4,2,2]; // 与固件 core/meihua.c 相同
const HEX=`乾为天 天泽履 天火同人 天雷无妄 天风姤 天水讼 天山遁 天地否
泽天夬 兑为泽 泽火革 泽雷随 泽风大过 泽水困 泽山咸 泽地萃
火天大有 火泽睽 离为火 火雷噬嗑 火风鼎 火水未济 火山旅 火地晋
雷天大壮 雷泽归妹 雷火丰 震为雷 雷风恒 雷水解 雷山小过 雷地豫
风天小畜 风泽中孚 风火家人 风雷益 巽为风 风水涣 风山渐 风地观
水天需 水泽节 水火既济 水雷屯 水风井 坎为水 水山蹇 水地比
山天大畜 山泽损 山火贲 山雷颐 山风蛊 山水蒙 艮为山 山地剥
地天泰 地泽临 地火明夷 地雷复 地风升 地水师 地山谦 坤为地`.split('\n').map(l=>l.trim().split(' '));
const GR=['下下签','下签','中签','中上签','上签','上上签'];
const KW=[[1,10,13,25,44,6,33,12],[43,58,49,17,28,47,31,45],[14,38,30,21,50,64,56,35],[34,54,55,51,32,40,62,16],[9,61,37,42,57,59,53,20],[5,60,63,3,48,29,39,8],[26,41,22,27,18,4,52,23],[11,19,36,24,46,7,15,2]]; // 通行本卦序
const HE='The Creative|The Receptive|Difficulty at the Beginning|Youthful Folly|Waiting|Conflict|The Army|Holding Together|Small Taming|Treading|Peace|Standstill|Fellowship|Great Possession|Modesty|Enthusiasm|Following|Work on the Decayed|Approach|Contemplation|Biting Through|Grace|Splitting Apart|Return|Innocence|Great Taming|Nourishment|Great Excess|The Abysmal|The Clinging|Influence|Duration|Retreat|Great Power|Progress|Darkening of the Light|The Family|Opposition|Obstruction|Deliverance|Decrease|Increase|Breakthrough|Coming to Meet|Gathering|Pushing Upward|Oppression|The Well|Revolution|The Cauldron|The Arousing|Keeping Still|Gradual Development|The Marrying Maiden|Abundance|The Wanderer|The Gentle|The Joyous|Dispersion|Limitation|Inner Truth|Small Excess|After Completion|Before Completion'.split('|');
const ANI=['Rat','Ox','Tiger','Rabbit','Dragon','Snake','Horse','Goat','Monkey','Rooster','Dog','Pig'];
const BR='子丑寅卯辰巳午未申酉戌亥',MO='正二三四五六七八九十冬腊',DG='一二三四五六七八九十';
const dayName=d=>d===20?'二十':d===30?'三十':['初','十','廿'][Math.floor((d-1)/10)]+DG[(d-1)%10];
const mod=(v,n)=>v%n||n;
let lang='en';
if(typeof Element!=='undefined'&&!Element.prototype.replaceChildren) Element.prototype.replaceChildren=function(...n){ this.textContent=''; this.append(...n); }; // 旧浏览器
const LUNAR='38CEA5 5E0725 48064B 32AC97 560CAB 42055A 2C6AD6 520B69 3D7752 620B52 4C0B25 36DA4B 5A0A4B 4404AB 2EA55B 5405AD 3E0B6A 2A5B52 500D92 3AFD25 5E0D25 480A55 32B4AD 5804B6 4005B5 2C6DAA 520EC9 3F1E92 620E92 4C0D26 36CA56 5A0A57 440556 2E86D5 540755 400749'.split(' ').map(x=>parseInt(x,16)); // 2025–2060，与固件 core/lunar_table.h 相同
function lunarOf(y,m,d,h){                       // 公历 → [年支,月,日,时支]（.leap = 闰月），算法同 core/lunar.c；超出范围返回 null
  const leapY=v=>v%4===0&&v%100!==0||v%400===0;
  let n=(Date.UTC(y,m-1,d)-Date.UTC(y,0,1))/864e5+(h===23),t=LUNAR[y-2025]; if(!t) return null;
  if(n<(t>>17&63)){ y--; n+=365+leapY(y); t=LUNAR[y-2025]; if(!t) return null; }
  n-=t>>17&63; const leap=t>>13&15; let i=0; for(;i<12+(leap>0);i++){ const k=29+(t>>i&1); if(n<k) break; n-=k; }
  const o=[(y+8)%12+1,leap&&i+1>leap?i:i+1,n+1,Math.floor((h+1)/2)%12+1]; o.leap=leap>0&&i===leap; return o;
}
function castOf(t,r){                            // t=[年支,月,日,时支] 或 null，r=三个随机数 → 上卦、下卦、动爻
  const d=t?t[0]+t[1]+t[2]:0,e=d+(t?t[3]:0); return[mod(d+r[0],8),mod(e+r[1],8),mod(e+r[2],6)];
}
const rev=b=>[0,1,2,3,4,5].reduce((a,i)=>a|(b>>i&1)<<5-i,0); // 综卦：整个卦倒过来
function solve(up,lo,mv){
  const ben=TRI[lo]|TRI[up]<<3,hu=ben>>1&7|(ben>>2&7)<<3,bian=ben^1<<mv-1;
  const low=mv<=3,ti=low?up:lo,yo=low?lo:up,y2=NUM[low?bian&7:bian>>3],a=ELE[ti],b=ELE[yo];
  const k=(b+5-a)%5,rel=['体用比和','体生用','体克用','用克体','用生体'][k];
  const g=k===3?((a+5-ELE[y2])%5===2?'下下签':'下签'):['上签','中签','中上签','','上上签'][k];
  return{ben,hu,bian,ti,yo,y2,rel,g};
}
const kw=b=>KW[NUM[b>>3]-1][NUM[b&7]-1];
const hexName=b=>lang==='zh'?HEX[NUM[b>>3]-1][NUM[b&7]-1]:`${kw(b)}. ${HE[kw(b)-1]}`;
const store=v=>{try{return v?localStorage.setItem('lang',v):localStorage.getItem('lang');}catch{return null;}};
const firstLang=()=>{const s=store(); return s==='zh'||s==='en'?s:/^zh\b/i.test(navigator.language||'')?'zh':'en';};

/* ---- 背景：字符梅花，像终端里的雪花一样按字符格落下 ---- */
function plum(){
  const cv=$('fall'),cx=cv.getContext('2d'),still=matchMedia('(prefers-reduced-motion:reduce)'),R=Math.random,CW=9,CH=15;
  const BIG=[['  o  ','o * o',' o o '],['  0  ','0 1 0',' 0 0 ']],TINY=[['*'],['*'],['+'],['·'],['·']]; // 大的是五瓣梅
  const INK=['#d9546a','#e4808f','#eba3ad'];
  let W=0,H=0,list=[],timer=0,n=0;
  const pick=a=>a[R()*a.length|0];
  const born=(o,top)=>{ const k=R(),g=pick(k<.34?BIG:TINY); // 每 every 拍落一格；横向随机左右飘
    return Object.assign(o,{g,ink:k<.34?INK[R()*2|0]:pick(INK),c:R()*(W/CW)|0,r:top?-3:R()*(H/CH)|0,every:2+(R()*4|0),at:R()*6|0,p:R()*7,w:.05+R()*.06,s:1+R()*2}); };
  const draw=()=>{ const m=document.querySelector('main').getBoundingClientRect(); cx.clearRect(0,0,W,H); cx.font='600 15px ui-monospace,Menlo,Consolas,"Roboto Mono",monospace'; cx.textAlign='center'; cx.textBaseline='middle';
    for(const o of list){ const c=o.c+Math.round(Math.sin(n*o.w+o.p)*o.s); cx.fillStyle=o.ink; const px=c*CW,py=o.r*CH;
      cx.globalAlpha=px+o.g[0].length*CW>m.left&&px<m.right&&py<m.bottom?.3:1; // 文字后面的淡一些
      o.g.forEach((l,y)=>[...l].forEach((ch,x)=>{ if(ch===' ') return; if(o.g.length>1&&y===1&&x===l.length>>1) cx.fillStyle='#d99a1c'; cx.fillText(ch,(c+x+.5)*CW,(o.r+y+.5)*CH); cx.fillStyle=o.ink; })); } };
  const tick=()=>{ n++; for(const o of list) if((n+o.at)%o.every===0&&++o.r*CH>H) born(o,true); draw(); };
  const size=()=>{ const k=Math.min(devicePixelRatio||1,3),w=innerWidth,h=innerHeight; if(w===W&&h===H) return;
    const ow=W||w,oh=H||h; W=w; H=h; cv.width=Math.round(w*k); cv.height=Math.round(h*k); cx.setTransform(k,0,0,k,0,0);
    for(const o of list){ o.c=Math.round(o.c*w/ow); o.r=Math.round(o.r*h/oh); }
    const m=Math.max(14,Math.min(60,Math.round(w*h/17000))); while(list.length<m) list.push(born({},false)); list.length=m; draw(); };
  const run=()=>{ clearInterval(timer); if(!still.matches&&!document.hidden) timer=setInterval(tick,110); };
  addEventListener('resize',size); document.addEventListener('visibilitychange',run); still.addEventListener('change',run); size(); run();
}
