(async()=>{
const root=document.getElementById('setupRoot'),config=window.IR_TRACKER_SETUP,r=await fetch('/assets/setup.html?v='+window.IR_TRACKER_CONFIG.firmwareVersion);if(!r.ok){root.textContent='Einstellungen konnten nicht geladen werden.';return}root.innerHTML=await r.text();
const form=root.querySelector('form'),field=n=>form.elements[n],set=(n,v)=>field(n).value=v??'',check=(n,v)=>field(n).checked=!!v;for(const n of['admin_pass','admin_pass_confirm'])field(n).minLength=6;for(const p of root.querySelectorAll('p'))if(p.textContent.includes('Erlaubt sind 4 bis 64 Zeichen'))p.textContent=p.textContent.replace('Erlaubt sind 4 bis 64 Zeichen','Neue Admin-Passwörter: 6 bis 64 Zeichen');
config.ssids.forEach((ssid,i)=>{const row=document.createElement('div');row.className='inline';row.innerHTML=`<div><label>WLAN ${i+1}</label><input name="ssid${i}" maxlength="32" placeholder="Netzwerkname"></div><div><label>Passwort</label><input type="password" name="pass${i}" maxlength="64" autocomplete="off" data-lpignore="true" placeholder="${ssid?'gespeichert':'offenes WLAN'}"></div>`;row.querySelector(`[name=ssid${i}]`).value=ssid;document.getElementById('wifiSlots').appendChild(row)});
const pins=(n,v,off)=>{const s=field(n);if(off)s.add(new Option('Aus','-1'));config.gpios.forEach(p=>s.add(new Option(p,p)));s.value=String(v)};pins('rx_pin',config.rx_pin,false);pins('tx_pin',config.tx_pin,true);pins('led_pin',config.led_pin,true);[300,600,1200,2400,4800,9600,19200,38400,115200].forEach(v=>field('baud').add(new Option(v,v)));set('hostname',config.hostname);set('timezone',config.timezone);set('ap_minutes',config.ap_minutes);set('meter_protocol',config.meter_protocol);set('baud',config.baud);set('wifi_off_start',`${String(Math.floor(config.wifi_off_start/60)).padStart(2,'0')}:${String(config.wifi_off_start%60).padStart(2,'0')}`);set('wifi_off_end',`${String(Math.floor(config.wifi_off_end/60)).padStart(2,'0')}:${String(config.wifi_off_end%60).padStart(2,'0')}`);['led_inv','eco_mode','eco_led_off','wifi_power_auto','wifi_ps','wifi_schedule_off','gh_check','gh_auto'].forEach(n=>check(n,config[n]));if(config.developer_io){document.getElementById('developerIo').hidden=false;check('sniffer',config.sniffer);check('bridge',config.bridge)}
const gpio9Label=document.createElement('label'),gpio9Toggle=document.createElement('input'),gpio9Hint=document.createElement('p');gpio9Toggle.className='fit';gpio9Toggle.type='checkbox';gpio9Toggle.name='scan_gpio9';gpio9Toggle.value='1';gpio9Label.append(gpio9Toggle,document.createTextNode(' Solakon/GPIO9 als zusätzlichen RX-Suchpin prüfen'));gpio9Hint.className='muted';gpio9Hint.textContent='Standard aus. Nur einschalten, wenn der Empfänger auch an GPIO9 angeschlossen ist. IR-Tracker-Hauptplatine V1 verwendet GPIO3; GPIO9 ist dort der Boot-Taster.';field('rx_pin').insertAdjacentElement('afterend',gpio9Label);gpio9Label.insertAdjacentElement('afterend',gpio9Hint);check('scan_gpio9',config.scan_gpio9);
field('wifi_lan_both').checked=!!config.wifi_lan_both;
const el=id=>document.getElementById(id),status=t=>el('backupStatus').textContent=t,token=async()=>{const q=await fetch('/api/v1/admin-session',{cache:'no-store'}),j=await q.json();if(!q.ok||!j.csrf_token)throw Error();return j.csrf_token},post=async(u,b,type='application/json')=>fetch(u,{method:'POST',headers:{'Content-Type':type,'X-CSRF-Token':await token()},body:b}),download=(n,d)=>{const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([d],{type:'application/json'}));a.download=n;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000)};
el('settingsExport').onclick=async()=>{try{status('Einstellungen werden geladen …');const q=await fetch('/api/v1/backup/settings');if(!q.ok)throw Error();download('irtracker-settings.json',await q.text());status('Einstellungsbackup erstellt.');return true}catch(_){status('Einstellungsbackup konnte nicht erstellt werden.');return false}};
el('fullBackup').onclick=async()=>{el('fullBackup').disabled=true;try{if(!await el('settingsExport').onclick())return;if(!await el('historyExport').onclick())return;status('Vollständiges Backup erstellt.')}finally{el('fullBackup').disabled=false}};
el('settingsImport').onclick=async()=>{const f=el('settingsFile').files[0];if(!f)return status('Bitte Einstellungsbackup auswählen.');const text=await f.text();try{const d=JSON.parse(text);if(d.format!=='irtracker-settings'||d.version!==1)throw Error()}catch(_){return status('Ungültiges Einstellungsbackup.')}if(!confirm('Einstellungen ersetzen und Tracker neu starten?'))return;try{const q=await post('/api/v1/backup/settings/restore',text);status(q.ok?'Wiederhergestellt; Tracker startet neu.':'Wiederherstellung fehlgeschlagen.')}catch(_){status('Wiederherstellung fehlgeschlagen.')}};
el('historyExport').onclick=async()=>{try{status('Historie wird gelesen …');const out={format:'irtracker-history',version:1,created:new Date().toISOString(),tiers:{}};for(const[n,range]of Object.entries({minute:'minute_all',five:'five_all',quarter:'quarter_all',half:'half_all',hour:'hour_all',day:'day_all'})){const q=await fetch('/api/v1/history?range='+range);if(!q.ok)throw Error();out.tiers[n]=(await q.json()).values;if(!Array.isArray(out.tiers[n]))throw Error()}download('irtracker-history.json',JSON.stringify(out));status('Historienbackup erstellt.');return true}catch(_){status('Historienbackup konnte nicht erstellt werden.');return false}};
el('historyImport').onclick=async()=>{
const f=el('historyFile').files[0];if(!f)return status('Bitte Historienbackup auswählen.');
let b;const tiers=['minute','five','quarter','half','hour','day'];
try{
  b=JSON.parse(await f.text());
  if(b.format!=='irtracker-history'||b.version!==1||!b.tiers)throw Error();
  // Only these two tiers were absent from older valid backups.
  for(const n of ['five','half'])if(b.tiers[n]===undefined)b.tiers[n]=[];
  for(const n of tiers){
    if(!Array.isArray(b.tiers[n]))throw Error();
    let previous=0;
    for(const v of b.tiers[n]){
      if(!v||!Number.isInteger(v.ts)||v.ts<1700000000||v.ts>4294967295||v.ts<previous||
         !Number.isFinite(v.avg)||!Number.isFinite(v.min)||!Number.isFinite(v.max)||
         v.min>v.avg||v.avg>v.max||
         (v.import!=null&&(!Number.isFinite(v.import)||v.import<0))||
         (v.export!=null&&(!Number.isFinite(v.export)||v.export<0)))throw Error();
      previous=v.ts;
    }
  }
}catch(_){return status('Ungültiges oder unvollständiges Historienbackup. Es wurde nichts verändert.')}
if(!confirm('Vorhandene Historie durch dieses Backup ersetzen?'))return;
const button=el('historyImport');if(button.disabled)return;button.disabled=true;
try{
  for(const n of tiers){
    status(`Importiere ${n} …`);
    let q=await post('/api/v1/history/import/start',JSON.stringify({tier:n}));if(!q.ok)throw Error(n);
    for(let i=0;i<b.tiers[n].length;i+=50){
      q=await post('/api/v1/history/import/batch',JSON.stringify({tier:n,values:b.tiers[n].slice(i,i+50)}));
      if(!q.ok)throw Error(n);
    }
  }
  status('Historie vollständig wiederhergestellt.');
}catch(e){status('Import unterbrochen bei '+e.message+'. Einige Stufen können bereits ersetzt sein; Backup erneut importieren.')}
finally{button.disabled=false}
};
el('historyClear').onclick=async()=>{if(!confirm('Wirklich ALLE lokalen Messwerte dauerhaft löschen? Vorher Backup erstellen!'))return;try{const q=await post('/api/v1/history/clear','confirm=DELETE','application/x-www-form-urlencoded');status(q.ok?'Historie vollständig gelöscht.':'Historie konnte nicht gelöscht werden.')}catch(_){status('Historie konnte nicht gelöscht werden.')}};
})();
