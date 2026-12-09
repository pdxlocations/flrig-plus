#!/usr/bin/env python3
"""Real Hamlib NET rigctl client -> managed rigctld -> fake flrig XML-RPC.

c++ -std=c++11 -Isrc/include tests/rigctl_process_test.cxx \
    src/server/rigctl_process.cxx -o /tmp/rigctl-process-test
python3 tests/rigctl_server_test.py /tmp/rigctl-process-test
Requires rigctl and rigctld on PATH. All listeners use ephemeral loopback ports.
"""
import concurrent.futures
import os
import pathlib
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
from xmlrpc.server import SimpleXMLRPCServer, SimpleXMLRPCRequestHandler
from socketserver import ThreadingMixIn


class Handler(SimpleXMLRPCRequestHandler):
    protocol_version = "HTTP/1.1"


class TestXMLServer(ThreadingMixIn, SimpleXMLRPCServer):
    daemon_threads = True

    def _marshaled_dispatch(self, data, *args, **kwargs):
        # Hamlib emits a nonstandard clientid processing instruction.
        data = re.sub(br"<\?clientid.*?\?>", b"", data)
        return super()._marshaled_dispatch(data, *args, **kwargs)



def free_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


class Radio:
    def __init__(self):
        self.freq = 14195000
        self.calls = []

    def _dispatch(self, method, args):
        self.calls.append((method, args))
        if method.startswith('rig.set_vfo') and args:
            self.freq = int(args[0])
            return float(self.freq)
        if method.startswith('rig.get_vfo'):
            return str(self.freq)
        return {
            'main.get_version': '2.0.0', 'rig.get_xcvr': 'Isolated test radio',
            'rig.get_pwrmeter_scale': 100, 'rig.get_modeA': 'USB',
            'rig.get_modeB': 'USB', 'rig.get_mode': 'USB',
            'rig.get_bwA': ['2400'], 'rig.get_bwB': ['2400'],
            'rig.get_bw': ['2400'], 'rig.get_AB': 'A',
            'rig.get_modes': ['LSB', 'USB', 'CW', 'AM', 'FM'],
            'rig.get_split': 0, 'rig.get_ptt': 0,
        }.get(method, 0)


def main():
    fixture = os.path.abspath(sys.argv[1])
    daemon = shutil.which('rigctld')
    client = shutil.which('rigctl')
    assert daemon and client, 'Install Hamlib (rigctld and rigctl)'
    radio = Radio()
    xml = TestXMLServer(('127.0.0.1', 0), requestHandler=Handler, logRequests=False)
    xml.register_instance(radio)
    thread = threading.Thread(target=xml.serve_forever, daemon=True)
    thread.start()
    port = free_port()
    with tempfile.TemporaryDirectory(prefix='flrig-rigctl-') as directory:
        log = pathlib.Path(directory) / 'rigctl.log'
        if os.name != 'nt':
            subprocess.run([fixture, '--check-descriptors', str(log)], check=True, timeout=10)
        # Space in executable path also verifies argv handling without a shell.
        alias = pathlib.Path(directory) / 'hamlib rigctld'
        alias.symlink_to(daemon)
        def launch(executable=alias):
            p = subprocess.Popen([fixture, str(executable), str(port),
                                  str(xml.server_address[1]), str(log)],
                                 stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                 text=True)
            return p, p.stdout.readline().strip()
        def ask(p, command):
            p.stdin.write(command + '\n'); p.stdin.flush()
            return p.stdout.readline().strip()
        def query(*commands):
            r = subprocess.run([client, '-m', '2', '-r', f'127.0.0.1:{port}',
                                *commands], capture_output=True, text=True, timeout=15)
            assert r.returncode == 0, (r.returncode, r.stdout, r.stderr, log.read_text()[-4000:], radio.calls[-20:])
            return r.stdout.strip()
        def ready(p):
            for _ in range(150):
                assert ask(p, 'status').startswith('RUNNING'), log.read_text()
                try:
                    with socket.create_connection(('127.0.0.1', port), .1):
                        return
                except OSError:
                    time.sleep(.05)
            raise AssertionError(log.read_text())
        p, state = launch()
        try:
            assert state == 'STARTED', state
            ready(p)
            assert query('f') == '14195000'
            mode = query('m').splitlines()
            assert mode == ['USB', '2400'], (mode, radio.calls[-15:])
            assert query('t') == '0'
            query('F', '14205000')
            assert query('f') == '14205000' and radio.freq == 14205000
            # Simultaneous independent CAT clients share one radio state.
            with concurrent.futures.ThreadPoolExecutor(3) as pool:
                assert list(pool.map(lambda _: query('f'), range(3))) == ['14205000'] * 3
            with socket.create_connection(('127.0.0.1', port), 1) as s:
                s.sendall(b'+f\n')
                data = s.makefile('rb')
                assert b'get_freq:' in data.readline()
                assert b'Frequency:' in data.readline()
                assert b'RPRT 0' in data.readline()
            assert ask(p, 'invalid') == 'PRESERVED'
            assert ask(p, 'stop') == 'STOPPED'
            with socket.socket() as s:
                assert s.connect_ex(('127.0.0.1', port)) != 0
            assert ask(p, 'start') == 'STARTED'
            ready(p)
            assert query('f') == '14205000'
        finally:
            p.stdin.close();p.wait(timeout=5)
        # Destructor stops and reaps the child even without an explicit stop.
        with socket.socket() as s:
            assert s.connect_ex(('127.0.0.1', port)) != 0
        p, state = launch(pathlib.Path(directory) / 'missing-rigctld')
        assert state == 'FAILED'
        p.stdin.close();p.wait(timeout=5)
        # A colliding port must not disturb the unrelated listener.
        port = free_port()
        with socket.socket() as occupied:
            occupied.bind(('127.0.0.1', port));occupied.listen()
            p, state = launch()
            try:
                assert state == 'STARTED'
                for _ in range(150):
                    if ask(p, 'status').startswith('EXITED'):
                        break
                    time.sleep(.05)
                else:
                    raise AssertionError('Port collision not reported')
                assert occupied.getsockname()[1] == port
            finally:
                p.stdin.close();p.wait(timeout=5)
    xml.shutdown();xml.server_close();thread.join()
    print('RIGCTL_PASS: real Hamlib clients, frequency/mode/PTT reads, frequency writes, '
          'multiple clients, extended protocol, restart, invalid settings, missing binary, '
          'port collision and child cleanup (isolated fake radio)')


if __name__ == '__main__':
    main()
