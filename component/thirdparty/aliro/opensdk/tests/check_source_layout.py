#!/usr/bin/env python3
"""Check imported Aliro source coverage and the original binary library hashes."""
from pathlib import Path
import hashlib
import json

package = Path(__file__).resolve().parents[2]
repo = package.parents[2]
adapter = package / 'opensdk'
snapshot = json.loads((adapter / 'upstream-package.sha256.json').read_text())
legacy = json.loads((adapter / 'upstream-files.sha256.json').read_text())
missing = sorted({row['destination'] for row in snapshot['files'] + legacy
                  if not (repo / row['destination']).is_file()})
if missing:
    raise SystemExit('Missing imported files:\n' + '\n'.join(missing))

for group in ('applications/aliro-access-control-app',
              'applications/matter-aliro-door-lock-app',
              'applications/matter-door-lock-app', 'subsys'):
    count = sum(row['source'].startswith(group + '/') for row in snapshot['files'])
    if count == 0:
        raise SystemExit('Source manifest omits ' + group)
    print(f'{group}: {count} imported files present')

libraries = [row for row in snapshot['files']
             if row['source'].startswith('lib/aliro/bin/') and row['source'].endswith('.a')]
if len(libraries) != 6:
    raise SystemExit('Expected all six Aliro core library variants')
for row in libraries:
    actual = hashlib.sha256((repo / row['destination']).read_bytes()).hexdigest()
    if actual != row['upstream_sha256']:
        raise SystemExit('Core library differs from input: ' + row['destination'])
print(f'PASS: {len(snapshot["files"])} imported files, {len(legacy)} legacy mappings, '
      f'{len(libraries)} matching Aliro core libraries')
