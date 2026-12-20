#!/usr/bin/env python3
"""Full production launch/tune/quit/relaunch regression on a fake FT-891.

python3 tests/ft891_restart_test.py /path/to/src/flrig-plus [--with-rigctl]
Requires a desktop session and POSIX PTYs. Never opens a physical radio, a user
profile or a well-known TCP port. Optional Hamlib clients also use random ports.
"""
import os
import pathlib
import pty
import re
import select
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time
import tty
import xmlrpc.client


def free_port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]


def prefs(path, values):
    path.write_text('; FLTK preferences file format 1.0\n; vendor: test\n'
                    '; application: test\n\n[.]\n\n' +
                    ''.join(f'{key}:{value}\n' for key, value in values.items()))


class Transport(xmlrpc.client.Transport):
    def make_connection(self, host):
        connection = super().make_connection(host)
        connection.timeout = 1
        return connection


class Fake891:
    def __init__(self):
        self.master, self.slave = pty.openpty()
        tty.setraw(self.slave)
        self.path = os.ttyname(self.slave)
        self.freq = {'FA': 14110000, 'FB': 14205000}
        self.split = 0
        self.commands = []
        self.running = True
        self.thread = threading.Thread(target=self.serve, daemon=True)
        self.thread.start()

    def serve(self):
        buffer = b''
        while self.running:
            if not select.select([self.master], [], [], .1)[0]:
                continue
            try:
                buffer += os.read(self.master, 4096)
            except OSError:
                continue
            while b';' in buffer:
                raw, buffer = buffer.split(b';', 1)
                cmd = raw.decode('ascii', errors='replace')
                self.commands.append(cmd)
                response = None
                if cmd in self.freq:
                    response = f'{cmd}{self.freq[cmd]:09d};'
                elif re.fullmatch(r'(FA|FB)\d{9}', cmd):
                    self.freq[cmd[:2]] = int(cmd[2:])
                elif cmd == 'SV':
                    self.freq['FA'], self.freq['FB'] = self.freq['FB'], self.freq['FA']
                elif cmd in ('ST0', 'ST1'):
                    self.split = int(cmd[-1])
                elif cmd == 'ST':
                    response = f'ST{self.split};'
                elif cmd in ('TX', 'FT', 'VS'):
                    response = cmd + '0;'
                elif cmd == 'MD0':
                    response = 'MD02;'
                elif cmd == 'SH0':
                    response = 'SH0006;'
                elif cmd == 'NA0':
                    response = 'NA00;'
                elif cmd.startswith('EX') and len(cmd) == 6:
                    response = cmd + '0;'
                elif cmd in ('AG0', 'RG0', 'MG', 'PC', 'SQ0', 'NR0', 'RL0', 'BP00',
                             'BC0', 'IS0', 'NB0', 'PR0', 'PA0', 'RA0', 'GT0', 'AC',
                             'VX', 'VG', 'VD', 'KR', 'KS', 'BI', 'SM0', 'RM0',
                             'RM4', 'RM5', 'RM6', 'PL', 'NL0'):
                    response = cmd + '000;'
                if response:
                    os.write(self.master, response.encode('ascii'))

    def close(self):
        self.running = False
        self.thread.join(timeout=2)
        os.close(self.master)
        os.close(self.slave)


def run(executable, with_rigctl, missing_port=False):
    with tempfile.TemporaryDirectory(prefix='flrig-restart-') as directory:
        profile = pathlib.Path(directory)
        radio = Fake891()
        port = profile / 'cat' if missing_port else pathlib.Path(radio.path)
        xmlport, netport = free_port(), free_port()
        assert xmlport != netport
        prefs(profile / 'flrig.prefs', {'xcvr_name': 'FT-891'})
        prefs(profile / 'FT-891.prefs', {
            'version': '2.0.0', 'uisize': 0, 'xmlport': xmlport,
            'xcvr_serial_port': str(port), 'serial_baudrate': 7,
            'use_rig_data': 1, 'freq_A_l': 14110000, 'freq_B_l': 14110000,
            # Reproduce an existing stock profile; migration must handle these.
            'restore_frequency': 1, 'restore_mode': 1,
            'restore_bandwidth': 1, 'restore_split': 1,
            'poll_smeter': 0, 'poll_frequency': 0, 'poll_mode': 0, 'poll_ptt': 0})
        prefs(profile / 'rigctl.prefs', {
            'enabled': int(with_rigctl), 'address': '127.0.0.1', 'port': netport,
            'executable': shutil.which('rigctld') or 'rigctld'})
        try:
            targets = (None, 7110000) if missing_port else (7110000, 7125000)
            for target in targets:
                # Simulate plugging the same USB device back in between launches.
                if missing_port and target is not None:
                    port.symlink_to(radio.path)
                initial = dict(radio.freq)
                start = len(radio.commands)
                with (profile / 'process.log').open('w') as output:
                    args = [executable, '--config-dir', directory]
                    if target is None:
                        args.append('--test')  # Suppress modal alerts during the failed open.
                    process = subprocess.Popen(args, stdout=output, stderr=output)
                    try:
                        proxy = xmlrpc.client.ServerProxy(
                            f'http://127.0.0.1:{xmlport}/RPC2', transport=Transport())
                        for _ in range(200):
                            assert process.poll() is None, 'App exited during startup'
                            try:
                                if proxy.rig.get_xcvr() == 'FT-891':
                                    break
                            except (OSError, xmlrpc.client.Error):
                                pass
                            time.sleep(.1)
                        else:
                            raise AssertionError('Startup did not finish')
                        if target is None:
                            proxy.rig.shutdown()
                            assert process.wait(timeout=15) == 0
                            assert 'Cannot open ' + str(port) in (profile / 'debug_log.txt').read_text()
                            # FLTK wraps long values onto '+' continuation lines.
                            saved = (profile / 'FT-891.prefs').read_text().replace('\n+', '').splitlines()
                            assert f'xcvr_serial_port:{port}' in saved, 'Lost port after failed open'
                            assert not radio.commands
                            continue
                        assert int(proxy.rig.get_vfoA()) == initial['FA']
                        assert radio.freq == initial, 'Startup changed radio tuning'
                        if with_rigctl:
                            for _ in range(100):
                                try:
                                    with socket.create_connection(('127.0.0.1', netport), .1):
                                        break
                                except OSError:
                                    time.sleep(.05)
                            else:
                                raise AssertionError('Managed rigctld did not listen')
                            client = subprocess.run([
                                shutil.which('rigctl'), '-m', '2', '-r',
                                f'127.0.0.1:{netport}', 'f'],
                                capture_output=True, text=True, timeout=10)
                            assert client.returncode == 0, (client.returncode, client.stdout, client.stderr,
                                (profile / 'rigctl.log').read_text()[-2000:])
                            assert int(client.stdout) == initial['FA']
                        # Model front-panel tuning, then let flrig read the new dial.
                        radio.freq['FA'] = target
                        assert int(proxy.rig.get_vfoA()) == target
                        proxy.rig.shutdown()
                        assert process.wait(timeout=15) == 0
                        time.sleep(.2)  # Drain final CAT writes before checking exit behavior.
                    finally:
                        if process.poll() is None:
                            # Stop only children of this isolated test process.
                            children = subprocess.run(['pgrep', '-P', str(process.pid)],
                                                      capture_output=True, text=True)
                            for child in children.stdout.split():
                                try:
                                    os.kill(int(child), signal.SIGTERM)
                                except ProcessLookupError:
                                    pass
                            process.terminate()
                            process.wait(timeout=5)
                assert radio.freq['FA'] == target, ('Quit restored old tuning', radio.freq)
                assert radio.freq['FB'] == initial['FB']
                prohibited = [cmd for cmd in radio.commands[start:] if re.fullmatch(
                    r'(?:FA|FB)\d{9}|SV|AB|BA|BS\d+|MD0[0-9A-D]|SH0\d{3}|NA0[01]|ST[01]', cmd)]
                assert not prohibited, ('Automatic tuning command', prohibited)
                saved = (profile / 'FT-891.prefs').read_text()
                assert 'tuning_restore_policy:1' in saved
                for flag in ('frequency', 'mode', 'bandwidth', 'split'):
                    assert f'restore_{flag}:0' in saved
                if with_rigctl:
                    with socket.socket() as sock:
                        assert sock.connect_ex(('127.0.0.1', netport)) != 0
            if missing_port:
                print('FT891_PORT_PASS: saved missing port and reconnected on restart')
                return
            print(f'FT891_RESTART_PASS rigctl={with_rigctl}: full production startup, '
                  'legacy settings migration, front-panel tuning, normal quit, '
                  'relaunch and zero automatic tuning commands')
        except Exception:
            print('Recent CAT commands:', radio.commands[-50:])
            print((profile / 'process.log').read_text()[-3000:])
            raise
        finally:
            radio.close()


if __name__ == '__main__':
    executable = os.path.abspath(sys.argv[1])
    run(executable, False)
    run(executable, False, missing_port=True)
    if '--with-rigctl' in sys.argv:
        assert shutil.which('rigctl') and shutil.which('rigctld'), 'Install Hamlib'
        run(executable, True)
