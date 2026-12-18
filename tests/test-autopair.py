#!/usr/bin/python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Exercise the installed shell paths in an unprivileged tree with fake devices."""
import fcntl
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile

if os.geteuid() == 0:
    raise SystemExit('Test requires an unprivileged account')
src = Path(__file__).resolve().parents[1] / 'autopair'
os.umask(0o077)
with tempfile.TemporaryDirectory() as td:
    root = Path(td)
    base = root / 'base'
    state = base / 'autopair'
    store = root / 'store'
    runtime = root / 'runtime'
    lock = root / 'setup.lock'
    cred = store / 'lg-gram-fp-pairing'
    tools = root / 'tools'
    assets = root / 'images'
    for p in (base, store, runtime, tools, assets):
        p.mkdir(mode=0o700)
    lock.touch()
    cred.write_bytes(b'synthetic-opaque-envelope')
    config = b'c' * 256
    fw = b'x' * 26456
    (base / 'sensor-config.bin').write_bytes(config)
    (assets / 'firmware.bin').write_bytes(fw)
    env = dict(PATH=str(tools) + ':/usr/bin:/bin', TEST=str(root), CREDENTIALS_DIRECTORY=str(root / 'credentials'),
               MODE='matched', TLS='ok', ACTIVE='inactive')

    def script(path, text):
        path.write_text(text)
        path.chmod(0o700)

    # Production paths stay fixed. Replace them in test copies only.
    replacements = {
        '/usr/lib/lg-gram-fp-17zd990-autopair': str(root),
        '/usr/bin/lg-gram-fp-compat': str(tools / 'diag'),
        '/var/lib/lg-gram-fingerprint': str(base),
        '/etc/credstore.encrypted': str(store),
        '/run/credentials/lg-gram-fp-autopair.service': env['CREDENTIALS_DIRECTORY'],
        '/run/lg-gram-fp-autopair': str(runtime),
        '/run/lg-gram-fp-setup.lock': str(lock),
        '/run/systemd/shutdown/scheduled': str(root / 'scheduled'),
        '-c /dev/spidev0.0': '-f "$TEST/spi"',
        '-c /dev/gpiochip0': '-f "$TEST/gpio"',
        'PATH=/usr/sbin:/usr/bin': 'PATH=' + env['PATH'],
        '$EUID == 0': '$EUID != 0',
        '(( EUID == 0 ))': '(( EUID != 0 ))',
        '0:0:': f'{os.getuid()}:{os.getgid()}:',
        ' -o root -g root ': ' ',
        '226f0173ba2c61ba6df92f3d1ee15d3e2096646e78752c1a2d3314ccbda0c92f': hashlib.sha256(fw).hexdigest(),
        '1d661034be3adda17e7c017389ec4fb12a574f52e2f16dc36a234e3fd0b4bda5': hashlib.sha256(config).hexdigest(),
    }
    for name in ('common.sh', 'control', 'run'):
        text = (src / name).read_text()
        for old, new in replacements.items():
            text = text.replace(old, new)
        script(root / name, text)
    script(tools / 'systemctl', '''#!/bin/sh
case "$1" in
    show) echo "$ACTIVE" ;;
    enable) touch "$TEST/enabled" ;;
    disable) rm -- "$TEST/enabled" ;;
    is-enabled) test -f "$TEST/enabled" ;;
    *) exit 99 ;;
esac
''')
    script(tools / 'sleep', '#!/bin/sh\nexit 0\n')
    script(tools / 'sync', '#!/bin/sh\nexit 0\n')
    script(tools / 'diag', '''#!/bin/sh
test "$*" = session || exit 99
echo session >> "$TEST/events"
test "$TLS" = ok
''')
    script(root / 'worker', '''#!/bin/sh
echo check >> "$TEST/events"
case "$MODE" in
    matched) exit 0 ;;
    error) exit 1 ;;
    repaired|interrupted)
        touch "$TEST/runtime/attempted" "$TEST/base/autopair/pending"
        test "$MODE" = repaired ;;
    *) exit 1 ;;
esac
''')

    def check(*args, ok=True, events='', **extra):
        log = root / 'events'
        log.write_text('')
        result = subprocess.run([root / args[0], *args[1:]], env=env | extra,
                                text=True, capture_output=True, timeout=6)
        if (result.returncode == 0) != ok or log.read_text().split() != events.split():
            raise SystemExit(f'Failed {args} {extra} rc={result.returncode} events={log.read_text()} '
                             f'{result.stdout} {result.stderr}')
        if 'synthetic-opaque' in result.stdout + result.stderr:
            raise SystemExit('Unexpected credential output')
        return result.stdout

    enable = ('control', 'enable', str(assets))
    check('run', ok=False)
    check(*enable, ok=False, TLS='bad', events='session')
    assert not (root / 'enabled').exists()
    check(*enable, events='session')
    assert 'boot=enabled' in check('control', 'status')
    check('run', ok=False)
    for node in ('spi', 'gpio'):
        (root / node).touch()
    check('run', ok=False, CREDENTIALS_DIRECTORY='/tmp')
    check('run', ok=False, ACTIVE='active')
    check('run', ok=False, ACTIVE='activating')
    with lock.open() as handle:
        fcntl.flock(handle, fcntl.LOCK_EX)
        check('run', ok=False)
        check('control', 'disable', ok=False)
    (root / 'scheduled').touch()
    check('run', ok=False)
    (root / 'scheduled').unlink()
    cred.write_bytes(b'changed-credential')
    check('run', ok=False)
    cred.write_bytes(b'synthetic-opaque-envelope')
    (state / 'firmware.bin').write_bytes(b'y' * len(fw))
    check('run', ok=False)
    (state / 'firmware.bin').write_bytes(fw)
    (state / 'firmware.bin').chmod(0o644)
    check('run', ok=False)
    (state / 'firmware.bin').chmod(0o600)
    (base / 'private').mkdir()
    (base / 'private/pairing.bin').symlink_to('absent')
    check('run', ok=False)
    (base / 'private/pairing.bin').unlink()
    check('run', events='check')
    check('run', MODE='error', events='check', ok=False)
    assert not (state / 'pending').exists()
    check('run', MODE='repaired', events='check session')
    assert not (state / 'pending').exists()
    check('run')
    (runtime / 'attempted').unlink()
    check('run', MODE='interrupted', ok=False, events='check')
    (runtime / 'attempted').unlink()
    check('run', ok=False)
    check(*enable, TLS='bad', ok=False, events='session')
    check('run', ok=False)
    check(*enable, events='session')
    check('run', MODE='repaired', TLS='bad', events='check session', ok=False)
    assert (state / 'pending').exists()
    check('control', 'disable')
    assert (state / 'pending').exists() and not (state / 'authorized').exists()
    assert not (state / 'firmware.bin').exists() and cred.read_bytes() == b'synthetic-opaque-envelope'
    assert 'boot=disabled' in check('control', 'status')
    check('run', ok=False)
    print('PASS: opt-in, idle guard, input checks, one attempt, persistent latch, TLS, disable')
