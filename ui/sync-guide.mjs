// The offline manual, README and web guide share one set of instructions.
import { readFileSync, writeFileSync } from 'node:fs'

const file = name=>new URL(name,import.meta.url)
const read = name=>readFileSync(file(name),'utf8').replaceAll('\r\n','\n')
const chapters = JSON.parse(read('./src/guide.json'))
const html = s=>s.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;')
const md = s=>s.replaceAll('<','&lt;')
const mdBody = ['## Instrument guide','Open **? → Guide** in BLANDA to search these chapters and jump to a control.']
const web = ['<h2 id="instrument">Instrument guide</h2>','<p>Open <strong>? → Guide</strong> in BLANDA to search these chapters and jump to a control.</p>',
 '<ol class="contents">'+chapters.map(([name,id])=>'<li><a href="#'+id+'">'+html(name)+'</a></li>').join('')+'</ol>']

for (const [title,id,rows,exercise] of chapters) {
 mdBody.push('### '+title)
 web.push('<h2 id="'+id+'">'+html(title)+'</h2>')
 for (const [heading,text] of [...rows,['Try this',exercise]]) {
  mdBody.push('**'+md(heading)+'** — '+md(text))
  web.push('<p><strong>'+html(heading)+'</strong> — '+html(text)+'</p>')
 }
}
function sync(path,body,separator,end) {
 const original = read(path)
 const start = original.indexOf(body[0])
 const stop = original.indexOf(end,start)
 if (start<0 || stop<start) throw Error('Missing guide headings in '+path)
 const updated = original.slice(0,start)+body.join(separator)+separator+original.slice(stop)
 if (updated===original) return
 if (process.argv.includes('--check')) throw Error('Run node ui/sync-guide.mjs to update '+path)
 writeFileSync(file(path),updated)
}
sync('../README.md',mdBody,'\n\n','## What is new in BLANDA 2.0')
sync('../docs/guide.html',web,'\n','<h2>What is new in BLANDA 2.0</h2>')
