(function(){
"use strict";
let currentRangeHours=24;
const RANGE_STORAGE_KEY="mot-history-range";
const RANGE_STORAGE_TTL_MS=7*24*60*60*1000;
const ALLOWED_RANGES=[24,168,720];
let latestRenderRequest=0;
let lowVoltageHistoryVehicle=null;
let inFlightHistory=null;
let inFlightHistoryKey="";
const hoverCharts=new Map();
let sharedHoverTimestamp=null;
const finePointerQuery=window.matchMedia?.("(hover: hover) and (pointer: fine)");
const translated=value=>window.MOT_I18N?.translate?.(value)||value;

async function init(){
  if(!document.getElementById("soc-history-chart")) return;
  currentRangeHours=restoreRange();
  bindButtons();
  updateRangeButtons(currentRangeHours);
  await render(currentRangeHours);
  window.addEventListener("mot-history-sample",()=>render(currentRangeHours));
  window.addEventListener("mot-history-cleared",()=>render(currentRangeHours));
  window.addEventListener("mot-language-change",()=>render(currentRangeHours));
}

async function render(hours=currentRangeHours){
  const requestedHours=Number(hours);
  hours=ALLOWED_RANGES.includes(requestedHours)?requestedHours:currentRangeHours;
  currentRangeHours=hours;
  updateRangeButtons(hours);
  const vehicleId=getVehicleId();
  if(lowVoltageHistoryVehicle!==vehicleId){
    lowVoltageHistoryVehicle=vehicleId;
    renderLowVoltageHistory([],hours,null,true);
  }
  const requestId=++latestRenderRequest;
  const requestKey=`${vehicleId}|${hours}`;
  let samples=[];
  let resolutionSeconds=null;
  let pendingHistory=null;
  try{
    if(!inFlightHistory||inFlightHistoryKey!==requestKey){
      inFlightHistoryKey=requestKey;
      inFlightHistory=loadHistory(vehicleId,hours);
    }
    pendingHistory=inFlightHistory;
    const result=await pendingHistory;
    if(inFlightHistory===pendingHistory){
      inFlightHistory=null;
      inFlightHistoryKey="";
    }
    if(requestId!==latestRenderRequest) return false;
    if(result){
      samples=Array.isArray(result?.points)?result.points:[];
      resolutionSeconds=result?.resolutionSeconds||null;
    }
  }catch(error){
    if(inFlightHistory===pendingHistory){
      inFlightHistory=null;
      inFlightHistoryKey="";
    }
    if(requestId!==latestRenderRequest) return false;
    console.error("MOT history request failed",error);
    updateRequestStatus("History-Aktualisierung fehlgeschlagen · letzte Daten bleiben sichtbar",true);
    const lowMeta=document.getElementById("board-network-low-meta");
    if(lowMeta) lowMeta.textContent=translated("History-Aktualisierung fehlgeschlagen · letzte Daten bleiben sichtbar");
    return false;
  }
  updateRequestStatus("",false);
  renderLowVoltageHistory(samples,hours,resolutionSeconds);
  renderSeries({
    canvasId:"soc-history-chart",
    emptyId:"soc-history-empty",
    samples,
    field:"soc",
    label:"SoC",
    unit:"%",
    min:0,
    max:100,
    color:"#38bdf8",
    secondary:{
      field:"socInternal",
      label:"Interner SoC",
      color:"#a78bfa",
      dash:[7,5]
    },
    rangeHours:hours,
    resolutionSeconds
  });

  const speedField=samples.some(s=>s.speed!==undefined)?"speed":"speedKmh";
  updateSpeedStatus(samples,speedField,resolutionSeconds);
  const ukUnits=window.MOTUnits?.normalize(window.MOTUnitSystem)==="uk";
  const speedSamples=closeInactiveGaps(samples,speedField,resolutionSeconds).map(sample=>({
    ...sample,
    [speedField]:sample[speedField]===null||sample[speedField]===undefined
      ?sample[speedField]
      :(ukUnits?Number(sample[speedField])*0.621371192237334:Number(sample[speedField]))
  }));
  renderSeries({
    canvasId:"speed-history-chart",
    emptyId:"speed-history-empty",
    samples:speedSamples,
    field:speedField,
    label:"Ø Speed",
    unit:ukUnits?"mph":"km/h",
    min:0,
    max:null,
    color:"#22c55e",
    rangeHours:hours,
    resolutionSeconds
  });

  const powerSource=samples
    .filter(s=>s.power!==null&&s.power!==undefined&&Number.isFinite(Number(s.power)))
    .map(s=>{
      const signedPower=Number(s.power)/10;
      return {
        ...s,
        power:historyDisplayPower(signedPower),
        _signedPower:signedPower,
        _powerMode:powerMode(signedPower,s)
      };
    })
    .sort((a,b)=>a.ts-b.ts);
  updatePowerStatus(powerSource,resolutionSeconds);
  const powerSamples=closeInactiveGaps(
    powerSource,
    "power",
    resolutionSeconds
  );
  renderSeries({
    canvasId:"power-history-chart",
    emptyId:"power-history-empty",
    samples:powerSamples,
    field:"power",
    label:"Ø Nettoleistung",
    unit:"kW",
    min:null,
    max:null,
    color:"#f59e0b",
    decimals:1,
    rangeHours:hours,
    includeZero:true,
    axisStep:5,
    zeroBaseline:true,
    symmetricAroundZero:true,
    latestPoint:powerSource[powerSource.length-1],
    formatValue:(value,point)=>`${point?._powerMode||"Leistung"} ${formatSignedPower(value)}`,
    resolutionSeconds
  });

  renderBinaryHistory(samples,hours,resolutionSeconds);

  const supplyPoints=samples.filter(sample=>
    sample.supplyVoltage!==null&&sample.supplyVoltage!==undefined&&
    Number.isFinite(Number(sample.supplyVoltage))
  );
  const hasObd=samples.some(sample=>sample.obdVoltage!=null&&Number.isFinite(Number(sample.obdVoltage)));
  const hasSupply=supplyPoints.length>0;
  renderSeries({
    canvasId:"supply-history-chart",
    emptyId:"supply-history-empty",
    samples,
    field:hasSupply?"supplyVoltage":"obdVoltage",
    hideLatest:true,
    label:hasSupply?"12-V-Bordnetz":"OBD",
    secondary:hasSupply&&hasObd?{field:"obdVoltage",label:"OBD",color:"#38bdf8",dash:[6,4]}:null,
    unit:"V",
    min:null,
    max:null,
    minAxisSpan:0.4,
    color:hasSupply?"#22c55e":"#38bdf8",
    decimals:2,
    axisDecimals:1,
    rangeHours:hours,
    resolutionSeconds
  });
  const supplyStatus=document.getElementById("supply-history-status");
  const supplyValues=document.getElementById("supply-history-values");
  if(supplyValues){
    const latest=(field)=>samples.reduce((best,point)=>
      point[field]!=null&&Number.isFinite(Number(point[field]))&&
      (!best||Number(point.ts)>=Number(best.ts))?point:best,null);
    const bat=latest("supplyVoltage");
    const obd=latest("obdVoltage");
    const fmt=new Intl.NumberFormat(activeLocale(),{minimumFractionDigits:2,maximumFractionDigits:2});
    supplyValues.textContent=[
      bat?`${translated("12-V-Bordnetz")}: ${fmt.format(Number(bat.supplyVoltage))} V`:"",
      obd?`OBD: ${fmt.format(Number(obd.obdVoltage))} V`:""
    ].filter(Boolean).join(" · ");
    supplyValues.hidden=!supplyValues.textContent;
  }
  if(supplyStatus){
    const source=[...supplyPoints].reverse().find(point=>point.supplySource)?.supplySource;
    const text=source==="bm2_ble"||source==="bm6_ble"
      ?"Quelle: Batteriemonitor"
      :source==="bm2_ble_history"?"Quelle: rekonstruierte BM2-History (2-Minuten-Raster)"
      :source==="bm6_ble_history"?"Quelle: rekonstruierte BM6-History (30-Minuten-Raster)"
      :source==="adapter_adc"?"Quelle: Adaptermessung":"";
    supplyStatus.textContent=[window.MOT_I18N?.translate?.(text)||text,hasObd?"OBD":""].filter(Boolean).join(" · ");
  }

  const meta=document.getElementById("soc-history-meta");
  if(meta){
    const charging=samples.filter(s=>s.charging===true).length;
    const plugged=samples.filter(s=>s.plugged===true).length;
    const resolution=resolutionSeconds?` · Auflösung ${formatResolution(resolutionSeconds)}`:"";
    meta.textContent=`${samples.length} Punkte · ${vehicleId} · letzte ${Math.round(hours/24)}d${resolution} · Laden ${charging} · Kabel ${plugged} Intervalle`;
  }
  return true;
}

const LOW_VOLTAGE_THRESHOLD=12.5;
function lowVoltageRows(samples){
  const voltage=value=>{
    const number=Number(value);
    return Number.isFinite(number)&&number>=6&&number<=18?number:null;
  };
  return samples.map(sample=>{
    const warning=sample.batteryWarning;
    return {
      ts:Number(sample.ts),
      obd:voltage(warning?warning.obdVoltage:sample.obdVoltage),
      batmon:voltage(warning?warning.supplyVoltage:
        sample.supplySource==="adapter_adc"?null:sample.supplyVoltage),
      faultCode:warning?.faultCode??sample.faultCode??null,
      alarm:warning?.supplyAlarm===true,
      flags:Number(warning?.displayFlags)||0,
      low:warning?.supplyLow===true
    };
  }).filter(row=>Number.isFinite(row.ts)&&row.ts>0&&(row.alarm||row.low||row.flags||row.faultCode!=null||
    [row.obd,row.batmon].some(value=>value!==null&&value<LOW_VOLTAGE_THRESHOLD))
  ).sort((a,b)=>b.ts-a.ts);
}

function warningHistoryRows(samples,mode){
  const rows=lowVoltageRows(samples);
  if(mode!=="can") return rows.filter(row=>row.alarm||row.low||
    [row.obd,row.batmon].some(value=>value!==null&&value<LOW_VOLTAGE_THRESHOLD));
  const recent=new Map();
  const grouped=[];
  for(const row of rows){
    if(!row.flags&&row.faultCode==null) continue;
    const key=`${row.flags}:${row.faultCode??""}`;
    const previous=recent.get(key);
    if(previous&&previous.oldest-row.ts<=5000){
      previous.oldest=row.ts;
      previous.row.count++;
    }else{
      const entry={...row,count:1};
      recent.set(key,{oldest:row.ts,row:entry});
      grouped.push(entry);
    }
  }
  return grouped;
}

function renderLowVoltageHistory(samples,hours,resolutionSeconds,loading=false){
  const table=document.getElementById("board-network-low-table");
  const meta=document.getElementById("board-network-low-meta");
  if(!table||!meta) return;
  const filter=document.getElementById("board-network-warning-filter");
  if(filter) filter.onchange=()=>renderLowVoltageHistory(samples,hours,resolutionSeconds,loading);
  const can=filter?.value==="can";
  const rows=warningHistoryRows(samples,can?"can":"voltage");
  const description=can
    ? (rows.length?"CAN-Codes und Warnsymbole":"Keine CAN-Codes oder Warnsymbole")
    : (rows.length?"Unterspannungsalarme und Messwerte unter 12,5 V":"Keine Unterspannungsalarme oder Messwerte unter 12,5 V");
  const windowLabel=`${translated("History-Zeitraum")}: ${hours/24} d`;
  const resolution=resolutionSeconds?` · ${formatResolution(resolutionSeconds)}`:"";
  meta.textContent=loading?translated("History wird geladen …"):
    `${windowLabel}${resolution} · ${translated(description)}`;
  const date=new Intl.DateTimeFormat(activeLocale(),{dateStyle:"short",timeStyle:"medium"});
  const number=new Intl.NumberFormat(activeLocale(),{minimumFractionDigits:2,maximumFractionDigits:2});
  const format=value=>value===null?"—":`${number.format(value)} V`;
  table.tBodies[0].replaceChildren(...rows.map(row=>{
    const tr=document.createElement("tr");
    const events=[];
    if(row.flags&1) events.push(translated("Antriebswarnung (gelb)"));
    if(row.flags&2) events.push(translated("HBL/AH"));
    if(row.alarm) events.push(translated("Unterspannungsalarm"));
    else if(row.low) events.push(translated("12-V-Unterspannung"));
    if(!events.length) events.push(translated(row.faultCode!=null?"Fahrzeugwarnung":"12-V-Unterspannung"));
    [date.format(row.ts),events.join(" · ")+(row.count>1?` ×${row.count}`:""),format(row.obd),format(row.batmon),row.faultCode==null?"—":`W90/${row.faultCode}`].forEach((value,index)=>{
      const td=document.createElement("td");
      td.textContent=value;
      const reading=index===2?row.obd:index===3?row.batmon:null;
      if(reading!==null&&reading<LOW_VOLTAGE_THRESHOLD) td.dataset.low="true";
      tr.append(td);
    });
    return tr;
  }));
  table.hidden=rows.length===0;
}

async function loadHistory(vehicleId,hours){
  if(window.MOTHistorySource?.getHistory){
    return window.MOTHistorySource.getHistory(hours);
  }
  if(window.MOTHistoryDB){
    const points=await window.MOTHistoryDB.getSamples(vehicleId,Date.now()-hours*3600000);
    return {points};
  }
  return {points:[]};
}

function updateRequestStatus(message,isError){
  const status=document.getElementById("history-request-status");
  if(!status) return;
  status.textContent=message;
  status.classList.toggle("is-error",Boolean(isError));
}

// OBD history uses five-minute buckets, but a parked adapter can publish
// at ten-minute intervals while still powered.
const OBD_HISTORY_MAX_GAP_MS=10*60*1000;
function drawObdHistory(ctx,points,x,y,color,dash){
  const isGap=(left,right)=>!left||!right||right.ts-left.ts>OBD_HISTORY_MAX_GAP_MS;
  ctx.beginPath();
  points.forEach((point,index)=>{
    const px=x(point.ts),py=y(Number(point.obdVoltage));
    if(isGap(points[index-1],point)) ctx.moveTo(px,py);
    else ctx.lineTo(px,py);
  });
  ctx.strokeStyle=color;
  ctx.lineWidth=2.5;
  ctx.setLineDash(dash);
  ctx.stroke();
  ctx.setLineDash([]);
  ctx.fillStyle=color;
  points.forEach((point,index)=>{
    if(!isGap(points[index-1],point)||!isGap(point,points[index+1])) return;
    ctx.beginPath();
    ctx.arc(x(point.ts),y(Number(point.obdVoltage)),2.5,0,2*Math.PI);
    ctx.fill();
  });
}

function renderSeries(o){
  const canvas=document.getElementById(o.canvasId);
  const empty=document.getElementById(o.emptyId);
  if(!canvas) return;

  const points=o.samples.filter(s=>s[o.field]!==null&&s[o.field]!==undefined&&Number.isFinite(Number(s[o.field])));

  if(!points.length){
    unregisterHoverChart(canvas);
    if(empty) empty.style.display="block";
    canvas.style.display="none";
    return;
  }

  if(empty) empty.style.display="none";
  canvas.style.display="block";
  draw(canvas,points,o);
}

function renderBinaryHistory(samples,rangeHours,resolutionSeconds){
  const canvas=document.getElementById("charging-history-chart");
  const empty=document.getElementById("charging-history-empty");
  if(!canvas) return;
  const series=[
    binarySeries(samples,"charging","Lädt","#a855f7",[]),
    binarySeries(samples,"plugged","Kabel","#ec4899",[8,5])
  ].filter(item=>item.points.length);
  if(!series.length){
    unregisterHoverChart(canvas);
    if(empty) empty.style.display="block";
    canvas.style.display="none";
    return;
  }
  if(empty) empty.style.display="none";
  canvas.style.display="block";
  drawBinaryHistory(canvas,series,rangeHours,resolutionSeconds);
}

function binarySeries(samples,field,label,color,dash){
  const points=samples
    .filter(sample=>sample[field]!==null&&sample[field]!==undefined)
    .map(sample=>({ts:Number(sample.ts),value:Number(sample[field])>=0.5?1:0}))
    .filter(point=>Number.isFinite(point.ts))
    .sort((a,b)=>a.ts-b.ts);
  return {field,label,color,dash,points};
}

// The adapter can publish only every ten minutes while stationary.
const PLUGGED_HISTORY_MAX_GAP_MS=15*60*1000;
function binaryStepPath(points,endTs,maxGapMs=Infinity){
  if(!points.length) return [];
  const path=[{ts:points[0].ts,value:points[0].value}];
  for(let i=1;i<points.length;i++){
    const previous=points[i-1];
    const current=points[i];
    const gap=current.ts-previous.ts>maxGapMs;
    if(!gap) path.push({ts:current.ts,value:previous.value});
    path.push({ts:current.ts,value:current.value, gap});
  }
  const last=points[points.length-1];
  if(Number.isFinite(endTs)&&endTs>last.ts&&endTs-last.ts<=maxGapMs) path.push({ts:endTs,value:last.value});
  return path;
}

function drawBinaryHistory(canvas,series,rangeHours,resolutionSeconds){
  const ctx=canvas.getContext("2d");
  const dpr=window.devicePixelRatio||1;
  const w=canvas.clientWidth||600;
  const h=canvas.clientHeight||220;
  canvas.width=w*dpr;
  canvas.height=h*dpr;
  ctx.scale(dpr,dpr);
  ctx.clearRect(0,0,w,h);

  const L=42,R=18,T=28,B=28;
  const PW=w-L-R,PH=h-T-B;
  const timestamps=series.flatMap(item=>item.points.map(point=>point.ts));
  const minTs=Math.min(...timestamps);
  const lastTs=Math.max(...timestamps);
  const maxTs=lastTs>minTs?lastTs:minTs+1;
  const x=ts=>L+((ts-minTs)/Math.max(1,maxTs-minTs))*PW;
  const y=value=>T+(1-Number(value))*PH;

  ctx.strokeStyle="rgba(148,163,184,.25)";
  ctx.lineWidth=1;
  ctx.fillStyle="rgba(148,163,184,.9)";
  ctx.font="12px system-ui";
  ctx.textAlign="left";
  [[1,"Ein"],[0,"Aus"]].forEach(([value,label])=>{
    const py=y(value);
    ctx.beginPath();
    ctx.moveTo(L,py);
    ctx.lineTo(w-R,py);
    ctx.stroke();
    ctx.fillText(label,6,py+4);
  });

  series.forEach(item=>{
    const plugged=item.field==="plugged";
    const path=binaryStepPath(item.points,maxTs,plugged?PLUGGED_HISTORY_MAX_GAP_MS:Infinity);
    ctx.beginPath();
    path.forEach((point,index)=>{
      const px=x(point.ts),py=y(point.value);
      if(index===0||point.gap) ctx.moveTo(px,py); else ctx.lineTo(px,py);
    });
    ctx.strokeStyle=item.color;
    ctx.lineWidth=item.dash.length?2.5:3;
    ctx.setLineDash(item.dash);
    ctx.lineJoin="miter";
    ctx.stroke();
    if(plugged){
      ctx.fillStyle=item.color;
      path.forEach((point,index)=>{
        if((index!==0&&!point.gap)||(path[index+1]&&!path[index+1].gap)) return;
        ctx.beginPath();
        ctx.arc(x(point.ts),y(point.value),2.5,0,2*Math.PI);
        ctx.fill();
      });
    }
  });
  ctx.setLineDash([]);

  const latest=series.map(item=>{
    const point=item.points[item.points.length-1];
    return `${item.label}: ${point.value?"Ja":"Nein"}`;
  }).join(" · ");
  ctx.fillStyle="rgba(226,232,240,.95)";
  ctx.font="13px system-ui";
  ctx.textAlign="right";
  ctx.fillText(latest,w-R,17);

  ctx.fillStyle="rgba(148,163,184,.9)";
  ctx.font="11px system-ui";
  ctx.textAlign="left";
  ctx.fillText(formatAxisTime(minTs,rangeHours),L,h-8);
  ctx.textAlign="right";
  ctx.fillText(formatAxisTime(lastTs,rangeHours),w-R,h-8);

  registerHoverChart(canvas,{
    kind:"binary",
    series,
    rangeHours,
    resolutionMs:historyResolutionMs(rangeHours,resolutionSeconds),
    minTs,
    maxTs,
    bounds:{left:L,right:R,top:T,bottom:B,width:w,height:h},
    snapshot:ctx.getImageData(0,0,canvas.width,canvas.height)
  });
}

function closeInactiveGaps(samples,field,resolutionSeconds){
  const points=samples
    .filter(s=>s[field]!==null&&s[field]!==undefined&&Number.isFinite(Number(s[field])))
    .map(s=>({...s}))
    .sort((a,b)=>a.ts-b.ts);
  if(!points.length) return points;

  const intervalMs=Math.max(60,Number(resolutionSeconds)||300)*1000;
  const gapThresholdMs=intervalMs*1.5;
  const closed=[points[0]];

  for(let i=1;i<points.length;i++){
    const previous=points[i-1];
    const current=points[i];
    if(current.ts-previous.ts>gapThresholdMs){
      const stopTs=Math.min(previous.ts+intervalMs,current.ts-1000);
      if(Number(previous[field])!==0&&stopTs>previous.ts){
        closed.push({ts:stopTs,[field]:0,_syntheticGap:true});
      }
      const restartTs=current.ts-1000;
      const lastClosed=closed[closed.length-1];
      if(Number(current[field])!==0&&restartTs>lastClosed.ts){
        closed.push({ts:restartTs,[field]:0,_syntheticGap:true});
      }
    }
    closed.push(current);
  }

  const last=closed[closed.length-1];
  if(Number(last[field])!==0&&Date.now()-last.ts>gapThresholdMs){
    closed.push({ts:last.ts+intervalMs,[field]:0,_syntheticGap:true});
  }
  return closed;
}

function updateSpeedStatus(samples,field,resolutionSeconds){
  const status=document.getElementById("speed-history-status");
  if(!status) return;
  const points=samples
    .filter(s=>s[field]!==null&&s[field]!==undefined&&Number.isFinite(Number(s[field])))
    .sort((a,b)=>a.ts-b.ts);
  if(!points.length){
    status.textContent=window.MOTFreshness.status(0,0,{locale:activeLocale(),translate:translated});
    status.classList.add("is-stale");
    return;
  }
  const intervalMs=Math.max(60,Number(resolutionSeconds)||300)*1000;
  const last=points[points.length-1];
  const stale=Date.now()-last.ts>intervalMs*1.5;
  const freshness=window.MOTFreshness.status(last.ts,intervalMs*1.5,{locale:activeLocale(),translate:translated});
  status.textContent=stale
    ?`${freshness} (${translated("Stillstand oder offline")})`
    :freshness;
  status.classList.toggle("is-stale",stale);
}

function updatePowerStatus(points,resolutionSeconds){
  const status=document.getElementById("power-history-status");
  if(!status) return;
  if(!points.length){
    status.textContent=window.MOTFreshness.status(0,0,{locale:activeLocale(),translate:translated});
    status.classList.add("is-stale");
    return;
  }
  const intervalMs=Math.max(60,Number(resolutionSeconds)||300)*1000;
  const last=points[points.length-1];
  const stale=Date.now()-last.ts>intervalMs*1.5;
  const freshness=window.MOTFreshness.status(last.ts,intervalMs*1.5,{locale:activeLocale(),translate:translated});
  status.textContent=stale
    ?`${freshness} (${translated("Stillstand oder offline")})`
    :freshness;
  status.classList.toggle("is-stale",stale);
}

function powerMode(signedPower,sample){
  if(Math.abs(signedPower)<0.05) return "Leistung";
  if(signedPower>0) return "Verbrauch";
  return sample.charging===true||Number(sample.charging)>=0.5?"Laden":"Rekuperation";
}

function historyDisplayPower(signedPower){
  const value=-Number(signedPower);
  return Object.is(value,-0)?0:value;
}

function formatSignedPower(value){
  const numeric=Number(value);
  if(Math.abs(numeric)<0.05) return "0.0";
  return `${numeric>0?"+":"−"}${Math.abs(numeric).toFixed(1)}`;
}

function draw(canvas,points,o){
  const ctx=canvas.getContext("2d");
  const dpr=window.devicePixelRatio||1;
  const w=canvas.clientWidth||600;
  const h=canvas.clientHeight||220;

  canvas.width=w*dpr;
  canvas.height=h*dpr;
  ctx.scale(dpr,dpr);
  ctx.clearRect(0,0,w,h);

  const L=42,R=18,T=18,B=28;
  const PW=w-L-R,PH=h-T-B;
  const secondaryPoints=o.secondary
    ?o.samples.filter(p=>p[o.secondary.field]!==null&&p[o.secondary.field]!==undefined&&Number.isFinite(Number(p[o.secondary.field])))
    :[];
  const allPoints=[...points,...secondaryPoints].sort((a,b)=>a.ts-b.ts);
  const vals=allPoints.flatMap(p=>{
    const values=[];
    if(Number.isFinite(Number(p[o.field]))) values.push(Number(p[o.field]));
    if(o.secondary&&Number.isFinite(Number(p[o.secondary.field]))) values.push(Number(p[o.secondary.field]));
    return values;
  });
  const minY=o.min ?? Math.min(...vals);
  let chartMinY=o.includeZero?Math.min(minY,0):minY;
  let maxY=o.max ?? Math.max(...vals,1);
  if(o.includeZero) maxY=Math.max(maxY,0);
  if(o.minAxisSpan && maxY-chartMinY<o.minAxisSpan){
    const center=Math.round(((chartMinY+maxY)/2)*10)/10;
    chartMinY=Math.min(chartMinY,center-o.minAxisSpan/2);
    maxY=Math.max(maxY,center+o.minAxisSpan/2);
  }
  if(o.axisStep){
    chartMinY=Math.floor(chartMinY/o.axisStep)*o.axisStep;
    maxY=Math.ceil(maxY/o.axisStep)*o.axisStep;
  }
  if(o.symmetricAroundZero){
    const extent=Math.max(Math.abs(chartMinY),Math.abs(maxY),o.axisStep||1);
    chartMinY=-extent;
    maxY=extent;
  }
  if(maxY<=chartMinY){
    const fallback=o.axisStep||1;
    chartMinY=o.includeZero?-fallback:chartMinY;
    maxY=chartMinY+fallback*2;
  }
  if(o.field==="speedKmh"||o.field==="speed") maxY=Math.max(20,Math.ceil(maxY/10)*10);

  ctx.strokeStyle="rgba(148,163,184,.25)";
  ctx.lineWidth=1;
  ctx.fillStyle="rgba(148,163,184,.9)";
  ctx.font="12px system-ui";

  for(let i=0;i<=4;i++){
    const y=T+i*(PH/4);
    ctx.beginPath();
    ctx.moveTo(L,y);
    ctx.lineTo(w-R,y);
    ctx.stroke();
    ctx.fillText((maxY-(i*(maxY-chartMinY)/4)).toFixed(o.axisDecimals??0),6,y+4);
  }

  const minTs=allPoints[0].ts;
  const maxTs=allPoints[allPoints.length-1].ts||minTs+1;
  const x=ts=>L+((ts-minTs)/Math.max(1,maxTs-minTs))*PW;
  const y=v=>T+(1-(v-chartMinY)/(maxY-chartMinY))*PH;

  if(o.zeroBaseline&&chartMinY<=0&&maxY>=0){
    const zeroY=y(0);
    ctx.beginPath();
    ctx.moveTo(L,zeroY);
    ctx.lineTo(w-R,zeroY);
    ctx.strokeStyle="rgba(226,232,240,.65)";
    ctx.lineWidth=1.5;
    ctx.stroke();
  }

  if(o.field==="obdVoltage"){
    drawObdHistory(ctx,points,x,y,o.color,[6,4]);
  } else {
    const gradient=ctx.createLinearGradient(0,T,0,h-B);
    gradient.addColorStop(0,o.color+"55");
    gradient.addColorStop(1,o.color+"00");

    ctx.beginPath();
    points.forEach((p,i)=>{
      const px=x(p.ts), py=y(Number(p[o.field]));
      if(i===0)ctx.moveTo(px,py);else ctx.lineTo(px,py);
    });
    const fillBaseline=o.zeroBaseline?y(0):h-B;
    ctx.lineTo(x(points[points.length-1].ts),fillBaseline);
    ctx.lineTo(x(points[0].ts),fillBaseline);
    ctx.closePath();
    ctx.fillStyle=gradient;
    ctx.fill();

    ctx.beginPath();
    points.forEach((p,i)=>{
      const px=x(p.ts), py=y(Number(p[o.field]));
      if(i===0)ctx.moveTo(px,py);else ctx.lineTo(px,py);
    });
    ctx.strokeStyle=o.color;
    ctx.lineWidth=3;
    ctx.stroke();
  }

  if(secondaryPoints.length&&o.secondary.field==="obdVoltage"){
    drawObdHistory(ctx,secondaryPoints,x,y,o.secondary.color,o.secondary.dash||[]);
  } else if(secondaryPoints.length){
    ctx.beginPath();
    secondaryPoints.forEach((p,i)=>{
      const px=x(p.ts),py=y(Number(p[o.secondary.field]));
      if(i===0) ctx.moveTo(px,py); else ctx.lineTo(px,py);
    });
    ctx.strokeStyle=o.secondary.color;
    ctx.lineWidth=2.5;
    ctx.setLineDash(o.secondary.dash||[]);
    ctx.stroke();
    ctx.setLineDash([]);
  }

  const first=points[0], last=points[points.length-1];
  const latestPoint=o.latestPoint||last;
  ctx.fillStyle="rgba(226,232,240,.95)";
  ctx.font="13px system-ui";
  ctx.textAlign="right";
  const latestValue=o.formatValue
    ?o.formatValue(latestPoint[o.field],latestPoint)
    :Number(latestPoint[o.field]).toFixed(o.decimals??0);
  const secondaryLatest=secondaryPoints[secondaryPoints.length-1];
  const secondaryLabel=secondaryLatest
    ?` · ${o.secondary.label}: ${Number(secondaryLatest[o.secondary.field]).toFixed(o.decimals??0)}${o.unit?" "+o.unit:""}`
    :"";
  if(!o.hideLatest) ctx.fillText(`${o.label}: ${latestValue}${o.unit?" "+o.unit:""}${secondaryLabel}`,w-R,T+14);

  ctx.fillStyle="rgba(148,163,184,.9)";
  ctx.font="11px system-ui";
  ctx.textAlign="left";
  ctx.fillText(formatAxisTime(minTs,o.rangeHours),L,h-8);
  ctx.textAlign="right";
  ctx.fillText(formatAxisTime(maxTs,o.rangeHours),w-R,h-8);

  const hoverSeries=[{
    label:o.label,field:o.field,unit:o.unit||"",decimals:o.decimals??0,
    points:points.filter(point=>!point._syntheticGap),color:o.color,
    formatValue:o.formatValue
  }];
  if(o.secondary&&secondaryPoints.length){
    hoverSeries.push({
      label:o.secondary.label,field:o.secondary.field,unit:o.unit||"",
      decimals:o.decimals??0,points:secondaryPoints,color:o.secondary.color
    });
  }
  registerHoverChart(canvas,{
    kind:"numeric",series:hoverSeries,rangeHours:o.rangeHours,minTs,maxTs,
    resolutionMs:historyResolutionMs(o.rangeHours,o.resolutionSeconds),
    bounds:{left:L,right:R,top:T,bottom:B,width:w,height:h},
    snapshot:ctx.getImageData(0,0,canvas.width,canvas.height)
  });
}

function registerHoverChart(canvas,chart){
  hoverCharts.set(canvas.id,{...chart,canvas});
  const tooltip=ensureTooltip(canvas);
  if(!finePointerQuery?.matches){
    tooltip.hidden=true;
    return;
  }
  if(canvas.dataset.historyHoverBound!=="true"){
    canvas.dataset.historyHoverBound="true";
    canvas.addEventListener("pointermove",event=>{
      const active=hoverCharts.get(canvas.id);
      if(!active) return;
      const rect=canvas.getBoundingClientRect();
      const localX=event.clientX-rect.left;
      const plotWidth=Math.max(1,rect.width-active.bounds.left-active.bounds.right);
      const ratio=Math.max(0,Math.min(1,(localX-active.bounds.left)/plotWidth));
      const pointerTimestamp=active.minTs+ratio*(active.maxTs-active.minTs);
      sharedHoverTimestamp=nearestChartTimestamp(active,pointerTimestamp);
      renderSharedHover();
    });
    canvas.addEventListener("pointerleave",clearSharedHover);
  }
  if(sharedHoverTimestamp!==null) drawHoverChart(hoverCharts.get(canvas.id));
}

function unregisterHoverChart(canvas){
  hoverCharts.delete(canvas.id);
  const tooltip=ensureTooltip(canvas);
  tooltip.hidden=true;
}

function ensureTooltip(canvas){
  const wrapper=canvas.closest(".history-chart-wrap")||canvas.parentElement;
  let tooltip=wrapper?.querySelector(".history-hover-tooltip");
  if(!tooltip&&wrapper){
    tooltip=document.createElement("div");
    tooltip.className="history-hover-tooltip";
    tooltip.hidden=true;
    tooltip.setAttribute("role","tooltip");
    wrapper.appendChild(tooltip);
  }
  return tooltip||{hidden:true};
}

function renderSharedHover(){
  hoverCharts.forEach(drawHoverChart);
}

function clearSharedHover(){
  sharedHoverTimestamp=null;
  hoverCharts.forEach(chart=>{
    restoreChartSnapshot(chart);
    ensureTooltip(chart.canvas).hidden=true;
  });
}

function restoreChartSnapshot(chart){
  if(chart?.snapshot) chart.canvas.getContext("2d").putImageData(chart.snapshot,0,0);
}

function drawHoverChart(chart){
  if(!chart||sharedHoverTimestamp===null) return;
  restoreChartSnapshot(chart);
  const {canvas,bounds,minTs,maxTs}=chart;
  const tooltip=ensureTooltip(canvas);
  if(sharedHoverTimestamp<minTs||sharedHoverTimestamp>maxTs){
    tooltip.hidden=true;
    return;
  }
  const ctx=canvas.getContext("2d");
  const plotWidth=bounds.width-bounds.left-bounds.right;
  const px=bounds.left+((sharedHoverTimestamp-minTs)/Math.max(1,maxTs-minTs))*plotWidth;
  ctx.save();
  ctx.beginPath();
  ctx.moveTo(px,bounds.top);
  ctx.lineTo(px,bounds.height-bounds.bottom);
  ctx.strokeStyle="rgba(226,232,240,.72)";
  ctx.lineWidth=1;
  ctx.setLineDash([4,4]);
  ctx.stroke();
  ctx.restore();

  const rows=chart.kind==="binary"
    ?binaryTooltipRows(chart.series,sharedHoverTimestamp,chart.resolutionMs)
    :numericTooltipRows(chart.series,sharedHoverTimestamp,chart.resolutionMs);
  if(!rows.length){
    tooltip.hidden=true;
    return;
  }
  tooltip.replaceChildren();
  const heading=document.createElement("strong");
  heading.textContent=formatTooltipTime(sharedHoverTimestamp,chart.rangeHours);
  tooltip.appendChild(heading);
  rows.forEach(row=>{
    const line=document.createElement("span");
    const swatch=document.createElement("i");
    swatch.style.backgroundColor=row.color;
    line.append(swatch,document.createTextNode(`${row.label}: ${row.value}`));
    tooltip.appendChild(line);
  });
  tooltip.hidden=false;
  const tooltipWidth=tooltip.offsetWidth||170;
  const left=px+12+tooltipWidth<bounds.width?px+12:px-tooltipWidth-12;
  tooltip.style.left=`${Math.max(4,left)}px`;
  tooltip.style.top=`${Math.max(4,bounds.top+6)}px`;
}

function numericTooltipRows(series,timestamp,resolutionMs){
  return series.flatMap(item=>{
    const point=pointInTimeBucket(item.points,timestamp,resolutionMs);
    if(!point) return [];
    const numeric=Number(point[item.field]);
    if(!Number.isFinite(numeric)) return [];
    const value=item.formatValue?item.formatValue(numeric,point):numeric.toFixed(item.decimals);
    return [{label:item.label,value:`${value}${item.unit?" "+item.unit:""}`,color:item.color}];
  });
}

function binaryTooltipRows(series,timestamp,resolutionMs){
  return series.flatMap(item=>{
    const point=pointInTimeBucket(item.points,timestamp,resolutionMs);
    return point?[{label:item.label,value:point.value?"Ein":"Aus",color:item.color}]:[];
  });
}

function historyResolutionMs(rangeHours,resolutionSeconds){
  const seconds=Number(resolutionSeconds);
  if(Number.isFinite(seconds)&&seconds>0) return seconds*1000;
  if(Number(rangeHours)>168) return 2*60*60*1000;
  if(Number(rangeHours)>24) return 30*60*1000;
  return 5*60*1000;
}

function nearestChartTimestamp(chart,timestamp){
  const primaryPoints=chart?.series?.[0]?.points;
  if(!primaryPoints?.length) return timestamp;
  let low=0,high=primaryPoints.length-1;
  while(low<high){
    const mid=Math.floor((low+high)/2);
    if(Number(primaryPoints[mid].ts)<timestamp) low=mid+1; else high=mid;
  }
  const after=primaryPoints[low];
  const before=primaryPoints[Math.max(0,low-1)];
  return Math.abs(Number(after.ts)-timestamp)<Math.abs(Number(before.ts)-timestamp)
    ?Number(after.ts)
    :Number(before.ts);
}

function pointInTimeBucket(points,timestamp,resolutionMs){
  if(!points?.length||!Number.isFinite(Number(timestamp))) return null;
  const interval=Math.max(1000,Number(resolutionMs)||5*60*1000);
  const bucketStart=Math.floor(Number(timestamp)/interval)*interval;
  const bucketEnd=bucketStart+interval;
  let low=0,high=points.length;
  while(low<high){
    const mid=Math.floor((low+high)/2);
    if(Number(points[mid].ts)<bucketStart) low=mid+1; else high=mid;
  }
  const point=points[low];
  return point&&Number(point.ts)<bucketEnd?point:null;
}

function formatTooltipTime(timestamp,rangeHours=24){
  const options=rangeHours<=24
    ?{hour:"2-digit",minute:"2-digit",second:"2-digit"}
    :{weekday:"short",day:"2-digit",month:"2-digit",hour:"2-digit",minute:"2-digit"};
  return new Date(timestamp).toLocaleString(activeLocale(),options);
}

function formatAxisTime(timestamp,rangeHours=24){
  const date=new Date(timestamp);
  const locale=activeLocale();
  if(rangeHours<=24){
    return date.toLocaleTimeString(locale,{hour:"2-digit",minute:"2-digit"});
  }
  if(rangeHours<=168){
    return date.toLocaleDateString(locale,{weekday:"short",day:"2-digit",month:"2-digit"});
  }
  return date.toLocaleDateString(locale,{day:"2-digit",month:"2-digit",year:"numeric"});
}

function bindButtons(){
  document.querySelectorAll("[data-history-range]").forEach(btn=>btn.addEventListener("click",()=>{
    const hours=Number(btn.dataset.historyRange);
    updateRangeButtons(hours);
    storeRange(hours);
    render(hours);
  }));
  const refresh=document.getElementById("history-refresh");
  refresh?.addEventListener("click",async()=>{
    refresh.disabled=true;
    refresh.setAttribute("aria-busy","true");
    try{
      await render(currentRangeHours);
    }finally{
      refresh.disabled=false;
      refresh.removeAttribute("aria-busy");
    }
  });
}

function updateRangeButtons(hours){
  document.querySelectorAll("[data-history-range]").forEach(btn=>{
    btn.classList.toggle("active",Number(btn.dataset.historyRange)===hours);
  });
}

function restoreRange(){
  try{
    const stored=JSON.parse(localStorage.getItem(RANGE_STORAGE_KEY)||"null");
    const hours=Number(stored?.hours);
    if(ALLOWED_RANGES.includes(hours)&&Number(stored?.expiresAt)>Date.now()) return hours;
    localStorage.removeItem(RANGE_STORAGE_KEY);
  }catch(_error){
    // Storage can be unavailable in restrictive browser/privacy modes.
  }
  return 24;
}

function storeRange(hours){
  if(!ALLOWED_RANGES.includes(hours)) return;
  try{
    localStorage.setItem(RANGE_STORAGE_KEY,JSON.stringify({
      hours,
      expiresAt:Date.now()+RANGE_STORAGE_TTL_MS
    }));
  }catch(_error){
    // The chart remains functional even when browser storage is unavailable.
  }
}

function getVehicleId(){
  return window.MOTHistorySource?.getVehicleId?.()||
    window.MOT_CONFIG?.mqtt?.vehicleId||
    window.MOT_CONFIG?.vehicleId||
    window.MOT?.vehicleId||
    window.CONFIG?.vehicleId||
    window.CONFIG?.mqtt?.vehicle||
    "pioneer";
}

function formatResolution(seconds){
  return seconds<3600?`${Math.round(seconds/60)} min`:`${Math.round(seconds/3600)} h`;
}

function activeLocale(){
  return window.MOT_I18N?.locale||window.MOT_CONFIG?.dashboard?.locale||"de-CH";
}

window.MOTHistoryChart={init,render,closeInactiveGaps,binaryStepPath,historyDisplayPower,formatSignedPower};
})();
