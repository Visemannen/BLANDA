const statusLine = document.querySelector('#status');
const tracks = document.querySelector('#tracks');
const previous = document.querySelector('#previous');
const mix = document.querySelector('#mix');
const pages = [clips.slice(0,4)];
let page = 0, active, dispose = [];

function shuffled(list) {
  const result = list.slice();
  for (let i=result.length-1; i>0; --i) {
    const j = Math.floor(Math.random()*(i+1));
    [result[i], result[j]] = [result[j], result[i]];
  }
  return result;
}

// Each set pairs a low or percussive sound, a lead, keys or pluck, and a sustained or wild sound.
function cycle(first) {
  const groups = [0,1,2,3].map(group => shuffled(clips.filter(c => c.group===group && !first.includes(c))));
  if (!first.length) {
    const last = pages.at(-1);
    for (const group of groups)
      if (last.includes(group[0])) [group[0], group[1]] = [group[1], group[0]];
  }
  for (let i=0; i<groups[0].length; i++) pages.push(shuffled(groups.map(g => g[i])));
}
cycle(pages[0]);

function clock(seconds) { return '0:' + String(Math.floor(seconds)).padStart(2, '0'); }

function addClip(clip) {
  const track = document.createElement('div');
  track.className = 'track';
  track.innerHTML = '<button class="play" type="button">▶</button><div class="voice"><div class="name"></div><div class="engines"></div></div>' +
    '<div class="wave"><svg viewBox="0 0 640 100" preserveAspectRatio="none" aria-hidden="true"></svg>' +
    '<input type="range" min="0" max="1000" step="1" value="0"></div>' +
    '<span class="time"></span><div class="motion"><span>WOBBLE</span><b></b><div></div></div>' +
    '<button type="button" class="seed"><span>BASE SEED</span><strong></strong><svg width="16" height="17" viewBox="0 0 16 17" fill="none" stroke="currentColor" stroke-width="1.4" aria-hidden="true"><rect x="5" y="5" width="9" height="10" rx="1"/><path d="M3 11H2V2h9v1"/></svg></button>';
  tracks.append(track);
  const el = s => track.querySelector(s);
  el('.name').textContent = clip.name;
  for (const engine of clip.engines) {
    const tag = document.createElement('span');
    tag.textContent = engine;
    el('.engines').append(tag);
  }
  el('.motion b').textContent = clip.wobble+'%';
  el('.motion').style.setProperty('--value',clip.wobble+'%');
  const btn = el('.play'), copy = el('.seed'), slider = el('input');
  const audio = new Audio();
  audio.preload = 'none';
  let pending = 0;
  dispose.push(() => {
    audio.onpause = audio.onplay = audio.ontimeupdate = audio.onloadedmetadata = audio.onended = null;
    audio.pause();
    if (audio.hasAttribute('src')) { audio.removeAttribute('src'); audio.load(); }
  });
  const bars = clip.levels.map((level, i) => {
    const bar = document.createElementNS('http://www.w3.org/2000/svg', 'rect');
    const height = Math.max(4,level);
    for(const [k,v] of Object.entries({x:i*5,y:50-height/2,width:3,height,rx:1.5})) bar.setAttribute(k,v);
    el('svg').append(bar);
    return bar;
  });
  const update = () => {
    const duration = audio.duration || clip.seconds;
    const time = pending || audio.currentTime;
    const fraction = time / duration;
    slider.value = Math.round(fraction * 1000);
    el('.time').textContent = clock(time || duration);
    slider.setAttribute('aria-valuetext', clock(time)+' of '+clock(duration));
    bars.forEach((bar,i) => bar.classList.toggle('lit',i < fraction*bars.length));
  };
  const display = playing => {
    btn.textContent = playing ? 'Ⅱ' : '▶';
    btn.setAttribute('aria-label',(playing ? 'Pause ' : 'Play ')+clip.name);
    track.classList.toggle('playing',playing);
  };
  display(false);
  update();
  audio.onloadedmetadata = () => {
    if(pending) { audio.currentTime = pending; pending=0; }
    update();
  };
  audio.ontimeupdate = update;
  audio.onpause = () => display(false);
  audio.onended = () => { audio.currentTime=0; display(false); update(); };
  audio.onplay = () => display(!audio.paused);
  slider.setAttribute('aria-label','Seek in '+clip.name);
  slider.oninput = () => {
    if(Number.isFinite(audio.duration)) audio.currentTime = audio.duration * slider.value / 1000;
    else pending = clip.seconds * slider.value / 1000;
    update();
  };
  btn.onclick = async () => {
    if(!audio.paused) { audio.pause(); return; }
    if(active && active !== audio) { active.pause(); active.currentTime=0; }
    active=audio;
    if (!audio.hasAttribute('src')) audio.src='sounds/'+clip.seed+'.mp3';
    try { await audio.play(); }
    catch (error) {
      if(track.isConnected && active===audio && error.name!=='AbortError')
        statusLine.textContent='Audio could not start. Press Play to try again.';
    }
  };
  const number=el('.seed strong');
  number.textContent=clip.seed;
  copy.setAttribute('aria-label','Copy '+clip.name+' seed '+clip.seed);
  copy.onclick = async () => {
    try {
      await navigator.clipboard.writeText(clip.seed);
      if(!track.isConnected) return;
      el('.seed span').textContent='COPIED';
      statusLine.textContent=clip.name+' seed copied. Paste '+clip.seed+' into Base seed in BLANDA.';
    } catch {
      if(!track.isConnected) return;
      const selection = window.getSelection(), range = document.createRange();
      range.selectNodeContents(number); selection.removeAllRanges(); selection.addRange(range);
      statusLine.textContent='Seed selected. Copy '+clip.seed+' from the highlighted number.';
    }
  };
}

function show() {
  dispose.forEach(stop=>stop());
  dispose=[];
  active=null;
  tracks.replaceChildren();
  pages[page].forEach(addClip);
  previous.disabled = page===0;
  const n=String(page%25+1).padStart(2,'0');
  document.querySelector('#set').textContent=n+' / 25';
  statusLine.textContent=pages[page].map(c=>c.name).join(' · ');
}
previous.onclick=()=>{ if(page>0) { page--; show(); } };
mix.onclick=()=>{
  if (page+1===pages.length) {
    cycle([]);
    if(pages.length>75) { pages.splice(0,25); page-=25; }
  }
  page++;
  show();
};
show();
mix.disabled=false;
