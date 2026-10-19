#!/usr/bin/env python3
"""Exercise lifecycle contracts without flashing or loading vendor ARM code."""
from pathlib import Path
import subprocess
import tempfile

component = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='aliro_test_') as name:
    out = Path(name)
    headers = {
        'psa/crypto.h': '#pragma once\n#define PSA_SUCCESS 0\ninline int psa_crypto_init() { return 0; }\n',
        'zephyr/kernel.h': '''#pragma once
#include <cassert>
struct k_mutex { bool locked; };
#define K_MUTEX_DEFINE(name) k_mutex name{false}
#define K_FOREVER 0
inline void k_mutex_lock(k_mutex *m, int) { assert(!m->locked); m->locked=true; }
inline void k_mutex_unlock(k_mutex *m) { assert(m->locked); m->locked=false; }
''',
        'aliro/init.h': '''#pragma once
int AliroInit(); int AliroStart(); int AliroStop(); void ClearStorageAliro(bool);
''',
        'reader_storage/reader.h': '''#pragma once
namespace DoorLock::ReaderStorage { bool IsIdentifierSet(); bool IsPrivateKeySet(); }
''',
    }
    for path, value in headers.items():
        p = out / path
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(value)
    binary = out / 'lifecycle'
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                    '-I'+str(out), '-I'+str(component/'include'),
                    str(component/'tests/lifecycle_test.cpp'), '-o', str(binary)], check=True)
    for case in ['success', 'init_failure', 'start_failure', 'stop_failure']:
        subprocess.run([str(binary), case], check=True)
    print('PASS: Aliro idempotency, provisioning guard, callbacks, rollback and failure states')
    # Use the vendor's real calendar type, stub only its unrelated dependency.
    (out/'aliro/types.h').write_text('#pragma once\n#include <cstddef>\n#include <cstdint>\n#include <array>\nnamespace Aliro { using Timestamp = std::array<uint8_t,20>; }\n')
    for matter in [0, 1]:
        args = ['-DCONFIG_CHIP=1'] if matter else []
        subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', *args,
                        '-I'+str(out), '-I'+str(component/'include'),
                        '-I'+str(component.parent/'thirdparty/aliro/include'),
                        '-I'+str(component/'runtime/aliro/time_utils/include'),
                        str(component/'tests/time_test.cpp'), '-o', str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
    print('PASS: custom UTC source, leap-day conversion, unavailable time and Matter fallback')
