import { attachWheels } from './wheels.js'
import { mountGuide } from './guide.js'

import discordSymbol from './discord-symbol.svg?inline'
import vstLogo from '../../docs/vst-compatible.png?inline'
import licenceText from '../../LICENSE?raw'
const colors = ['#ffc676', '#ee9676', '#b5cdae', '#e9bc83'];
const names = ['MIX', 'L1', 'L2', 'L3'];
const bins = 112;
const axis = [60, 125, 250, 500, 1000, 2000, 4000, 8000, 12000];
const freq = (hz) => Math.log(hz / 38) / Math.log(16000 / 38);
const magnitude = Float32Array.from({ length: 256 }, (_, i) => Math.min(1, (i / 195) ** 1.25));
const transparent = (hex, a) => hex + Math.round(255 * a).toString(16).padStart(2, '0');
// Draw only on a native frame, resize or user action. All histories are bounded.
// No React state changes per audio frame and no extra animation timer.
// Render a 112-bin spectrum once. The path follows its packet through the depth history.
const paths=new WeakMap()
let depthGrid
function geometry(packet) {
 let item=paths.get(packet)
 if(item)return item
 let y=-magnitude[packet[11]]
 const trace=new Path2D()
 trace.moveTo(0,y)
 for(let i=1;i<112;++i){
  const next=-magnitude[packet[11+i]]
  // Adjacent equal spectrum bins form a straight line. Keep its two ends.
  if(next!==y||i<2||packet[9+i]!==packet[10+i]||i===111||packet[12+i]!==packet[11+i])
   trace.quadraticCurveTo(i-1,y,i-.5,(y+next)*.5)
  y=next
 }
 trace.lineTo(111,y)
 item={trace}
 paths.set(packet,item)
 return item
}
function depth(canvas,ctx,w,h,dpi,focus,frames,silent){
 const color=colors[focus],base=h-16
 let layout=depthGrid
 if(!layout||layout.w!==w||layout.h!==h||layout.dpi!==dpi||layout.focus!==focus){
  const grid=document.createElement('canvas')
  grid.width=canvas.width;grid.height=canvas.height
  const g=grid.getContext('2d')
  g.scale(dpi,dpi)
  const offset=d=>w*(.025+.30*d),span=d=>w*(.95-.38*d)
  const row=d=>base-h*.4*d
  function line(x,y,a,b,alpha){g.strokeStyle=transparent(color,alpha);g.beginPath();g.moveTo(x,y);g.lineTo(a,b);g.stroke()}
  for(let i=0;i<=28;i++)line(offset(0)+span(0)*i/28,base,offset(1)+span(1)*i/28,row(1),i%4?.05:.16)
  for(let j=0;j<=10;j++){let d=j/10;line(offset(d),row(d),offset(d)+span(d),row(d),.09)}
  g.font='10px Consolas, monospace';g.textAlign='center';g.fillStyle='#c3ae91'
  for(let f of axis)g.fillText(f>=1000?f/1000+'k':String(f),w*(.025+.95*freq(f)),h-3)
  const levels=Array.from({length:18},(_,index)=>{
    const d=index/17,x=offset(d),width=span(d),y=row(d),height=h*(.665-.27*d),alpha=1-.81*d
    const col=d>.68?'#e8a765':color,fill=ctx.createLinearGradient(0,y-height,0,y+.5)
    fill.addColorStop(0,transparent(col,.64*alpha))
    fill.addColorStop(.78,transparent(col,.13*alpha))
    fill.addColorStop(1,'#20150db8')
    return {matrix:{a:width/111,d:height,e:x,f:y},line:transparent(col,alpha),fill,x,y,width}
  })
  layout=depthGrid={grid,levels,w,h,dpi,focus}
 }
 ctx.setTransform(1,0,0,1,0,0)
 ctx.drawImage(layout.grid,0,0)
 ctx.setTransform(dpi,0,0,dpi,0,0)
 if(silent||!frames.length){
  ctx.fillStyle='#9cc6bc';ctx.textAlign='center';ctx.font='10px Consolas, monospace'
  ctx.fillText('·   PLAY A NOTE   ·',w/2,base*.35);return
 }
 ctx.lineWidth=1
 for(let i=Math.min(frames.length,18)-1;i>=0;i--){
  const l=layout.levels[i],p=new Path2D()
  p.addPath(geometry(frames[i].packet).trace,l.matrix)
  if(i===0){
    ctx.lineWidth=6;ctx.strokeStyle=transparent(color,.12);ctx.stroke(p)
    ctx.lineWidth=3;ctx.strokeStyle=transparent(color,.31);ctx.stroke(p)
    ctx.lineWidth=1.55
  }
  ctx.strokeStyle=i===0?'#fff2ce':l.line;ctx.stroke(p)
  // The wide landscape keeps every spectrum, but only shades the foreground.
  // Avoid repainting twelve overlapping, nearly transparent gradient layers.
  if(skin===1&&i>=6)continue
  p.lineTo(l.x+l.width,l.y+.5);p.lineTo(l.x,l.y+.5);p.closePath()
  ctx.fillStyle=l.fill;ctx.fill(p)
 }
}

class Plot {
    frames = [];
    serial = 0;
    flat = 0;
    push(packet) {
        this.flat = packet[3] || packet[4] || packet[5] || packet[6] ? 0 : this.flat + 1;
        const at = performance.now();
        if (this.frames.length && at - this.frames[0].at > 280)
            this.frames.length = 0;
        this.frames.unshift({ packet, at });
        if (this.frames.length > 64)
            this.frames.pop();
        this.serial++;
    }
    paint(canvas, mode, focus, scale) {
        const w = viewW, h = viewH;
        const c = canvas.getContext('2d');
        if (!c || !w || !h)
            return;
        const dpi = Math.max(.65, Math.min(2, scale * window.devicePixelRatio));
        if (canvas.width !== Math.round(w * dpi) || canvas.height !== Math.round(h * dpi)) {
            canvas.width = Math.round(w * dpi);
            canvas.height = Math.round(h * dpi);
        }
        canvas.dataset.frames = String(this.serial);
        c.setTransform(dpi, 0, 0, dpi, 0, 0);
        c.clearRect(0, 0, w, h);
        c.lineJoin = 'round';
        c.lineCap = 'round';
        const color = colors[focus], base = h - 16;
        const line = (x, y, u, v, col) => {
            c.strokeStyle = col;
            c.lineWidth = 1;
            c.beginPath();
            c.moveTo(x, y);
            c.lineTo(u, v);
            c.stroke();
        };
        const label = (txt, x, y, col = '#c3ae91', align = 'center') => {
            c.font = '10px Consolas, monospace';
            c.textAlign = align;
            c.fillStyle = col;
            c.fillText(txt, x, y);
        };
        const ridge = (data, start, x, width, y, height, col, alpha, glow, fill = true) => {
            let px = x, py = y - height * magnitude[data[start]];
            c.beginPath();
            c.moveTo(x, py);
            for (let i = 1; i < bins; i++) {
                const nx = x + width * i / (bins - 1), ny = y - height * magnitude[data[start + i]];
                c.quadraticCurveTo(px, py, (nx + px) * .5, (ny + py) * .5);
                px = nx;
                py = ny;
            }
            c.lineTo(px, py);
            if (glow) {
                c.lineWidth = 6;
                c.strokeStyle = transparent(col, .12);
                c.stroke();
                c.lineWidth = 3;
                c.strokeStyle = transparent(col, .31);
                c.stroke();
            }
            c.lineWidth = glow ? 1.55 : 1;
            c.strokeStyle = glow ? '#fff2ce' : transparent(col, alpha);
            c.stroke();
            if (!fill)
                return;
            c.lineTo(x + width, y + .5);
            c.lineTo(x, y + .5);
            c.closePath();
            const g = c.createLinearGradient(0, y - height, 0, y + .5);
            g.addColorStop(0, transparent(col, .64 * alpha));
            g.addColorStop(.78, transparent(col, .13 * alpha));
            g.addColorStop(1, '#20150db8');
            c.fillStyle = g;
            c.fill();
        };
        const current = this.frames[0];
        const silent = this.flat > 1;
        if (mode === 0) { depth(canvas,c,w,h,dpi,focus,this.frames,silent);return }
        else if (mode === 1) {
            const row = (base - 2) / 4;
            for (const f of axis) {
                const x = 32 + freq(f) * (w - 42);
                line(x, 3, x, base, '#ffffff14');
            }
            for (let a = 0; a < 4; a++) {
                const j = (a + 1) % 4, y = (a + 1) * row + 1;
                label(names[j], 6, y - row * .32, colors[j], 'left');
                line(32, y, w - 10, y, transparent(colors[j], .24));
                for (let k = Math.min(2, this.frames.length - 1); k >= 0 && !silent; k--)
                    ridge(this.frames[k].packet, 11 + j * bins, 32, w - 42, y, row * .97, colors[j], k ? .17 : .93, !k && j === focus, !k);
            }
        }
        else {
            const now = current?.at ?? 0;
            const x = (ms) => w - 12 + (w - 27) * (ms - now) / 3000;
            for (let i = 0; i <= 3; i++) {
                const pos = x(now - i * 1000);
                line(pos, 8, pos, base, '#ffffff1d');
                label(i ? '-' + i + 's' : 'NOW', pos, h - 3);
            }
            line(15, base, w - 12, base, '#ffffff30');
            for (const frame of this.frames) {
                const px = x(frame.at);
                if (px < 12)
                    break;
                if (frame.packet[2]) {
                    line(px, 14, px, base, '#bddeec44');
                    label(frame.packet[2] === 3 ? '↕' : frame.packet[2] === 1 ? '↑' : '↓', px, 11, '#c8dbda');
                }
            }
            for (const j of [1, 2, 3, 0].filter(k => k !== focus).concat(focus)) {
                c.beginPath();
                let left = w - 12, first = true;
                for (const frame of this.frames) {
                    const px = x(frame.at);
                    if (px < 12)
                        break;
                    const py = base - (base - 16) * Math.min(1, frame.packet[7 + j] / 225);
                    if (first) {
                        c.moveTo(px, py);
                        first = false;
                    }
                    else
                        c.lineTo(px, py);
                    left = px;
                }
                c.strokeStyle = transparent(colors[j], j === focus ? 1 : .72);
                c.lineWidth = j === focus ? 1.9 : 1;
                c.stroke();
                if (j === focus && !first) {
                    c.lineTo(left, base);
                    c.lineTo(w - 12, base);
                    c.closePath();
                    const g = c.createLinearGradient(0, 12, 0, base);
                    g.addColorStop(0, transparent(color, .35));
                    g.addColorStop(1, transparent(color, .03));
                    c.fillStyle = g;
                    c.fill();
                }
            }
        }
        if (mode !== 2)
            for (const f of axis) {
                const x = mode === 0 ? w * (.025 + .95 * freq(f)) : 32 + freq(f) * (w - 42);
                label(f >= 1000 ? f / 1000 + 'k' : String(f), x, h - 3);
            }
        if (!current || (this.flat > 1 && mode !== 2)) {
            label('·   PLAY A NOTE   ·', w / 2, mode === 1 ? base / 2 - 3 : base * .35, '#9cc6bc');
        }
    }
}

const $=s=>document.querySelector(s),all=s=>[...document.querySelectorAll(s)],deck=$('#deck'),el=(parent,cls,html='',type='div')=>{
 const d=document.createElement(type);d.className=cls;d.innerHTML=html;parent.append(d);return d
},btn=(p,c,t,fn,hint='')=>{let b=el(p,c,t,'button');b.onclick=fn;b.title=hint;return b}
const set=(b,active)=>{const v=String(!!active);if(b.getAttribute('aria-pressed')!==v)b.setAttribute('aria-pressed',v)},clone=structuredClone
const icon=d=>'<svg width="19" height="19" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-linecap="round" stroke-linejoin="round" stroke-width="1.85"><path d="'+d+'"/></svg>'
const icons={shuffle:'M3 5h3c5 0 7 14 12 14h3m-3-3 3 3-3 3M3 19h3q2 0 4-4m4-6q2-4 4-4h3m-3-3 3 3-3 3',write:'M4 3h12l5 5v13H3V3h1m3 0v7h9V3m-4 10v6m-3-3h6',overwrite:'M4 8a9 9 0 1 1-1 7M4 2v6h6M9 13l2 2 5-6',undo:'M9 5l-6 6 6 6M3 11h11a6 6 0 0 1 6 6v2',copy:'M8 8h13v13H8zM4 16H3V3h13v1',paste:'M8 5H4v16h16V5h-4M9 3h6v4H9zM8 12h8m-8 4h6'}
icons.redo=icons.undo
for(const [id,d] of Object.entries(icons))$('#'+id).innerHTML=icon(d)
const reroll=icon('M4 8a9 9 0 1 1-1 7M4 2v6h6'),link=icon('M10 13a5 5 0 0 0 7 0l3-3a5 5 0 1 0-7-7l-2 2M14 11a5 5 0 0 0-7 0l-3 3a5 5 0 0 0 7 7l2-2')
const families=['Bass','Lead Classic','Lead FM','Lead Wave','Stab','Pluck','Pad','Keys','Strings','Texture','Wild']
const fullNames={SUB:'Subtractive',WT:'Wavetable',FM:'Frequency modulation',PM:'Phase modulation',AIR:'Texture · Air',BOW:'Texture · Bow',GLS:'Texture · Glass',PLS:'Texture · Pulse',REED:'Texture · Reed'}
const engines=Object.keys(fullNames)
const layerName=(t,j)=>t.eng[j]
const labels='GAIN BRIGHT TEXTURE WOBBLE UNISON CHAOS WIDTH DRIVE ROOM DAMP REVERB TIME FEEDBACK DELAY RATE DEPTH CHORUS PHASER'.split(' ').concat(...Array(3).fill(['VOL','PAN','ATK','REL','LP','HP']))
const divisions='1/1 1/2d 1/2 1/2t 1/4d 1/4 1/4t 1/8d 1/8 1/8t 1/16d 1/16 1/16t 1/32'.split(' ')
// The original four locks retain their existing preset fields.
const extraDials=[1,2,4,8,9,10,11,12,13,14,15,16,17]
function dialLocks(opts={},drive=false){
 const extra=extraDials.map(i=>[i,!!(opts.dialLocks&(1<<i))])
 return {...Object.fromEntries(extra),3:opts.wobbleLock===false,5:opts.chaosLock===false,6:opts.widthLock===false,7:drive}
}
const initial={seed:'',family:'',eng:['','',''],on:[true,true,false],next:[true,true,false],held:[false,false,false],links:[true,true],locks:dialLocks(),sync:false,filter:'All Types',id:null,dirty:false,v:Array(36).fill(0)}
const slots=[clone(initial),null],knobs=[],strips=[],groups=[],sources=[],forecast=[],canvas=$('.scope-canvas'),plot=new Plot()
const letters='ABCDEFGHIJKLMNOPQRSTUVWXYZ',letter=i=>letters[i]
let pin=0,compared=-1,takes=[{slot:0,name:'',seed:'1377',layers:['L1','L2','L3']}]
const quickPair=()=>[pin,compared<0?(pin===0?1:0):compared]
let hasOther=false,side=0,s=slots[0],source=0,mode=0,paused=false,skin=0,scale=1,tips=true,toastTimer,drawer=0
const getPref=(k,f)=>{try{return JSON.parse(localStorage.getItem('blanda11-'+k))??f}catch{return f}}
function store(k,v){try{localStorage.setItem('blanda11-'+k,JSON.stringify(v))}catch{}}
function message(t){clearTimeout(toastTimer);$('#msg').textContent=t;toastTimer=setTimeout(status,2800)}
function lockSummary(){
 const held=Object.keys(s.locks).filter(i=>s.locks[i])
 return held.length?'   /   '+(held.length===1?labels[held[0]]:held.length+' knobs')+' locked':''
}
function status(){$('#msg').textContent=s.family+'   /   '+s.on.filter(Boolean).length+(s.on.filter(Boolean).length===1?' layer':' layers')+lockSummary()}
function setValue(i,value){if(i===7&&s.v[7]>0)s.lastDrive=s.v[7];s.v[i]=Math.max(0,Math.min(1,value));send("set",i,s.v[i]);s.dirty=true;drawDial(i);presetLabel();if(i===7)driveStatus();if(!book.hidden)showLesson();message(labels[i]+'   '+fmt(i))}
function fmt(i,v=s.v[i]){
 if(i===7&&v>0&&v<.005)return '<1%'
 if(i===0)return v?(20*Math.log10(v*1.5)).toFixed(1)+' dB':'−∞ dB'
 if((i===11||i===14)&&s.sync)return divisions[Math.round(v*13)]
 if(labels[i]==='PAN')return Math.abs(v-.5)<.005?'C':(v<.5?'L ':'R ')+Math.round(Math.abs(v-.5)*200)
 return Math.round(v*(i===6?200:100))+'%'
}
function drawDial(i){
 const node=knobs[i],{d,ctrl,out,lock}=node,v=s.v[i];const key=v+' '+s.locks[i]+' '+((i===11||i===14)&&s.sync);if(node.cache===key)return;node.cache=key
 ctrl.style.setProperty('--turn',v*280+'deg');if(i>=18&&(i-18)%6===0)ctrl.style.setProperty('--value',v*100+'%')
 out.textContent=fmt(i);ctrl.setAttribute('aria-valuenow',(100*v).toFixed(2));ctrl.setAttribute('aria-valuetext',out.textContent)
 if(lock){let held=s.locks[i];lock.innerHTML=icon('M5 10h14v11H5z M8 10V7a4 4 0 0 1 8 0'+(held?'v3':'')+' M12 14v3');set(lock,held)
  lock.dataset.knob=i
  lock.setAttribute('aria-label','Lock '+labels[i])
  hint(lock,labels[i]+(held?' is locked for ∞ and group rolls. Click to unlock.':' can change on ∞ and group rolls. Click to lock its value.'))}
}
function dial(p,i){
 const d=el(p,'dial '+(i>=18?'mini '+labels[i].toLowerCase():''))
 const ctrl=el(d,'ctrl','<div class="rotor"><div class="cap"><i class="pointer"></i></div></div>')
 ctrl.tabIndex=0;ctrl.setAttribute('role','slider');ctrl.setAttribute('aria-label',(i>=18?'L'+(1+Math.floor((i-18)/6))+' ':'')+labels[i]);ctrl.title=labels[i]
 if(labels[i]==='VOL'){el(ctrl,'scale','<span>100</span><span>75</span><span>50</span><span>25</span><span>0</span>');el(ctrl,'meter')}
 el(d,'label',labels[i]);const out=el(d,'','','output')
 const lock=i in s.locks?btn(d,'lock','',()=>{if(i===7)return order(async()=>receive(await send('driveHold',!s.locks[7]),true));s.locks[i]=!s.locks[i];optionsChanged()}):null
 knobs[i]={d,ctrl,out,lock}
 ctrl.onpointerdown=e=>{
  if(e.button)return
  send('begin',i);let y=e.clientY,v=s.v[i];ctrl.setPointerCapture(e.pointerId);d.classList.add('drag');hideTip()
  ctrl.onpointermove=ev=>{let range=skin===0&&d.classList.contains('vol')?ctrl.clientHeight-26:i?150:200
    v=Math.min(1,Math.max(0,v+(y-ev.clientY)/(scale*(ev.shiftKey?1500:range))));y=ev.clientY;setValue(i,v)}
 }
 ctrl.onlostpointercapture=()=>{ctrl.onpointermove=null;d.classList.remove('drag');send('end');order(resyncControls)}
 ctrl.onwheel=e=>{e.preventDefault();setValue(i,s.v[i]-Math.sign(e.deltaY)*(i?.01:.02)*(e.shiftKey?.1:1))}
 ctrl.onkeydown=e=>{if(e.key.startsWith('Arrow')){e.preventDefault();setValue(i,s.v[i]+(['ArrowUp','ArrowRight'].includes(e.key)?1:-1)*(e.shiftKey?.001:.01))}}
 ctrl.ondblclick=()=>{if(i<=4||i===6||labels[i]==='PAN')setValue(i,i===0?.668/1.5:i<=4?0:.5)}
}
for(const f of ['All Types',...families])$('#family').add(new Option(f,f))
for(let j=0;j<3;j++){
 let p=el($('.voices'),'strip');p.style.setProperty('--ch',colors[j+1])
 let on=btn(p,'on','',()=>{if(s.on[j]&&s.on.filter(Boolean).length===1)return message('Keep at least one layer on');s.on[j]=!s.on[j];send("set",36+j,+s.on[j]);s.dirty=true;render()},'Toggle layer')
 let pair=el(p,'pair'),local=btn(pair,'local',reroll,()=>change('layer',j),'Roll this layer')
 const pin=btn(pair,'layerHold','',()=>{
  s.held[j]=!s.held[j];optionsChanged()
  message('L'+(j+1)+(s.held.every(Boolean)?' locked · Unlock a layer to roll':s.held[j]?' locked · ∞ rolls unlocked layers':s.held.some(Boolean)?' unlocked':' unlocked · Full roll restored'))
 })
 pin.setAttribute('aria-label','Lock layer '+(j+1))
 local.setAttribute('aria-label','Roll layer '+(j+1))
 let auto=btn(pair,'auto','',()=>{s.next[j]=!s.next[j];optionsChanged()},j?'Enable on the next roll':'L1 always starts on a roll')
 auto.disabled=!j;strips.push({p,on,local,auto,pin})
 for(let i=1;i<=6;i++)dial(p,18+6*j+i%6)
}
for(let j=0;j<2;j++){
 let p=$(j?'.fx':'.mac'),bar=el(p,'bar','<strong>'+(j?'Effects':'Macros')+'</strong>')
 let linked=btn(bar,'linked','',()=>{s.links[j]=!s.links[j];if(j){send('set',40,+s.links[j]);s.dirty=true;render()}else optionsChanged()},'Link to next roll')
 btn(bar,'local',reroll+' ROLL',()=>change(j?'fx':'macro'),'Roll only '+(j?'effects':'macros')+' even when unlinked')
 let bank=el(p,'bank');groups.push({p,linked})
 for(let i=j?5:0;i<(j?18:5);i++)dial(bank,i)
}
for(let j=0;j<4;j++){
 let b=btn($('.sources'),'source','<b></b><span></span>',()=>{if(mode===0&&source!==j)paused=false;source=j;render()},j?'Pre-FX · no solo':'Post-master mix')
 b.style.setProperty('--ch',colors[j]);sources.push(b)
}
for(let name of ['L1','L2','L3','MAC','FX'])forecast.push(el($('.forecast span'),'',name,'i'))
const modesUI=all('.modes button').slice(0,3)
modesUI.forEach((b,i)=>b.onclick=()=>{if(mode!==i)paused=false;mode=i;render()})
$('#freeze').onclick=()=>{paused=!paused;render()}
const decoded=t=>{const str=atob(t),bytes=new Uint8Array(str.length);for(let i=0;i<str.length;i++)bytes[i]=str.charCodeAt(i);return bytes}
const leds=all('.source span'),meters=all('.meter')
let viewW=0,viewH=0
const peakText=$('#peak')
const labelsDB=Array.from({length:256},(_,p)=>p?((p-255)*75/255).toFixed(1)+' dBFS':'−∞ dBFS')

// Keep the spectrum and its native 15 Hz clock separate from the readouts.
// Measure only when layout changes. Each surface covers just its own readouts.
function meterPlane(nodes,kind){
 const sheet=el(deck,'readout','','canvas')
 sheet.dataset.kind=kind
 sheet.setAttribute('aria-hidden','true')
 const ctx=sheet.getContext('2d')
 let slots=[],unit=1
 function fit(box,ratio){
  const covered=kind!=='vertical'&&!book.hidden&&!compact
  const next=(covered?[]:nodes).map((node,i)=>{
   const r=node.getBoundingClientRect()
   return {i,x:r.left-box.left,y:r.top-box.top,w:r.width,h:r.height,value:-1}
  }).filter(r=>r.w&&r.h)
  slots=next
  sheet.hidden=!slots.length
  if(!slots.length){
   sheet.width=sheet.height=1
   return
  }
  const left=Math.floor(Math.min(...slots.map(r=>r.x))*ratio)-2
  const top=Math.floor(Math.min(...slots.map(r=>r.y))*ratio)-2
  const right=Math.ceil(Math.max(...slots.map(r=>r.x+r.w))*ratio)+2
  const bottom=Math.ceil(Math.max(...slots.map(r=>r.y+r.h))*ratio)+2
  unit=ratio*scale
  const width=right-left,height=bottom-top
  sheet.style.cssText='left:'+left/unit+'px;top:'+top/unit+'px;width:'+width/unit+'px;height:'+height/unit+'px'
  if(sheet.width!==width)sheet.width=width
  if(sheet.height!==height)sheet.height=height
  ctx.clearRect(0,0,width,height)
  for(const r of slots){r.x=r.x*ratio-left;r.y=r.y*ratio-top;r.w*=ratio;r.h*=ratio}
  if(kind==='peak'){
   ctx.textAlign='right';ctx.textBaseline='middle'
   ctx.font='600 '+(13*unit)+'px Consolas, monospace'
   ctx.fillStyle='#f6c683';ctx.shadowColor=skin===1?'transparent':'#0009';ctx.shadowBlur=2*unit;ctx.shadowOffsetY=unit
  }
 }
 function update(data){
  for(const r of slots){
   const vertical=kind==='vertical'
   const channel=vertical?r.i+1:r.i
   const value=data?.[kind==='peak'?3+source:7+channel]||0
   const active=kind==='peak'||!channel||s.on[channel-1]
   if(value===r.value&&r.active===active)continue
   r.active=active
   r.value=value
   const {x,y,w,h}=r
   ctx.clearRect(Math.floor(x)-2,Math.floor(y)-2,Math.ceil(w)+5,Math.ceil(h)+5)
   if(kind==='peak'){
    const text=labelsDB[value]
    ctx.fillText(text,Math.round(x+w),Math.round(y+h/2))
    peakText.setAttribute('aria-label',text)
    continue
   }
   const len=Math.min(1,value/224)*(vertical?h:w)
   const start=vertical?y+h:x
   const span=vertical?h:w
   const step=(vertical?6:5)*unit,segment=(vertical?4:3)*unit
   const origin=Math.round(vertical?x:y),breadth=Math.round(vertical?x+w:y+h)-origin
   // Snap segment boundaries to device pixels. Keep the fractional leading edge.
   ctx.globalAlpha=active?1:(vertical ? .51 : .42)
   for(let k=0;k<span;k+=step){
    const end=Math.min(span,k+segment)
    const a=Math.round(vertical?start-k:start+k)
    const b=Math.round(vertical?start-end:start+end)
    const size=b-a
    ctx.fillStyle=vertical?'#161614':'#ffffff16'
    if(vertical)ctx.fillRect(origin,a,breadth,size)
    else ctx.fillRect(a,origin,size,breadth)
    if(len<=k)continue
    ctx.fillStyle=colors[channel]
    const lit=len>=end?size:size*(len-k)/(end-k)
    if(vertical)ctx.fillRect(origin,a,breadth,lit)
    else ctx.fillRect(a,origin,lit,breadth)
   }
  }
 }
 sheet.addEventListener('contextrestored',()=>{fitMeters();paint()})
 return {fit,update}
}
const readouts=[meterPlane(leds,'horizontal'),meterPlane(meters,'vertical'),meterPlane([peakText],'peak')]
function fitMeters(){
 if(!(scale>0))return
 const box=deck.getBoundingClientRect()
 for(const plane of readouts)plane.fit(box,devicePixelRatio)
}
function paint(){
 if(!viewW||!viewH)return
 if(book.hidden||compact)plot.paint(canvas,mode,source,scale)
 for(const plane of readouts)plane.update(plot.frames[0]?.packet)
}

function render(){
 if(source&&!s.on[source-1]){source=0;paused=false}
 const partial=s.held.some(Boolean),locked=s.held.every(Boolean)
 $('#blend').disabled=locked
 hint($('#blend'),locked?'Unlock a layer to roll again.':partial?'Roll only unlocked layers. The base seed, switches, macros and FX stay put.':'Roll all layers. Lit labels show which layers start and which groups follow.')
 hint($('#family'),partial?'This family will apply after you unlock all layers.':'Choose a family for the next full roll. The current sound stays the same.')
 strips.forEach(({p,on,local,auto,pin},j)=>{
  p.classList.toggle('off',!s.on[j]);on.innerHTML='<strong>L'+(j+1)+'</strong>'+layerName(s,j)+'<em>'+(s.on[j]?'ON':'OFF')+'</em>';set(on,s.on[j])
  const held=s.held[j]
  set(pin,held)
  pin.innerHTML=icon('M5 10h14v11H5z M8 10V7a4 4 0 0 1 8 0'+(held?'v3':'')+' M12 14v3')
  hint(pin,held?'Unlock L'+(j+1)+' to allow rolls again.':'Lock L'+(j+1)+' to keep it while ∞ rolls the others.')
  local.disabled=!s.on[j]||held
  auto.disabled=!j||partial
  const start=partial?s.on[j]:s.next[j]
  auto.textContent='∞ '+(start?'ON':'OFF');set(auto,start)
  hint(auto,partial?'Layer locks keep the current on/off switches. Unlock all layers to use Next ∞.':j?'Choose whether this layer starts on the next full roll.':'L1 always starts on a full roll.')
 })
 groups.forEach(({linked},j)=>{hint(linked,partial?'Link resumes when all layers are unlocked. Local rolls still work.':'Follow a full ∞ roll when linked. Local rolls always work.');set(linked,s.links[j]);linked.innerHTML=(s.links[j]?link:icon('M4 4l16 16M14 4l1-1a5 5 0 0 1 7 7l-3 3M5 11l-2 2a5 5 0 0 0 7 7l2-2'))+(s.links[j]?'LINK ON':'LINK OFF')})
 knobs.forEach((_,i)=>drawDial(i));forecast.forEach((b,i)=>b.classList.toggle('in',(partial?[...s.on,false,false]:[...s.next,...s.links])[i]))
 sources.forEach((b,j)=>{b.firstChild.textContent=j?'L'+j+' '+layerName(s,j-1):'MIX';b.disabled=!!j&&!s.on[j-1];set(b,j===source)})
 modesUI.forEach((b,i)=>set(b,i===mode));$('#tap').textContent=source?'PRE FX':'POST FX';$('#freeze').textContent=paused?'▶':'Ⅱ';set($('#freeze'),paused)
 if(document.activeElement!==$('#seed'))$('#seed').value=s.seed;$('#family').value=s.filter;$('#undo').disabled=!s.undo
 $('#sync').textContent='SYNC '+(s.sync?'ON':'OFF');set($('#sync'),s.sync)
 ;[$('#A'),$('#B')].forEach((b,j)=>{
  const k=quickPair()[j]
  b.textContent=letter(k)+(slots[k]?'':'+')
  b.classList.toggle('active',side===k);set(b,side===k)
 })
 presetLabel();driveStatus();historyStatus();status();syncScope();paint();if(!book.hidden)showLesson()
}
let clearMarks,running=[]
function stopSignals(){clearTimeout(clearMarks);all(".updated").forEach(e=>e.classList.remove("updated"));running.forEach(a=>a.cancel());running=[];all('.pulse,.blink').forEach(x=>x.remove())}
function signal(prev,kind,j){
 stopSignals()
 if(!feedback||matchMedia('(prefers-reduced-motion: reduce)').matches)return
 function light(target,delay){
  if(!target)return
  let p=el(target,'pulse'),a=p.animate([{transform:'translateX(0)',opacity:0},{opacity:1,offset:.24},{opacity:1,offset:.8},{transform:'translateX(310%)',opacity:0}],{delay,duration:350,fill:'both'})
  a.onfinish=()=>p.remove();running.push(a)
 }
 const full=kind==='all'&&!s.held.some(Boolean)
 let voice=kind==='all'||kind==='layer',fx=kind==='fx'||full&&s.links[1]
 if(voice)strips.forEach(({p,on},i)=>{if(kind==='all'?!s.held[i]:i===j){light(p,i*40);if(prev.on[i]!==s.on[i])running.push(on.animate([{background:'#ffbd6470'},{background:'transparent'}],850))}})
 if(fx)light($('.fx'),110)
 if(kind==='macro'||full&&s.links[0])light($('.mac'),45)
 if(skin===3&&(drawer?voice:fx))light($('.tabs').children[drawer?0:1],60)
 knobs.forEach(({ctrl},i)=>{if(prev.v[i]!==s.v[i])ctrl.classList.add("updated")});clearMarks=setTimeout(()=>all(".updated").forEach(n=>n.classList.remove("updated")),360)
}





const shade=$('#shade'),modal=$('#modal'),esc=x=>String(x).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;')

// One bridge per editor. All patch operations are sequenced, including rapid take switches.
const backend=window.__JUCE__.backend, pending=new Map()
const resizeWheels=attachWheels($('.midiPair'),backend)
let serial=0, queue=Promise.resolve(), busy=0, session=-1, scopeKey=''

backend.addEventListener('__juce__complete',({promiseId,result})=>{
 const f=pending.get(promiseId)
 if(f){pending.delete(promiseId);f(result)}
})
function invoke(name,params){
 return new Promise(resolve=>{
  pending.set(++serial,resolve)
  backend.emitEvent('__juce__invoke',{name,params,resultId:serial})
 })
}
let editVersion=0
function send(...args){
 if(args[0]==='set'||args[0]==='options')++editVersion
 if(busy&&['begin','end','set','options'].includes(args[0]))return order(()=>invoke('control',args))
 return invoke('control',args)
}
async function resyncControls(){
 const version=editVersion,m=await send('state')
 if(version===editVersion)receive(m)
}
function order(fn){
 ++busy
 queue=queue.then(fn).catch(e=>{console.error(e);message('Could not complete the action')}).finally(()=>--busy)
 return queue
}
function syncScope(){
 const enabled=!paused&&shade.hidden&&!document.hidden&&(book.hidden||compact)
 const key=[mode,source,enabled].join()
 if(scopeKey===key)return
 if(scopeKey[0]!==String(mode)||mode===0&&scopeKey[2]!==String(source))plot.frames.length=0
 scopeKey=key
 invoke('scopeControl',[mode,source,enabled])
}
document.addEventListener('visibilitychange',()=>{syncScope();if(!document.hidden)order(resyncControls)})
backend.addEventListener('landscape',data=>{
 if(paused||!shade.hidden||document.hidden||(!book.hidden&&!compact))return
 const packet=decoded(data)
 if(packet[0]===mode&&packet[1]===source){plot.push(packet);paint()}
})
function optionsChanged(){
 const [macroLink,fxLink]=s.links
 const [holdL1,holdL2,holdL3]=s.held
 const mask=extraDials.reduce((bits,i)=>s.locks[i]?bits|(1<<i):bits,0)
 send('options',JSON.stringify({family:s.filter==='All Types'?'All':s.filter,macroLink,fxLink,
   ...(mask?{dialLocks:mask}:{}),wobbleLock:!s.locks[3],chaosLock:!s.locks[5],widthLock:!s.locks[6],l2Lock:s.next[1],l3Lock:s.next[2],...(s.held.some(Boolean)?{holdL1,holdL2,holdL3}:{})}))
 s.dirty=true;render()
}
function receive(m,action=false){
 if(!m)return
 if(session!==m.session){
  if(session!=null && !$('#seedPanel').hidden)cancelSeed()
  session=m.session;slots.length=0
  if(!shade.hidden)hide()
 }
 hasOther=m.hasOther;side=m.slot;pin=m.pin??0;compared=m.compared??-1
 takes=m.takes||[{slot:side,name:'',seed:m.seed,layers:m.eng}]
 for(let k=0;k<26;k++)if(!takes.some(t=>t.slot===k))slots[k]=null
 for(const t of takes){
  const item=slots[t.slot]??=clone(initial)
  item.name=t.name
  if(t.slot!==side)Object.assign(item,t)
 }
 s=slots[side]
 let opts={}
 try{opts=JSON.parse(m.opts)||{}}catch{}
 const on=m.v.slice(36,39).map(Boolean)
 const filter=families.includes(opts.family)?opts.family:'All Types'
 const full=action||s.locks[7]!==m.holdDrive||s.variations?.join()!==m.variations.join()||s.seed!==m.seed||s.eng.some((x,j)=>x!==m.eng[j])||s.opts!==m.opts||
    s.on.some((x,j)=>x!==on[j])||s.sync!==!!m.v[39]||s.links[1]!==!!m.v[40]
 let edited=false
 for(let i=0;i<36;i++){
  if(!action&&knobs[i].d.classList.contains('drag'))continue
  if(Math.abs(s.v[i]-m.v[i])>1e-7){s.v[i]=m.v[i];edited=true;if(!full)drawDial(i)}
 }
 if(m.id)s.dirty=m.dirty
 else if(!action&&s.seed&&(edited||full))s.dirty=true
 if(action&&!m.id)s.dirty=!!(m.dirty||m.undo)
 Object.assign(s,{id:m.id||null,part:m.part||0,equal:m.equal,stamp:m.stamp,lastDrive:m.lastDrive,variations:m.variations,classicChaos:m.classicChaos,sampleRate:m.sampleRate,undoLabel:m.undoLabel,redoLabel:m.redoLabel})
 if(m.takes)s.dirty=m.dirty
 historyStatus()
 Object.assign(s,{seed:m.seed,family:m.family,eng:m.eng,on,sync:!!m.v[39],undo:m.undo,opts:m.opts,filter,
    held:[opts.holdL1,opts.holdL2,opts.holdL3].map(x=>x===true),
    next:[true,opts.l2Lock??true,opts.l3Lock??false],links:[opts.macroLink??true,!!m.v[40]],
    locks:dialLocks(opts,m.holdDrive)})
 if(full)render()
 else{$('#undo').disabled=!s.undo;if(edited||m.id)presetLabel();if(edited){driveStatus();if(!book.hidden)showLesson()}}
 if($('.audition')&&(full||edited))detail()
}
// Never consume an old host echo over a pending gesture. Re-read once the burst settles.
let resync
backend.addEventListener('paramSync',m=>{
 if(!busy&&!pending.size){receive(m);return}
 clearTimeout(resync)
 resync=setTimeout(()=>order(resyncControls),100)
})
function choose(i){
 return order(async()=>{
  if(i===side)return
  const first=!hasOther
  const m=await send('compare',i,false)
  slots[i]??=clone(hasOther?initial:s)
  receive(m,true)
  illuminate($('.audition button[aria-pressed=true]')||$('.compare .active'))
  message(first?letter(side)+' starts as a copy of '+letter(pin):letter(side)+' · '+s.family+' · '+s.seed)
 })
}
function change(kind,j=0,seed='next'){
 return order(async()=>{
  if((kind==='macro'||kind==='fx')&&Object.keys(s.locks).every(i=>(kind==='macro'?i>4:i<5)||s.locks[i]))
   return message('All '+(kind==='macro'?'macro':'effect')+' knobs locked')
  const prev=clone(s),rand=String(10000000+Math.floor(Math.random()*990000000))
  const args=kind==='all'?[seed]:kind==='layer'?[j,rand]:[rand]
  const m=await send(kind,...args)
  if(!m)return message('Could not load this sound')
  if(kind==='all'&&!prev.held.some(Boolean))s.id=null
  s.dirty=true;receive(m,true);signal(prev,kind,j)
  if(kind==='all'&&s.held.some(Boolean)){
   const rolled=s.held.flatMap((held,i)=>held?[]:['L'+(i+1)+(s.on[i]?'':' (off)')])
   return message('∞ · Rolled '+rolled.join(' + '))
  }
  const changed=s.on.flatMap((v,i)=>prev.on[i]!==v?['L'+(i+1)+(v?' ON':' OFF')]:[])
  if(prev.v[7]===0&&s.v[7]>0&&(kind==='fx'||kind==='all'))message((kind==='fx'?'FX ROLL':'∞')+' · Drive on '+fmt(7))
  else message(kind==='all'?s.family+' · '+(changed.join(' · ')||'New patch'):kind==='layer'?'L'+(j+1)+' · '+layerName(prev,j)+' → '+layerName(s,j)+(s.v[18+j*6]===0?' · VOL is zero':''):(kind==='fx'?'FX':'Macros')+' · local roll')
 })
}

const db={folders:[''],bank:[],recent:[],skipped:0,index:new Map(),tags:[],counts:new Map(),favourites:0}
const keyOf=(name,cat)=>cat+'/'+name
const byId=id=>db.index.get(id)
const persist=()=>store('recent',db.recent)
let scanToken=0
async function scan(){
 const token=++scanToken,data=await send('list')
 if(token!==scanToken)return
 db.folders=['',...data.categories.sort((a,b)=>a.localeCompare(b,'en'))]
 db.skipped=data.skipped;db.counts.clear();db.index.clear();db.favourites=0
 const tags=new Set()
 db.bank=data.presets.map(p=>{
  const id=keyOf(p.name,p.cat),labels=tagsOf(p.tags)
  labels.forEach(t=>tags.add(t))
  if(p.fav)db.favourites++
  db.counts.set(p.cat,(db.counts.get(p.cat)||0)+1)
  const versions=(p.takes?.length?p.takes:[p,p.second].filter(Boolean)).map((t,index)=>{
   const enabled=active(t),types=enabled.map(typeOf)
   const text=[p.name,t.takeName||'',p.cat||'Unfiled',...labels,t.seed,t.family,...t.eng.map((x,j)=>t.on[j]?'L'+(j+1)+' '+x+' '+fullNames[x]:'')].join(' ').toLowerCase()
   return {...t,slot:t.slot??index,enabled,types,text}
  })
  const item={...p,id,labels,versions,modern:!!p.modern,start:p.start??0};db.index.set(id,item);return item
 })
 db.tags=[...tags].sort()
 const recent=getPref('recent',[])
 db.recent=Array.isArray(recent)?recent.filter(byId).slice(0,20):[]
 if(scope!=='used')frozen=db.recent.slice()
 if(!db.folders.includes(folder))resetFilter()
 matches=null;presetLabel()
}
function remap(p,name,cat){
 const next=name?keyOf(name,cat):null
 for(const t of slots)if(t?.id===p.id)t.id=next
 if(selected===p.id)selected=next
 db.recent=db.recent.map(x=>x===p.id?next:x).filter(Boolean);persist()
}
function failure(back=openBank){
 dialog('Could not complete the action','<p>The file may have changed elsewhere. Check permissions and naming conflicts. Folders containing other files are kept.</p>','small',back)
}
async function mutate(args,success,back=openBank){
 const ok=await send(...args)
 if(ok)success()
 await scan()
 if(!ok){failure(back);return false}
 receive(await send('state'),true)
 return true
}
let selected=s.id,dragId,scope='all',folder='',term='',fam='',sort='recent',onlyFav=false,scroll=0
let returnFocus,closeAction=null
function dialog(title,content,cls='',exit=null){
 if(shade.hidden)returnFocus=document.activeElement
 shade.hidden=false;syncScope();closeAction=exit;modal.className=cls
 modal.innerHTML='<div class="topline"><h2>'+esc(title)+'</h2><button class="dismiss" aria-label="Close">×</button></div>'+content
 $('.dismiss').onclick=close
 $('.dismiss').focus()
}
function close(){if(closeAction){let f=closeAction;closeAction=null;f();return}hide()}
function hide(){shade.hidden=true;closeAction=null;modal.replaceChildren();returnFocus?.focus();render()}
shade.onclick=e=>{if(e.target===shade)close()}
document.addEventListener('keydown',e=>{
 if(shade.hidden)return
 if(e.key==='Escape'){e.preventDefault();close()}
 if(e.key==='Tab'){const elems=all('#modal :is(button,input,select,[tabindex]):not(:disabled)').filter(x=>x.offsetWidth&&x.tabIndex>=0)
 if(e.shiftKey&&document.activeElement===elems[0]){e.preventDefault();elems.at(-1)?.focus()}else if(!e.shiftKey&&document.activeElement===elems.at(-1)){e.preventDefault();elems[0]?.focus()}}
})
function ask(text,ok,back=null,label='Confirm'){
 dialog('Confirm','<p>'+esc(text)+'</p><div class="actions"><button id="cancel">Cancel</button><button class="primary" id="confirm">'+esc(label)+'</button></div>','small',back)
 $('#cancel').onclick=close;$('#confirm').onclick=()=>{hide();ok()}
}
const textureCodes=['AIR','BOW','GLS','PLS','REED']
const typeOf=e=>textureCodes.includes(e)?'Texture':e
const fxFields={drive:'Drive',chorus:'Chorus',phaser:'Phaser',delay:'Delay',rev:'Reverb',chaos:'Chaos',width:'Width'}
const toggle=(a,v)=>a.includes(v)?a.filter(t=>t!==v):[...a,v]
const tagsOf=text=>[...new Set(String(text||'').split(',').map(t=>t.trim()).filter(Boolean))]
const blankFilters=()=>({eng:[],any:false,tags:[],texture:'',layers:'',sync:'',ranges:{},similar:null})
let filters=blankFilters(),frozen=[],matches,part=0,inspectId=null,savedQueries=getPref('searches',[])
if(!Array.isArray(savedQueries))savedQueries=[]
let feedback=getPref('libraryLights',!matchMedia('(prefers-reduced-motion: reduce)').matches)
deck.toggleAttribute('data-still',!feedback)
let flashTimer,lit
function illuminate(node){
 if(lit)lit.classList.remove('litNow')
 clearTimeout(flashTimer);lit=null
 if(!node||!feedback||document.hidden)return
 lit=node;lit.classList.add('litNow')
 flashTimer=setTimeout(()=>{lit?.classList.remove('litNow');lit=null},118)
}
function external(){return !!(s.id&&s.stamp&&byId(s.id)?.stamp!==s.stamp)}
$('#unfilter').onclick=()=>{resetFilter();presetLabel();message('Library filters cleared. Sound unchanged.')}
function criteria(){
 const f=filters,clear=k=>()=>{f[k]=''}
 return [[term,()=>term=''],[fam,()=>fam=''],[scope==='folder'?folder||'Unfiled':scope==='used'?'Recently used':'',()=>{scope='all';folder=''}],
 [onlyFav&&'Favourites',()=>onlyFav=false],...f.eng.map(v=>[v,()=>f.eng=toggle(f.eng,v)]),...f.tags.map(v=>[v,()=>f.tags=toggle(f.tags,v)]),
 [f.texture,clear('texture')],[f.layers&&f.layers+' layer'+(f.layers==='1'?'':'s'),clear('layers')],[f.sync&&'Sync '+f.sync,clear('sync')],
 ...Object.entries(f.ranges).map(([k,r])=>[fxFields[k]+' '+r.join('–')+'%',()=>delete f.ranges[k]]),
 [f.similar&&'Like '+f.similar.name,()=>f.similar=null]].filter(x=>x[0])
}
function presetLabel(){
 const p=byId(s.id),b=$('#library'),name=p?.name||s.id?.split('/').pop()||s.family
 const filtered=criteria().length>0,list=filtered?search():db.bank
 const sameOnly=list.length===1&&list[0].id===s.id&&(!filtered||list[0].hits.some(i=>list[0].versions[i].slot===s.part))
 const count=filtered?(sameOnly?'Only match':list.length+' match'+(list.length===1?'':'es')):s.id?'Preset':'Seed'
 b.querySelector('span').textContent=name
 b.querySelector('small').textContent=count
 b.querySelector('em').textContent=[s.dirty&&!external()?'Edited':'',external()?'File changed':''].filter(Boolean).join(' · ')
 hint(b,name+' · '+count+' · Open preset library')
 $('#overwrite').disabled=!p||external()
 for(const id of ['prev','next','shuffle']){
  const control=$('#'+id);control.disabled=!list.length||sameOnly
  hint(control,sameOnly?'Only match already loaded. Clear filters to browse.':!list.length?'No matching presets.':({prev:'Previous match',next:'Next match',shuffle:'Pick a different match at random'})[id])
 }
 $('#unfilter').hidden=!filtered
 hint($('#overwrite'),external()?'Changed on disk. Save as a new preset.':'Update '+(p?.name||'the loaded preset')+' from '+letter(side)+'.')
}
function active(t){return t.eng.filter((_,j)=>t.on[j])}
function compareMetadata(a,b){
 const shared=[...new Set(active(a))].filter(e=>active(b).includes(e)),sameFamily=a.family===b.family
 if(!sameFamily&&!shared.length)return null
 let score=(sameFamily?5:0)+2*shared.length
 const why=[sameFamily?'Same family':'',shared.join(' + ')]
 if(active(a).length===active(b).length){score++;why.push('Same layer count')}
 for(const k of ['drive','chorus','phaser','delay','rev'])if(a[k]>=0&&b[k]>=0)score+=(1-Math.abs(a[k]-b[k]))/2
 if(a.rev>=0&&b.rev>=0)why.push(a.rev===b.rev?'Same reverb':a.rev<b.rev?'Less reverb':'More reverb')
 return {score,why:why.filter(Boolean).join(' · ')}
}
function search(){
 if(matches)return matches
 const words=term.toLowerCase().trim().split(/\s+/),f=filters,list=[]
 for(const p of db.bank){
  if(onlyFav&&!p.fav||scope==='folder'&&p.cat!==folder||scope==='used'&&!frozen.includes(p.id)||!f.tags.every(t=>p.labels.includes(t))||p.id===f.similar?.id)continue
  const hits=[]
  let best
  for(const [i,t] of p.versions.entries()){
   if(fam&&fam!==t.family||f.sync&&(f.sync==='On')!==t.sync||f.layers&&t.enabled.length!==+f.layers||f.texture&&!t.enabled.includes(f.texture))continue
   if(f.eng.length&&!f.eng[f.any?'some':'every'](e=>t.types.includes(e)))continue
   if(!words.every(w=>t.text.includes(w)))continue
   if(!Object.entries(f.ranges).every(([k,[lo,hi]])=>t[k]>=0&&Math.round(t[k]*100)>=lo&&Math.round(t[k]*100)<=hi))continue
   const ranking=f.similar?compareMetadata(t,f.similar.patch):{score:0}
   if(!ranking)continue
   hits.push(i)
   if(!best||ranking.score>best.score||(!f.similar&&t.slot===p.start))best={...ranking,state:t,version:i}
  }
  if(best)list.push({...p,...best,hits})
 }
 const az=(a,b)=>a.name.localeCompare(b.name,'en')
 return matches=list.sort((a,b)=>f.similar?b.score-a.score:scope==='used'?frozen.indexOf(a.id)-frozen.indexOf(b.id):sort==='recent'?b.time-a.time:sort==='za'?az(b,a):sort==='family'?a.state.family.localeCompare(b.state.family)||az(a,b):az(a,b))
}
function resetFilter(){term=fam=folder='';scope='all';onlyFav=false;scroll=0;filters=blankFilters();matches=null}
function applyQuery(q){
 resetFilter();({term,fam,folder,scope,onlyFav,filters}=clone(q))
 frozen=db.recent.slice();openBank()
}
function saveQuery(){
 dialog('Save search','<label>Search name<input id="searchName" maxlength="40"></label><p class="error"></p><div class="actions"><button id="cancel">Cancel</button><button class="primary" id="confirm">Save search</button></div>','small',openBank)
 $('#cancel').onclick=close;$('#searchName').focus()
 $('#confirm').onclick=()=>{
  const name=$('#searchName').value.trim()
  if(!name||savedQueries.some(q=>same(q.name,name)))return $('.error').textContent='Enter a unique search name.'
  savedQueries.push(clone({name,term,fam,folder,scope,onlyFav,filters}));store('searches',savedQueries);openBank()
 }
}
function moreFilters(){
 const f=filters
 dialog('More filters','<div class="extra"><label>Layers on<select id="layerCount"></select></label><label>Texture<select id="textureKind"></select></label><label>Sync<select id="tempo"></select></label></div><p>Saved settings in %. A layer at zero volume still counts if it is on. Missing values are excluded from active ranges.</p><div id="ranges"></div><p class="error"></p><div class="actions"><button id="cancel">Cancel</button><button id="confirm" class="primary">Apply filters</button></div>','small',openBank)
 const options=(id,a,k)=>{let b=$(id);b.add(new Option('Any',''));a.forEach(v=>b.add(new Option(k==='texture'?fullNames[v].split(' · ')[1]:v,v)));b.value=f[k]}
 options('#layerCount',['1','2','3'],'layers');options('#textureKind',textureCodes,'texture');options('#tempo',['On','Off'],'sync')
 for(const [k,name] of Object.entries(fxFields)){
  const max=k==='width'?200:100,[lo,hi]=f.ranges[k]||[0,max]
  const row=el($('#ranges'),'range',name+'<input type="number" aria-label="'+name+' minimum" min="0" max="'+max+'" value="'+lo+'"> to <input type="number" aria-label="'+name+' maximum" min="0" max="'+max+'" value="'+hi+'">')
  btn(row,'plain','Reset',()=>{row.firstElementChild.value=0;row.children[1].value=max})
 }
 $('#cancel').onclick=close
 $('#confirm').onclick=()=>{
  const ranges={}
  for(const [i,k] of Object.keys(fxFields).entries()){
   const [a,b]=all('.range')[i].querySelectorAll('input'),lo=a.valueAsNumber,hi=b.valueAsNumber
   if(!(lo>=0&&lo<=hi&&hi<=+b.max))return $('.error').textContent='Check the '+fxFields[k]+' range.'
   if(lo||hi!==+b.max)ranges[k]=[lo,hi]
  }
  Object.assign(f,{ranges,layers:$('#layerCount').value,texture:$('#textureKind').value,sync:$('#tempo').value})
  matches=null;scroll=0;openBank()
 }
}
function loadPreset(p,dest=side,keep=false,choice=part){
 if(!p)return
 return order(()=>applyPreset(p,dest,keep,choice))
}
async function applyPreset(p,dest=side,keep=false,choice=p?.version||0){
 if(!p)return message('No matches · open the library')
 const m=await send('load',p.name,p.cat,dest,choice===-1?-1:p.versions[choice].slot,p.stamp)
 if(!m){await scan();failure();return}
 selected=p.id;part=choice===-1?p.versions.findIndex(v=>v.slot===m.slot):choice;inspectId=p.id
 db.recent=[p.id,...db.recent.filter(x=>x!==p.id)].slice(0,20);persist()
 receive(m,true)
 if(keep&&$('.list')){detail();illuminate($('.audition button[aria-pressed=true]'))}
 else{hide();illuminate($('.compare .active'))}
 message(letter(side)+' · '+p.name)
}
function navigate(dir){return order(async()=>{
 let list=search(),idx=list.findIndex(p=>p.id===s.id&&p.hits.some(i=>p.versions[i].slot===s.part))
 if(!list.length){message('No matches · clear filters');return}
 if(list.length===1&&idx===0)return
 if(!dir){if(idx>=0)list=list.filter((_,i)=>i!==idx);return applyPreset(list[Math.floor(Math.random()*list.length)])}
 return applyPreset(list[idx<0?(dir===1?0:list.length-1):(idx+dir+list.length)%list.length])
})}
$('#prev').onclick=()=>navigate(-1);$('#next').onclick=()=>navigate(1);$('#shuffle').onclick=()=>navigate(0)
$('#library').onclick=()=>order(async()=>{await scan();selected=s.id;inspectId=s.id;part=byId(s.id)?.versions.findIndex(t=>t.slot===s.part)??0;openBank()})
$('#write').onclick=()=>edit('save')
$('#overwrite').onclick=()=>overwrite()
const slotName=k=>letter(k)+' · '+(slots[k]?.name||byId(slots[k]?.id)?.name||slots[k]?.seed||'Empty')+(slots[k]?.dirty?' · Edited':'')
function loadCollection(p){
 const count=p.versions.length
 const start=p.modern?p.start:part
 const unsaved=takes.filter(t=>t.dirty).map(t=>letter(t.slot))
 ask('Load '+count+' takes from “'+p.name+'” and start on '+letter(start)+'? This replaces the whole working set, including any takes missing from this file.'+
   (unsaved.length?' Unsaved takes: '+unsaved.join(', ')+'.':'')+' Save your work first. This cannot be undone as a set.',
   ()=>loadPreset(p,start,false,-1),openBank,'Load all takes')
}
function openTakes(){
 const free=Array.from(letters).findIndex((_,i)=>!slots[i])
 const next=free<0?'':letter(free)
 const current=takes.find(t=>t.slot===side)
 const baseName=byId(s.id)?.name||s.family
 dialog('Takes',`
  <div class="takeSummary"><strong></strong><span></span></div>
  <div class="takeGrid" role="group" aria-label="Select a take"></div>
  <div class="takeTools"><input id="takeName" aria-label="Take name" maxlength="40" placeholder="Name this take">
   <button id="renameTake">Rename</button><button id="pinTake">Pin reference</button>
   <button id="removeTake">Delete…</button></div>
  <div class="takeTools"><button id="duplicateTake">+ Duplicate</button><button id="randomTake">∞ New random take</button>
   <span id="takeLimit"></span></div>
  <div class="takeBuild">
   <h3>Build from Takes</h3>
   <div class="takeSources"></div>
   <div class="takeTools"><span id="buildHint"></span><button class="primary" id="buildTake"></button></div>
  </div>
  <div class="takeTools takeFoot"><button id="takeSave">Save as…</button><button id="takeUpdate"></button>
  <span id="takeStatus" role="status"></span><button id="takeDone">Done</button></div>`,'takeDialog')
 const $grid=$('.takeGrid')
 $('.takeSummary strong').textContent=baseName+'  /  '+letter(side)+' · '+(current.name||s.seed)
 $('.takeSummary span').textContent=takes.length+' / 26   ·   REF '+letter(pin)
 function run(...args){
  if(modal.dataset.taking==='1')return
  modal.dataset.taking='1'
  const token=session
  order(async()=>{
   try{
    if(session!==token||!$('.takeGrid'))return
    const m=await send(...args)
    if(!m){if($('#takeStatus'))$('#takeStatus').textContent='Take unavailable';return}
    if(session!==token)return
    receive(m,true)
    if($('.takeGrid'))openTakes()
   }finally{delete modal.dataset.taking}
  })
 }
 for(const t of takes){
  const k=t.slot
  const b=btn($grid,'','',()=>{if(k!==side)run('compare',k,false)},slotName(k))
  el(b,'',letter(k)+(k===pin?' · REF':'')+(t.dirty?' •':''),'b')
  el(b,'',esc(t.name||t.seed),'span')
  b.dataset.take=k;set(b,k===side)
  b.setAttribute('aria-label',slotName(k)+(k===pin?', reference':''))
 }
 const input=$('#takeName')
 input.value=current.name
 $('#renameTake').onclick=()=>run('take','rename',side,input.value.trim())
 input.onkeydown=e=>{if(e.key==='Enter')$('#renameTake').click()}
 $('#pinTake').disabled=side===pin
 $('#pinTake').onclick=()=>run('take','pin',side,'')
 $('#removeTake').disabled=takes.length===1
 $('#removeTake').onclick=()=>ask('Remove '+slotName(side)+' and its undo history? Saved presets stay unchanged.',()=>{openTakes();run('take','remove',side,'')},openTakes,'Remove take')
 $('#duplicateTake').disabled=free<0
 $('#duplicateTake').onclick=()=>run('take','duplicate',side,'')
 const locked=s.held.every(Boolean)
 $('#randomTake').disabled=free<0||locked
 $('#randomTake').onclick=()=>run('randomTake','next')
 $('#takeLimit').textContent=free<0?'Full · 26 takes':locked?'Unlock a layer to randomise':'Next · '+next
 const inputs=['Layer 1','Layer 2','Layer 3','FX'].map((label,i)=>{
  const field=el($('.takeSources'),'',label,'label')
  const select=el(field,'','','select')
  for(const t of takes){
   select.add(new Option(letter(t.slot)+' · '+(i===3?t.name||t.seed:t.layers[i]),t.slot))
  }
  select.value=String(side)
  select.onchange=review
  return select
 })
 function review(){
  const silent=inputs.slice(0,3).every((sel,k)=>takes.find(t=>t.slot===+sel.value).layers[k].endsWith(' off'))
  $('#buildHint').textContent=silent?'All three layers are off. Choose an active layer.':'Keep '+letter(side)+'’s macros, gain and voicing. FX includes Sync and Width.'
  $('#buildTake').disabled=silent||free<0||takes.length<2
  $('#buildTake').textContent=free<0?'Full':takes.length<2?'Need two takes':'Create '+next
 }
 review()
 $('#buildTake').onclick=()=>run('buildTake',...inputs.map(n=>+n.value))
 $('#takeSave').onclick=()=>edit('save',null,openTakes)
 $('#takeUpdate').textContent='Update '+letter(side)+'…'
 $('#takeUpdate').disabled=!byId(s.id)||external()
 $('#takeUpdate').onclick=()=>overwrite(openTakes)
 $('#takeDone').onclick=close
 $('#takeStatus').textContent=external()?'File changed':takes.some(t=>t.dirty)?'• Edited':''
 $grid.querySelector('[aria-pressed=true]').focus()
}
function save(name,cat,overwrite,back,fav=false,stamp='',tags='',pair=false){
 return order(async()=>{
  if(await mutate(['save',name,cat,fav,overwrite,tags,pair,stamp],()=>{
    s.id=selected=keyOf(name,cat);s.dirty=false
    inspectId=selected;part=pair?takes.findIndex(t=>t.slot===side):overwrite?Math.max(0,byId(s.id)?.versions.findIndex(t=>t.slot===s.part)??0):0
    if(!overwrite){resetFilter();sort='recent'}
  },back)){hide();if(back)back();else message('Saved '+(pair?'all takes':letter(side))+' · '+name);illuminate($('#write'))}
 })
}
function overwrite(back=null){
 const p=byId(s.id);if(!p)return
 if(external())return message('File changed · save as a new preset')
 edit('update',p,back)
}
const same=(a,b)=>a.toLocaleLowerCase()===b.toLocaleLowerCase(),collision=(name,cat,id)=>db.bank.some(p=>p.id!==id&&same(p.name,name)&&same(cat,p.cat))

function move(p,cat,name=p?.name,tags=p?.tags||''){
 if(!p)return
 if(collision(name,cat,p.id))return ask('This name already exists in the destination folder. Nothing was moved.',openBank,openBank,'Back')
 order(async()=>{
   if(await mutate(['move',p.name,p.cat,name,cat,tags,p.stamp],()=>remap(p,name,cat)))openBank()
 })
}
function edit(action,p,back=null){
 const folders=action==='create'||action==='renameCat',saving=action==='save'||action==='update',updating=action==='update'
 let cat=p?.cat??(scope==='folder'?folder:byId(s.id)?.cat||'')
 const source=byId(s.id),both=saving&&(hasOther||(updating&&source?.versions.length>1))
 dialog(({save:'Save a new preset',update:'Update loaded preset',rename:'Edit preset',create:'Create folder',renameCat:'Rename folder'})[action],
 (saving?'<p>'+esc(slotName(side))+' · Active sound</p>':'')+
 (updating?'<p>Target file &nbsp; <strong>'+esc((p.cat||'Unfiled')+' / '+p.name)+'</strong></p>':'<label>Name<input id="name" maxlength="56" autocomplete="off"></label>'+(folders?'':'<label>Folder<select id="cat"></select></label>'))+
 (folders?'':'<label>Tags · separate with commas<input id="tags" maxlength="512" placeholder="Warm, Dreamy, Intro, Keeper"></label>')+
 (both?'<label class="saveMode"><input type="radio" name="saveMode" '+(updating?'checked':'')+'> '+(updating?'Update saved take '+letter(s.part)+' only':'Current take · '+letter(side))+'</label><label class="saveMode"><input id="savePair" type="radio" name="saveMode" '+(updating?'':'checked')+'> '+(updating?'Replace entire preset':'All takes')+' · '+takes.length+'</label>':'')+
  '<p class="error"></p><div class="actions">'+(action==='save'?'<button id="exportLive">Export selection…</button>':'')+'<button id="cancel">Cancel</button><button id="confirm" class="primary">'+(updating?'Review update':saving?'Save as new':'Save')+'</button></div>','small',back)
 if(!folders){
  if(!updating){db.folders.forEach(c=>$('#cat').add(new Option(c||'Unfiled',c)));$('#cat').value=cat}
  $('#tags').value=(p||source)?.tags||''
 }
 if($('#exportLive'))$('#exportLive').onclick=()=>{
  const name=$('#name').value.trim()||source?.name||s.family+' '+s.seed
  exportSound(['export',name,tagsOf($('#tags').value).join(', '),!!$('#savePair')?.checked],()=>back?back():hide())
 }
 const input=$('#name')
 if(input){
  input.value=action==='renameCat'?folder:p?.name||'';input.focus();input.select()
  input.onkeydown=e=>{if(e.key==='Enter')$('#confirm').click()}
 }
 $('#cancel').onclick=close
 $('#confirm').onclick=()=>{
  const name=updating?p.name:input.value.trim(),fail=m=>$('.error').textContent=m
  if(!name||/[<>:"/\\|?*]/.test(name)||name.endsWith('.'))return fail('Enter a valid name.')
  if(folders){
   if(db.folders.some(x=>same(x,name))||same(name,'Unfiled'))return fail('This folder name is taken.')
   const old=folder
   $('#confirm').disabled=true
   order(async()=>{
    if(await mutate(action==='create'?['create',name]:['renameCat',old,name],()=>{
     if(action==='renameCat')for(const x of db.bank)if(x.cat===old)remap(x,x.name,name)
     scope='folder';folder=name
    }))openBank()
   })
  }else{
   if(!updating)cat=$('#cat').value
   const tags=tagsOf($('#tags').value).join(', ')
   if(tags.length>512)return fail('Please shorten the tags to 512 characters.')
   if(!updating&&collision(name,cat,p?.id))return fail('This folder already contains a preset with that name.')
   $('#confirm').disabled=true
   if(updating){
    if(external()||p.id!==s.id)return fail('The loaded file changed. Save as a new preset.')
    const pair=!!$('#savePair')?.checked
    const warn=pair?'Replace the whole preset with '+takes.length+' working takes? Saved takes outside this set will be removed.':'Update saved take '+letter(s.part)+' from '+slotName(side)+'? Other saved takes stay unchanged.'
    ask((cat||'Unfiled')+' / '+name+' · '+warn+' Sound Undo cannot reverse file changes.',
      ()=>save(name,cat,true,back,p.fav,p.stamp,tags,pair),back,pair?'Replace preset':'Update take')
   }else if(saving)save(name,cat,false,back,false,'',tags,!!$('#savePair')?.checked)
   else move(p,cat,name,tags)
  }
 }
}
function removePreset(p){
 ask('Delete ”'+p.name+'” from '+(p.cat||'Unfiled')+'?',()=>order(async()=>{
  if(await mutate(['delete',p.name,p.cat,p.stamp],()=>remap(p,null,'')))openBank()
 }),openBank,'Delete')
}
function removeFolder(){
 const old=folder,items=db.bank.filter(p=>p.cat===old)
 if(items.some(p=>collision(p.name,'',p.id)))return ask('A preset with the same name exists in Unfiled. Rename or move it first. The folder is unchanged.',openBank,openBank,'Back')
 ask('Delete ”'+old+'” and move '+items.length+' presets to Unfiled?',()=>order(async()=>{
  if(await mutate(['deleteCat',old],()=>{items.forEach(p=>remap(p,p.name,''));resetFilter()}))openBank()
 }),openBank,'Move and delete')
}
function exportSound(args,back){
 order(async()=>{
  const token=session,result=await send(...args)
  if(token!==session)return
  if(!result){if(shade.hidden)back();return}
  dialog('Export preset','<p>'+esc(result)+'</p><div class="actions"><button id="done">Done</button></div>','small',back)
  $('#done').onclick=close
 })
}
function previewCopies(rows){
 const valid=rows.filter(x=>!x.error)
 const cancel=()=>{send('discardCopies');openBank()}
 dialog('Import presets','<p>Add copies without changing the playing sound. Existing files are kept.</p><div id="imports"></div><label>Destination folder<select id="dest"></select></label><label class="saveMode"><input type="checkbox" id="markFav"> Add to favourites</label><div class="actions"><button id="cancel">Cancel</button><button class="primary" id="addCopies">Add copies</button></div>','small',cancel)
 const dest=$('#dest')
 db.folders.forEach(c=>dest.add(new Option(c||'Unfiled',c)))
 if(scope==='folder')dest.value=folder
 const names=rows.map(x=>{
  const row=el($('#imports'),'importItem')
  if(x.error){row.textContent=x.name+' · Skipped · '+x.error;return null}
  const name=el(row,'','','input');name.maxLength=120;name.setAttribute('aria-label','Copy name')
  const description=el(row,'')
  description.textContent=x.versions.join(' / ')+' · '+x.note+(x.tags?' · '+x.tags:'')
  return name
 })
 function suggest(){
  const used=new Set()
  names.forEach((field,i)=>{
   if(!field)return
   const base=rows[i].name;let name=base,n=2
   while(used.has(name.toLowerCase())||collision(name,dest.value))name=base.slice(0,110)+' ('+(n++)+')'
   used.add(name.toLowerCase());field.value=name
  })
 }
 suggest();dest.onchange=suggest
 $('#cancel').onclick=close
 $('#addCopies').disabled=!valid.length
 $('#addCopies').onclick=()=>{
  const list=names.map(field=>field?.value.trim()||''),folderName=dest.value,fav=$('#markFav').checked
  $('#addCopies').disabled=true
  order(async()=>{
   const token=session,result=await send('addCopies',list,folderName,fav)
   if(token!==session)return
   await scan()
   if(!result)return dialog('Could not import','<p>Reopen the files and try again.</p>','small',openBank)
   resetFilter()
   const first=result.indexOf(true)
   if(first>=0)selected=keyOf(list[first],folderName)
   const lines=rows.map((x,i)=>'<p>'+esc((result[i]?'Added · ':'Skipped · ')+(list[i]||x.name)+(result[i]?'':' · '+(x.error||'Check the name, folder and write permissions.')))+'</p>').join('')
   dialog('Imported '+result.filter(Boolean).length+' of '+rows.length,lines+'<div class="actions"><button id="done">View library</button></div>','small',openBank)
   $('#done').onclick=close
  })
 }
}
function openBank(){
 dialog('Preset library','<div class="searchbar"><input id="query" placeholder="Search presets, tags, folders or seed…" aria-label="Search"><select id="fam" aria-label="Family"></select><button id="advanced">More filters</button><button id="bookmark">Save search</button><button id="faves">★ Favourites</button><button id="clear" title="Clear all library filters">Clear all</button></div><div class="columns"><aside id="folders"></aside><div class="middle"><div class="engines"><small>Engines</small><select id="logic" aria-label="Match enabled engines"></select></div><div id="criteria"></div><div class="sortline"><b id="count"></b><select id="sort" aria-label="Sort by"><option value="recent">Last modified</option><option value="az">Name A–Z</option><option value="za">Name Z–A</option><option value="family">Family</option></select></div><div class="list" tabindex="0" aria-label="Results"></div></div><aside id="detail"></aside></div><div class="bottom"><button id="importPreset">Import preset…</button><button id="exportPreset">Export preset…</button><span>↑ ↓ Select · Enter Load</span><button id="lights" class="plain"></button><button id="update">Update</button><button id="save" class="primary">Save as new…</button></div>','browser')
 $('#importPreset').onclick=()=>order(async()=>{
  const rows=await send('import')
  if(Array.isArray(rows))previewCopies(rows)
 })
 $('#exportPreset').onclick=()=>{
  const p=byId(selected)
  if(p)ask('Export saved '+(p.versions.length+' take(s) from')+' “'+p.name+'”? Unsaved edits are excluded.',
    ()=>exportSound(['exportSaved',p.name,p.cat,p.stamp],openBank),openBank,'Export preset…')
 }
 const top=$('.topline'),compare=el(top,'audition')
 for(let j=0;j<2;j++)btn(compare,'','',()=>choose(quickPair()[j]))
 $('#query').value=term
 $('#query').oninput=e=>{term=e.target.value;refresh(true)}
 $('#query').onkeydown=e=>{if(e.key==='ArrowDown'||e.key==='Enter'){e.preventDefault();$('.list').focus();if(e.key==='Enter')loadPreset(byId(selected))}}
 $('#fam').add(new Option('All families',''));families.forEach(f=>$('#fam').add(new Option(f,f)));$('#fam').value=fam
 $('#fam').onchange=e=>{fam=e.target.value;refresh(true)}
 $('#advanced').onclick=moreFilters;$('#bookmark').onclick=saveQuery
 const lights=()=>{set($('#lights'),feedback);$('#lights').textContent='Animations · '+(feedback?'On':'Off')}
 $('#lights').onclick=()=>{feedback=!feedback;deck.toggleAttribute('data-still',!feedback);if(!feedback)stopSignals();store('libraryLights',feedback);lights();illuminate($('.ridgeView'))};lights()
 hint($('#lights'),'Toggle short highlights and roll animations. Use Pause on the sound display to freeze its meters.')
 const logic=$('#logic')
 logic.add(new Option('Match all','all'));logic.add(new Option('Match any','any'));logic.value=filters.any?'any':'all'
 logic.onchange=()=>{filters.any=logic.value==='any';refresh(true)}
 for(const e of ['SUB','WT','FM','PM','Texture']){
  let b=btn($('.engines'),'tagButton',e,()=>filterEngine(e),(fullNames[e]||'All Texture types')+' · Matches enabled layers, including zero volume.')
  b.dataset.engine=e
 }
 $('#faves').onclick=()=>{onlyFav=!onlyFav;refresh(true)}
 $('#clear').onclick=()=>{resetFilter();openBank()}
 $('#sort').value=sort;$('#sort').onchange=e=>{sort=e.target.value;refresh(true)}
 $('#save').onclick=()=>edit('save',null,openBank);$('#update').onclick=()=>overwrite(openBank)
 $('.list').onscroll=e=>{scroll=e.target.scrollTop;renderRows()}
 $('.list').onkeydown=e=>{
  if(e.target!==$('.list')||selected==null)return
  let list=search(),i=list.findIndex(x=>x.id===selected)
  if(e.key==='ArrowDown'||e.key==='ArrowUp'){
    e.preventDefault();selected=list[Math.max(0,Math.min(list.length-1,i+(e.key==='ArrowDown'?1:-1)))].id;mark()
  }else if(e.key==='Enter')loadPreset(byId(selected))
  else if(e.key==='Delete')removePreset(byId(selected))
 }
 refresh(false);$('#query').focus()
}
function filterEngine(e){filters.eng=toggle(filters.eng,e);refresh(true)}
function tagButton(target,t){
 const b=btn(target,'tagButton',esc(t),()=>{filters.tags=toggle(filters.tags,t);refresh(true)},'Show presets tagged '+t)
 set(b,filters.tags.includes(t))
}
function refresh(reset){
 const list=$('.list'),nav=$('#folders')
 if(!list)return
 if(reset){matches=null;scroll=0;inspectId=null;frozen=db.recent.slice()}
 const items=search()
 if(reset||!items.some(p=>p.id===selected))selected=items[0]?.id
 set($('#faves'),onlyFav);$('#faves').textContent='★ Favourites  '+db.favourites
 $('#sort').hidden=scope==='used'||!!filters.similar
 $('#count').textContent=items.length+' of '+db.bank.length+' preset'+(db.bank.length===1?'':'s')+(db.skipped?' · '+db.skipped+' unreadable':'')+(filters.similar?' · Similarity':'')
 for(const b of all('[data-engine]'))set(b,filters.eng.includes(b.dataset.engine))
 const chips=$('#criteria');chips.replaceChildren()
 for(const [name,remove] of criteria())btn(chips,'tagButton',esc(name)+' ×',()=>{remove();$('#fam').value=fam;$('#query').value=term;refresh(true)},'Remove '+name)
 const y=nav.scrollTop;nav.replaceChildren();list.replaceChildren()
 function category(name,key,n,cat=''){
  const b=btn(nav,'filter',esc(name)+'<span>'+n+'</span>',()=>{scope=key;folder=cat;refresh(true)},name)
  set(b,key===scope&&(key!=='folder'||cat===folder))
  if(key==='folder'){
   b.ondragover=e=>{e.preventDefault();b.classList.add('drop')};b.ondragleave=()=>b.classList.remove('drop')
   b.ondrop=e=>{e.preventDefault();if(dragId)move(byId(dragId),cat)}
  }
 }
 category('All sounds','all',db.bank.length);category('Recently used','used',db.recent.length)
 el(nav,'title','Folders');db.folders.forEach(c=>category(c||'Unfiled','folder',db.counts.get(c)||0,c))
 btn(nav,'plain','＋ New folder',()=>edit('create',null,openBank))
 if(scope==='folder'&&folder){btn(nav,'plain','Rename folder',()=>edit('renameCat',null,openBank));btn(nav,'plain','Delete folder',removeFolder)}
 if(savedQueries.length)el(nav,'title','Saved searches')
 savedQueries.forEach((q,i)=>{
  const div=el(nav,'savedQuery');btn(div,'filter',esc(q.name),()=>applyQuery(q),q.name)
  btn(div,'plain','×',()=>{savedQueries.splice(i,1);store('searches',savedQueries);refresh(false)},'Remove saved search '+q.name)
 })
 el(nav,'title','My tags · match all')
 const tags=el(nav,'tagCloud')
 for(const t of db.tags)tagButton(tags,t)
 if(!db.tags.length)el(nav,'tagHelp','Add tags when saving or editing a preset.')
 nav.scrollTop=y;list.dataset.start=''
 if(!items.length){
  if(db.bank.length){el(list,'empty','No matches.');btn(list,'','Clear filters',()=>{resetFilter();openBank()})}
  else {el(list,'empty','Your library is empty.');btn(list,'primary','Save your first sound…',()=>edit('save',null,openBank))}
 }else{
  el(list,'rowspace').style.height=items.length*60+'px';list.scrollTop=scroll
 }
 mark();presetLabel()
 if(reset)illuminate($('#count'))
}
function level(parent,value,color){
 const rail=el(parent,'level'),amount=el(rail,'','', 'i')
 amount.style.width=Math.max(0,Math.min(100,Math.round(value*100)))+'%';amount.style.backgroundColor=color
}
// Bound DOM work to visible rows plus a short margin on each side.
function renderRows(){
 const list=$('.list'),space=$('.rowspace')
 if(!list||!space)return
 const items=search(),start=Math.max(0,Math.floor(list.scrollTop/60)-5)
 if(+list.dataset.start===start&&space.childElementCount)return
 list.dataset.start=start;space.replaceChildren();space.style.paddingTop=start*60+'px'
 for(const p of items.slice(start,start+21)){
  let row=el(space,'row');row.dataset.id=p.id;row.draggable=true;row.ondragstart=()=>dragId=p.id;row.ondragend=()=>dragId=null
  row.classList.toggle('selected',p.id===selected)
  btn(row,'star',p.fav?'★':'☆',e=>{
    e.stopPropagation()
    order(async()=>{if(await mutate(['star',p.name,p.cat,!p.fav,p.stamp],()=>{})&&$('.list'))refresh(false)})
  },'Add or remove this preset from favourites.')
  const title=el(row,'item'),name=el(title,'',esc(p.name),'b');hint(name,p.name)
  if(p.versions.length>1)el(title,'pairMark',p.versions.length+'T','small')
  if(p.why){const why=el(title,'why',esc(p.why));hint(why,p.why)}
  else btn(title,'cat',esc(p.cat||'Unfiled'),e=>{e.stopPropagation();scope='folder';folder=p.cat;refresh(true)})
  el(row,'family',esc(p.state.family))
  const marks=el(row,'marks'),mini=el(row,'mini')
  p.state.eng.forEach((v,j)=>{
   const on=p.state.on[j],b=btn(marks,'engineTag',v,e=>{e.stopPropagation();filterEngine(typeOf(v))},fullNames[v]+(on?' · Filter by '+typeOf(v):' · Off'))
   b.disabled=!on;b.style.color=on?colors[j+1]:'#9b978f';level(mini,on?p.state.vol[j]:0,colors[j+1])
  })
  row.onclick=e=>{if(e.target.closest('button'))return;selected=p.id;list.focus();mark()}
  row.ondblclick=e=>{if(!e.target.closest('button'))loadPreset(p)}
 }
}
function mark(){
 const l=$('.list'),items=search(),i=items.findIndex(p=>p.id===selected)
 if(i>=0&&l){
  if(i*60<l.scrollTop)l.scrollTop=i*60
  else if((i+1)*60>l.scrollTop+l.clientHeight)l.scrollTop=(i+1)*60-l.clientHeight
  renderRows()
  if(inspectId!==selected||!items[i].hits.includes(part))part=items[i].version
 }
 all('.row').forEach(row=>row.classList.toggle('selected',row.dataset.id===selected))
 const changed=inspectId!==selected
 inspectId=selected;detail()
 if(changed)illuminate($('.ridgeView'))
}
function ridge(d,t){
 const svg=el(d,'ridgeView')
 let lines=''
 t.vol.forEach((v,j)=>{
  if(!t.on[j]||v<=0)return
  const x=[94,202,144][j],phase=engines.indexOf(t.eng[j])*.65
  for(let n=0;n<7;n++){
   let points=''
   for(let i=0;i<=60;i++){
    const u=(i*5-x)/300+n*.009
    const y=45+j*6+n-35*v*(1-n*.105)*Math.exp(-u*u*19)*(1+.18*Math.sin(20*u+phase+n*.27))*Math.sin(Math.PI*i/60)
    points+=i*5+','+y.toFixed(1)+' '
   }
   lines+='<polyline stroke="'+colors[j+1]+'" stroke-opacity="'+(1-.12*n)+'" points="'+points+'"/>'
  }
 })
 svg.innerHTML='<svg viewBox="0 0 300 65" preserveAspectRatio="none" fill="none">'+lines+'</svg>'
 hint(svg,'Illustration of enabled layers and saved volume settings. No live signal.')
}
function detail(){
 if(!$('#detail'))return
 all('.audition button').forEach((b,j)=>{const k=quickPair()[j];b.textContent=!slots[k]?letter(k)+'+  Create from '+letter(pin):slotName(k);hint(b,b.textContent);set(b,k===side)})
 $('#save').textContent='Save '+letter(side)+' as new…';$('#update').disabled=!byId(s.id)||external();$('#update').textContent=external()?'Changed on disk':'Update '+(byId(s.id)?.name||'loaded preset');hint($('#update'),$('#update').textContent)
 const p=byId(selected),d=$('#detail');d.replaceChildren()
 $('#exportPreset').disabled=!p
 if(!p){el(d,'empty','Select a sound to inspect it.');return}
 if(!p.versions[part])part=0
 const t=p.versions[part],pair=p.versions.length>1
 el(d,'title','Inspecting · '+esc(t.family));const title=el(d,'',esc(p.name),'h2');title.tabIndex=0;hint(title,p.name)
 el(d,'metadata','SEED '+t.seed+'　 SYNC '+(t.sync?'ON':'OFF')+'　 '+esc(p.cat||'Unfiled'))
 if(pair){
  const pairBar=el(d,'actions versions')
  const inspect=el(pairBar,'','','select')
  inspect.setAttribute('aria-label','Inspect a saved take')
  p.versions.forEach((v,k)=>inspect.add(new Option('Inspect '+letter(v.slot)+' · '+(v.takeName||v.family)+' · '+v.seed,k)))
  inspect.value=String(part)
  inspect.onchange=()=>{part=Number(inspect.value);detail();illuminate($('.ridgeView'))}
 }
 ridge(d,t)
 const percent=v=>v<0?'—':v>0&&v<.005?'&lt;1%':Math.round(v*100)+'%'
 const n=t.enabled.length
 el(d,'sectionLine',n+' layer'+(n===1?'':'s')+' on <span>Saved VOL</span>')
 t.eng.forEach((v,j)=>{
  const row=el(d,'layerInfo'+(t.on[j]?'':' off'),'<b>L'+(j+1)+'</b><strong>'+v+'</strong><small>'+(t.on[j]?'ON':'OFF')+'</small>')
  hint(row,fullNames[v]+' · Stored volume, not measured loudness.')
  row.style.setProperty('--ch',colors[j+1]);level(row,t.vol[j],colors[j+1]);el(row,'',percent(t.vol[j]),'output')
 })
 el(d,'sectionLine','Effects <span>'+(t.legacy?'Classic':'Modern')+'</span>')
 for(const [k,name] of Object.entries(fxFields).slice(0,5)){
  const row=el(d,'fxInfo',name);level(row,t[k],'var(--amber)');el(row,'',percent(t[k]),'output')
 }
 const info=el(d,'metadata fxinfo','Chaos '+percent(t.chaos)+' · Width '+percent(t.width))
 btn(info,'plain','Find similar',()=>{
  resetFilter();filters.similar={id:p.id,name:p.name,patch:t};openBank()
 },'Rank other sounds by family, enabled engines, layer count and five saved effect amounts.')
 const tags=el(d,'tagCloud');p.labels.forEach(t=>tagButton(tags,t));btn(tags,'plain','+ Tag',()=>edit('rename',p,openBank))
 const sub=el(d,'actions manage');btn(sub,'plain','Rename / move',()=>edit('rename',p,openBank));btn(sub,'plain','Delete',()=>removePreset(p))
 if(pair)btn(d,'both','Load all '+p.versions.length+' takes…',()=>loadCollection(p))
 const actions=el(d,'actions loadActions')
 for(const k of quickPair()){
  const name='Load '+(pair?letter(t.slot)+' ':'')+'into '+letter(k)
  btn(actions,k===side?'primary':'',name,()=>loadPreset(p,k,k!==side),'Replace only '+letter(k)+'. Other takes stay unchanged.')
 }
}
let tipTimer
function hideTip(){clearTimeout(tipTimer);$('#tip').hidden=true}
deck.onpointerover=e=>{
 hideTip();const t=e.target.closest('[title],[data-hint]')
 if(!t)return
 if(t.title){t.dataset.hint=t.title;t.removeAttribute('title')}
 if(!tips||!t.dataset.hint||e.buttons)return
 if(!book.hidden&&shade.hidden)return
 const r=deck.getBoundingClientRect()
 tipTimer=setTimeout(()=>{let tip=$('#tip');tip.textContent=t.dataset.hint;tip.hidden=false;tip.style.left=Math.min(1252-tip.offsetWidth,Math.max(4,(e.clientX-r.left)/scale+9))+'px';tip.style.top=Math.min(778-tip.offsetHeight,(e.clientY-r.top)/scale+23)+'px'},550)
}
deck.addEventListener('focusin',e=>{
 const b=e.target.closest('[data-hint]')
 if(!b||!tips||!b.matches(':focus-visible')||!book.hidden)return
 const r=b.getBoundingClientRect()
 b.dispatchEvent(new PointerEvent('pointerover',{bubbles:true,clientX:r.left,clientY:r.bottom}))
})
deck.addEventListener('focusout',hideTip)
deck.onpointerout=hideTip;deck.addEventListener('pointerdown',hideTip)
function resize(){

 scale=Math.min(innerWidth/1260,innerHeight/790)
 resizeWheels(scale)
 const z=Math.round(innerWidth/11)
 $('#zoom').value=[60,75,100,120,150].includes(z)?z+'%':'0'
 $('#frame').style.cssText='width:'+1260*scale+'px;height:'+790*scale+'px'
 deck.style.transform='scale('+scale+')';viewW=canvas.clientWidth;viewH=canvas.clientHeight;fitMeters();paint()
}

const picker=$('.skin-picker'),skinButton=$('#skin'),skinMenu=$('#skin-menu')
const layouts=[
 ['studio','Studio Console','M2 3h7v14H2zM12 3h12v6H12zM12 12h12v5H12z'],
 ['scenic','Soundscape','M2 3h22v8H2zM2 14h6v3H2zM11 14h4v3h-4zM18 14h6v3h-6z'],
 ['modular','Modular Synth','M2 3h6v6H2zM2 12h6v5H2zM11 3h4v14h-4zM18 3h6v6h-6zM18 12h6v5h-6z'],
 ['live','Performance','M2 3h5v5H2zM10 3h14v5H10zM2 11h22v6H2z']
]
const glyph=path=>'<svg width="24" height="19" viewBox="0 0 26 20" fill="none" stroke="currentColor" stroke-width="1.45" stroke-linejoin="round"><path d="'+path+'"/></svg>'
const items=layouts.map(([,name,path],i)=>{
 const option=btn(skinMenu,'','<span aria-hidden="true" class="skin-symbol">'+glyph(path)+'</span>'+name+
  '<svg aria-hidden="true" width="14" height="14" viewBox="0 0 16 16"><path d="m2 8 4 4 8-9" stroke="currentColor" stroke-width="2" fill="none"/></svg>',()=>selectSkin(i))
 option.tabIndex=-1
 option.setAttribute('role','menuitemradio')
 return option
})
function menuOpen(index,defer=false){
 hideTip()
 skinMenu.hidden=false
 skinButton.setAttribute('aria-expanded','true')
 const focus=()=>{if(!skinMenu.hidden&&document.activeElement!==items[index])items[index].focus({preventScroll:true})}
 if(defer)requestAnimationFrame(()=>{if(!skinMenu.contains(document.activeElement))focus()})
 else focus()
}
function menuClose(restore=false){
 if(skinMenu.hidden)return
 skinMenu.hidden=true
 skinButton.setAttribute('aria-expanded','false')
 if(restore&&document.activeElement!==skinButton)skinButton.focus({preventScroll:true})
}
skinButton.onclick=()=>{if(!skinMenu.hidden)return menuClose(true)
 if(document.activeElement!==skinButton)skinButton.focus({preventScroll:true})
 menuOpen(skin,true)
}
picker.addEventListener('keydown',e=>{
 const key=e.key
 if(e.altKey||e.ctrlKey||e.metaKey)return
 if(key==='Tab'){menuClose(true);return}
 if(key==='Escape'&&!skinMenu.hidden)menuClose(true)
 else if(key==='ArrowUp'||key==='ArrowDown'){
  const i=items.indexOf(e.target)
  menuOpen(i<0?skin:(i+(key==='ArrowDown'?1:3))%4)
 }else if(!skinMenu.hidden&&(key==='Home'||key==='End'))menuOpen(key==='Home'?0:3)
 else if(!skinMenu.hidden&&key.length===1&&key!==' '){
  const i=layouts.findIndex(([,name])=>name[0].toLowerCase()===key.toLowerCase())
  if(i>=0)menuOpen(i)
 }else return
 e.preventDefault();e.stopPropagation()
})
document.addEventListener('pointerdown',e=>{if(!skinMenu.hidden&&!picker.contains(e.target))menuClose()},true)
document.addEventListener('focusin',e=>{if(!skinMenu.hidden&&!picker.contains(e.target))menuClose()})
window.addEventListener('blur',()=>menuClose())
function layout(k){
 skin=k
 stopSignals()
 const [cls,name,path]=layouts[k]
 deck.className=cls
 skinButton.firstElementChild.innerHTML=glyph(path)
 $('#skin-name').textContent=name
 skinButton.setAttribute('aria-label','Layout, '+name)
 items.forEach((b,j)=>b.setAttribute('aria-checked',String(j===k)))
 viewW=canvas.clientWidth;viewH=canvas.clientHeight;fitMeters()
 paint()
}
function selectSkin(k){
 menuClose()
 if(k!==skin)layout(k)
 skinButton.focus({preventScroll:true})
 store('layout',k)
}
$('#zoom').onchange=e=>{const w=(parseInt(e.target.value)||100)*11;invoke('resizeEditor',[w,Math.round(w*790/1260)])}
window.addEventListener('resize',resize)
const tabs=el(deck,'tabs');tabs.hidden=true
;['LAYERS','EFFECTS'].forEach((name,j)=>btn(tabs,'',name,()=>{drawer=j;deck.dataset.page=j;[...tabs.children].forEach((b,i)=>set(b,i===j))}))
tabs.firstChild.click()
$('#blend').onclick=()=>change('all')
$('#family').onchange=e=>{s.filter=e.target.value;optionsChanged()}
$('#sync').onclick=()=>{s.sync=!s.sync;send('set',39,+s.sync);s.dirty=true;render()}
$('#A').onclick=()=>choose(pin);$('#B').onclick=()=>choose(quickPair()[1])
$('#takes').onclick=()=>order(async()=>{await resyncControls();openTakes()})
for(const op of ['undo','redo'])$('#'+op).onclick=()=>order(async()=>{
 const label=s[op+'Label']
 if(!label)return
 receive(await send(op),true)
 message((op==='undo'?'Undo':'Redo')+' · '+letter(side)+' · '+label)
})
const input=$('#seed')
const seedPanel=$('#seedPanel'),keep=$('#keepFX')
function cancelSeed(){
 seedPanel.hidden=true;keep.checked=false;input.value=s.seed
 if(seedPanel.contains(document.activeElement)||document.activeElement===input)document.activeElement.blur()
}
function showSeed(){
 const anchor=input.getBoundingClientRect(),box=deck.getBoundingClientRect(),scale=box.width/deck.offsetWidth
 seedPanel.style.left=Math.max(26,Math.min(deck.offsetWidth-344,(anchor.left-box.left)/scale-88))+'px'
 seedPanel.style.top=((anchor.bottom-box.top)/scale+14)+'px'
 seedPanel.hidden=false
}
input.onfocus=()=>{showSeed();input.select()}
function commit(raw){
 const text=raw.trim(),v=/^\d{1,3}([ ,\u00a0\u202f])\d{3}(?:\1\d{3})?$/.test(text)?text.replace(/\D/g,''):text
 const personal=keep.checked
 cancelSeed()
 if(!/^\d{1,9}$/.test(v))return message('Enter a seed from 0 to 999999999.')
 order(async()=>{
  const prev=clone(s),m=await send('base',String(Number(v)),personal)
  if(!m)return message('Could not load seed.')
  receive(m,true);signal(prev,'all',0)
  message(s.family+' · '+s.seed+(personal?' · Your FX kept':' · Base sound'))
 })
}
document.addEventListener('focusin',e=>{
 if(!seedPanel.hidden&&!seedPanel.contains(e.target)&&!e.target.closest('.seed'))cancelSeed()
})
document.addEventListener('pointerdown',e=>{
 if(!seedPanel.hidden&&!seedPanel.contains(e.target)&&!e.target.closest('.seed'))cancelSeed()
},true)
function seedKey(e){
 if(e.key==='Escape'){e.preventDefault();cancelSeed()}
 else if(e.key==='Enter'){e.preventDefault();commit(input.value)}
}
input.onkeydown=seedKey
keep.onkeydown=seedKey
$('#loadSeed').onclick=()=>commit(input.value)
input.onpaste=e=>{e.preventDefault();commit(e.clipboardData.getData('text'))}
$('#copy').onclick=async()=>{cancelSeed();try{await navigator.clipboard.writeText(s.seed);message('Base seed copied. Export a preset to include edits.')}catch{input.focus();input.select();message('Copy with Ctrl+C')}}
$('#paste').onclick=async()=>{try{commit(await navigator.clipboard.readText())}catch{input.focus();input.select();message('Paste with Ctrl+V')}}
function openGuide(startTab='#guideTab',returnTo=''){
 dialog('BLANDA 2.0',`
  <div class="guide" id="guidePanel" role="tabpanel" aria-labelledby="guideTab"></div>
  <div class="guide" id="aboutPanel" role="tabpanel" aria-labelledby="aboutTab" hidden>
    <div class="aboutHeader">
      <div class="aboutName">BLANDA <sup>2.0</sup></div>
      <button type="button" id="discord" role="link" title="Open the Discord invite in your default browser" aria-description="Opens the community invite in your default browser">
        <img src="${discordSymbol}" width="20" height="15" alt="">
        Join Discord <span aria-hidden="true">↗</span>
      </button>
    </div>
    <div id="inviteStatus" role="status" hidden></div>
    <p>A three-layer synthesizer by Wiseman.</p>
    <h3>© 2026 Wiseman</h3>
    <p>Free software under GNU AGPL v3 only. You may modify and redistribute it under this licence. No warranty to the extent permitted by law.</p>
    <div class="aboutLinks">
      <button id="licence">Read the licence</button>
      <button id="notices">Notices &amp; privacy</button>
    </div>
    <div class="aboutFormat">
      <img src="${vstLogo}" alt="VST Compatible">
      <div><strong>VST® 3 instrument · Windows x64</strong>
        <small>VST is a registered trademark of Steinberg Media Technologies GmbH.</small>
      </div>
    </div>
  </div>`,'guideDialog')
 $('.topline h2').outerHTML=`
  <div role="tablist" aria-label="BLANDA 2.0">
    <button id="guideTab" role="tab" aria-controls="guidePanel">Guide</button>
    <button id="aboutTab" role="tab" aria-controls="aboutPanel">About</button>
  </div><button type="button" class="guideMaker plain" aria-label="About BLANDA by Wiseman">WISEMAN</button>`
 const tabs=all('.guideDialog [role=tab]')
 const maker=$('.guideMaker')
 maker.onclick=()=>selectTab($('#aboutTab'))
 function selectTab(tab){
  for(const item of tabs){
   const active=item===tab
   item.tabIndex=active?0:-1
   item.setAttribute('aria-selected',String(active))
   document.getElementById(item.getAttribute('aria-controls')).hidden=!active
  }
  maker.disabled=tab.id==='aboutTab'
  maker.dataset.hint=maker.disabled?'':'About BLANDA'
  modal.scrollTop=0
  tab.focus()
 }
 for(const tab of tabs){
  tab.onclick=()=>selectTab(tab)
  tab.onkeydown=e=>{
   if(!['ArrowLeft','ArrowRight','Home','End'].includes(e.key))return
   e.preventDefault()
   selectTab(e.key==='Home'?tabs[0]:e.key==='End'?tabs[1]:tabs.find(t=>t!==tab))
  }
 }
 selectTab($(startTab))
 if(returnTo)$(returnTo).focus()
 mountGuide($('#guidePanel'),k=>{
  hide()
  lockTopic=0
  compact=['DISPLAY','VIEW','PAUSE','PITCH','MOD'].includes(k)
  showLesson(k)
  bookMode(true)
 })
 const discord=$('#discord'), inviteStatus=$('#inviteStatus')
 discord.onclick=async event=>{
  if(!event.isTrusted||event.detail>1)return
  inviteStatus.hidden=true
  const result=await send('openDiscord')
  if(result===true||!discord.isConnected)return
  inviteStatus.textContent=typeof result==='string'
   ? 'Could not open your browser. Copy this invite: '+result
   : 'Could not open the Discord invite.'
  inviteStatus.hidden=false
 }
 $('#licence').onclick=()=>{
  dialog('GNU AGPL · Version 3','<pre tabindex="0" style="white-space:pre-wrap;overflow-wrap:anywhere;user-select:text;font:14px/1.5 Consolas,monospace"></pre>','',()=>openGuide('#aboutTab','#licence'))
  $('#modal pre').textContent=licenceText
  $('#modal').scrollTop=0
 }
 $('#notices').onclick=async()=>{
  dialog('Notices & privacy','<pre tabindex="0" style="white-space:pre-wrap;overflow-wrap:anywhere;user-select:text;font:14px/1.5 Consolas,monospace">Loading…</pre>','',()=>openGuide('#aboutTab','#notices'))
  const out=$('#modal pre')
  $('#modal').scrollTop=0
  try{
   const response=await fetch('./BLANDAnotices.txt')
   if(!response.ok)throw Error()
   out.textContent=await response.text()
  }catch{out.textContent='Cannot read the embedded notices. See Notices and LICENSE in the source package.'}
 }
 const label=()=>$('#tips').textContent='Hover tips · '+(tips?'On':'Off')
 label();$('#tips').onclick=()=>{tips=!tips;store('tips',tips);label()}
}
// Context help stays in the scope area until explicitly closed.
const book=el($('.glass'),'book','<div class="page"><div class="folio"><b></b><span></span><button class="depthMode">Expert</button><button class="format"></button><button class="manual">Guide</button><button class="shut" aria-label="Close help">×</button></div><div class="reading"><div><h2></h2><p></p></div><aside><b>TRY THIS</b><p></p></aside></div></div>')
book.hidden=true
let compact=getPref('compact',false),expert=getPref('expert',false),topic='DRIVE'
let lockTopic=0
const lessons={
 PAUSE:['Display','Inspect a moment','Pause freezes the graph. The wheels and audio stay live. Press play to see the moving display again.','Use Split to watch the display as you read.'],
 VIEW:['Display','Choose a view','Depth shows the spectrum over time. Layers compares three pre-FX signals and the mix. Trails shows note activity and levels.','Try Layers while rolling one sound. The mix also includes shared FX.'],
 SAVE:['Presets','Keep the finished sound','Save the current take or all A–Z takes in one preset. Export the selection to share it.','Use All takes to keep names, the reference and the active take.'],
 UPDATE:['Presets','Update one take','Update writes to the original saved letter, even when loaded elsewhere. Review the preset and letter before confirming.','Save as new leaves the original preset untouched.'],
 BROWSE:['Presets','Try another preset','The arrows and shuffle load saved sounds from the current results. Clear removes the filters. Layer locks do not block a preset load.','Open the library to see the active filters. Save edits before browsing.'],
 FAMILY:['Generator','Choose a family','Pick a family for the next full roll. Changing this menu does not change the current sound. Open all layer locks to use it.','Try Bass for a single note or Pad for chords.'],
 GROUP:['Generator','Roll one section','Roll changes unlocked knobs in this group. It works even with Link off or a layer locked. Shared controls can affect every layer.','Compare in B first. Use Undo to restore this group.'],
 SAT:['Saturation','Bypass or restore Drive','SAT OFF sets Drive to zero. Switch it back on to restore the previous amount. The Drive lock protects its value during random rolls.','Compare at a similar listening level. The rest of the effects keep working.'],
 DISPLAY:['Display','See the sound','Select Mix or an active layer to inspect its signal. Changing the display does not mute other layers.','Switch to Split. Try Layers to compare the signals, then return to Depth.'],
 PITCH:['Pitch bend','Bend the playing note','Drag up or down for pitch bend. Release to return to 0.00. The wheel also follows MIDI.','Hold a note and drag up. Hold Shift for finer control.'],
 MOD:['Modulation','Add vibrato','Drag MOD to add vibrato on supported engines. It stays where you leave it and follows MIDI CC1.','Try a sustained SUB layer. Drag up, then double-click to reset.'],
 ZOOM:['Zoom','Resize the instrument','Select a percentage to resize the entire panel. You can also drag a window edge if your host allows it.','Try 120% to read the guide. Return to 100% from the same menu.'],
 SKIN:['Layout','Change the view','All four panels use the same controls. In Performance, use the tabs to switch between layers and effects.','Open the layout menu. Use the arrow keys to explore and Enter to choose.'],
 DRIVE:['Saturation','Warm up the sound','Drive rounds off peaks and adds harmonics. More drive gives a note extra bite. Turn it down to zero for a clean comparison.','Hold a chord. Raise Drive slowly, then switch saturation off and back on.'],
 AB:['Takes','Compare and combine','Select a letter to play it. Pin a reference, then choose a second take. The two letters in the header recall this pair.','Duplicate a sound. Try New random take or build a fresh take from three layers and FX.'],
 UNDO:['History','Retrace your steps','Undo takes you back one edit in the current slot. Redo brings back the exact edit, including variations.','Try a layer roll, then Undo and Redo. A fresh edit replaces the steps ahead.'],
 CHAOS:['Motion','Bring a note to life','Chaos changes the sound, never the choice of patch. Above halfway, layer two bends and the effects move more.','Hold a note with L2 on. Compare 50% and 75%, then mute L2.'],
 PIN:['Layers','Keep a layer','Close a padlock and press ∞ to roll only the other layers. The locked layer and the shared sound settings stay put.','Turn on all three, lock L1 and press ∞. Undo restores both changes together.'],
 ARROW:['Layers','Try a different engine','Roll just this layer. The dot shows a local variation. A closed padlock protects it from both this arrow and ∞.','Save the preset to keep this version. The seed alone recalls the base sound.'],
 NEXT:['Layers','Choose what starts','ON changes the sound now. ∞ ON starts this layer on the next full roll. L1 always starts on a full roll.','If you want to keep a layer, close its padlock.'],
 SEED:['Seed','Recall a starting point','The number recalls the base sound. It does not include local variations or edits. Save a preset for the full sound.','Load a seed in B to compare it with A. Loading replaces locked layers too.'],
 BLEND:['Generator','Start with the next roll','With open layer locks, ∞ creates a new sound. The ∞ switches choose what starts. Close a layer lock to roll only unlocked layers.','Turn FX Link off to keep your effects while exploring a new sound.'],
 BANK:['Presets','Explore the library','Open the library to search saved sounds by name, tags, engine or family. A new library starts empty. Save or import your first preset.','Star a favourite. Try Find similar to explore nearby sounds.'],
 LINK:['Generator','Follow the next roll','Link includes this group on a full ∞ roll. A layer lock pauses Link. A local group roll always works.','Lock a knob to keep its value during both kinds of roll.'],
 LOCK:['Knob locks','Keep a knob setting','A closed gold lock keeps a knob fixed during ∞ and group rolls. Gain always stays fixed. You can still turn a locked knob.','Lock Reverb and roll Effects. Room and Damp can change while the Reverb amount stays fixed.'],
 LAYER:['Layers','Now or next?','ON changes this layer now. VOL at zero keeps it silent. A padlock protects the sound during rolls, even if this layer is off.','Press the circular arrow to give one active layer a new engine and sound.'],
 SYNC:['Tempo','Follow the project','Sync ties delay Time, chorus Rate and some engine motion to the host tempo. Phaser stays independent.','Try a dotted eighth on the delay. The letter d means dotted and t means triplet.']
}
function detailFor(i){
 const v=s.v[i],duration=sec=>sec>=1?sec.toFixed(2)+' s':(sec*1000).toFixed(1)+' ms'
 if(i>=18){
  const k=Math.floor((i-18)/6),part=(i-18)%6,cut=part===4?Math.min(s.sampleRate*.46,20*1000**v):Math.min(s.sampleRate*.44,20*250**v)
  return [s.eng[k]+' · Layer gain before pan and shared effects. At zero this layer contributes no new signal once the gain settles.',
   'Centre feeds both channels. Pan attenuates the opposite channel linearly before shared effects.',
   'Attack target · '+duration(Math.max(.003,4*v*v))+'. The control has a quadratic response and a 3 ms minimum.',
   'Release target · '+duration(Math.max(.003,5*v*v))+'. Effect tails may last longer than the envelope.',
   'Low-pass target · '+Math.round(cut)+' Hz. After the high-pass filter, before layer level and pan.',
   'High-pass target · '+Math.round(cut)+' Hz. Before the low-pass filter and the shared effects.'][part]
 }
 return ({
 GAIN:'Gain follows the effects. The readout shows relative gain, before master protection. It is not a peak meter.',
 BRIGHT:'Brightness is applied inside the selected engines. A fixed knob position does not correspond to a single cutoff frequency.',
 TEXTURE:'Layer 2 gain and the colour of the active engines change together. Drive must be above zero for extra saturation.',
 WOBBLE:'Controls motion in the engines and effects. Sync keeps chorus rate on its division but does not stop modulation.',
 UNISON:'Base voice spread depends on the family. Bass uses a narrower range than Pad. This is separate from master Width.',
 CHAOS:s.classicChaos?'This sound uses the original Chaos model. Editing Chaos switches to the newer model. Undo restores the previous one.':'Beyond 50%, motion increases along a smooth curve. The extra pitch motion affects L2. Extra wavefolding requires Drive.',
 WIDTH:'The side signal changes relative to the mid signal. Modern FX limits excess side energy and reduces bass widening above 100%.',
 DRIVE:'The sum of the layers feeds Drive before chorus and phaser. Texture and Chaos can increase drive. Drive also colours delay feedback.',
 ROOM:'Reverb decay target · '+duration(.5+v*7.5)+'. This is the feedback design target. Damping changes how quickly the highs disappear.',
 DAMP:'Reverb damping filter target · '+Math.round(20000*.1**v)+' Hz. The filter sits in the feedback network.',
 REVERB:'The reverb follows the delay. Bass patches route the lows around the spatial effects after Drive.',
 TIME:(s.sync?'Synced interval · '+fmt(i):'Base interval · '+duration(.05+1.15*v))+'. The right tap is about 1.5 times the left interval. Modulation can shift repeats.',
 FEEDBACK:'Controls recirculation. Chaos can increase the effective amount. Drive colours the feedback path.',
 DELAY:'The echo follows chorus and phaser. Feedback sets the amount sent back into the delay line.',
 RATE:s.sync?'Tempo division · '+fmt(i)+'. Sync applies to the chorus and delay. The phaser uses its own clock.':'The unsynced chorus rate depends on Wobble and Chaos as well as Rate. It is not a fixed tempo division.',
 DEPTH:'Controls the chorus delay swing. Faster rates constrain the excursion. Wobble and Chaos can change the audible depth.',
 CHORUS:'The chorus follows Drive and precedes the phaser. Its base delay depends on the sound family.',
 PHASER:'The sweep rate follows Wobble and Chaos. Feedback is affected by Texture. Sync does not lock the phaser.',
 AB:'Build from Takes keeps the active macros, gain and voicing. Each source supplies its own engine, variation and layer controls. FX includes Width and Sync.',
 UNDO:'Each slot holds 24 steps. A drag counts as one. A new edit clears redo on that side. Undo restores settings but does not change files.',
 PIN:'Locked layers keep their engine, variation and controls. Editing, automation, seed loads and preset recall can still change them.',
 ARROW:'The arrow changes engine, timbre, attack, release and filters. Volume and pan stay fixed. The dot is independent of the lock.',
 NEXT:'A full roll rebuilds even silent layers. Layer locks pause Next ∞ and preserve the current switches.',
 SEED:'Copy shares the base seed. Keep my FX preserves FX, models, Sync, SAT, Chaos and Width. A seed load replaces all layers.',
 BLEND:'A full roll changes the seed. Layer locks keep it fixed and roll only unlocked layers. Use a preset to share those variations.',
 BANK:'Combine filters and save a search to reuse it. Export preset shares a saved file. Export current sound in Save includes your latest edits.',
 LINK:'A linked group follows full rolls. FX Link also covers Drive, Width and Chaos. Both rolls respect knob locks.',
 LOCK:'Knob locks skip random changes. Manual edits, automation, seed loads and preset recall can still change values. Gain never rolls.',
 LAYER:'A layer roll switches engines and changes tone, attack, release and filters. Volume, pan, other layers, macros and FX stay put. Undo restores the previous sound.',
 SYNC:'Time and Rate use 14 divisions. SUB, FM and Texture can also follow tempo. Range 30–400 BPM, default 120 BPM if unavailable.',
 PAUSE:'The display pauses independently of MIDI and audio processing. Changing the view resumes the graph.',
 VIEW:'Depth shows frequency over time. Layers compares the three signals before effects with the mix. Trails shows three seconds of activity.',
 SAVE:'Update changes only the saved take by default. Replace entire preset also removes any saved takes missing from the working set.',
 UPDATE:'Update writes the loaded preset after confirmation. If the file changed on disk, save as a new preset instead.',
 BROWSE:'Navigation follows the current search and sort order. Shuffle selects another matching preset. Clear leaves the sound unchanged.',
 FAMILY:'The family sets the base voicing and polyphony. Locked rolls keep that base. A family change applies on the next full roll.',
 GROUP:'Macro Roll changes Bright, Texture, Wobble and Unison. FX Roll includes Chaos and Width. Held controls stay fixed.',
 SAT:'SAT OFF stores the previous Drive amount. If none is available, switching on starts at 25%. A roll can change Drive unless held.',
 DISPLAY:'Layer taps are taken after filters and pan, before shared effects. Mix includes output processing. The individual taps will not sum to the final meter.',
 PITCH:'The 14-bit bend range is approximately ±2 semitones. Mouse bends play locally. Record MIDI in your host for playback.',
 MOD:'MOD follows the latest drag or CC1 message across channels. PM has no direct CC1 vibrato. Wobble and Chaos do not move this wheel.',
 ZOOM:'60%, 75%, 100%, 120% and 150% scale the same panel. Host limits and screen resolution can affect the available size. Zoom leaves the audio unchanged.',
 SKIN:'The layout preference is local to the host browser profile. Changing the panel does not change automation or the sound.'
 })[topic]
}
function showLesson(key){
 if(key){topic=key;if(key!=='LOCK')lockTopic=0}
 let [group,title,body,idea]=lessons[topic]||lessons.DRIVE
 const partial=s.held.some(Boolean)
 if(partial&&topic==='BLEND'){
  title=s.held.every(Boolean)?'All layers locked':'Roll unlocked layers'
  body=s.held.every(Boolean)?'Unlock one layer to roll it. Unlock all layers to start a new sound.':'∞ changes only unlocked layers. Off layers stay off. Family, Next ∞ and Link resume when all layer locks are open.'
  idea='The base seed, mixer, macros and FX stay put. Undo reverses the entire roll.'
 }
 if(partial&&topic==='NEXT')body='Layer locks keep the current switches. Open all layer locks to use Next ∞ again.'
 if(topic==='PIN'&&partial)body='Locked · '+s.held.flatMap((v,i)=>v?['L'+(i+1)]:[]).join(' + ')+'. '+(s.held.every(Boolean)?'Unlock a layer to roll again.':'Press ∞ to change only unlocked layers. Unlock all layers to restore full rolls.')
 const i=knobs.findIndex(n=>n.ctrl.getAttribute('aria-label')===topic)
 if(topic==='LOCK'&&lockTopic){
  const name=labels[lockTopic],held=s.locks[lockTopic]
  title=name+(held?' is locked':' is unlocked')
  body=held?name+' stays fixed during ∞ and group rolls. Manual edits still work. Click the gold lock to unlock.':'Lock '+name+' to keep its value during ∞ and group rolls. Click the padlock again to unlock.'
 }
 $('.folio b').textContent=group
 $('.folio span').textContent=i>=0?topic+'   '+fmt(i):topic==='AB'?'TAKE  '+letter(side):topic==='LOCK'&&lockTopic?labels[lockTopic]+' '+(s.locks[lockTopic]?'LOCKED':'OPEN'):''
 $('.book h2').textContent=title
 $('.reading p').textContent=expert?(detailFor(i)||body):topic==='CHAOS'&&s.classicChaos?'This sound uses the original Chaos response. Adjust Chaos to use the new motion. Undo returns to the original.':body
 $('.depthMode').textContent=expert?'Basics':'Expert'
 set($('.depthMode'),expert)
 $('.reading aside p').textContent=idea
 $('.format').textContent=compact?'Expand':'Split'
}
function bookMode(open){
 book.hidden=!open
 $('.glass').classList.toggle('split',open&&compact)
 for(const n of all('.sources,.modes,.midiPair'))n.inert=open&&!compact
 set($('#help'),open)
 if(open){hideTip();showLesson()}
 viewW=canvas.clientWidth;viewH=canvas.clientHeight;fitMeters();syncScope();paint()
}
$('.depthMode').onclick=()=>{expert=!expert;store('expert',expert);showLesson()}
$('.shut').onclick=()=>bookMode(false)
$('.format').onclick=()=>{compact=!compact;store('compact',compact);bookMode(true)}
$('.manual').onclick=()=>openGuide()
for(const logo of all('.brand,footer .maker'))logo.onclick=()=>openGuide('#aboutTab')
$('#help').onclick=()=>{
 if(book.hidden)compact=getPref('compact',false)
 bookMode(book.hidden)
}
document.addEventListener('keydown',e=>{if(e.key==='Escape'&&!book.hidden&&shade.hidden&&skinMenu.hidden&&!e.defaultPrevented&&e.target!==input)bookMode(false)})
function inspectControl(e){
 if(book.hidden||!shade.hidden||book.contains(e.target)||(e.type==='pointerover'&&e.buttons))return
 const b=e.target.closest('button,input,select,.ctrl,.midiWheel')
 if(!b)return
 const k=b.id==='freeze'?'PAUSE':b.matches('.modes button')?'VIEW':b.matches('.source')?'DISPLAY':b.id==='zoom'?'ZOOM':b.id==='pitchBend'?'PITCH':b.id==='modWheel'?'MOD':b.matches('#skin,.tabs button')?'SKIN':b.matches('.ctrl')?b.getAttribute('aria-label'):b.matches('.lock')?'LOCK':b.matches('.linked')?'LINK':b.matches('.layerHold')?'PIN':b.matches('.strip .local')?'ARROW':b.matches('.auto')?'NEXT':b.matches('.strip *')?'LAYER':b.matches('.mac .local,.fx .local')?'GROUP':({sat:'SAT',A:'AB',B:'AB',takes:'AB',undo:'UNDO',redo:'UNDO',library:'BANK',unfilter:'BROWSE',prev:'BROWSE',next:'BROWSE',write:'SAVE',overwrite:'UPDATE',shuffle:'BROWSE',blend:'BLEND',family:'FAMILY',sync:'SYNC',seed:'SEED',copy:'SEED',paste:'SEED',keepFX:'SEED',loadSeed:'SEED'})[b.id]
 if(k==='LOCK'){lockTopic=Number(b.dataset.knob);showLesson(k)}
 else if(k&&lessons[k]&&k!==topic)showLesson(k)
}
for(const ev of ['pointerover','pointerdown','focusin','click'])deck.addEventListener(ev,inspectControl,true)
function hint(b,t){
 b.removeAttribute('title');b.dataset.hint=t
 b.setAttribute('aria-description',t)
 if(!b.textContent.trim()&&!b.hasAttribute('aria-label'))b.setAttribute('aria-label',t)
}
function historyStatus(){
 for(const op of ['undo','redo']){
  const b=$('#'+op),v=s[op+'Label'],action=op==='undo'?'Undo':'Redo'
  b.disabled=!v
  const t=v?action+' '+v+' in '+letter(side):'Nothing to '+op+' in '+letter(side)
  hint(b,t);b.setAttribute('aria-label',t)
 }
}
const fxbar=$('.fx .bar')
const sat=btn(fxbar,'led','',()=>order(async()=>{
 const amount=s.v[7]?0:s.lastDrive||.25
 await invoke('control',['set',7,amount]);receive(await send('state'),true)
 message(amount?'Saturation on · '+fmt(7):'Saturation off')
}))
sat.id='sat'
fxbar.insertBefore(sat,fxbar.children[1])
function driveStatus(){
 const on=s.v[7]>0
 set(sat,on);sat.textContent=on?'SAT ON':'SAT OFF'
 hint(sat,on?'Turn off saturation. Restore this amount with a second click.':'Restore Drive at '+fmt(7,s.lastDrive||.25)+'. FX Roll can change it unless held.')
 if(tabs.children.length)tabs.lastChild.innerHTML='EFFECTS<small>SAT '+(on?'ON':'OFF')+'</small>'
 for(let j=0;j<3;j++){
  const v=s.variations?.[j]
  strips[j].p.classList.toggle('varied',!!v&&v!=='-1')
  hint(strips[j].local,(v&&v!=='-1'?'Dot = local variation '+v+'. ':'')+(s.held[j]?'Unlock this layer to roll it.':!s.on[j]?'Switch this layer on to roll it.':'New engine, tone, filters and envelope for this layer only. Keeps volume and pan.'))
 }
 for(const [j,id] of ['A','B'].entries()){
  const k=quickPair()[j],t=slots[k]
  hint($('#'+id),t?slotName(k):'Duplicate the active sound into '+letter(k))
  $('#'+id).classList.toggle('changed',!!t?.dirty)
 }
 hint($('#takes'),'Takes · Compare, duplicate, pin or build a new sound')
}
const helpText=[
 ['Set the output level','Adjust the final level. This does not change how hard the sound hits Drive.','Match levels before comparing sounds. Double-click to reset.'],
 ['Shape the attack','Bright adds definition to the attack and opens up the tone. Each engine reacts differently.','Try a short note and listen for the leading edge.'],
 ['Add harmonic colour','This macro differs from the Texture engine. It brings out overtones and gives layer two more weight. It can push an active Drive harder.','Listen with L2 on and off, then add a little Drive.'],
 ['Add movement','Wobble moves filters and timbre and adds drift to echoes. Lock Wobble to keep its value during rolls.','Sustain a chord and raise it slowly.'],
 ['Widen the voices','Unison spreads voices in pitch. High settings can add voices to some engines.','Compare a single note with a full chord.'],
 null,
 ['Shape stereo width','100% keeps the base width. Turn left to narrow the sound or right to widen it.','Check at 0% to hear the mono sum. Double-click to return to 100%.'],
 null,
 ['Size the space','Room controls the size of the reverb space. Reverb sets how much you hear.','Raise Reverb before adjusting Room.'],
 ['Darken the tail','Damp softens the highs in the reverb decay. It does not filter the original note.','Try a short, bright note with Reverb turned up.'],
 ['Add a sense of space','Reverb adds a diffuse tail after the note. Zero closes the send.','Set a comfortable amount, then adjust Room and Damp.'],
 ['Space the repeats','Time sets the delay interval. With Sync on, values follow the host tempo.','Turn Delay up first. Compare straight and dotted eighth notes.'],
 ['Repeat the echo','Feedback sends part of the echo back to the delay. More feedback makes the repeats last longer.','Raise it gradually and listen between notes.'],
 ['Blend in echoes','Delay adds discrete repeats. Drive also colours the feedback path.','Start with low Feedback so you can hear the timing.'],
 ['Set the chorus speed','Rate controls how quickly the chorus moves. Sync uses musical divisions.','Turn up Chorus and Depth before setting the speed.'],
 ['Set the chorus depth','Depth controls how far the chorus sweeps. It works together with Rate.','Use a slow rate and increase Depth until the pitch starts to move.'],
 ['Thicken the sound','Chorus blends in slightly shifted copies of the sound. Zero closes the mix.','Listen to a sustained note and compare the width.'],
 ['Add a moving sweep','Phaser mixes in moving notches in the spectrum. Wobble and Chaos affect their motion.','Try a harmonically rich sound and hold a note.'],
 ['Balance the layer','Volume changes this layer before the common effects. Muting the layer keeps its settings.','Bring it up from zero while the other layers play.'],
 ['Place the layer','Pan moves this layer left or right before the shared effects.','Double-click to centre it.'],
 ['Soften the onset','Attack sets how gradually a note starts. A layer roll replaces this value.','Play short notes and increase the attack.'],
 ['Lengthen the ending','Release controls the fade after you lift a key. Effects can still ring afterwards.','Lower Reverb and Delay to hear the envelope.'],
 ['Soften high frequencies','The low-pass filter removes highs as you turn it down.','Sweep down slowly until the layer sits behind the others.'],
 ['Clear the low end','The high-pass filter removes lows as you turn it up.','Raise it on upper layers to leave room for the bass.']
]
knobs.forEach(({ctrl},i)=>{
 const title=ctrl.getAttribute('aria-label'),k=i<18?i:18+(i-18)%6
 if(helpText[k])lessons[title]=[i<5?'Macros':i<18?'Effects':title.split(' ')[0],...helpText[k]]
 const a=lessons[title]
 hint(ctrl,a[2])
})
for(const el of all('[title]'))hint(el,el.title)

hint($('#seed'),'Enter 0–999999999. Load the base sound or choose Keep my FX. Esc cancels.')
hint($('#freeze'),'Pause or resume the graph. The wheels and audio stay live.')
hint($('#sync'),'Sync delay Time, chorus Rate and some engine motion to host tempo.')
hint($('#zoom'),'Resize the panel without changing your sound.')
hint($('#skin'),'Switch layouts. Use arrows to explore, Enter to select and Escape to close.')

for(const b of all('.on'))hint(b,'Switch this layer on or off now. The last active layer must stay on.')

for(const b of all('.bar .local'))hint(b,'Roll only the unlocked knobs in this group.')
for(const [i,b] of sources.entries())hint(b,i?'Inspect layer '+i+' before effects. This does not solo it.':'View the final mix after effects and master.')

tips=!!getPref('tips',true)
const preferred=getPref('layout',0)
layout([0,1,2,3].includes(preferred)?preferred:0)
resize()
deck.inert=true
order(async()=>{
 receive(await send('state'),true)
 deck.inert=false
 // Keep knob edits and rolls responsive during the initial directory walk.
 scan().catch(()=>message('Library unavailable. Open it to try again.'))
})
