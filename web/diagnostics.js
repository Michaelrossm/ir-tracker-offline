(()=>{
const el=id=>document.getElementById(id),out=el('selftest');
const shown=(v,d=3,u='')=>v==null?'nicht verfügbar':Number(v).toLocaleString('de-DE',{maximumFractionDigits:d})+(u?' '+u:'');
async function loadDiagnosis(){try{const r=await fetch('/api/v1/meter-report',{cache:'no-store'});if(!r.ok)throw Error(r.status);const m=await r.json(),d=m.diagnosis,v=m.values,s=m.system;
const labels={ok:'OK',warn:'HINWEIS',error:'FEHLER'},colors={ok:'#63e68b',warn:'#ffb454',error:'#ff8d69'},badge=el('diagnosisState');badge.textContent=labels[d.state]||'HINWEIS';badge.style.borderColor=colors[d.state];badge.style.color=colors[d.state];
el('diagnosisSummary').textContent=d.summary;el('diagnosisHints').replaceChildren(...d.hints.map(h=>{const li=document.createElement('li');li.textContent=h;return li}));
const integrity=m.integrity_present?(m.last_crc_valid?'gültig':'fehlerhaft'):'nicht geliefert';
el('diagnosisIr').textContent=`RX-Bytes: ${m.rx_bytes} · Telegramme: ${m.telegram_count} · Letztes: ${m.telegram_age_s==null?'nicht verfügbar':m.telegram_age_s+' s'} · CRC/Integrität: ${integrity} · Parsefehler: ${m.parse_errors} · CRC-Fehler: ${m.crc_errors}`;
el('diagnosisProtocol').textContent=`Konfiguriert: ${m.configured_protocol} · Erkannt: ${m.protocol}`;
const phases=m.phases.map(p=>`${p.phase}: ${shown(p.power_w,1,'W')} / ${shown(p.voltage_v,1,'V')} / ${shown(p.current_a,3,'A')}`).join(' · ');
el('diagnosisValues').textContent=`Leistung: ${shown(v.power_w,1,'W')} · Bezug: ${shown(v.import_kwh,6,'kWh')} · Einspeisung: ${shown(v.export_kwh,6,'kWh')} · ${phases}`;
const mqtt={connected:'verbunden',disconnected:'nicht verbunden',not_configured:'nicht konfiguriert'}[s.mqtt_state]||s.mqtt_state;
const modbus=s.modbus_enabled?` · Modbus: ${s.modbus_running?'aktiv':'inaktiv'}, Verbindungen ${s.modbus_connections}, gültig ${s.modbus_valid_requests}, ungültig ${s.modbus_invalid_requests}, letzter Client ${s.modbus_last_client??'–'}`:'';
el('diagnosisSystem').textContent=`Verbindung: ${s.transport} · WLAN-Signal: ${s.wifi_rssi==null?'nicht aktiv':s.wifi_rssi+' dBm'} · Heap: ${s.free_heap} Byte · Minimum: ${s.minimum_free_heap} Byte · Historie: ${s.history_ready?'bereit':'Fehler'} · MQTT: ${mqtt}${modbus}`}
catch(e){el('diagnosisState').textContent='FEHLER';el('diagnosisSummary').textContent='Diagnosedaten konnten nicht geladen werden. Verbindung zum Tracker prüfen.'}}
let logsLoading=false;
async function readLogSource(url,format){
const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),10000);
try{const response=await fetch(url,{cache:'no-store',signal:controller.signal});
if(!response.ok)throw Error(response.status===401?'Anmeldung abgelaufen. Seite neu laden.':'HTTP '+response.status);
return format==='json'?await response.json():await response.text();
}catch(error){if(error.name==='AbortError')throw Error('Zeitüberschreitung: Tracker antwortet nicht.');throw error}
finally{clearTimeout(timer)}}
async function loadLogs(){
const area=el('diagnosticLog'),status=el('logStatus')||el('copyStatus'),button=el('reloadLogs');
if(!area||logsLoading)return;
logsLoading=true;if(button)button.disabled=true;area.setAttribute('aria-busy','true');
if(!area.dataset.loaded)area.value='Diagnose- und Ereignisprotokoll wird geladen …';
if(status)status.textContent='Protokoll wird vom Tracker abgerufen …';
try{
const results=await Promise.allSettled([
readLogSource('/api/v1/support-report?technical=1','text'),
readLogSource('/api/v1/events','json')]);
const parts=[],errors=[];
if(results[0].status==='fulfilled')parts.push('=== TECHNISCHE DIAGNOSE ===\n'+results[0].value);
else errors.push('Technische Diagnose: '+results[0].reason.message);
if(results[1].status==='fulfilled'){
const data=results[1].value;
if(!Array.isArray(data.events))errors.push('Ereignisprotokoll: ungültige Antwort vom Tracker.');
else{
const events=data.events.map(item=>{
const timestamp=item.ts>1700000000?new Date(item.ts*1000).toLocaleString('de-DE'):'Uptime '+(item.uptime_s??'?')+' s';
return timestamp+' ['+(item.level??'?')+'] '+(item.code??'')+': '+(item.message??'');
}).join('\n');
parts.push('=== EREIGNISPROTOKOLL ===\n'+(events||'Keine gespeicherten Ereignisse.'));
}}
else errors.push('Ereignisprotokoll: '+results[1].reason.message);
if(parts.length){area.value=parts.join('\n\n')+(errors.length?'\n\n=== LADEFEHLER ===\n'+errors.join('\n'):'');area.dataset.loaded='true'}
else if(area.dataset.loaded)area.value+='\n\nAktualisierung fehlgeschlagen: '+errors.join(' · ');
else area.value=errors.join('\n')+'\nBitte Verbindung prüfen und erneut laden.';
if(status)status.textContent=errors.length?'Nicht vollständig geladen: '+errors.join(' · '):'Aktualisiert um '+new Date().toLocaleTimeString('de-DE')+'.';
}catch(error){if(status)status.textContent='Protokoll konnte nicht geladen werden: '+error.message;if(!area.dataset.loaded)area.value='Protokoll konnte nicht geladen werden. Bitte erneut laden.'}
finally{logsLoading=false;area.setAttribute('aria-busy','false');if(button)button.disabled=false}
}
async function copyReport(technical){const status=el('copyStatus');try{const r=await fetch('/api/v1/support-report'+(technical?'?technical=1':''),{cache:'no-store'});if(!r.ok)throw Error(r.status);const text=await r.text();
if(navigator.clipboard&&window.isSecureContext)await navigator.clipboard.writeText(text);else{const area=document.createElement('textarea');area.value=text;area.style.position='fixed';area.style.opacity='0';document.body.appendChild(area);area.select();if(!document.execCommand('copy'))throw Error('copy');area.remove()}status.textContent=technical?'Technische Diagnose kopiert.':'Diagnose für Support kopiert.'}
catch(e){status.textContent='Kopieren nicht möglich. Bitte Browserberechtigung prüfen.'}}
if(el('copySupport'))el('copySupport').onclick=()=>copyReport(false);
if(el('copyTechnical'))el('copyTechnical').onclick=()=>copyReport(true);
if(el('reloadLogs'))el('reloadLogs').onclick=loadLogs;
let overviewLoading=false;
async function test(){
if(!out||overviewLoading)return;
overviewLoading=true;
const button=el('runSelftest'),status=el('selftestStatus');
if(button)button.disabled=true;
out.setAttribute('aria-busy','true');
if(status)status.textContent='Status wird aktualisiert …';
try{
const result=await readLogSource('/api/v1/selftest','json');
if(!Array.isArray(result.tests)||!result.tests.length)throw Error('Keine Statusprüfungen geliefert.');
const cards=result.tests.map(check=>{
const state=['ok','warn','error','off'].includes(check.state)?check.state:'warn';
const card=document.createElement('div');card.className='stat diagnostic-check';card.dataset.state=state;
const badge=document.createElement('span');badge.className='check-state';
badge.textContent={ok:'OK',warn:'HINWEIS',error:'FEHLER',off:'AUS / OPTIONAL'}[state];
const label=document.createElement('strong');label.textContent=check.label||'Status';
const detail=document.createElement('small');detail.textContent=check.detail||'Keine Details';
card.append(badge,label,detail);return card;
});
out.replaceChildren(...cards);
if(status)status.textContent='Aktualisiert um '+new Date().toLocaleTimeString('de-DE')+'.';
}catch(error){
if(status)status.textContent='Aktualisierung fehlgeschlagen: '+error.message+' Vorherige Statuswerte bleiben sichtbar.';
if(!out.children.length)out.textContent='Status konnte nicht geladen werden. Bitte erneut aktualisieren.';
}finally{overviewLoading=false;out.setAttribute('aria-busy','false');if(button)button.disabled=false}
}
if(el('runSelftest'))el('runSelftest').onclick=test;
loadLogs();
if(el('diagnosisState'))loadDiagnosis();
if(out)test();
const meterSearch=el('startMeterSearch'),meterSearchStatus=el('meterSearchStatus');
if(meterSearch&&meterSearchStatus)meterSearch.onclick=async()=>{meterSearch.disabled=true;meterSearchStatus.textContent='Zählersuche wird gestartet …';try{const r=await fetch('/api/v1/meter-search/start',{method:'POST',headers:{'X-CSRF-Token':window.IR_TRACKER_CONFIG.csrfToken}}),j=await r.json();if(!r.ok)throw Error(j.error||r.status);meterSearchStatus.textContent='Zählersuche läuft. Der Empfänger testet automatisch die unterstützten Profile.';loadDiagnosis()}catch(e){meterSearchStatus.textContent=e.message==='meter_search_busy_or_not_auto'?'Zählersuche ist bereits aktiv oder das Zählerprotokoll steht nicht auf „Automatisch“.':'Zählersuche konnte nicht gestartet werden.'}finally{meterSearch.disabled=false}};
const irButton=el('irHardwareStart'),irSend=el('irHardwareSend'),irOut=el('irHardwareResult');
if(irButton&&irOut){let irTimer;
const directHint=j=>j.diagnosis==='reference_pattern_sent'?'Referenztracker hat das definierte Testmuster gesendet. Jetzt Ergebnis am Empfänger prüfen.':j.diagnosis==='direct_link_ok'?'OK: Direkttest bestanden; vollstaendige Telegramme kommen am RX an.':j.diagnosis==='rx_data_without_valid_telegram'?'Signal vom Referenztracker angekommen, aber es ist kein Zählertelegramm – die elektrische TX/RX-Verbindung funktioniert.':j.diagnosis==='no_rx_signal'?'Kein Pegelwechsel am RX. Referenz-TX -> Prüfling-RX GPIO, GND -> GND sowie gleiche Baudrate prüfen; niemals ein 5-V-Signal an den ESP32-C3 anschliessen.':'Bereit';
const ensureCopy=()=>{let b=el('copyIrHardwareResult');if(b)return b;b=document.createElement('button');b.type='button';b.id='copyIrHardwareResult';b.className='secondary';b.textContent='Direkttest kopieren';irOut.insertAdjacentElement('afterend',b);return b};
const showIr=j=>{const text=j.result==='running'?'Empfänger hört 15 Sekunden zu ...':directHint(j);const report=`IR-Tracker Direkttest\nRolle: ${j.role}\nErgebnis: ${j.diagnosis||j.result}\n${text}\nRX GPIO: ${j.rx_gpio}\nTX GPIO: ${j.tx_gpio}\nBaudrate: ${j.baud}\nGesendete Testbytes: ${j.transmitted_bytes}\nRX-Bytes (15 s): ${j.rx_bytes}\nGueltige Telegramme: ${j.valid_telegrams}\nParserfehler: ${j.parser_errors}\nProtokoll: ${j.protocol}`;irOut.textContent=`${text} | Rolle ${j.role} | RX ${j.rx_gpio} / TX ${j.tx_gpio} | ${j.baud} Baud | Bytes ${j.rx_bytes} | Telegramme ${j.valid_telegrams}`;const copy=ensureCopy();copy.disabled=j.result==='running'||j.result==='idle';copy.onclick=async()=>{try{await navigator.clipboard.writeText(report);copy.textContent='Direkttest kopiert.'}catch(_){irOut.textContent=report}};if(j.result==='running')irTimer=setTimeout(pollIr,1000);else{irButton.disabled=false;if(irSend)irSend.disabled=false}};
async function pollIr(){try{const r=await fetch('/api/v1/ir-hardware-test',{cache:'no-store'});if(!r.ok)throw Error(r.status);showIr(await r.json())}catch(e){irButton.disabled=false;irOut.textContent='Teststatus nicht erreichbar. Verbindung zum Tracker pruefen.'}}
irButton.onclick=async()=>{clearTimeout(irTimer);irButton.disabled=true;irOut.textContent='Starte IR-Test ...';try{const r=await fetch('/api/v1/ir-hardware-test/start',{method:'POST',headers:{'X-CSRF-Token':window.IR_TRACKER_CONFIG.csrfToken}});if(!r.ok)throw Error(r.status);showIr(await r.json())}catch(e){irButton.disabled=false;irOut.textContent='IR-Test konnte nicht gestartet werden.'}}
if(irSend)irSend.onclick=async()=>{irSend.disabled=true;irOut.textContent='Sende Testmuster ...';try{const r=await fetch('/api/v1/ir-hardware-test/send',{method:'POST',headers:{'X-CSRF-Token':window.IR_TRACKER_CONFIG.csrfToken}});if(!r.ok)throw Error(r.status);showIr(await r.json())}catch(e){irSend.disabled=false;irOut.textContent='Testmuster konnte nicht gesendet werden.'}}
const rxSampleButton=el('rxSignalSample'),rxSampleOut=el('rxSignalResult');
if(rxSampleButton&&rxSampleOut)rxSampleButton.onclick=async()=>{rxSampleButton.disabled=true;rxSampleOut.textContent='RX-Pegel wird gemessen ...';try{const r=await fetch('/api/v1/rx-signal-test',{cache:'no-store'}),j=await r.json();if(!r.ok)throw Error(j.error||r.status);const labels={rx_static_during_sample:'Kein Pegelwechsel im Messfenster.',pin_toggles_without_uart_bytes:'Pegelwechsel erkannt, aber keine UART-Bytes dekodiert.',uart_bytes_without_telegram:'UART-Bytes erkannt, aber kein vollständiges Telegramm.',telegram_received:'Gültiges Telegramm im Messfenster empfangen.'};const text=labels[j.diagnosis]||j.diagnosis;rxSampleOut.textContent=`${text} RX GPIO ${j.rx_gpio}, ${j.rx_inverted?'invertiert':'nicht invertiert'}, ${j.baud} Baud; High ${j.high_permille/10} %, Übergänge ${j.transitions}, Samples ${j.sample_count} (Ø ${j.sample_interval_us} us), Bytes ${j.rx_bytes}, Telegramme ${j.valid_telegrams}, Parser/CRC ${j.parse_errors}/${j.crc_errors}.`; }catch(e){rxSampleOut.textContent=e.message==='rx_test_busy'?'Messung gerade nicht möglich: Zählersuche, GPIO-Test oder IR-Senden läuft.':'RX-Pegelmessung fehlgeschlagen.'}finally{rxSampleButton.disabled=false}};
const rawCaptureButton=el('rawCaptureStart'),rawCaptureStatus=el('rawCaptureStatus'),rawCaptureData=el('rawCaptureData');
if(rawCaptureButton&&rawCaptureStatus&&rawCaptureData)rawCaptureButton.onclick=async()=>{rawCaptureButton.disabled=true;rawCaptureData.value='';rawCaptureStatus.textContent='Starte flüchtige UART-Aufzeichnung ...';let captureId=0,offset=0,hex='';try{const start=await fetch('/api/v1/raw-capture/start',{method:'POST',headers:{'X-CSRF-Token':window.IR_TRACKER_CONFIG.csrfToken}}),info=await start.json();if(!start.ok)throw Error(info.error||start.status);captureId=info.capture_id;const deadline=Date.now()+info.max_lifetime_ms;while(Date.now()<deadline){const r=await fetch(`/api/v1/raw-capture?capture_id=${captureId}&offset=${offset}`,{cache:'no-store'});if(r.status===410)break;if(!r.ok)throw Error(r.status);const d=await r.json();if(d.next_offset>offset){hex+=d.data_hex;offset=d.next_offset}rawCaptureStatus.textContent=`RX${d.rx_gpio}, ${d.baud} Baud, ${d.protocol}; ${d.observed_bytes} Bytes gesehen, ${d.dropped_bytes} wegen Pufferlimit verworfen; Aufnahme ${d.active?'läuft':'beendet'}.`;if(!d.active&&offset>=d.retained_bytes)break;if(offset<d.retained_bytes)continue;await new Promise(resolve=>setTimeout(resolve,200))}rawCaptureData.value=hex.match(/.{1,2}/g)?.join(' ')||'(keine UART-Bytes im Capture)';rawCaptureStatus.textContent+=` Hexdaten: ${offset} Bytes; nur Browseranzeige, nicht auf dem Tracker gespeichert.`}catch(e){rawCaptureStatus.textContent=e.message==='raw_capture_busy'?'UART belegt (Auto-Suche/GPIO-/IR-Test) oder vorheriger Capture noch aktiv. Nach Abschluss erneut starten.':'Rohdaten-Capture fehlgeschlagen: '+e.message}finally{rawCaptureButton.disabled=false}};
const peerStart=el('peerAutoStart'),peerReceiver=el('peerReceiverIp'),peerSender=el('peerSenderIp'),peerOut=el('peerAutoResult'),peerPassword=el('peerPassword');
if(peerStart&&peerReceiver&&peerSender&&peerOut){let peerTimer;
const peerErrors={peer_password_required:'Bitte das Passwort des anderen Trackers eingeben.',peer_password:'Passwort des anderen Trackers wurde abgelehnt.',peer_locked:'Der andere Tracker sperrt nach Fehlversuchen die Anmeldung. Bitte später erneut versuchen.'};
const peerError=e=>{const key=Object.keys(peerErrors).find(k=>String(e||'').endsWith(k));return key?peerErrors[key]:e};
const peerForm=values=>({method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-CSRF-Token':window.IR_TRACKER_CONFIG.csrfToken},body:new URLSearchParams({...values,peer_password:peerPassword?peerPassword.value:''})});
const peerMessage=j=>j.ok?`OK: Signal von ${j.sender||''} ist bei ${j.receiver||''} angekommen.`:`Test fehlgeschlagen: ${peerError(j.error)||j.diagnosis||'unbekannt'}`;
const pollPeer=async receiver=>{try{const r=await fetch('/api/v1/ir-peer-test/status',peerForm({receiver_ip:receiver}));if(!r.ok)throw Error(r.status);const j=await r.json();if(!j.complete){peerOut.textContent='Empfänger misst noch ...';peerTimer=setTimeout(()=>pollPeer(receiver),1000);return}peerOut.textContent=peerMessage(j);peerStart.disabled=false}catch(_){peerOut.textContent='Autotest-Status nicht erreichbar.';peerStart.disabled=false}};
peerStart.onclick=async()=>{clearTimeout(peerTimer);const receiver=peerReceiver.value.trim(),sender=peerSender.value.trim();peerStart.disabled=true;peerOut.textContent='Starte Empfänger und Referenztracker ...';try{const r=await fetch('/api/v1/ir-peer-test',peerForm({receiver_ip:receiver,sender_ip:sender}));if(!r.ok)throw Error(r.status);const j=await r.json();if(j.diagnosis==='measuring'){peerOut.textContent='Empfänger misst 15 Sekunden ...';peerTimer=setTimeout(()=>pollPeer(receiver),15000)}else{peerOut.textContent=peerMessage(j);peerStart.disabled=false}}catch(e){peerOut.textContent='Autotest konnte nicht ausgeführt werden.';peerStart.disabled=false}};
}
}
})();
