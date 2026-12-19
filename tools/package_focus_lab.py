"""Package only the Focus Lab module and public documentation."""
import hashlib
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
module = Path('OptixFocusLab.ofx.bundle/Contents/Win64/OptixFocusLab.ofx')
archive = root / 'docs/downloads/OptixFocusLab-1.0-Win64.zip'
files = {
    module.as_posix(): root / 'dist' / module,
    'README.md': root / 'focus-lab/README.md',
    'LICENSE': root / 'LICENSE',
    'REFERENCES.md': root / 'REFERENCES.md',
}
contents = {name: path.read_bytes() for name, path in files.items()}
archive.parent.mkdir(parents=True, exist_ok=True)
with zipfile.ZipFile(archive, 'w') as bundle:
    for name, data in contents.items():
        bundle.writestr(zipfile.ZipInfo(name), data, zipfile.ZIP_DEFLATED, 9)
with zipfile.ZipFile(archive) as bundle:
    assert set(bundle.namelist()) == set(contents)
    for name, data in contents.items():
        assert bundle.read(name) == data
digest = hashlib.sha256(archive.read_bytes()).hexdigest()
archive.with_suffix('.zip.sha256').write_bytes(f'{digest}  {archive.name}\n'.encode('ascii'))
print(archive.name, archive.stat().st_size, digest)
