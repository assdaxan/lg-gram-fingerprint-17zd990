"""Audit only the extracted, locally built package. No SPI or credential file access."""
import os
import pathlib
import sys

pkg = pathlib.Path(sys.argv[1])
expected = {
    'DEBIAN/' + n for n in ('control', 'preinst', 'postinst', 'prerm', 'postrm')
} | {
    'usr/bin/lg-gram-fp-compat',
    'usr/lib/lg-gram-fp-17zd990-compat/bind',
    'usr/lib/systemd/system/fprintd.service.d/lg-gram-fingerprint.conf',
    'usr/lib/udev/rules.d/60-lg-gram-fingerprint.rules',
    'usr/lib/x86_64-linux-gnu/libfprint-2/tod-1/libfprint-2-tod-lg-gram-fingerprint.so',
    'usr/share/doc/lg-gram-fp-17zd990-compat/LICENSE',
    'usr/share/doc/lg-gram-fp-17zd990-compat/NOTICE',
    'usr/share/doc/lg-gram-fp-17zd990-compat/goodix-fp-dump-MIT.txt',
}
seen = set()
for p in pkg.rglob('*'):
    if p.is_symlink() or p.stat().st_mode & 0o6022:
        sys.exit(f'Unsafe mode or symlink: {p.name}')
    if p.is_dir():
        continue
    name = str(p.relative_to(pkg))
    if name not in expected or not p.is_file():
        sys.exit(f'Unexpected payload: {name}')
    seen.add(name)
    data = p.read_bytes()
    for token in (b'test-only', b'__wrap_', b'gv_key_prepare', b'gv_provision', b'gv_wrap_key', b'gv_flash',
                  b'--with-key=', b'gv_tpm_configured', b'/home/', b'/etc/pam.d/', b'pair-17zd990', b'firmware.bin',
                  bytes.fromhex('ccfa1999') + bytes(27) + bytes([0xa5])):
        if token in data:
            sys.exit(f'Unexpected test or development content in {name}')
    if b'pairing.bin' in data and name != 'DEBIAN/preinst':
        sys.exit(f'Legacy key reference in {name}')
    if name == 'DEBIAN/preinst':
        if data.count(b'pairing.bin') != 1 or b'lgfp_exists "$lgfp_base/private/pairing.bin"' not in data:
            sys.exit('Unexpected legacy key handling in install script')
        for token in (b'lgfp_require_tpm || stop', b'lgfp_test_delivery "$lgfp_cred"',
                      b'LoadCredentialEncrypted=$lgfp_id:$1'):
            if token not in data:
                sys.exit('Missing mandatory TPM installation check')
    if name.endswith('lg-gram-fingerprint.conf'):
        credential = b'LoadCredentialEncrypted=lg-gram-fp-pairing:/etc/credstore.encrypted/lg-gram-fp-pairing'
        if [x for x in data.splitlines() if x.startswith(b'LoadCredential')] != [credential]:
            sys.exit('Expected one mandatory, absolute TPM credential path')
        if not {b'LimitCORE=0', b'MemorySwapMax=0'}.issubset(data.splitlines()):
            sys.exit('Missing service memory restrictions')
    if 'LGFP_TEST_BLOBS' in os.environ:
        for vendor in ('firmware.bin', 'sensor-config.bin'):
            blob = pathlib.Path(os.environ['LGFP_TEST_BLOBS'], vendor)
            if blob.read_bytes() in data:
                sys.exit(f'OEM binary present in {name}')
if seen != expected:
    sys.exit(f'Missing payload: {expected - seen}')
print(f'PASS: exact file set ({len(seen)} entries), ownership mode restrictions, no forbidden markers')
