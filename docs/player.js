const statusLine = document.querySelector('#status');
let active;
function clock(seconds) { return '0:' + String(Math.floor(seconds)).padStart(2, '0'); }

for (const clip of clips) {
  const track = document.createElement('div');
  track.className = 'track';
  track.innerHTML = '<button class="play" type="button">▶</button><div class="name"></div>' +
    '<div class="wave"><svg viewBox="0 0 640 100" preserveAspectRatio="none" aria-hidden="true"></svg>' +
    '<input type="range" min="0" max="1000" step="1" value="0"></div>' +
    '<span class="time"></span><button type="button" class="seed"></button>';
  document.querySelector('#tracks').append(track);
  const el = s => track.querySelector(s);
  el('.name').textContent = clip.name;
  const btn = el('.play'), copy = el('.seed'), slider = el('input');
  const audio = new Audio();
  audio.preload = 'metadata';
  const bars = clip.levels.map((level, i) => {
    const bar = document.createElementNS('http://www.w3.org/2000/svg', 'rect');
    const height = Math.max(4,level);
    for(const [k,v] of Object.entries({x:i*5,y:50-height/2,width:3,height,rx:1.5,fill:'#898073'})) bar.setAttribute(k,v);
    el('svg').append(bar);
    return bar;
  });
  const update = () => {
    const fraction = audio.currentTime / audio.duration || 0;
    slider.value = Math.round(fraction * 1000);
    el('.time').textContent = clock(audio.currentTime || audio.duration || 0);
    slider.setAttribute('aria-valuetext', clock(audio.currentTime)+' of '+clock(audio.duration || 0));
    bars.forEach((bar,i) => bar.setAttribute('fill', i < fraction*bars.length ? '#ffca88' : '#898073'));
  };
  const display = playing => {
    btn.textContent = playing ? 'Ⅱ' : '▶';
    btn.setAttribute('aria-label',(playing ? 'Pause ' : 'Play ')+clip.name);
    track.classList.toggle('playing',playing);
  };
  display(false);
  audio.onloadedmetadata = audio.ontimeupdate = update;
  audio.onpause = () => display(false);
  audio.onended = () => { audio.currentTime=0; display(false); update(); };
  audio.onplay = () => display(true);
  slider.setAttribute('aria-label','Seek in '+clip.name);
  slider.oninput = () => { if(Number.isFinite(audio.duration)) audio.currentTime = audio.duration * slider.value / 1000; };
  btn.onclick = async () => {
    if(!audio.paused) { audio.pause(); return; }
    if(active && active !== audio) { active.pause(); active.currentTime=0; }
    active=audio;
    try { await audio.play(); }
    catch { statusLine.textContent='Audio could not start. Try opening the page in a different browser.'; }
  };
  copy.innerHTML = clip.seed+'<span>Copy</span>';
  copy.setAttribute('aria-label','Copy '+clip.name+' seed '+clip.seed);
  copy.onclick = async () => {
    try {
      await navigator.clipboard.writeText(clip.seed);
      statusLine.textContent=clip.name+' seed copied. Paste '+clip.seed+' into Base seed in BLANDA.';
    } catch {
      const selection = window.getSelection(), range = document.createRange();
      range.selectNodeContents(copy.firstChild); selection.removeAllRanges(); selection.addRange(range);
      statusLine.textContent='Seed selected. Press Ctrl+C to copy '+clip.seed+'.';
    }
  };
  audio.src=clip.file;
}