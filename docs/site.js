const looks = [
  [
    "Window Light",
    "Nine rounded blades soften the edges of small highlights."
  ],
  [
    "City Portrait",
    "Round highlights with a crisp edge and light corner shading."
  ],
  [
    "Balcony 22",
    "The wide 22 mm lens keeps more of the distant street in focus."
  ],
  [
    "Tele Velvet",
    "The 250 mm lens spreads highlights into soft discs with bright centers."
  ],
  [
    "Brass 50",
    "Seven blades give the smaller highlights a subtle polygonal edge."
  ],
  [
    "Blue Hour",
    "The Petzval lens produces large discs with soft edges and lower highlight gain."
  ],
  [
    "Vista 1.33×",
    "A mild 1.33× squeeze gives highlights a slight vertical stretch."
  ],
  [
    "Portrait 1.5×",
    "Soft edges and a 1.5× squeeze turn distant lights into ovals."
  ],
  [
    "Panorama 1.8×",
    "A 1.8× squeeze increases toward the outer edges of the frame."
  ],
  [
    "Classic 2×",
    "Vertical 2× ovals with a thin rim and uniform squeeze across the frame."
  ],
  [
    "Long Glass 2×",
    "A 101 mm Petzval combines 2× squeeze in the center with rounder highlights near the edges."
  ],
  [
    "Silver 2.4×",
    "Narrow 2.4× ovals with a fine color fringe along their edges."
  ],
  [
    "Midnight Blue",
    "Vertical 2× ovals with blue horizontal streaks across the brightest lights."
  ],
  [
    "Amber Taxi",
    "Amber streaks cross soft ovals from an eight-blade aperture."
  ],
  [
    "Ice Station",
    "Long, pale blue streaks cross the frame behind 1.8× oval bokeh."
  ],
  [
    "Red Signal",
    "Short red streaks and a strong vignette draw light toward the center."
  ],
  [
    "Ultraviolet",
    "Violet streaks follow an optical axis tilted by six degrees."
  ],
  [
    "Arcade",
    "Each streak takes its color from the light that produced it."
  ],
  [
    "Carousel 101",
    "The 101 mm Petzval lens bends the outer highlights into a swirl."
  ],
  [
    "Soap Bubble",
    "Light gathers in a thin ring around a translucent center."
  ],
  [
    "Old Cinema",
    "Soft hexagons show a narrow fringe of color at the edges."
  ],
  [
    "Cat Eye",
    "A front mask clips the highlights near the corners into cat-eye shapes."
  ],
  [
    "Mist 101",
    "Bright centers and soft edges meet faint internal reflections."
  ],
  [
    "Comet Tail",
    "Coma pulls small tails from highlights near the frame edges."
  ],
  [
    "Chromatic Glass",
    "Red and blue separate along opposite edges of each highlight."
  ],
  [
    "Jade Halo",
    "A green and magenta fringe traces an annular aperture."
  ],
  [
    "Onion Rings",
    "Fine concentric rings appear inside each disc of light."
  ],
  [
    "Three Petals",
    "A three-lobed aperture shapes the outline of each light."
  ],
  [
    "Vortex",
    "Swirl, astigmatism and vignetting compress the outer highlights."
  ],
  [
    "Sideways",
    "Rotating the squeeze axis by 90 degrees turns the ovals sideways."
  ],
  [
    "Mirror Lens",
    "A central obstruction turns defocused lights into hollow rings."
  ],
  [
    "Five Point",
    "A five-point aperture turns individual lights into stars."
  ],
  [
    "Valentine",
    "A heart-shaped stop gives each isolated highlight a distinct outline."
  ],
  [
    "Diamond",
    "A diamond aperture gives highlights four straight sides."
  ],
  [
    "Cinema Blade",
    "Four slightly rounded blades form a tilted square."
  ],
  [
    "Light Bars",
    "A narrow slit turns point lights into angled bars."
  ]
];
const $ = selector => document.querySelector(selector);
const pad = n => String(n).padStart(2,'0');
const scenes = {
  night: ['Double-Gauss 50 mm · Midnight Blue 2×','1.65 m → 40 m',1860,846,'A red raincoat in focus against the lights of a city at night'],
  motorcycle: ['Petzval 101 mm · Depth Slicing','2.32 m → 3.83 m',1620,1094,'A red motorcycle in front of storage shelves'],
  flowers: ['Double-Gauss 50 mm · Depth Slicing','0.86 m → 1.38 m → 2.035 m',1620,1114,'Three fabric flowers at different distances'],
  vintage: ['Petzval 101 mm · Depth Slicing','1.41 m → 2.05 m → 2.58 m',1620,1070,'A row of computers receding toward the back wall']
};
const compare = $('#compare');
const frame = $('#frame');
function split(){
  frame.style.setProperty('--split',compare.value+'%');
  compare.setAttribute('aria-valuetext',compare.value+'% original');
  const x = frame.clientWidth*Number(compare.value)/100;
  $('.start').style.opacity = x>$('.start').offsetWidth+50 ? 1:0;
  $('.end').style.opacity = frame.clientWidth-x>$('.end').offsetWidth+50 ? 1:0;
}
compare.addEventListener('input',split);
new ResizeObserver(split).observe(frame);
const shots = [...document.querySelectorAll('[data-shot]')];
const selectedShot = () => $('.shots [aria-pressed=true]');
for (const button of shots){
  button.onclick = () => {
    const key = button.dataset.shot;
    const [lens,range,w,h,alt] = scenes[key];
    for(const entry of shots) entry.setAttribute('aria-pressed',String(entry===button));
    $('#source').src = 'media/'+key+'-source.webp';
    $('#render').src = button.querySelector('img').src;
    $('#source').alt = alt + ' before processing';
    $('#render').alt = alt + ' with depth of field';
    frame.style.aspectRatio = w+'/'+h;
    frame.style.maxWidth = key==='night'?'none':'max(65%, min(100%, 94vh))';
    $('#lens').textContent = lens;
    $('#range').textContent = range;
    $('#watch').href = 'media/'+key+'.mp4';
    if(compare.value<8 || compare.value>92) compare.value=44;
    split();
    if($('#stage').getBoundingClientRect().top < 0) $('#stage').scrollIntoView({block:'center'});
  };
}
const dialog = $('#player');
const film = $('#film');
for (const link of [$('#watch'),$('#reel')]){
  link.onclick = event => {
    if(!dialog.showModal || event.ctrlKey || event.shiftKey || event.metaKey || event.altKey) return;
    event.preventDefault();
    const isReel = link.id==='reel';
    $('#movieTitle').textContent = isReel ? 'All 36 bokeh presets' : selectedShot().textContent.trim()+' · Focus pull';
    $('#movieNote').textContent = isReel ? 'Night traffic and point lights' : $('#range').textContent;
    $('#openVideo').href = film.src = link.href;
    film.poster = isReel ? 'media/looks/01.webp' : $('#render').src;
    dialog.showModal();
    film.play().catch(()=>{ /* The player exposes native controls when autoplay is unavailable. */ });
  };
}
$('#dismiss').onclick=()=>dialog.close();
dialog.onclose = () => {film.pause();film.removeAttribute('src');film.load()};
dialog.onclick = e => {
  const box=dialog.getBoundingClientRect();
  if(e.target===dialog && (e.clientX<box.left || e.clientX>box.right || e.clientY<box.top || e.clientY>box.bottom)) dialog.close();
};

const families=[...document.querySelectorAll('.families button')];
const list=$('#choices');
let index=12;
let group=-1;
function choose(i){
  index=(i+looks.length)%looks.length;
  const family=Math.floor(index/6);
  if(group!==family){
    group=family;
    families.forEach((b,j)=>b.setAttribute('aria-pressed',String(j===group)));
    list.replaceChildren();
    for(let j=group*6;j<group*6+6;j++){
      const b=document.createElement('button');
      const sample=document.createElement('span');
      sample.className='sample';
      const img=new Image();
      img.src='media/lights/'+pad(j+1)+'.webp';
      img.alt='';
      img.loading='lazy';
      sample.append(img);
      const n=document.createElement('b');
      n.textContent=pad(j+1);
      b.append(sample,n,looks[j][0]);
      b.onclick=()=>choose(j);
      list.append(b);
    }
  }
  [...list.children].forEach((el,k)=>el.setAttribute('aria-pressed',String(k===index%6)));
  const [name,note]=looks[index];
  const id=pad(index+1);
  $('#lookTitle').textContent=name;
  $('#lookDescription').textContent=note;
  $('#position').textContent=id+' / '+looks.length;
  $('#still').src='media/looks/'+id+'.webp';
  $('#points').src='media/lights/'+id+'.webp';
  $('#still').alt=name+' applied to night traffic';
  $('#points').alt=name+' applied to point lights';
}
families.forEach((b,i)=>b.onclick=()=>choose(i*6));
$('#back').onclick=()=>choose(index-1);
$('#forward').onclick=()=>choose(index+1);
function mode(points){
  $('#test').setAttribute('aria-pressed',String(points));
  $('#city').setAttribute('aria-pressed',String(!points));
  $('#still').hidden=points;
  $('#points').hidden=!points;
}
$('#test').onclick=()=>mode(true);
$('#city').onclick=()=>mode(false);
$('#presets').addEventListener('keydown',e=>{
  if(!['ArrowLeft','ArrowRight'].includes(e.key) || e.altKey || e.ctrlKey || e.metaKey)return;
  e.preventDefault();
  const onList=list.contains(e.target);
  choose(index+(e.key==='ArrowRight'?1:-1));
  if(onList)list.children[index%6].focus({preventScroll:true});
});
choose(index);
split();

// Each target uses a matched pair of frames rendered by the Windows plugin.
(() => {
  const lab = $('#focus-lab');
  const photo = $('#labPhoto');
  const positions = {
    bike: ['Motorcycle · 2.40 m', 'The motorcycle in focus against soft shelves', 'Green focus highlight on the motorcycle'],
    background: ['Shelves · 3.98 m', 'Sharp shelves behind the defocused motorcycle', 'Green focus highlight on the shelves']
  };
  function chooseFrame(button, group) {
    lab.querySelectorAll(group).forEach(b=>b.setAttribute('aria-pressed',String(b===button)));
    const target=lab.querySelector('[data-target][aria-pressed="true"]').dataset.target;
    const view=lab.querySelector('[data-lab-view][aria-pressed="true"]').dataset.labView;
    photo.src='media/focus-lab/'+target+'-'+view+'.webp';
    photo.alt=positions[target][view==='plane'?2:1];
    $('#labReading').textContent=positions[target][0];
  }
  for (const group of ['[data-target]','[data-lab-view]']) {
    lab.querySelectorAll(group).forEach(b=>b.addEventListener('click',()=>chooseFrame(b,group)));
  }
})();
