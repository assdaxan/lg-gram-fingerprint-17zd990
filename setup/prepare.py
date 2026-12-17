#!/usr/bin/python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Adapted 2026-12-18 from the lg-gram-fingerprint-linux extractor. See NOTICE.
"""Extract only the two pinned 20011 resources outside the checkout. No device I/O."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

CAB_URL = ('https://catalog.s.download.windowsupdate.com/c/msdownload/update/driver/drvs/2019/12/'
           '93885a6c-2f43-4992-9df4-1007d8e11d41_dd7e75b027e6e1347bcb82015dcbef3a4c42088b.cab')
CAB_SHA = 'dba78fdc5fd862f4ad67e8499fa1c571ca2d2cc3e13cff46eb87fde1d1032374'
DLL_SHA = '7437c02cabd69f25eaeced55f901b965625b9fcbb7fb45ebd2c32a5d9e4e609a'
CONFIG_SHA = '1d661034be3adda17e7c017389ec4fb12a574f52e2f16dc36a234e3fd0b4bda5'
IMAGE_SHA = '226f0173ba2c61ba6df92f3d1ee15d3e2096646e78752c1a2d3314ccbda0c92f'


def verify(data, digest, name):
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f'Unexpected SHA-256 for {name}. Stopping.')
    return data


def extract(cab):
    # Pass exactly the bytes we checked to the decompressor. Never run vendor code.
    archive = verify(cab, CAB_SHA, 'Goodix 3.1.100.320 CAB')
    with tempfile.TemporaryDirectory() as tmp:
        verified = Path(tmp) / 'verified.cab'
        verified.write_bytes(archive)
        result = subprocess.run(['cabextract', '-q', '-p', '-F', 'Wbdi.dll', verified],
                                capture_output=True, check=True)
    dll = verify(result.stdout, DLL_SHA, 'Wbdi.dll')
    # See the original lg-gram-fingerprint-linux extraction routine (NOTICE).
    config = bytearray(dll[0x11a6c0:0x11a6c0 + 256])
    checksum = -(0xa5a5 + sum(int.from_bytes(config[i:i+2], 'little') for i in range(0, 254, 2)))
    config[254:256] = (checksum & 0xffff).to_bytes(2, 'little')
    image = dll[0xf86fa:0xf86fa + 26456]
    return {'sensor-config.bin': verify(config, CONFIG_SHA, 'configuration'),
            'firmware.bin': verify(image, IMAGE_SHA, 'sensor application')}


def main():
    if os.geteuid() == 0:
        sys.exit('Run as an ordinary user. Do not use sudo.')
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--download', action='store_true', help='fetch the pinned Microsoft Update CAB')
    source.add_argument('--cab', type=Path, help='use a previously downloaded, identical CAB')
    args = parser.parse_args()
    if args.download:
        cab = subprocess.run(['curl', '-q', '--proto', '=https', '--proto-redir', '=https',
                              '-fsSL', '--max-filesize', '2097152', '--max-time', '90',
                              '--retry', '2', CAB_URL], stdout=subprocess.PIPE, check=True).stdout
    else:
        if not args.cab.is_file() or args.cab.stat().st_size > 2097152:
            sys.exit('Expected the 3.1.100.320 CAB file.')
        cab = args.cab.read_bytes()
    data = extract(cab)
    out = Path.home() / '.cache' / 'lg-gram-fp-17zd990' / '20011'
    if out.resolve().is_relative_to(Path(__file__).resolve().parents[1]):
        sys.exit('Refusing to put vendor files inside this checkout.')
    out.mkdir(parents=True, exist_ok=True, mode=0o700)
    if out.is_symlink() or out.stat().st_uid != os.geteuid() or out.stat().st_mode & 0o077:
        sys.exit('Expected a private, user-owned output directory.')
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        for name, blob in data.items():
            staged = Path(tmp) / name
            staged.write_bytes(blob)
            target = out / name
            if target.is_symlink() or (target.exists() and target.read_bytes() != blob):
                sys.exit(f'Unexpected existing {name}. Stopping.')
            staged.replace(target)
    print('Verified CAB, Wbdi.dll, sensor configuration and application 20011.')
    print('Prepared ~/.cache/lg-gram-fp-17zd990/20011. No sensor access.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        sys.exit(f'Preparation failed: {exc}')
