#!/usr/bin/python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Inspect the isolated, extracted boot package. Never access a live device."""
from pathlib import Path
import os
import sys

root = Path(sys.argv[1])
name = 'lg-gram-fp-17zd990-autopair'
unit = 'usr/lib/systemd/system/lg-gram-fp-autopair.service'
allowed = {f'DEBIAN/{f}' for f in ('control', 'prerm', 'postinst', 'postrm')} | {
    f'usr/share/doc/{name}/{f}' for f in ('NOTICE', 'LICENSE', 'goodix-fp-dump-MIT.txt')
} | {f'usr/lib/{name}/{f}' for f in ('worker', 'run', 'common.sh')} | {
    unit, 'usr/lib/tmpfiles.d/lg-gram-fp-autopair.conf', 'usr/sbin/lg-gram-fp-autopair'
}
seen = set()
blobs = []
if 'LGFP_TEST_BLOBS' in os.environ:
    blobs = [Path(os.environ['LGFP_TEST_BLOBS'], f).read_bytes() for f in ('firmware.bin', 'sensor-config.bin')]
for file in root.rglob('*'):
    if file.is_symlink() or file.stat().st_mode & 0o6022:
        sys.exit(f'Unsafe package entry {file.name}')
    if file.is_dir():
        continue
    rel = str(file.relative_to(root))
    if rel not in allowed or not file.is_file():
        sys.exit(f'Unexpected package entry {rel}')
    seen.add(rel)
    data = file.read_bytes()
    for forbidden in [b'__wrap_', b'/home/', b'/etc/pam.d/', b'--with-key=', b'--download',
                      b'fprintd-enroll', b'PAIR-17ZD990', b'RESUME-17ZD990', *blobs]:
        if forbidden in data:
            sys.exit(f'Unexpected package content in {rel}')
if seen != allowed:
    sys.exit(f'Missing package entries: {allowed - seen}')
lines = (root / unit).read_text().splitlines()
required = {'Before=fprintd.service', 'Type=oneshot', 'Restart=no', 'LimitCORE=0',
            'MemorySwapMax=0', 'NoNewPrivileges=yes', 'ProtectHome=yes', 'ProtectSystem=strict',
            'PrivateNetwork=yes', 'RuntimeDirectoryPreserve=yes', 'WantedBy=multi-user.target',
            'ConditionPathExists=/var/lib/lg-gram-fingerprint/autopair/authorized'}
if not required.issubset(lines):
    sys.exit('Missing boot safety settings')
if [s for s in lines if s.startswith(('LoadCredential', 'SetCredential', 'ImportCredential'))] != [
    'LoadCredentialEncrypted=lg-gram-fp-pairing:/etc/credstore.encrypted/lg-gram-fp-pairing'
]:
    sys.exit('One exact TPM credential must be required')
commands = [s for s in lines if s.startswith('Exec')]
if len(commands) != 1 or not commands[0].startswith(
        'ExecStart=/usr/bin/systemd-inhibit --what=sleep:shutdown:idle:handle-lid-switch --mode=block '):
    sys.exit('Boot service must inhibit power events during maintenance')
if not commands[0].endswith(f' /usr/lib/{name}/run'):
    sys.exit('Unexpected maintenance executable')
hook = [s.strip() for s in (root / 'DEBIAN/postinst').read_text().splitlines()
        if s.strip() and not s.lstrip().startswith('#')]
if hook != ['set -eu', 'if [ "$1" = configure ]; then',
            'systemd-tmpfiles --create lg-gram-fp-autopair.conf', 'systemctl daemon-reload', 'fi']:
    sys.exit('Installation must not activate automatic repair')
print(f'PASS: separate boot package, {len(seen)} allowed files, opt-in and unit guards')
