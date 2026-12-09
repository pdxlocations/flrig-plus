#!/usr/bin/env python3
"""python3 tests/rigctl_gui_test.py /tmp/flrig-build/src/rigctl-smoke
Launches a native test instance with an isolated profile, radio port NONE and
random XML-RPC/rigctl loopback ports. Requires a desktop session and Hamlib.
"""
import os
import pathlib
import shutil
import socket
import subprocess
import sys
import tempfile
import time


def port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


def prefs(path, application, entries):
    path.write_text('; FLTK preferences file format 1.0\n'
                    f'; vendor: test\n; application: {application}\n\n[.]\n\n'
                    + ''.join(f'{k}:{v}\n' for k, v in entries.items()))


def main():
    daemon = shutil.which('rigctld')
    client = shutil.which('rigctl')
    assert daemon and client
    fixture = os.path.abspath(sys.argv[1])
    with tempfile.TemporaryDirectory(prefix='flrig-native-rigctl-') as directory:
        profile = pathlib.Path(directory)
        upstream, downstream = port(), port()
        assert upstream != downstream
        prefs(profile/'flrig.prefs', 'flrig', {'xcvr_name': 'FT-891'})
        prefs(profile/'FT-891.prefs', 'FT-891', {
            'version': '2.0.0', 'uisize': 0, 'xmlport': upstream,
            'xcvr_serial_port': 'NONE', 'xcvr_auto_on': 0, 'xcvr_auto_off': 0})
        prefs(profile/'rigctl.prefs', 'rigctl', {
            'enabled': 1, 'address': '127.0.0.1', 'port': downstream,
            'executable': daemon})
        # Two launches prove persisted startup as well as normal shutdown.
        for launch in range(2):
            with (profile/'output.log').open('w+') as output:
                p = subprocess.Popen([fixture, '--test', '--config-dir', directory],
                                     stdout=output, stderr=output)
                try:
                    for _ in range(120):
                        assert p.poll() is None, (profile/'output.log').read_text()
                        if 'RIGCTL_GUI_READY' in (profile/'output.log').read_text():
                            break
                        time.sleep(.1)
                    else:
                        raise AssertionError((profile/'output.log').read_text())
                    r = subprocess.run([client, '-m', '2', '-r',
                                        f'127.0.0.1:{downstream}', 'f'],
                                       capture_output=True, text=True, timeout=5)
                    assert r.returncode == 0 and float(r.stdout.strip()) > 0, (
                        r.stdout, r.stderr, (profile/'rigctl.log').read_text())
                    assert p.wait(timeout=15) == 0, (profile/'output.log').read_text()
                    assert 'RIGCTL_GUI_PASS' in (profile/'output.log').read_text()
                finally:
                    if p.poll() is None:
                        p.terminate();p.wait(timeout=5)
            with socket.socket() as s:
                assert s.connect_ex(('127.0.0.1', downstream)) != 0
            saved = (profile/'rigctl.prefs').read_text()
            assert f'port:{downstream}' in saved and 'enabled:1' in saved
    print('RIGCTL_GUI_PASS: native configuration, actual flrig XML-RPC bridge, '
          'saved startup across two launches, normal shutdown cleanup')


if __name__ == '__main__':
    main()
