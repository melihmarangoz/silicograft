"""Check a Pages staging directory. The application is built offline by design/build.sh."""
from pathlib import Path
import sys
import json
import shutil

root = Path(sys.argv[1]).resolve()
src = Path(__file__).resolve().parents[1]
if root == src or not (root/'index.html').is_file():
    raise SystemExit('Expected a separate staging copy of site/')
for dataset in ('tibia', 'sockets'):
    folder = root/'data'/dataset
    if not (folder/'manifest.json').is_file():
        raise SystemExit(f'Missing {dataset} data. Stage the v3 release under _site/data/ first.')
    m = json.loads((folder/'manifest.json').read_text())
    if m['version'] != 3 or m['dataset'] != dataset:
        raise SystemExit(f'Unexpected dataset in {folder}')
    for file in m['files']:
        if not (folder/file['path']).is_file():
            raise SystemExit(f"Missing {dataset}/{file['path']}")
for name in ('js/scope.js', 'js/scope-worker.js', 'scope.css'):
    if not (root/name).is_file():
        raise SystemExit(f'Missing {name}')
for lang in ('', 'tr'):
    for route in ('viewer','cells','dental'):
        target = root/lang/route/'index.html'
        # Older workflows overwrite the two English entry points after copying site/.
        if src/target.relative_to(root) != target:
            shutil.copyfile(src/target.relative_to(root), target)
        if 'js/scope.js' not in target.read_text():
            raise SystemExit(f'Unexpected viewer entry {target}')
print('Checked both v3 datasets and six viewer entry points')
