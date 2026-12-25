(()=>{
const el=id=>document.getElementById(id),status=t=>el('maintenanceStatus').textContent=t;
const boundedFetch=async(url,init={},timeout=8000)=>{
  const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),timeout);
  try{return await fetch(url,{...init,signal:controller.signal})}finally{clearTimeout(timer)}
};
const token=async()=>{
  const r=await boundedFetch('/api/v1/admin-session',{cache:'no-store'}),j=await r.json();
  if(!r.ok||!j.csrf_token)throw Error('Sitzung abgelaufen');
  window.IR_TRACKER_CONFIG.csrfToken=j.csrf_token;
  return j.csrf_token;
};
const post=async(u,b)=>fetch(u,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-CSRF-Token':await token()},body:b});
async function network(){try{const r=await fetch('/api/v1/status',{cache:'no-store'}),s=await r.json(),lan=s.ethernet_connected,wifi=s.wifi_connected,active=s.mode==='ethernet'||s.mode==='lan'?'LAN':'WLAN';el('networkActive').textContent=(lan||wifi)?`${active} · ${s.ip||'ohne IP'}`:'Nicht verbunden';el('networkLan').textContent=lan?`verbunden · ${s.ethernet_ip}`:s.ethernet_detected?'Kabel/Link nicht aktiv':'nicht verfügbar';el('networkWifi').textContent=wifi?`${s.wifi_ssid||'verbunden'} · ${s.wifi_ip}${s.wifi_rssi?` · ${s.wifi_rssi} dBm`:''}`:'nicht verbunden';el('networkSummary').textContent=lan?'LAN ist aktiv und hat Vorrang. WLAN bleibt als automatische Reserve verfügbar.':wifi?'WLAN ist aktiv. Bei verbundenem LAN schaltet der Tracker automatisch auf LAN um.':'Weder LAN noch WLAN verbunden – Setup-Hotspot oder Verkabelung prüfen.'}catch(_){el('networkSummary').textContent='Netzwerkstatus konnte nicht geladen werden.'}}
async function loadUpdate(){try{const r=await fetch('/api/v1/update/status'),u=await r.json();el('updateCurrent').textContent=u.current_version;el('updateAvailable').textContent=u.available?u.latest_version:'–';el('updateLast').textContent=u.last_success?new Date(u.last_success*1000).toLocaleString():'Noch nicht geprüft';el('updateInstall').hidden=!u.available;el('updateError').hidden=!u.error;el('updateErrorCode').textContent=u.error||'';el('updateState').textContent=u.error?'Updateprüfung fehlgeschlagen: '+u.error:u.available?'Ein neueres vollständiges Update ist verfügbar.':u.checked?'Das installierte vollständige Update ist aktuell.':'Noch keine manuelle Updateprüfung in dieser Laufzeit.'}catch(_){el('updateState').textContent='Update-Status konnte nicht geladen werden.'}}
async function events(){try{const r=await fetch('/api/v1/events'),d=await r.json();el('events').textContent=d.events.map(i=>`${i.ts>1700000000?new Date(i.ts*1000).toLocaleString('de-DE'):'Uptime '+i.uptime_s+' s'} [${i.level}] ${i.code}: ${i.message}`).join('\n')||'Keine Ereignisse'}catch(_){el('events').textContent='Protokoll konnte nicht geladen werden.'}}
el('eventsReload').onclick=events;el('eventsClear').onclick=async()=>{if(confirm('Protokoll wirklich löschen?')){const r=await post('/api/v1/events/clear','');if(r.ok)events();else status('Protokoll konnte nicht gelöscht werden.')}};
el('restartTracker').onclick=async()=>{if(!confirm('Tracker jetzt neu starten? Offene Minutenwerte werden vorher gespeichert.'))return;try{status('Minutenpuffer wird gespeichert, Tracker startet neu …');const r=await post('/system/restart','confirm=RESTART');if(!r.ok)throw Error('HTTP '+r.status);setTimeout(()=>location.replace('/maintenance?restarted='+Date.now()),5000)}catch(e){status('Neustart fehlgeschlagen: '+e.message)}};
el('safeShutdown').onclick=async()=>{if(!confirm('Tracker wirklich sicher herunterfahren? Zum Starten ist danach Strom Aus/Ein oder Reset nötig.'))return;try{const r=await post('/system/shutdown','confirm=SHUTDOWN');status(r.ok?'Tracker wurde sicher heruntergefahren.':'Herunterfahren fehlgeschlagen.')}catch(e){status('Herunterfahren fehlgeschlagen: '+e.message)}};
const box=el('combinedProgress'),stage=el('combinedStage'),bar=el('combinedProgressBar'),detail=el('combinedProgressDetail'),progress=(a,b,c,d=false)=>{box.hidden=false;stage.textContent=a;stage.className=d?'error':'';bar.value=b;detail.textContent=c};
let networkTimer;
const startNetworkRefresh=()=>{if(!networkTimer)networkTimer=setInterval(()=>{if(!document.hidden&&!uploadBusy)network()},10000)};
const stopNetworkRefresh=()=>{if(networkTimer){clearInterval(networkTimer);networkTimer=0}};
const waitForRestart=async previous=>{
  await new Promise(resolve=>setTimeout(resolve,3000));
  for(let attempt=1;attempt<=60;attempt++){
    try{
      const r=await boundedFetch('/api/v1/status',{cache:'no-store'},2500);
      if(r.ok){
        const current=await r.json();
        if(current.asset_manifest_valid&&(current.uptime_s<previous.uptime_s||current.firmware!==previous.firmware)){
          progress('Update abgeschlossen',100,'Tracker ist nach dem Neustart bereit.');
          location.replace('/maintenance?updated='+Date.now());return;
        }
      }
    }catch(_){}
    progress('4/4 Neustart wird erwartet',99,`Warte auf den Tracker … Versuch ${attempt} von 60.`);
    await new Promise(resolve=>setTimeout(resolve,2000));
  }
  progress('Update angenommen – Neustart nicht bestätigt',99,'Seite später neu laden oder Diagnose prüfen.',true);
};
let uploadBusy=false;
el('combinedUpdate').onsubmit=async e=>{
  e.preventDefault();
  const f=el('combinedBundle').files[0],b=e.target.querySelector('button');
  if(uploadBusy)return;
  if(!f||!f.name.toLowerCase().endsWith('.irup'))return status('Bitte ein signiertes Gesamtupdate (.irup) auswählen.');
  if(!confirm('Firmware und Weboberfläche gemeinsam installieren?'))return;
  uploadBusy=true;b.disabled=true;stopNetworkRefresh();
  progress('Vorbereitung',0,'Sitzung und Tracker werden geprüft …');
  let heartbeat=0;
  try{
    const csrf=await token(),state=await boundedFetch('/api/v1/status',{cache:'no-store'});
    if(!state.ok)throw Error('Tracker-Status nicht erreichbar');
    const previous=await state.json();
    await new Promise((resolve,reject)=>{
      const x=new XMLHttpRequest(),data=new FormData();data.append('file',f);
      x.open('POST','/api/v1/update/bundle');x.setRequestHeader('X-CSRF-Token',csrf);x.timeout=900000;
      x.upload.onloadstart=()=>progress('1/4 Upload gestartet',1,'IRUP wird übertragen …');
      x.upload.onprogress=v=>{if(v.lengthComputable)progress('1/4 IRUP wird übertragen',Math.max(1,Math.min(90,Math.round(v.loaded/v.total*90))),`${Math.round(v.loaded/v.total*100)} % · ${v.loaded} / ${v.total} Byte`)};
      x.upload.onload=()=>progress('2/4 Upload vollständig',92,'Firmware und Weboberfläche werden geprüft. Bitte nicht ausschalten.');
      heartbeat=setInterval(()=>{if(bar.value>=92&&bar.value<99)detail.textContent='Prüfung und Flash laufen. Warte auf Bestätigung des Trackers …'},1000);
      x.onload=()=>{let result;try{result=JSON.parse(x.responseText)}catch(_){}
        if(x.status>=200&&x.status<300&&result&&result.ok)resolve();
        else reject(Error(result&&result.error||'HTTP '+x.status));
      };
      x.onerror=()=>reject(Error('Verbindung während des Updates unterbrochen'));
      x.ontimeout=()=>reject(Error('Zeitüberschreitung beim Upload'));
      x.onabort=()=>reject(Error('Upload abgebrochen'));
      x.send(data);
    });
    clearInterval(heartbeat);
    progress('4/4 Neustart wird erwartet',99,'Update angenommen. Neustart wird geprüft …');
    await waitForRestart(previous);
  }catch(err){progress('Update nicht bestätigt',bar.value,err.message,true);status('Update: '+err.message)}
  finally{clearInterval(heartbeat);uploadBusy=false;b.disabled=false;startNetworkRefresh()}
};
network();loadUpdate();events();startNetworkRefresh();
})();
