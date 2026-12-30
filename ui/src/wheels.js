// One pre-rendered sheet for both wheels. Only the translucent inlay is
// coloured at runtime. No scene lighting or geometry in the audio processor.
const sheet = new Image()
sheet.src = './wheel.png'
const reduced = matchMedia('(prefers-reduced-motion: reduce)')

export function attachWheels(panel, backend) {
 const indicators = [...panel.querySelectorAll('.midiWheel')].map((element, index) => {
  const grip = element.querySelector('.tread').getContext('2d',{alpha:false})
  const digits = element.querySelector('.wheelValue').getContext('2d')
  const colour = getComputedStyle(element).getPropertyValue('--lit').trim()
  let previous, lastLabel, lastFrame = -1, target, from, since
  let pending = 0
  let drag = null, pitchHeld = false
  const max = index ? 127 : 16383
  function play(raw) {
   const value = Math.max(0, Math.min(max, Math.round(raw)))
   if (value === previous) return
   if (!index) pitchHeld = true
   setValue(value)
   backend.emitEvent('playWheel', {type:index ? 'mod' : 'pitch', value})
  }
  function finish() {
   const id = drag?.id
   drag = null
   if (id !== undefined && element.hasPointerCapture(id)) element.releasePointerCapture(id)
   if (pitchHeld) {
    pitchHeld = false
    setValue(8192)
    backend.emitEvent('playWheel', {type:'release', value:8192})
   }
  }
  element.onpointerdown = e=>{
   if (drag || e.button !== 0) return
   e.preventDefault()
   element.focus({preventScroll:true})
   element.setPointerCapture(e.pointerId)
   const distance = Math.max(88, element.getBoundingClientRect().height)
   drag = {id:e.pointerId, y:e.clientY, position:previous, sensitivity:max/distance}
  }
  element.onpointermove = e=>{
   if (drag?.id !== e.pointerId) return
   if (!(e.buttons & 1)) return finish()
   const delta = (drag.y-e.clientY)*drag.sensitivity*(e.shiftKey ? .1 : 1)
   drag.y = e.clientY
   drag.position = Math.max(0, Math.min(max, drag.position+delta))
   play(drag.position)
  }
  element.onpointerup = element.onpointercancel = element.onlostpointercapture = e=>{
   if (drag?.id === e.pointerId) finish()
  }
  if (index) element.ondblclick = ()=>play(0)
  const steps = {ArrowUp:1,ArrowRight:1,ArrowDown:-1,ArrowLeft:-1}
  element.onkeydown = e=>{
   if (e.key==='Escape') return finish()
   if (drag || !(Object.hasOwn(steps,e.key) || e.key==='Home' || e.key==='End')) return
   e.preventDefault()
   const step = index ? 1 : e.shiftKey ? 41 : 410
   play(e.key==='Home' ? 0 : e.key==='End' ? max : previous+steps[e.key]*step)
  }
  element.onkeyup = e=>{
   if (!drag && (Object.hasOwn(steps,e.key) || e.key==='Home' || e.key==='End')) finish()
  }
  element.onblur = finish
  window.addEventListener('blur',finish)
  document.addEventListener('visibilitychange',()=>{if (document.hidden) finish()})

  function paint(frame) {
   if (frame === lastFrame || !sheet.complete || !sheet.naturalWidth) return
   const w = sheet.naturalWidth / 13, h = sheet.naturalHeight / 10
   const dw = grip.canvas.width, dh = grip.canvas.height
   grip.fillStyle = colour
   grip.fillRect(0,0,dw,dh)
   grip.drawImage(sheet, frame%13*w, Math.floor(frame/13)*h, w,h, 0,0,dw,dh)
   lastFrame = frame
  }
  function drawNumber() {
   digits.clearRect(0,0,38,14)
   digits.fillText(lastLabel,19,7)
  }
  function resize(scale) {
   const density = scale*devicePixelRatio > 2 ? 4 : 2
   if (digits.canvas.width === 38*density && digits.canvas.height === 14*density && grip.canvas.width === 22*density) return
   digits.canvas.width = 38*density
   digits.canvas.height = 14*density
   digits.scale(density,density)
   digits.font = '600 11.5px "Segoe UI",sans-serif'
   digits.fillStyle = colour
   digits.textAlign = 'center'
   digits.textBaseline = 'middle'
   grip.canvas.width = 22*density
   grip.canvas.height = 67*density
   grip.imageSmoothingQuality = 'low' // Exact 2:1 reduction at normal size.
   lastFrame = -1
   if (lastLabel !== undefined) drawNumber()
   if (target !== undefined) paint(target)
  }
  function still() {
   return reduced.matches || panel.inert || document.hidden ||
    document.getElementById('deck').hasAttribute('data-still') || !document.getElementById('shade').hidden
  }
  function animate(now) {
   pending = 0
   const t = still() ? 1 : Math.max(0,Math.min(1,(now-since)/74))
   const eased = t + .5*t*t*(1-t)
   paint(Math.round(from+(target-from)*eased))
   if (lastFrame !== target && sheet.naturalWidth) pending = requestAnimationFrame(animate)
  }
  function setValue(value) {
   if (value === previous) return
   const travel = index ? value / 127 : value / 16383
   const semitones = (value - 8192) / 4096
   const number = Math.abs(semitones) < .005 ? '0.00'
    : (semitones > 0 ? '+' : '−') + Math.abs(semitones).toFixed(2)
   const label = index ? String(value) : number
   if (label !== lastLabel) {
    lastLabel = label
    drawNumber()
    element.setAttribute('aria-valuetext', index ? label + ' of 127' : label + ' semitones')
   }
   element.setAttribute('aria-valuenow', index ? label : String(semitones))
   previous = value
   const next = Math.round(travel*128)
   if (next === target) return
   target = next
   if (drag || lastFrame < 0 || still() || Math.abs(target-lastFrame)<=1) {
    if (pending) cancelAnimationFrame(pending)
    pending = 0
    paint(target)
    return
   }
   from = lastFrame
   since = performance.now()
   if (!pending) pending = requestAnimationFrame(animate)
  }
  resize(1)
  setValue(index ? 0 : 8192)
  if (!sheet.complete) sheet.addEventListener('load',()=>paint(target),{once:true})
  return {setValue,resize}
 })
 backend.addEventListener('midiWheels', packed=>{
  indicators[0].setValue(packed & 16383)
  indicators[1].setValue(packed >>> 14)
 })
 return scale=>indicators.forEach(wheel=>wheel.resize(scale))
}
