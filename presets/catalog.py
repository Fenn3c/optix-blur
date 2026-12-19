"""Editable source of the OFX look list. Existing ordinal IDs must remain stable."""
from pathlib import Path
import re,csv,json
root=Path(__file__).resolve().parents[1]
src=root/'src'
looks=[]
def look(group,title,description,**settings):
    cfg=dict(iris=1,scale=1.18,threshold=.78,boost=4.8,isolate=1,vig=.16)
    cfg.update(settings)
    number=len(looks)+1
    looks.append(dict(id=number,group=group,title=title,name=f'{number:02}  {group} - {title}',note=description,values=cfg))
def prime(title,desc,**s):look('Prime',title,desc,**s)
prime('Window Light','Nine rounded blades soften the edges of small highlights.',scale=.9,soft=.19,boost=3.6,glass=.62,roundness=.78,blades=9)
prime('City Portrait','Round highlights with a crisp edge and light corner shading.',scale=1.4,soft=.045,boost=5.8,glass=.42,coverage=.81)
prime('Balcony 22','The wide 22 mm lens keeps more of the distant street in focus.',lens=1,scale=2.35,iris=.86,soft=.09,boost=3.8,vig=.22)
prime('Tele Velvet','The 250 mm lens spreads highlights into soft discs with bright centers.',lens=2,scale=.96,iris=.91,impression=-.28,soft=.26,boost=5.4,vig=.36)
prime('Brass 50','Seven blades give the smaller highlights a subtle polygonal edge.',lens=5,scale=1.95,blades=7,angle=11,roundness=.27,glass=1.35,boost=5.3)
prime('Blue Hour','The Petzval lens produces large discs with soft edges and lower highlight gain.',lens=4,scale=.69,iris=.93,soft=.36,impression=-.13,boost=3.95,vig=.28)
def scope(title,desc,sq,**s):
    cfg=dict(squeeze=sq,scale=1.43,boost=5.8,glass=.52,soft=.06,edgeSqueeze=.08)
    cfg.update(s);look('Scope',title,desc,**cfg)
scope('Vista 1.33x','A mild 1.33× squeeze gives highlights a slight vertical stretch.',1.33,scale=1.06,blades=9,roundness=.69,boost=4.85)
scope('Portrait 1.5x','Soft edges and a 1.5× squeeze turn distant lights into ovals.',1.5,soft=.22,impression=-.14,boost=5.3)
scope('Panorama 1.8x','A 1.8× squeeze increases toward the outer edges of the frame.',1.8,edgeSqueeze=.37,scale=1.56,coverage=.94,vig=.24)
scope('Classic 2x','Vertical 2× ovals with a thin rim and uniform squeeze across the frame.',2,scale=1.57,impression=.085,edgeSqueeze=0,coverage=.74,glass=.28)
scope('Long Glass 2x','Petzval field curvature combines with 2× squeeze at the center.',2,lens=4,scale=.57,glass=1.48,edgeSqueeze=-.19,soft=.1,vig=.34)
scope('Silver 2.4x','Narrow 2.4× ovals with a fine color fringe along their edges.',2.4,scale=1.95,impression=.145,ca=.045,edgeSqueeze=.12,boost=6.15)
def neon(title,desc,sq,col,gain,length,**s):
    cfg=dict(squeeze=sq,scale=1.56,streak=gain,streakColor=col,streakLength=length,
             streakGate=.89,boost=5.95,glass=.56,edgeSqueeze=.12,vig=.26,soft=.082)
    cfg.update(s);look('Neon',title,desc,**cfg)
neon('Midnight Blue','Vertical 2× ovals with blue horizontal streaks across the brightest lights.',2,1,2.1,.29,impression=.07,boost=6.65,threshold=.848,streakGate=.884,scale=1.48)
neon('Amber Taxi','Amber streaks cross soft ovals from an eight-blade aperture.',1.5,3,1.36,.18,blades=8,roundness=.55,scale=1.23,streakGate=.84)
neon('Ice Station','Long, pale blue streaks cross the frame behind 1.8× oval bokeh.',1.8,2,2.8,.39,scale=1.82,edgeSqueeze=.3,streakGate=.925,soft=.15)
neon('Red Signal','Short red streaks and a strong vignette draw light toward the center.',1.33,4,1.31,.16,scale=.98,streakGate=.81,swirl=.23,vig=.55,boost=5)
neon('Ultraviolet','Violet streaks follow an optical axis tilted by six degrees.',2,5,2.35,.35,axis=6,impression=.085,ca=.08,streakGate=.91)
neon('Arcade','Each streak takes its color from the light that produced it.',1.6,0,1.14,.23,axis=-13,blades=6,angle=30,roundness=.1,boost=5.35,scale=1.37)
def vintage(title,desc,**s):look('Vintage',title,desc,**s)
vintage('Carousel 101','The 101 mm Petzval lens bends the outer highlights into a swirl.',lens=4,scale=.55,swirl=.53,glass=1.22,vig=.38,boost=6,coverage=1.12)
vintage('Soap Bubble','Light gathers in a thin ring around a translucent center.',impression=.315,power=2,glass=.27,scale=1.55,soft=.006,boost=6.45,coverage=.85)
vintage('Old Cinema','Soft hexagons show a narrow fringe of color at the edges.',lens=5,scale=3.34,glass=1.6,blades=6,angle=30,roundness=.09,ca=.11,boost=5.5,vig=.32)
vintage('Cat Eye','A front mask clips the highlights near the corners into cat-eye shapes.',scale=1.94,hood=1,hoodSize=.94,hoodShift=.32,swirl=.25,vig=.42,boost=6.35,impression=.11)
vintage('Mist 101','Bright centers and soft edges meet faint internal reflections.',lens=4,scale=.51,impression=-.53,soft=.4,glass=2.45,flare=.55,coating=.72,lights=5,boost=5.65,threshold=.72)
vintage('Comet Tail','Coma pulls small tails from highlights near the frame edges.',lens=0,scale=1.3,coma=1.07,astig=.29,ca=.055,boost=5.5,vig=.23)
def fx(title,desc,**s):look('Prism',title,desc,**s)
fx('Chromatic Glass','Red and blue separate along opposite edges of each highlight.',scale=1.24,ca=.235,gm=-.045,glass=.62,boost=5.9,impression=.105)
fx('Jade Halo','A green and magenta fringe traces an annular aperture.',cutout=1,obstruction=.62,gm=.13,coverage=.78,glass=.49,ca=.018,scale=1.38,boost=6.15)
fx('Onion Rings','Fine concentric rings appear inside each disc of light.',scale=1.95,rings=4,ripple=.128,impression=.055,boost=6.2,glass=.28)
fx('Three Petals','A three-lobed aperture shapes the outline of each light.',lobes=.35,lobeCount=3,lobeAngle=26,scale=1.65,impression=.13,boost=6.05)
fx('Vortex','Swirl, astigmatism and vignetting compress the outer highlights.',swirl=.79,astig=-.24,coverage=1.19,scale=1.54,soft=.065,boost=6.3,vig=.52)
fx('Sideways','Rotating the squeeze axis by 90 degrees turns the ovals sideways.',squeeze=1.89,axis=90,scale=1.7,boost=5.9,impression=.1,edgeSqueeze=.13)
def iris(title,desc,**s):
    cfg=dict(scale=1.62,glass=.2,boost=6.1,soft=.027,coverage=.72)
    cfg.update(s);look('Iris',title,desc,**cfg)
iris('Mirror Lens','A central obstruction turns defocused lights into hollow rings.',cutout=1,obstruction=.7,scale=1.52,coverage=.56)
iris('Five Point','A five-point aperture turns individual lights into stars.',cutout=2,scale=1.88,angle=0,soft=.05)
iris('Valentine','A heart-shaped stop gives each isolated highlight a distinct outline.',cutout=3,scale=1.75,soft=.038)
iris('Diamond','A diamond aperture gives highlights four straight sides.',cutout=5,scale=1.72,impression=.08)
iris('Cinema Blade','Four slightly rounded blades form a tilted square.',blades=4,angle=12,roundness=.035,scale=1.68,boost=5.8)
iris('Light Bars','A narrow slit turns point lights into angled bars.',cutout=4,angle=-19,scale=1.39,boost=5.48)

definitions={}
for line in (src/'params.def').read_text(encoding='utf-8-sig').splitlines():
    if not line.startswith(('REAL(','INT(','CHOICE(','BOOL(')):continue
    typ,body=line[:-1].split('(',1)
    parts=next(csv.reader([body]))
    k,label,d=parts[:3]
    if typ=='CHOICE':
        choices=parts[3].split('|')
        lo,hi=0,len(choices)-1
    else:
        choices=[]
        lo,hi=(map(float,parts[3:5]) if typ!='BOOL' else (0,1))
    definitions[k]=dict(t=typ,label=label,d=float(d) if typ=='REAL' else int(d),lo=lo,hi=hi,choices=choices)
keys='lens iris scale coverage vig boost threshold isolate glass impression power coma astig curve swirl ripple rings lobes lobeCount lobeAngle ca gm breath squeeze axis edgeSqueeze scopeBreath streak streakLength streakGate streakColor cutout obstruction blades angle roundness soft hood hoodSize hoodShift flare flareThreshold coating lights'.split()
defaults={k:definitions[k]['d'] for k in keys}
assert len(looks)==36
for item in looks:
    for key,v in item['values'].items():
        assert key in keys,key
        d=definitions[key]
        assert d['lo']<=v<=d['hi'],(key,v)
def write():
    choices='|'.join(['Manual']+[a['name'] for a in looks])
    (src/'look_menu.inc').write_text('GROUP(library,"Presets",1)\nCHOICE(look,"Look",0,"'+choices+'","Select a live optical recipe. Use Copy Look to Controls for manual editing. Focus, depth, quality and color management are retained.")\nREAL(sizeTrim,"Size Trim",1,0,3,"Multiplier for the selected look only.")\nREAL(lightTrim,"Light Trim (EV)",0,-8,8,"Highlight gain offset for the selected look only.")\n',encoding='utf8')
    (src/'look_keys.inc').write_text(''.join(f"OPTICAL({k},{int(definitions[k]['t']!='REAL')})\n" for k in keys),encoding='utf8')
    code=['// Generated by presets/catalog.py. Optics only. Never change host or focus settings.',
        'static void applyLook(Params& p){',f'    if(p.look<1||p.look>{len(looks)})return;', '    const Params defaults{};',
        '#define OPTICAL(k,n) p.k=defaults.k;', '#include "look_keys.inc"', '#undef OPTICAL','    switch(p.look){']
    for a in looks:
        code.append(f"        case {a['id']}: // {a['name']}")
        code.append('            '+''.join(f'p.{k}={v};' for k,v in a['values'].items())+'break;')
    code+=['    }','    p.scale=clampf(p.scale*p.sizeTrim,0.f,6.f);','    p.boost=clampf(p.boost+p.lightTrim,0.f,8.f);','}']
    (src/'looks.h').write_text('\n'.join(code)+'\n',encoding='utf8')
    (root/'presets'/'Looks.json').write_text(json.dumps({'defaults':defaults,'looks':looks},ensure_ascii=False,indent=2),encoding='utf8')
if __name__=='__main__':write()
