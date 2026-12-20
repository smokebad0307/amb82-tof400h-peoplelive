#pragma once
const char page[] = R"PEOPLE(<!doctype html>
<html lang="zh-Hant"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>PeopleLive · AMB82 MINI</title>
<style>
*{box-sizing:border-box}body{background:#0b1116;color:#ecf3f6;font:16px/1.5 system-ui,sans-serif;margin:0}
main{max-width:1140px;padding:20px;margin:auto}header,section{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap}
header{margin-bottom:20px}b{font-size:23px}em{font-style:normal;color:#94f6bc}small{color:#aabbc4;font-size:14px}
button,label{cursor:pointer;border:1px solid #4d626f;padding:9px 16px;border-radius:8px;color:white;background:#182732;font-size:15px}
canvas{display:block;width:100%;background:#131e25;border-radius:12px}canvas:fullscreen{object-fit:contain}
section{padding:14px 0;border-bottom:1px solid #344652}#info{color:#a2f5c2}#list{display:flex;gap:16px;flex-wrap:wrap;margin:18px 0}
#list span{border-left:3px solid #79ceff;padding:3px 12px}#msg{color:#ffc678}summary{cursor:pointer}input{max-width:145px}
</style>
<main><header><b><em>⌖</em> PeopleLive　<small>AMB82 MINI</small></b>
<button id="optical">顯示校正影像</button><button id="full">全螢幕</button></header>
<canvas width="1280" height="720"></canvas>
<section><strong id="info">正在連接鏡頭…</strong><small id="stats"></small><small id="perf"></small></section>
<div id="list"></div><p id="msg"></p>
<details open><summary>六點校正與距離設定</summary>
<p>校正時固定鏡頭並保持水平，從鏡頭正下方用捲尺沿地面量距。每排標出左、中、右三點。請一人站直，雙腳中點對準標記，畫面中只留一人。</p>
<section>
<span>鏡頭離地 mm <input type="number" id="height" value="1000" min="1"></span>
<span>近排 cm <input type="number" id="near" value="270" min="1"></span>
<span>遠排 cm <input type="number" id="far" value="330" min="1"></span>
<span>左右各 cm <input type="number" id="side" value="40" min="1"></span>
</section>
<p id="guide" role="status">確認場地尺寸後按開始。每個站位自動收集 7 幀。</p>
<button id="begin">開始校正</button> <button id="take" disabled>擷取此站位</button>
<button id="cancel" disabled>取消</button> <button id="save" disabled>下載 lens.json</button>
<p>中央人物採用 ToF 讀值。已內建魚眼校正。固定時請填入實際俯角，移動時取消勾選「固定鏡頭」，並讓中央人物完整入鏡。</p>
<p>已完成六點校正時可載入 lens.json，用腳點和鏡頭高度估算前向距離。鏡頭須保持左右水平，所有人站在同一平面。</p>
<input type="file" accept=".json" id="lens">
<label>固定鏡頭 <input type="checkbox" id="fixed"></label> <span>俯角 ° <input type="number" id="pitch" value="0" min="-45" max="45" step="0.5"></span> <button id="spec">規格估距（未校正）</button><button id="restoreOpt">光學校正估距</button><button id="reset">使用身高比例</button><p id="mode">身高比例模式</p>
</details></main>
<script>
const $=id=>document.getElementById(id),canvas=document.querySelector('canvas'),ctx=canvas.getContext('2d');
let lens=null,frames=0,start=performance.now(),fps=0;
let calibration=null,useLens=true;

const K=[[678.6769891577442, 0.0, 632.7649201667696], [0.0, 678.44884567601, 358.7127027788711], [0.0, 0.0, 1.0]],D=[-0.0686046377676537, 0.1334416754625109, -0.26025665195751685, 0.14010692432817862], F=550, CX=639.5,CY=359.5;
let optical=false, opticalLens=true;
const source=document.createElement('canvas');source.width=1280;source.height=720;
const sc=source.getContext('2d',{willReadFrequently:true});
const map=new Int32Array(1280*720);map.fill(-1);
function distort(x,y){const r=Math.hypot(x,y),t=Math.atan(r),q=t*t;const a=r? t*(1+q*(D[0]+q*(D[1]+q*(D[2]+q*D[3]))))/r:1;return [K[0][0]*x*a+K[0][2],K[1][1]*y*a+K[1][2]]}
for(let y=0;y<720;y++)for(let x=0;x<1280;x++){const [u,v]=distort((x-CX)/F,(y-CY)/F);const a=Math.round(u),b=Math.round(v);if(a>=0&&a<1280&&b>=0&&b<720)map[y*1280+x]=b*1280+a;}
const corrected=ctx.createImageData(1280,720),dest=new Uint32Array(corrected.data.buffer);
function drawOptical(image){if(!optical){ctx.drawImage(image,0,0,1280,720);return}sc.drawImage(image,0,0,1280,720);const src=new Uint32Array(sc.getImageData(0,0,1280,720).data.buffer);for(let i=0;i<map.length;i++)dest[i]=map[i]<0?0xff000000:src[map[i]];ctx.putImageData(corrected,0,0)}
function ray(u,v){const x=(u*1280-K[0][2])/K[0][0],y=(v*720-K[1][2])/K[1][1],r=Math.hypot(x,y);let t=r;for(let i=0;i<12;i++){const q=t*t;t-=(t*(1+q*(D[0]+q*(D[1]+q*(D[2]+q*D[3]))))-r)/(1+q*(3*D[0]+q*(5*D[1]+q*(7*D[2]+q*9*D[3]))));}const a=r?Math.tan(t)/r:1;return [x*a,y*a]}
function displayPoint(u,v){if(!optical)return [u*1280,v*720];const [x,y]=ray(u,v);return [CX+F*x,CY+F*y]}
$('optical').onclick=()=>{optical=!optical;$('optical').textContent=optical?'顯示原始影像':'顯示校正影像'};
function outline(box){const [l,t,r,b]=box;const points=[];for(let i=0;i<=12;i++){const a=i/12;points.push([l+(r-l)*a,t],[r,t+(b-t)*a],[r-(r-l)*a,b],[l,b-(b-t)*a]);}const ordered=[];for(let k=0;k<4;k++)for(let i=0;i<=12;i++)ordered.push(displayPoint(...points[i*4+k].map(v=>v/1000)));ctx.beginPath();ordered.forEach(([x,y],i)=>i?ctx.lineTo(x,y):ctx.moveTo(x,y));ctx.closePath();ctx.stroke();}

lens={fx:K[0][0]/1280,fy:K[1][1]/720};$('mode').textContent='光學校正估距';
const median=values=>{
 const a=[...values].sort((a,b)=>a-b),i=Math.floor(a.length/2);
 return a.length%2?a[i]:(a[i-1]+a[i])/2;
};
function setActive(active){
 for(const id of ['height','near','far','side','begin','lens','reset','spec','fixed','pitch','restoreOpt'])$(id).disabled=active;
 $('cancel').disabled=$('take').disabled=!active;
 if(!active)calibration=null;
}
function promptPoint(message=''){
 const i=calibration.uv.length,[x,z]=calibration.ground[i];
 const where=x===0?'中央':(x<0?'畫面左':'畫面右')+Math.abs(x)/10+' cm';
 $('guide').textContent=(i+1)+'/6　前方 '+z/10+' cm，'+where+'　'+message;
}
$('begin').onclick=()=>{
 const [h,n,f,w]=['height','near','far','side'].map(id=>Number($(id).value));
 if(!(h>0&&n>0&&f>n&&w>0)){
  $('guide').textContent='尺寸須大於零，遠排須比近排遠。';return;
 }
 const ground=[n,f].flatMap(z=>[-w,0,w].map(x=>[10*x,10*z]));
 calibration={h,ground,uv:[],batch:null};
 setActive(true);promptPoint('站穩後按擷取，或直接按空白鍵。');
};
$('take').onclick=()=>{
 calibration.batch=[];$('take').disabled=true;promptPoint('等待清晰畫面…');
};
window.addEventListener('keydown',e=>{
 if(calibration&&e.code==='Space'){
  e.preventDefault();if(!e.repeat&&!$('take').disabled)$('take').click();
 }
});
$('cancel').onclick=()=>{setActive(false);$('guide').textContent='已取消校正。'};
function collect(boxes){
 if(!calibration?.batch)return;
 const {h,ground,uv,batch}=calibration;
 const [l,t,r,b]=boxes[0]||[];
 const u=(l+r)/2000,v=b/1000,x=ground[uv.length][0];
 let issue='';
 if(boxes.length!==1)issue='請讓畫面只出現一個人';
 else if(b>=970)issue='腳點太靠下，請後退並重新量測站位距離';
 else if(l<=5||r>=995||t<=5||b<=500||r<=l)issue='請保持水平，讓全身入鏡';
 else if(x===0?Math.abs(u-.5)>.055:(u-.5)*Math.sign(x)<.025)issue='請核對左、中、右站位';
 if(issue){batch.length=0;promptPoint(issue);return}
 batch.push([u,v]);promptPoint('保持不動 '+batch.length+'/7');
 if(batch.length<7)return;
 calibration.batch=null;$('take').disabled=false;
 const point=[0,1].map(i=>median(batch.map(p=>p[i])));
 if(batch.some(p=>Math.hypot(p[0]-point[0],p[1]-point[1])>.045)){
  promptPoint('人物框晃動過大，請重拍此點。');return
 }
 uv.push(point);
 if(uv.length<6){promptPoint('移動到下一點，站穩後按擷取。');return}
 const fx=median(ground.flatMap(([x,z],i)=>x?[(uv[i][0]-.5)*z/x]:[]));
 const fy=median(ground.map(([,z],i)=>(uv[i][1]-.5)*z/h));
 const error=Math.max(...ground.map(([x,z],i)=>{
  const depth=fy*h/(uv[i][1]-.5);
  return Math.hypot((uv[i][0]-.5)*depth/fx-x,depth-z);
 }));
 setActive(false);
 if(!Number.isFinite(error)||error>250||fx<=0||fy<=0){
  $('guide').textContent='校正未通過，請確認相機水平、站位距離與腳點後重做。';return
 }
 opticalLens=false;lens={fx,fy,calibration_height:h,ground,uv};$('pitch').value=0;
 $('guide').textContent='六點已完成，最大校正殘差 '+Math.round(error)+' mm。請下載保存並換位置驗證。';
 useLens=true;$('mode').textContent='腳點校正模式';$('save').disabled=false;
}
$('save').onclick=()=>{
 const link=document.createElement('a');
 link.href=URL.createObjectURL(new Blob([JSON.stringify(lens,null,2)],{type:'application/json'}));
 link.download='lens.json';link.click();setTimeout(()=>URL.revokeObjectURL(link.href),1500);
};
$('restoreOpt').onclick=()=>{opticalLens=true;useLens=true;lens={fx:K[0][0]/1280,fy:K[1][1]/720};$('save').disabled=true;$('mode').textContent='光學校正估距'};
$('full').onclick=()=>canvas.requestFullscreen?.();
$('reset').onclick=()=>{opticalLens=false;useLens=false;$('mode').textContent='身高比例模式'};
$('lens').onchange=async e=>{
 try{
  const obj=JSON.parse(await e.target.files[0].text());
  if(![obj.fx,obj.fy,obj.calibration_height].every(n=>Number.isFinite(n)&&n>0))throw Error();
  lens=obj;opticalLens=false;useLens=true;$('height').value=obj.calibration_height;$('mode').textContent='腳點校正模式';$('save').disabled=false;
 }catch{$('guide').textContent='檔案無效，請重新選擇。'}
 $('lens').value='';
};
$('spec').onclick=()=>{opticalLens=false;lens={fx:1/(2*Math.tan(55*Math.PI/180)),fy:1/(2*Math.tan(30*Math.PI/180)),calibration_height:Number($('height').value),estimated:true};useLens=true;$('mode').textContent='規格估距（未校正）';$('save').disabled=true};
function footY([l,t,r,b]){
 return opticalLens?ray((l+r)/2000,b/1000)[1]:(b/1000-.5)/lens.fy;
}
function fixedDepth(box){
 const [l,t,r,b]=box,h=Number($('height').value),p=Number($('pitch').value)*Math.PI/180;
 if(!lens||h<=0||!Number.isFinite(p)||Math.abs(p)>Math.PI/4||b>=970||l<=5||r>=995)return null;
 const y=footY(box),down=Math.sin(p)+y*Math.cos(p),forward=Math.cos(p)-y*Math.sin(p);
 return down>.05&&forward>0?h*forward/down:null;
}
function depth(ref,box,d){
 const [l,t,r,b]=box;
 if(b>=970||ref[3]>=970||ref[0]<=5||ref[2]>=995||l<=5||r>=995)return null;
 if(!useLens){
  if(t<=15||ref[1]<=15||b-t<65||ref[3]-ref[1]<65)return null;
  return d*(ref[3]-ref[1])/(b-t)
 }
 const h=Number($('height').value),angle=Math.atan(footY(ref));
 const residual=p=>d*Math.cos(p)*Math.tan(p+angle)-h;
 let low=-Math.PI/15,high=-low;
 if(h<=0||angle<=0||angle+high>=1.55||residual(low)>0||residual(high)<0)return null;
 for(let i=0;i<20;i++){
  const mid=(low+high)/2;
  if(residual(mid)<0)low=mid;else high=mid
 }
 const p=(low+high)/2,y=footY(box);
 const down=Math.sin(p)+y*Math.cos(p);
 return down>.05?h*(Math.cos(p)-y*Math.sin(p))/down:null
}
let lastSample=null;
function render(image,meta,sample){
 const [state,mm,nn,...coords]=meta.split(','),boxes=[],d=Number(mm);
 if(coords.length%5||coords.length>70||coords.some(v=>!Number.isFinite(Number(v))))throw Error();
 for(let i=0;i<coords.length;i+=5)boxes.push(coords.slice(i,i+5).map(Number));
 if(nn!=='OK'||sample==null||lastSample!==sample)collect(nn==='OK'?boxes:[]);
 lastSample=sample;
 const valid=state==='OK'&&d>0&&d<=4000;
 const fx=lens?.fx||1/(2*Math.tan(55*Math.PI/180));
 const axis=500; // Co-located camera and ToF assumption
 // Nominal 27-degree cone: approximate horizontal footprint, not a measured ROI.
 const half=1000*fx*Math.tan(13.5*Math.PI/180);
 const hits=boxes.filter(([l,t,r,b])=>l<axis&&r>axis&&t<500&&b>500);
 const ref=hits.length===1&&valid?hits[0]:null;
 drawOptical(image);
 const [ax,ay]=displayPoint(axis/1000,.5);ctx.fillStyle='white';ctx.fillRect(ax-11,ay-1,22,2);ctx.fillRect(ax-1,ay-11,2,22);ctx.strokeStyle='#ffffff88';outline([axis-half,430,axis+half,570]);
 $('list').replaceChildren();
 const labels=[];
 boxes.forEach((box,i)=>{
  const [l,t,r,b,s]=box,[x,y]=displayPoint(l/1000,t/1000);
  const distance=ref===box?d:useLens&&$('fixed').checked?fixedDepth(box):ref?depth(ref,box,d):null;
  const text='P'+(i+1)+'  '+(distance>0&&Number.isFinite(distance)?(ref===box?'ToF ':'約 ')+(distance/1000).toFixed(2)+' m':'待測');
  const color=ref===box?'#8dffb4':'#78d5ff';
  ctx.strokeStyle=color;ctx.lineWidth=4;outline(box);
  ctx.font='bold 25px system-ui';const w=Math.ceil(ctx.measureText(text).width)+24;
  const left=Math.min(1280-w,Math.max(0,x));let top=Math.max(0,y-40);
  while(labels.some(a=>left<a.x+a.w&&left+w>a.x&&Math.abs(top-a.y)<40)&&top<635)top+=41;
  labels.push({x:left,y:top,w,text,color});
  const row=document.createElement('span');row.style.borderColor=color;row.textContent=text+'　'+s+'%';$('list').append(row)
 });
 for(const a of labels){
  ctx.fillStyle=a.color;ctx.fillRect(a.x,a.y,a.w,40);ctx.fillStyle='#071719';ctx.fillText(a.text,a.x+12,a.y+29)
 }
 // Always show the live ToF reading next to the central cross, even without a person.
 const tofLabel='ToF '+(valid?(d/1000).toFixed(2)+' m':'--');
 ctx.save();ctx.font='bold 28px system-ui';ctx.textAlign='left';ctx.textBaseline='middle';
 const tw=Math.ceil(ctx.measureText(tofLabel).width)+24;
 const tx=Math.max(0,Math.min(1280-tw,ax+18)),ty=Math.max(0,Math.min(720-40,ay+16));
 ctx.fillStyle='#071719dd';ctx.fillRect(tx,ty,tw,40);
 ctx.fillStyle=valid?'#8dffb4':'#ffffff';ctx.fillText(tofLabel,tx+12,ty+20);ctx.restore();
 $('info').textContent=(nn==='OK'?boxes.length+' 人':'等待推論')+'　中央 ToF '+(valid?(d/1000).toFixed(2)+' m':state);
 $('msg').textContent=nn!=='OK'?'等待相機推論結果':!valid?'ToF 無有效讀值，請確認接線和量程。':!ref?'ToF 目標不確定；固定鏡頭模式仍可獨立估距。':labels.some(a=>a.text.includes('待測'))?'請讓人物完整入鏡，並確認校正設定。':'';
 frames++;const now=performance.now();
 if(now-start>=1000){fps=frames*1000/(now-start);frames=0;start=now}
 $('stats').textContent=fps.toFixed(1)+' FPS　'+$('mode').textContent+(useLens?($('fixed').checked?' · 固定':' · 移動'):'');
 if(boxes.some(box=>box[3]>=970))$('msg').textContent+=' 人物框太靠近底邊，請留出鞋底下方空間。';
}
async function refresh(){
 let wait=0;
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),3500);
 try{
  const started=performance.now();
  const response=await fetch('/frame',{cache:'no-store',signal:controller.signal});
  if(!response.ok)throw Error();
  const blob=await response.blob(), received=performance.now();
  const image=await createImageBitmap(blob), decoded=performance.now();
  const perf=response.headers.get('X-Perf');
  try{render(image,response.headers.get('X-People'),perf?.split(',')[8])}finally{image.close()}
  const [interval,age,raw,persons,score,bytes,send,tof]= (perf||'').split(',').map(Number);
  $('perf').textContent=!perf?'':`NN ${interval>0?(1000/interval).toFixed(1):'--'} FPS | age ${age} ms | raw ${raw} / person ${persons} | max score ${score} | JPEG ${Math.round(bytes/1024)} KB | send(prev) ${send} ms | HTTP ${(received-started).toFixed(0)} ms | decode ${(decoded-received).toFixed(0)} ms | render ${(performance.now()-decoded).toFixed(0)} ms | ToF ${tof} ms`;
 }catch{
  $('perf').textContent='';collect([]);
  ctx.clearRect(0,0,1280,720);$('list').replaceChildren();$('stats').textContent='';
  $('info').textContent='影像中斷，正在重連…';$('msg').textContent='請確認電腦和開發板連上相同 Wi-Fi。';wait=900
 }finally{clearTimeout(timer);setTimeout(refresh,wait)}
}
refresh();
</script></html>)PEOPLE";
