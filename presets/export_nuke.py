"""Export presets and verify the resulting .nk snippets using Nuke in terminal mode."""
from pathlib import Path
import nuke,json
if nuke.GUI:
    raise RuntimeError("Run using Nuke -t in a fresh session")
root=Path(__file__).resolve().parents[1]
standalone=root/'presets'/'Nuke'
standalone.mkdir(exist_ok=True,parents=True)
data=json.loads((root/'presets'/'Looks.json').read_text(encoding='utf8'))
cls='OFXorg.optixblur.RayLens_v1'
def stem(a):
    return '%02d-%s-%s'%(a['id'],a['group'],a['title'].replace(' ','-'))
n=nuke.createNode(cls,inpanel=False)
# The explicit button exercises the OFX callback. These copies expose the
# optical settings on regular knobs, with no preview override left active.
def verify(n,item):
    assert n['look'].value()=='Manual'
    for k,target in {**data['defaults'],**item['values']}.items():
        v=n[k].value()
        if isinstance(v,str):v=n[k].values().index(v)
        assert abs(v-target)<.00001,(k,v,target)
for a in data['looks']:
    n['look'].setValue(a['id'])
    assert n['look'].value()==a['name']
    n['unpack'].execute()
    verify(n,a)
    n['quality'].setValue(2)
    n['label'].setValue(a['name'])
    n.setName('Optix_'+stem(a).replace('-','_').replace('.','_'))
    n.setSelected(True)
    nuke.nodeCopy((standalone/(stem(a)+'.nk')).as_posix())
    n.setSelected(False)
print('Verified and saved 36 editable nodes',flush=True)
nuke.scriptClear()
for a in data['looks']:
    single=nuke.nodePaste((standalone/(stem(a)+'.nk')).as_posix())
    verify(single,a)
    nuke.delete(single)
print('Round trip OK',flush=True)
