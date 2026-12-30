import chapters from './guide.json'

const names = {
 BLEND:'∞ BLANDA',BANK:'Library',AB:'Takes',FAMILY:'Family',NEXT:'Next ∞',SEED:'Base seed',
 ARROW:'Layer roll',LAYER:'Layers',PIN:'Layer locks',GROUP:'Group roll',LOCK:'Knob locks',
 DRIVE:'Drive',SAT:'SAT',SYNC:'Sync',CHAOS:'Chaos',DISPLAY:'Sources',LINK:'Link',SAVE:'Save',
 BROWSE:'Browse',UPDATE:'Update',UNDO:'Undo & redo',VIEW:'Views',PAUSE:'Pause',
 PITCH:'Pitch bend',MOD:'Modulation',SKIN:'Layout',ZOOM:'Zoom'
}
const searchable = chapters.map(([title,,rows,tip,links]) =>
 [title,...rows.flat(),tip,...links.map(k=>names[k])].join(' ').toLowerCase())

export function mountGuide(panel, openLesson) {
 panel.innerHTML = `
  <div class="guideTools">
   <input type="search" aria-label="Search guide" placeholder="Search chapters and controls…" autocomplete="off" spellcheck="false">
   <span role="status"></span><button id="tips"></button>
  </div>
  <div class="chapters">
   <nav class="topics" aria-label="Guide chapters"></nav>
   <article tabindex="0" aria-label="Guide text"></article>
  </div>`
 const search = panel.querySelector('input'), status = panel.querySelector('[role=status]')
 const list = panel.querySelector('nav'), page = panel.querySelector('article')
 let current, terms
 function add(parent, type, text, className='') {
  const item = document.createElement(type)
  item.className = className
  item.textContent = text
  parent.append(item)
  return item
 }
 function paragraph(parent, type, text) {
  const block = add(parent,type,'')
  const lower = text.toLowerCase()
  let offset = 0
  while (offset < text.length) {
   const matches = terms.map(term=>[lower.indexOf(term,offset),term]).filter(([i])=>i>=0)
   if (!matches.length) break
   const [start,term] = matches.sort(([a],[b])=>a-b)[0]
   block.append(text.slice(offset,start))
   offset = start + term.length
   add(block,'mark',text.slice(start,offset))
  }
  block.append(text.slice(offset))
 }
 function read(i) {
  current = i
  buttons.forEach((b,j)=>b.setAttribute('aria-current',String(i===j)))
  page.replaceChildren()
  page.scrollTop = 0
  if (i<0) {
   add(page,'h2','No matching chapters')
   add(page,'p','Try a shorter term, such as “pitch”, “seed” or “lock”. Press Esc to clear the search.')
   return
  }
  const [title,,rows,tip,links] = chapters[i]
  add(page,'b','CHAPTER '+String(i+1).padStart(2,'0')+' / '+chapters.length,'chapterNo')
  paragraph(page,'h2',title)
  const actions = add(page,'div','','guideLinks')
  add(actions,'span','Open help')
  for (const key of links) add(actions,'button',names[key]).onclick = ()=>openLesson(key)
  for(const [name,body] of rows){
   paragraph(page,'h3',name)
   paragraph(page,'p',body)
  }
  const exercise = add(page,'aside','','exercise')
  add(exercise,'b','TRY THIS')
  paragraph(exercise,'p',tip)
 }
 const buttons = chapters.map(([title],i)=>{
  const b = add(list,'button','')
  add(b,'span',String(i+1).padStart(2,'0'))
  b.append(title)
  b.onclick = ()=>read(i)
  return b
 })
 function filter() {
  terms = search.value.toLowerCase().split(/\s+/).filter(Boolean)
  buttons.forEach((b,i)=>b.hidden = !terms.every(term=>searchable[i].includes(term)))
  const n = buttons.filter(b=>!b.hidden).length
  status.textContent = n+' chapter'+(n===1?'':'s')
  // Prefer a section heading over an incidental mention elsewhere.
  const heading = chapters.findIndex(([title,,rows],i)=>!buttons[i].hidden &&
   terms.every(term=>[title,...rows.map(row=>row[0])].join(' ').toLowerCase().includes(term)))
  read(heading<0 ? buttons.findIndex(b=>!b.hidden) : heading)
  list.scrollTop = 0
  buttons[current]?.scrollIntoView({block:"nearest"})
 }
 search.oninput = filter
 panel.onkeydown = e=>{
  if(e.key==='Escape' && search.value){
   e.preventDefault()
   e.stopPropagation()
   search.value = ''
   filter()
   search.focus()
  } else if (e.target===search && e.key==='Enter' && current>=0){
   e.preventDefault()
   page.focus()
  } else if ((e.target===search || list.contains(e.target)) && ['ArrowDown','ArrowUp'].includes(e.key) && current>=0) {
   e.preventDefault()
   const visible = buttons.filter(b=>!b.hidden)
   const pos = visible.indexOf(buttons[current])
   const next = e.target===search ? pos : (pos+(e.key==='ArrowDown'?1:-1)+visible.length)%visible.length
   visible[next].focus()
   visible[next].click()
  }
 }
 filter()
}
