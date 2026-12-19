"""Export the OpenFX glass prescriptions and optionally package a built Windows bundle."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import zipfile

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / 'docs'
ARCHIVE = 'OptixBlur-1.3-Win64.zip'


def export_glass():
    definitions = (ROOT / 'src/params.def').read_text(encoding='utf-8-sig')
    names = re.search(r'CHOICE\(lens,"Lens",0,"([^"]+)"', definitions)[1].split('|')
    glass = (ROOT / 'src/glass.inc').read_text(encoding='utf-8-sig')
    chunks = [c for c in re.split(r'\}\}', glass) if '{' in c]
    if len(chunks) != len(names):
        raise ValueError('Lens name and prescription counts differ')
    lines = []
    for name, chunk in zip(names, chunks):
        rows = [re.findall(r'-?\d+(?:\.\d+)?', line) for line in chunk.splitlines()
                if line.strip().startswith('{')]
        count, stop, focal, film, _, _, aperture, circle = map(float, rows[0])
        surfaces = [list(map(float, s)) for s in rows[1:]]
        assert count == len(surfaces) and all(len(s) == 5 for s in surfaces)
        assert surfaces[int(stop)][0] == 0 and surfaces[int(stop)][-1] == aperture
        lens = dict(name=name, f=focal, sensor=film, stop=int(stop), radius=aperture,
                    circle=circle, surfaces=surfaces)
        lines.append('  '+json.dumps(lens, separators=(',', ':')))
    js = '// Generated from src/glass.inc and src/params.def by tools/prepare_site.py.\n'
    js += 'const lensModels = [\n' + ',\n'.join(lines) + '\n];\n'
    (DOCS / 'models.js').write_text(js, encoding='utf8', newline='\n')


def package():
    bundle = ROOT / 'dist/OptixBlur.ofx.bundle/Contents/Win64/OptixBlur.ofx'
    data = bundle.read_bytes()
    if data[:2] != b'MZ' or b'OfxGetPlugin' not in data:
        raise ValueError('Build the Win64 OpenFX module first')
    dest = DOCS / 'downloads' / ARCHIVE
    dest.parent.mkdir(exist_ok=True)
    entries = {bundle.relative_to(ROOT / 'dist').as_posix(): data}
    for path in [ROOT/'LICENSE', ROOT/'REFERENCES.md', ROOT/'INSTALL.md',
                 *sorted((ROOT/'presets/Nuke').glob('*.nk')),
                 *sorted((ROOT/'presets/Fusion').glob('*.setting'))]:
        entries[path.relative_to(ROOT).as_posix()] = path.read_bytes()
    assert len(entries) == 76
    with zipfile.ZipFile(dest, 'w') as archive:
        for name, content in entries.items():
            entry = zipfile.ZipInfo(name, date_time=(2026, 12, 19, 0, 0, 0))
            archive.writestr(entry, content, compress_type=zipfile.ZIP_DEFLATED)
    digest = hashlib.sha256(dest.read_bytes()).hexdigest()
    dest.with_suffix('.zip.sha256').write_text(digest+'  '+ARCHIVE+'\n', encoding='ascii')
    print(ARCHIVE, dest.stat().st_size, digest)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--package', action='store_true', help='Refresh the Win64 download after building')
    options = parser.parse_args()
    export_glass()
    if options.package:
        package()
