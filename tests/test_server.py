#!/usr/bin/env python3

import os, re, signal, socket, subprocess, sys, tempfile, threading, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'tools'))
from check_server import fetch, free_port, ready, stop  # supplied helpers

SERVER = Path(sys.argv[1] if len(sys.argv) > 1 else './wserver').resolve()


def launch(root, workers, capacity, policy, limit, trace=True):
    port = free_port()
    env = dict(os.environ, TRACE='1' if trace else '0')
    p = subprocess.Popen([str(SERVER), '-d', str(root), '-p', str(port), '-t', str(workers),
                          '-b', str(capacity), '-s', policy, '-n', str(limit)],
                         stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env)
    return p, port


def order_run(root, policy, names):
    """1 worker is held busy by a stalled download while `names` queue up."""
    p, port = launch(root, 1, 8, policy, len(names) + 1)
    slow = socket.socket()
    slow.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024)
    slow.settimeout(5)
    threads = []
    try:
        ready(p, port)
        slow.connect(('127.0.0.1', port))
        slow.sendall(b'GET /blocked.bin HTTP/1.0\r\n\r\n')
        slow.recv(1)                      # worker is now busy with this transfer
        for n in names:                   # arrival order is the list order
            t = threading.Thread(target=fetch, args=(port, n, 10)); t.start()
            threads.append(t); time.sleep(0.3)
        slow.close()                      # free the worker; the queue drains
        for t in threads: t.join()
        out, err = p.communicate(timeout=10)
        assert p.returncode == 0, 'server failed: ' + err
        assert out.splitlines()[1].startswith(str(len(names) + 1) + ','), 'wrong completed count'
        takes = [(int(i), int(b)) for i, b in re.findall(r'TAKE id=(\d+) bytes=(\d+)', err)]
        assert len(takes) == len(names) + 1, 'expected one selection per request'
        return takes[1:]                  # drop the blocker
    finally:
        slow.close(); stop(p)


def main():
    assert SERVER.is_file(), 'build first: make wserver'
    with tempfile.TemporaryDirectory(prefix='cosc372-itest-') as d:
        root = Path(d)
        with (root / 'blocked.bin').open('wb') as f: f.truncate(64 * 1024 * 1024)
        (root / 'big.bin').write_bytes(b'x' * 200000)
        (root / 'mid.bin').write_bytes(b'x' * 5000)
        (root / 'tiny1.txt').write_bytes(b'x' * 10)
        (root / 'tiny2.txt').write_bytes(b'y' * 10)
        names = ['big.bin', 'tiny1.txt', 'mid.bin', 'tiny2.txt']

        got = order_run(root, 'FIFO', names)
        assert [b for _, b in got] == [200000, 10, 5000, 10], f'FIFO order wrong: {got}'
        assert [i for i, _ in got] == sorted(i for i, _ in got), 'FIFO ids not in arrival order'
        print('PASS: FIFO selects in arrival order')

        got = order_run(root, 'SFF', names)
        assert [b for _, b in got] == [10, 10, 5000, 200000], f'SFF order wrong: {got}'
        assert got[0][0] < got[1][0], 'SFF tie not broken by arrival order'
        print('PASS: SFF selects smallest first; equal sizes keep arrival order')

        # Queue full: capacity 1 and one stalled worker; accept loop must wait, nothing is lost.
        p, port = launch(root, 1, 1, 'FIFO', 5, trace=False)
        slow = socket.socket(); slow.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024); slow.settimeout(5)
        try:
            ready(p, port); slow.connect(('127.0.0.1', port))
            slow.sendall(b'GET /blocked.bin HTTP/1.0\r\n\r\n'); slow.recv(1)
            ts = [threading.Thread(target=fetch, args=(port, 'tiny1.txt', 10)) for _ in range(4)]
            for t in ts: t.start(); time.sleep(0.2)
            assert p.poll() is None, 'server exited with a full queue'
            slow.close()
            for t in ts: t.join()
            out, err = p.communicate(timeout=10)
            assert p.returncode == 0 and out.splitlines()[1].startswith('5,'), 'full queue lost work'
        finally:
            slow.close(); stop(p)
        print('PASS: full queue blocks the accepting thread without losing requests')

        # Shutdown with idle workers: 8 workers, 1 request.
        p, port = launch(root, 8, 8, 'FIFO', 1, trace=False)
        try:
            ready(p, port); assert fetch(port, 'tiny1.txt')[0] == 200
            out, err = p.communicate(timeout=5)
            assert p.returncode == 0 and out.splitlines()[1].startswith('1,0,'), 'idle workers did not exit'
        finally:
            stop(p)
        print('PASS: idle workers wake and exit at shutdown')

        # -n 0 runs until interrupted: first Ctrl+C = clean shutdown after the next request.
        p, port = launch(root, 2, 8, 'FIFO', 0, trace=False)
        try:
            ready(p, port); assert fetch(port, 'tiny1.txt')[0] == 200
            time.sleep(0.3); assert p.poll() is None, 'server with -n 0 exited by itself'
            p.send_signal(signal.SIGINT); time.sleep(0.3)
            assert p.poll() is None, 'first Ctrl+C should wait for the next request'
            assert fetch(port, 'tiny1.txt')[0] == 200, 'request after Ctrl+C was dropped'
            out, err = p.communicate(timeout=5)
            assert p.returncode == 0 and out.splitlines()[1].startswith('2,0,'), 'no clean shutdown after Ctrl+C'
        finally:
            stop(p)
        print('PASS: first Ctrl+C drains and prints statistics')

        # Second Ctrl+C quits immediately.
        p, port = launch(root, 2, 8, 'FIFO', 0, trace=False)
        try:
            ready(p, port)
            p.send_signal(signal.SIGINT); time.sleep(0.2); p.send_signal(signal.SIGINT)
            p.communicate(timeout=5)
            assert p.returncode == 130, 'second Ctrl+C did not exit immediately'
        finally:
            stop(p)
        print('PASS: second Ctrl+C exits immediately')
    print('All integration tests passed.')


if __name__ == '__main__':
    try: main()
    except Exception as e: raise SystemExit(f'FAIL: {type(e).__name__}: {e}')