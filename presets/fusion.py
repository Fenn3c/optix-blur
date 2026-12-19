"""Write plain, editable Resolve Fusion nodes."""
from pathlib import Path
import json,re
root=Path(__file__).resolve().parents[1]
folder=root/'presets'/'Fusion'
folder.mkdir(exist_ok=True,parents=True)
data=json.loads((root/'presets'/'Looks.json').read_text(encoding='utf8'))
def node(name,cfg):
    lines=['\t\t'+name+' = ofx.org.optixblur.RayLens {','\t\t\tNameSet = true,','\t\t\tInputs = {']
    for k,v in cfg.items():lines.append('\t\t\t\t'+k+' = Input { Value = '+str(v)+' },')
    lines+=['\t\t\t},','\t\t\tViewInfo = OperatorInfo { Pos = { 330, 16.5 } }','\t\t}']
    return '\n'.join(lines)
for item in data['looks']:
    stem='%02d-%s-%s'%(item['id'],item['group'],item['title'].replace(' ','-'))
    name='Optix'+re.sub('[^0-9A-Za-z]','',stem)
    cfg=dict(look=0,quality=2,**data['defaults'])
    cfg.update(item['values'])
    f='{\n\tTools = ordered() {\n'+node(name,cfg)+'\n\t}\n}\n'
    (folder/(stem+'.setting')).write_text(f,encoding='utf8')
