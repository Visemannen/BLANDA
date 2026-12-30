// Offline orthographic rendering of the two read-only MIDI wheels.
// Run from the project root with node ui/render-wheel.mjs after Vite.
import {writeFileSync} from 'node:fs'
import {deflateSync} from 'node:zlib'

const output = new URL('./dist/wheel.png', import.meta.url)
const scale = 4
const columns=13, rows=10, frames=129
const width=22*scale, height=67*scale
const stride=width*columns+1
const data=Buffer.alloc(stride*height*rows)
const sq=x=>x*x, bell=x=>Math.exp(-x*x)
const clamp=x=>Math.min(1,Math.max(x,0))
function ramp(a,b,x){
 const u=clamp((x-a)/(b-a))
 return u*u*(3-2*u)
}
const R=36, travel=Math.asin(27/(R-2.25))
// Radial displacement in wheel coordinates. Its derivatives determine how
// the rim, raised edges and finger recess catch the light.
function profile(x,arc){
 const side=Math.abs(x), s=Math.abs(arc)
 const end=1-ramp(6.7,10.2,side)
 const shoulder=Math.max(0,side-8.3)/2.76
 const edge=1.94*(Math.sqrt(1-shoulder*shoulder)-1)
 const finger=2.1*bell(s/6.4)
 const lip=1.20*bell((s-9.15)/2.07)
 const ridge=s+0.009*x*x
 const v=Math.cos((ridge-13.6)*Math.PI*2/4.65)*.5+.5
 const knurl=.54*(v*v-.37)*ramp(10.55,12.95,s)
 return edge+end*(-finger+lip+knurl-.42*sq(x/11))+ .22*bell((side-9.59)/.51)
}
// Evaluate the light reflected toward the viewer by the visible face.
// Wide overhead diffuser, studio fill and two narrower edge lights.
function shade(x,y,arc,angle,dy,dx){
 const nx=-dx, ny=Math.sin(angle)-dy*Math.cos(angle), nz=Math.cos(angle)+dy*Math.sin(angle)
 const len=Math.hypot(nx,ny,nz)
 const u=nx/len,v=ny/len,w=nz/len
 const rx=2*u*w,ry=2*v*w,rz=2*w*w-1
 const a=Math.abs(arc), b=Math.abs(x)
 const contact=bell(arc/17)*bell(x/7)
 const side=ramp(8,10,b)
 const soften=1-.23*contact
 const window=bell((ry+.67)/(.33*soften))*bell((rx+.29)/.58)*ramp(-.46,.65,rz)
 const strip=bell((rx+.77)/.22)*bell((ry+.24)/.78)*ramp(-.5,.4,rz)
 const rim=bell((rx-.91)/.19)*bell((ry-.12)/.74)*ramp(-.66,.25,rz)
 const fill=bell((ry-.73)/.34)*bell((rx-.2)/.71)*ramp(-.22,.55,rz)
 const key=bell((ry+.63)/.11)*bell((rx+.14)/.56)*ramp(-.1,.64,rz)
 const overhead=clamp(-u*.26-v*.67+w*.63)
 const under=ramp(35,21,Math.abs(y))*ramp(11,10,b)
 const occ=1-.29*bell((a-6)/2.9)-.15*bell((a-11.35)/1.4)
 const edgePolish=bell((a-9.3)/1.3)+side*.38
 const sheen=1+.64*edgePolish+.30*contact
 let value=19+23*overhead+4*contact
 value+=sheen*(window*51+strip*101+rim*58+fill*28)
 value=(value+key*20+bell((b-9.62)/.22)*(27+20*Math.sin(angle*5.45)))*occ
 // Fine satin finish. The rubbed areas are smoother at the two thumb stops.
 const grain= Math.sin(arc*6.37+Math.sin(x*3.4)) * Math.sin(x*14.19-arc*12.01)
 const wear= Math.sin(arc*2.7+x*.76)+Math.cos(x*1.72+arc*.98)
 value+=(grain+wear*1.3+4*bell((a-9.1)/1.02)*Math.sin(arc*10+x*.2))*(1+.5*edgePolish)
 const rub=bell((a-9.15)/1.82)+.52*bell((b-9.58)/.51)
 const fine=Math.sin(83*arc+14.1*x)*Math.sin(17.2*arc-27.4*x)
 value+=(rub+.25)*(fine*9+3*Math.sin(arc*27.34+2.6*x)+2*Math.cos(x*16+arc*2))
 for(const [ac,xc] of [[8.9,3.8],[9.6,-5.7],[-8.8,-1.3]]){
  value+=22*bell((arc-ac+(x-xc)*.23)/.092)*bell((x-xc)/1.14)
 }
 const saddle=Math.hypot(Math.max(0,b-5.8),arc)
 if(saddle<2.08){
  const inset=ramp(2.06,1.72,saddle)
  value=value*(1-inset)+inset*(9+43*ramp(1.48,1.9,saddle)*ramp(-1.7,1.7,arc))
 }
 value*=.30+.7*under
 // Palette entries 128..255 let the chosen inlay colour show through.
 const glass=ramp(1.65,1.31,saddle)
 const trans=glass*(.80+.20*clamp(w))*(.93+.07*under)*(.98-.22*ramp(4.7,7.25,b))
 return [value,trans,clamp(.40-.285*arc+.27*bell((arc+.76)/.19)+.13*window-.06*x/7)]
}
// Scan the projected surface from above, keeping the nearest sample where
// the raised edges occlude the adjacent valleys. Average subpixels at the end.
function render(frame){
 const rotation=(1-frame/64)*travel
 const n=2, ss=scale*n
 const line=new Float64Array(height*n*4)
 const rgb=new Float64Array(height*3)
 const offset=1+(frame%columns)*width+Math.floor(frame/columns)*height*stride
 for(let ix=0;ix<width;ix++){
  rgb.fill(0)
  for(let sub=0;sub<n;sub++){
   line.fill(0)
   const x=(ix+(sub+.5)/n)/scale-11
   const dot=arc=>profile(x,arc)
   let prev=0
   for(let j=-Math.ceil(1.48*R*ss*1.8);j<=Math.ceil(1.48*R*ss*1.8);j++){
    const angle=j/(R*ss*1.8)
    const arc=(angle-rotation)*R
    const radius=R+dot(arc)
    const coord=(radius*Math.sin(angle)+33.5)*ss
    const i=Math.round(coord)
    const start=Math.max(0,prev)
    prev=i
    if(i<=start||start>=height*n)continue
    for(let k=start;k<Math.min(i,height*n);k++){
     const y=(k+.5)/ss-33.5
     const a=angle+(k+.5-coord)/(ss*R)
     const s=(a-rotation)*R
     const z=radius*Math.cos(a)
     if(z<=line[4*k])continue
     const dx=(profile(x+.016,s)-profile(x-.016,s))/.032
     const dy=(dot(s+.016)-dot(s-.016))/.032
     const [level,tint,gloss]=shade(x,y,s,a,dy,dx)
     line[4*k]=z
     line[4*k+1]=level
     line[4*k+2]=tint
     line[4*k+3]=gloss
    }
   }
   for(let k=0;k<height*n;k++)for(let c=0;c<3;c++)
    rgb[3*Math.floor(k/n)+c]+=line[4*k+c+1]/(n*n)
  }
  for(let k=0;k<height;k++){
   const [level,tint,gloss]=[rgb[k*3],rgb[k*3+1],rgb[k*3+2]]
   data[offset+ix+k*stride]=tint<.03?Math.round(Math.min(126,level*.7)):
    128+Math.round(15*tint)*8+Math.round(gloss*7)
  }
 }
}
const palette=Buffer.alloc(768),opacity=Buffer.alloc(256,255)
for(let i=0;i<256;i++){
 const lens=i>=128
 const x=lens?[8,12,16,20,45,165,235,255][i%8]:i/.7
 for(let c=0;c<3;c++)palette[i*3+c]=Math.min(255,Math.round(x*[1.024,1,.955][c]))
 if(lens)opacity[i]=Math.round(255*(1-(Math.floor((i-128)/8)/15)*[.70,.82,.92,.99,.99,.90,.75,.53][i%8]))
}
function be(x){const b=Buffer.alloc(4);b.writeUInt32BE(x);return b}
function chunk(type,payload){
 const bytes=Buffer.concat([Buffer.from(type),payload])
 let crc=-1
 for(const value of bytes){
  crc^=value
  for(let b=0;b<8;b++)crc=(crc>>>1)^((crc&1)?0xedb88320:0)
 }
 return Buffer.concat([be(payload.length),bytes,be((~crc)>>>0)])
}
for(let i=0;i<frames;i++)render(i)
writeFileSync(output,Buffer.concat([Buffer.from('89504e470d0a1a0a','hex'),
 chunk('IHDR',Buffer.concat([be(width*columns),be(height*rows),Buffer.from([8,3,0,0,0])])),
 chunk('PLTE',palette),chunk('tRNS',opacity),chunk('IDAT',deflateSync(data,{level:9})),chunk('IEND',Buffer.alloc(0))]))
