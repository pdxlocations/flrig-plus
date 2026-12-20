"""Exercise the production app with a virtual FT-891 over PTY and fragmented TCP."""
import contextlib
import os
import pathlib
import select
import socket
import subprocess
import sys
import tempfile
import threading
import time
import xmlrpc.client

from ft891_restart_test import Fake891, Transport, free_port, prefs


@contextlib.contextmanager
def tcp_bridge(radio):
    """Forward only the fixture's virtual serial port, fragmenting CAT replies."""
    stop = threading.Event()
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen()
        listener.settimeout(10)

        def forward():
            conn, _ = listener.accept()
            with conn:
                conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                while not stop.is_set():
                    ready = select.select([conn, radio.slave], [], [], .05)[0]
                    if conn in ready:
                        data = conn.recv(4096)
                        if not data:
                            return
                        os.write(radio.slave, data)
                    if radio.slave in ready:
                        data = os.read(radio.slave, 4096)
                        conn.sendall(data[:2])
                        time.sleep(.005)
                        conn.sendall(data[2:])

        worker = threading.Thread(target=forward, daemon=True)
        worker.start()
        try:
            yield listener.getsockname()[1]
        finally:
            stop.set()
            worker.join(timeout=2)


def run(executable, tcp, tuning=False):
    with tempfile.TemporaryDirectory() as directory, contextlib.ExitStack() as stack:
        profile = pathlib.Path(directory)
        radio = Fake891()
        stack.callback(radio.close)
        port = stack.enter_context(tcp_bridge(radio)) if tcp else 0
        rpc_port = free_port()
        prefs(profile / 'flrig.prefs', {'xcvr_name': 'FT-891'})
        prefs(profile / 'rigctl.prefs', {'enabled': 0, 'port': free_port()})
        prefs(profile / 'FT-891.prefs', {
            'version': '2.0.1', 'xmlport': rpc_port, 'uisize': 0,
            'xcvr_serial_port': 'NONE' if tcp else radio.path,
            'use_tcpip': int(tcp), 'tcpip_addr': '127.0.0.1', 'tcpip_port': port,
            'tcpip_ping_delay': 100, 'serial_timeout': 100, 'serial_baudrate': 7,
            'serloop_timing': 500 if tuning else 3000, 'serial_post_write_delay': 5,
            'use_rig_data': 1, 'ptt_via_cat': 1})
        app = subprocess.Popen([executable, '--config-dir', directory])
        try:
            rpc = xmlrpc.client.ServerProxy(
                f'http://127.0.0.1:{rpc_port}/RPC2', transport=Transport()).rig
            for _ in range(300):
                assert app.poll() is None
                try:
                    if rpc.get_xcvr() == 'FT-891':
                        break
                except (OSError, xmlrpc.client.Error):
                    pass
                time.sleep(.05)
            else:
                raise AssertionError((radio.commands[-15:], (profile / 'debug_log.txt').read_text()[-500:]))
            if tuning:
                # Change the front panel without a live RPC read. A fresh
                # query would update the application's copy of the dial.
                first = len(radio.commands)
                radio.freq['FA'] = 7123456
                deadline = time.monotonic() + 1.45
                while radio.commands[first:].count('FA') < 3 and time.monotonic() < deadline:
                    time.sleep(.01)
                commands = radio.commands[first:]
                assert commands.count('FA') >= 3 and commands.count('SM0') >= 2, commands
                assert not any(c.startswith('FA') and len(c) > 2 for c in commands)
                rpc.shutdown()
                assert app.wait(timeout=5) == 0
                print('RESPONSIVENESS_PASS front-panel tracking')
                return
            radio.freq['FA'] = 7123456
            assert int(rpc.get_vfoA()) == 7123456
            for state in (1, 0, 1, 0):
                start = len(radio.commands)
                before = time.monotonic()
                rpc.set_split(state)
                elapsed = time.monotonic() - before
                sent = radio.commands[start:]
                assert 'ST' + str(state) in sent and 'ST' in sent, sent
                assert elapsed < .45, elapsed
                assert rpc.get_split() == state
            assert not any(c in ('TX1', 'TX2') for c in radio.commands)
            before = time.monotonic()
            rpc.shutdown()
            assert app.wait(timeout=5) == 0
            assert time.monotonic() - before < 2.5
            print('RESPONSIVENESS_PASS', 'fragmented TCP' if tcp else 'PTY')
        finally:
            if app.poll() is None:
                app.terminate()
                app.wait(timeout=5)


if __name__ == '__main__':
    for remote in (False, True):
        run(sys.argv[1], remote)
    run(sys.argv[1], False, tuning=True)
