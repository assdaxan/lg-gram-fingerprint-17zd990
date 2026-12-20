#!/usr/bin/python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Check local guide links, commands, package version and language parity offline."""
from pathlib import Path
import re
import subprocess
from urllib.parse import urlsplit

root = Path(__file__).resolve().parents[1]
guides = sorted(root.glob('*.md')) + sorted((root / 'docs').glob('*.md')) + [root / 'resume/README.md']
version = re.search(r"version: '([^']+)'", (root / 'meson.build').read_text())[1]
links = 0


def check(ok, message):
    if not ok:
        raise SystemExit(message)


for path in guides:
    doc = path.read_text(encoding='utf-8')
    for target in re.findall(r'\]\(([^)]+)\)', doc):
        url = urlsplit(target)
        if url.scheme == 'https':
            continue
        file = (path.parent / url.path).resolve() if url.path else path
        check(not url.scheme and file.is_relative_to(root) and file.is_file(),
              f'{path.name} has a broken local link to {target}')
        if url.fragment:
            check(f'id="{url.fragment}"' in file.read_text(encoding='utf-8'),
                  f'{path.name} has a missing anchor in {target}')
        links += 1

for group in ('README', 'docs/first-use', 'docs/troubleshooting', 'docs/tpm2',
              'docs/autopair', 'docs/resume'):
    reference = None
    for locale in ('', '.en', '.ja'):
        path = root / (group + locale + '.md')
        doc = path.read_text(encoding='utf-8')
        blocks = re.findall(r'^```(\w+)\n(.*?)^```$', doc, re.MULTILINE | re.DOTALL)
        check(blocks and len(blocks) * 2 == doc.count('```'), f'Check code fences in {path.name}')
        if reference is None:
            reference = blocks
            for language, code in blocks:
                if language == 'bash':
                    subprocess.run(['bash', '-n'], input=code, text=True, check=True)
        check(blocks == reference, f'Command mismatch in {path.name}')
        if group in ('README', 'docs/resume'):
            check(f'v{version}' in doc, f'Update release tag in {path.name}')
            check(f'lg-gram-fp-17zd990-compat_{version}_amd64.deb' in doc,
                  f'Update package version in {path.name}')
        if group in ('docs/autopair', 'docs/resume'):
            check(f'lg-gram-fp-17zd990-autopair_{version}_amd64.deb' in doc,
                  f'Update boot package version in {path.name}')
        if group == 'docs/resume':
            script = (root / 'resume/make-deb.sh').read_text()
            package = re.search(r'^deb=(\S+)$', script, re.MULTILINE)[1]
            check(f'./{package}' in doc, f'Update daemon package in {path.name}')

print(f'PASS: three languages, identical code blocks, shell syntax, {links} local links')
