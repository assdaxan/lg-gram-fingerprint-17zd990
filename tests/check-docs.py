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
release = f'https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v{version}'
packages = {name: f'lg-gram-fp-17zd990-{name}_{version}_amd64.deb'
            for name in ('compat', 'autopair')}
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
        if group in ('README', 'docs/resume', 'docs/autopair'):
            targets = re.findall(r'\]\((https://[^)]+/releases/tag/[^)]+)\)', doc)
            check(set(targets) == {release}, f'Check release links in {path.name}')
            expected = {'autopair'} if group == 'docs/autopair' else set(packages)
            files = re.findall(r'lg-gram-fp-17zd990-[a-z]+_[^/\s]+?\.deb', doc)
            check(set(files) == {packages[name] for name in expected},
                  f'Check package versions in {path.name}')
        if group == 'README':
            commands = '\n'.join(code for language, code in blocks if language == 'bash')
            check(f'git checkout --detach v{version}' in commands.splitlines(),
                  f'Check source tag in {path.name}')
            check(all(f'./dist/{file}' in commands for file in packages.values()),
                  f'Check installation commands in {path.name}')
        if group == 'docs/resume':
            script = (root / 'resume/make-deb.sh').read_text()
            package = re.search(r'^deb=(\S+)$', script, re.MULTILINE)[1]
            check(f'./{package}' in doc, f'Update daemon package in {path.name}')

print(f'PASS: three languages, identical code blocks, shell syntax, {links} local links')
