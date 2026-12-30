// The processor posts a single packed value only when MIDI changes.
// Move a pre-painted tread under a fixed light. No JS frame loop or parameter writes.
export function attachWheels(panel, backend) {
 const indicators = [...panel.querySelectorAll('.midiWheel')].map((element, index) => {
  const grip = element.querySelector('.tread')
  // A fixed two-pixel-per-unit surface keeps digit changes out of layout.
  const digits = element.querySelector('.wheelValue').getContext('2d')
  digits.font = '24px Consolas, monospace'
  digits.fillStyle = getComputedStyle(element).getPropertyValue('--lit').trim()
  digits.textAlign = 'center'
  digits.textBaseline = 'middle'
  let previous, lastLabel
  return value => {
   if (value === previous) return
   const travel = index ? value / 127 : value / 16383
   const semitones = (value - 8192) / 4096
   const number = Math.abs(semitones) < .005 ? '0.00'
    : (semitones > 0 ? '+' : '−') + Math.abs(semitones).toFixed(2)
   const label = index ? String(value) : number
   grip.style.transform = 'translate3d(0,' + ((.5 - travel) * 54).toFixed(3) + 'px,0)'
   if (label !== lastLabel) {
    digits.clearRect(0,0,76,28)
    digits.fillText(label,38,14)
    element.setAttribute('aria-valuetext', index ? label + ' of 127' : label + ' semitones')
    lastLabel = label
   }
   element.setAttribute('aria-valuenow', index ? label : String(semitones))
   previous = value
  }
 })
 indicators[0](8192)
 indicators[1](0)
 function update(packed) {
  indicators[0](packed & 16383)
  indicators[1](packed >>> 14)
  panel.classList.add('receiving')
 }
 backend.addEventListener('midiWheels', update)
}
