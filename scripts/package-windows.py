#!/usr/bin/env python3
"""Package the native MinGW executable and its recursive runtime DLLs."""
import os
import pathlib
import re
import shutil
import subprocess
import sys
import zipfile

exe = pathlib.Path(sys.argv[1]).resolve()
archive = pathlib.Path(sys.argv[2]).resolve()
bin_dir = pathlib.Path(shutil.which('g++')).parent
system = {'kernel32.dll', 'user32.dll', 'gdi32.dll', 'advapi32.dll', 'shell32.dll',
          'ole32.dll', 'oleaut32.dll', 'comdlg32.dll', 'comctl32.dll', 'ws2_32.dll',
          'wsock32.dll', 'winmm.dll', 'msvcrt.dll', 'ucrtbase.dll', 'ntdll.dll',
          'imm32.dll', 'version.dll', 'shlwapi.dll', 'setupapi.dll', 'winspool.drv',
          'bcrypt.dll', 'dwmapi.dll', 'opengl32.dll', 'glu32.dll', 'secur32.dll',
          'crypt32.dll', 'iphlpapi.dll', 'normaliz.dll', 'dnsapi.dll', 'usp10.dll'}
system_dir = pathlib.Path(os.environ.get('SystemRoot', 'C:/Windows')) / 'System32'
files = {exe.name.lower(): exe}
queue = [exe]
while queue:
    binary = queue.pop()
    result = subprocess.run(['objdump', '-p', str(binary)], check=True,
                            capture_output=True, text=True).stdout
    for dll in re.findall(r'DLL Name:\s*(\S+)', result):
        key = dll.lower()
        if (key in files or key in system or key.startswith(('api-ms-', 'ext-ms-'))
                or (system_dir / dll).is_file()):
            continue
        dependency = next((p for folder in (exe.parent, bin_dir)
                           for p in folder.iterdir() if p.name.lower() == key), None)
        if dependency is None:
            raise SystemExit(f'Missing runtime dependency: {dll} (required by {binary.name})')
        files[key] = dependency
        queue.append(dependency)
archive.parent.mkdir(parents=True, exist_ok=True)
root = pathlib.Path(__file__).resolve().parent.parent
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as package:
    for path in files.values():
        package.write(path, 'flrig-plus/' + path.name)
    for name in ('COPYING', 'BUILDING.md'):
        package.write(root / name, 'flrig-plus/' + name)
print(archive)
