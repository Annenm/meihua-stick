// 校时页的串口流程：握手失败后能重连、断开时立即结束等待、升级命令没发出去不能报成功
const fs=require('fs'),vm=require('vm'),path=require('path'),rd=f=>fs.readFileSync(path.join(__dirname,'../docs',f),'utf8');
let bad=0; const t=(c,m)=>{ if(!c){ bad++; console.log('失败',m); } },sleep=ms=>new Promise(r=>setTimeout(r,ms));
const els={}; const el=i=>els[i]??={on:{},disabled:false,hidden:false,value:'',textContent:'',dataset:{},addEventListener(k,f){this.on[k]=f;},replaceChildren(){},append(){}};
const fake=answer=>{ let push,ctl; const p={opened:0,closed:0,failWrite:false,
  async open(){ p.opened++; p.readable=new ReadableStream({start(c){ctl=c;}}); p.writable=new WritableStream({write(b){ if(p.failWrite) throw new Error('write failed'); const a=answer(new TextDecoder().decode(b).trim()); if(a) ctl.enqueue(new TextEncoder().encode(a+'\n')); }}); },
  async close(){ if(p.readable.locked||p.writable.locked) throw new Error('locked'); p.closed++; }, unplug(){ ctl.error(new Error('lost')); } }; return p; };
const OK='{"fw":"0.2","time":"2027-02-06T08:00:00","valid":1,"bat":3900,"pct":75,"chg":1,"last":"","url":"https://a.b/"}';
let port; const box={document:{getElementById:el,querySelectorAll:()=>[],documentElement:{},createElement:()=>el(Math.random()),head:el('h')},navigator:{language:'zh-CN',serial:{requestPort:async()=>port}},location:{hash:'',protocol:'https:',origin:'https://x.y',pathname:'/'},localStorage:{getItem:()=>null,setItem(){}},addEventListener(){},setTimeout,clearTimeout,Date,TextEncoder,TextDecoder,URLSearchParams,console,Promise,Error,JSON,Math}; box.self=box; vm.createContext(box);
vm.runInContext(rd('common.js').replace(/function plum\(\)\{[\s\S]*$/,'function plum(){}')+rd('index.html').match(/<script>([\s\S]*)<\/script>/)[1].replace("'use strict';",''),box);
const click=i=>els[i].on.click({preventDefault(){}}),msg=()=>els.msg.textContent;
(async()=>{
  port=fake(()=>null); await click('link'); t(port.closed===1&&!els.link.disabled&&/没有回答/.test(msg()),'握手超时后应关端口、可重连：'+msg());
  port=fake(()=>'garbage'); await click('link'); t(port.closed===1&&!els.link.disabled,'回答无法解析后应可重连');
  port=fake(s=>s==='?'?OK:s==='I'?'{"led":1,"acc":1,"nfc":1,"field":0,"x32k":1,"rnd":1}':'OK'); await click('link'); t(els.link.disabled&&!els.sync.disabled&&port.closed===0,'正常连接');
  await click('test'); t(/都正常/.test(msg()),'自检 '+msg());
  els.url.value='https://a.b/m#k=542&r=1.2.3'; let sent=''; const p0=port; await click('save'); t(!/失败|要以/.test(msg()),'保存带 # 的地址 '+msg());
  port.failWrite=true; await click('boot'); t(!/已通知/.test(msg()),'没发出去却报成功：'+msg()); await sleep(20);
  port=fake(s=>s==='?'?OK:null); if(!els.link.disabled) await click('link'); else { p0.unplug(); await sleep(20); await click('link'); }
  const w=Date.now(),q=click('test'); await sleep(50); port.unplug(); await q; await sleep(20); t(Date.now()-w<1000&&!els.link.disabled,'拔线后应立即结束等待'); t(port.closed===1,'拔线后应关端口');
  port=fake(s=>s==='?'?OK:null); await click('link'); await click('boot'); t(/已通知/.test(msg()),'升级 '+msg()); port.unplug(); await sleep(20); t(/已通知/.test(msg()),'升级后断开不应盖掉提示 '+msg());
  console.log('网页串口流程 '+(bad?'没有通过':'通过')); process.exit(bad?1:0);
})();
