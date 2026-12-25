// Browser logic regression test; no firmware build or device writes.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const path=require('node:path');
const script=fs.readFileSync(path.join(__dirname,'../web/diagnostics.js'),'utf8');
const flush=()=>new Promise(resolve=>setImmediate(resolve));
async function run(fetch,timeout=false,overview=false){
  const nodes={diagnosticLog:{value:'initial',dataset:{},setAttribute(){}},
    logStatus:{textContent:''},reloadLogs:{disabled:false}};
  const timers=[];
  const element=()=>({dataset:{},children:[],textContent:'',setAttribute(){},
    append(...items){this.children.push(...items)},replaceChildren(...items){this.children=items}});
  if(overview){nodes.selftest=element();nodes.selftest.children=[{textContent:'Initial status'}];
    nodes.selftestStatus={textContent:''};nodes.runSelftest={disabled:false}}
  vm.runInNewContext(script,{
    document:{getElementById:id=>nodes[id]||null,createElement:element},window:{},fetch,
    AbortController,Date,Promise,setTimeout:fn=>{timers.push(fn);return timers.length},clearTimeout(){}
  });
  if(timeout)timers.forEach(fn=>fn());
  await flush();await flush();
  return nodes;
}
const response=(value,json=false)=>({ok:true,status:200,
  text:async()=>value,json:async()=>value});
(async()=>{
  let nodes=await run(async url=>url.includes('events')?
    response({events:[{uptime_s:12,level:'WARN',code:'RX',message:'Kein Signal'}]},true):
    response('Zeile 1\nZeile 2'));
  assert.match(nodes.diagnosticLog.value,/Zeile 1\nZeile 2\n\n=== EREIGNISPROTOKOLL ===\n/);
  assert.match(nodes.diagnosticLog.value,/\[WARN\] RX: Kein Signal/);
  assert.equal(nodes.reloadLogs.disabled,false);
  assert.equal(nodes.diagnosticLog.dataset.loaded,'true');
  nodes=await run(async url=>url.includes('selftest')?
    response({tests:[{label:'WLAN <b>raw</b>',state:'unknown',detail:'SML aktiv'}]},true):
    url.includes('events')?response({events:[]},true):response('Bericht'),false,true);
  assert.equal(nodes.selftest.children[0].dataset.state,'warn');
  assert.equal(nodes.selftest.children[0].children[1].textContent,'WLAN <b>raw</b>');
  assert.equal(nodes.runSelftest.disabled,false);
  nodes=await run(async()=>({ok:false,status:503}),false,true);
  assert.equal(nodes.selftest.children[0].textContent,'Initial status');
  assert.match(nodes.selftestStatus.textContent,/Vorherige Statuswerte bleiben sichtbar/);
  assert.equal(nodes.runSelftest.disabled,false);

  nodes=await run(async url=>url.includes('events')?
    response({events:[]},true):Promise.reject(Error('HTTP 503')));
  assert.match(nodes.diagnosticLog.value,/Keine gespeicherten Ereignisse/);
  assert.match(nodes.diagnosticLog.value,/HTTP 503/);

  nodes=await run(async url=>url.includes('events')?
    response({wrong:[]},true):response('Bericht verfügbar'));
  assert.match(nodes.diagnosticLog.value,/Bericht verfügbar/);
  assert.match(nodes.diagnosticLog.value,/ungültige Antwort/);

  nodes=await run(async()=>({ok:false,status:401}));
  assert.match(nodes.diagnosticLog.value,/Anmeldung abgelaufen/);
  assert.equal(nodes.reloadLogs.disabled,false);

  nodes=await run((url,{signal})=>new Promise((resolve,reject)=>{
    signal.addEventListener('abort',()=>reject(Object.assign(Error('aborted'),{name:'AbortError'})));
  }),true);
  assert.match(nodes.diagnosticLog.value,/Zeitüberschreitung/);
  assert.equal(nodes.reloadLogs.disabled,false);
  console.log('PASS: logs, newlines, partial failures, malformed response, expired login, timeout, missing UI, overview rendering, retained status');
})().catch(error=>{console.error(error);process.exitCode=1});
