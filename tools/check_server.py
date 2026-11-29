import argparse
import concurrent.futures
import csv
import io
import math
from pathlib import Path
import socket
import struct
import subprocess
import tempfile
import time
import urllib.error
import urllib.request


def free_port():
    with socket.socket() as connection:
        connection.bind(('127.0.0.1', 0))
        return connection.getsockname()[1]


def fetch(port, name, timeout=8):
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    try:
        with opener.open(f'http://127.0.0.1:{port}/{name}', timeout=timeout) as response:
            return response.status, response.read()
    except urllib.error.HTTPError as error:
        return error.code, error.read()


def start(executable, root, workers, policy, limit):
    port = free_port()
    process = subprocess.Popen(
        [str(executable), '-d', str(root), '-p', str(port), '-t', str(workers),
         '-b', '1', '-s', policy, '-n', str(limit)],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    return process, port


def ready(process, port):
    for _ in range(100):
        if process.poll() is not None:
            output, errors = process.communicate()
            raise AssertionError('Server exited at startup: ' + errors + output)
        try:
            if fetch(port, '__course_ready_probe__', timeout=1)[0] == 404:
                return
        except (OSError, urllib.error.URLError):
            pass
        time.sleep(0.03)
    raise AssertionError('Server did not answer the readiness request')


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.communicate(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.communicate()


def check_statistics(output, completed, failed):
    rows = list(csv.DictReader(io.StringIO(output)))
    assert len(rows) == 1, 'Expected a CSV header and one statistics row'
    row = rows[0]
    assert list(row) == ['completed', 'failed', 'mean_queue_seconds', 'mean_service_seconds'], 'Wrong CSV columns'
    assert int(row['completed']) == completed, 'Wrong completed count'
    assert int(row['failed']) == failed, 'Wrong failed count'
    for name in ['mean_queue_seconds', 'mean_service_seconds']:
        value = float(row[name])
        assert math.isfinite(value) and value >= 0, 'Invalid timing mean: ' + name


def transfers(executable, root, expected, workers, policy):
    process, port = start(executable, root, workers, policy, 24)
    try:
        ready(process, port)
        names = list(expected)
        requests = [names[i % len(names)] for i in range(24)]
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as clients:
            replies = list(clients.map(lambda name: fetch(port, name), requests))
        for name, reply in zip(requests, replies):
            assert reply == (200, expected[name]), 'Incorrect response for ' + name
        output, errors = process.communicate(timeout=7)
        assert process.returncode == 0, 'Server failed: ' + errors
        check_statistics(output, 24, 0)
    finally:
        stop(process)


def overlap(executable, root, expected):
    with (root / 'blocked.bin').open('wb') as file:
        file.truncate(64 * 1024 * 1024)
    process, port = start(executable, root, 2, 'FIFO', 2)
    slow = socket.socket()
    slow.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024)
    slow.settimeout(3)
    try:
        ready(process, port)
        slow.connect(('127.0.0.1', port))
        slow.sendall(b'GET /blocked.bin HTTP/1.0\r\n\r\n')
        assert slow.recv(1), 'Large response did not start'
        assert fetch(port, 'small.txt', timeout=2) == (200, expected['small.txt']), 'Small request was blocked'
        slow.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0))
        slow.close()
        output, errors = process.communicate(timeout=7)
        assert process.returncode == 0, 'Server failed after disconnect: ' + errors
        check_statistics(output, 2, 1)
    finally:
        slow.close()
        stop(process)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--server', default='./wserver')
    executable = Path(parser.parse_args().server).resolve()
    if not executable.is_file():
        raise SystemExit('Build the server first with make wserver')
    for arguments in [
        ['-t', '0'], ['-t', '9'], ['-t', '2abc'], ['-b', '0'], ['-b', '17'],
        ['-p', '0'], ['-n', '-1'], ['-n', '1000001'], ['-s', 'other'],
        ['-d'], ['extra'], ['-x'],
    ]:
        result = subprocess.run([str(executable), *arguments], capture_output=True, timeout=3)
        assert result.returncode != 0, 'Accepted invalid arguments: ' + ' '.join(arguments)
    print('PASS: invalid settings are rejected', flush=True)
    with tempfile.TemporaryDirectory(prefix='cosc372-check-') as directory:
        root = Path(directory)
        expected = {'small.txt': b'small file\n', 'large.bin': bytes(range(256)) * 8192, 'empty.txt': b''}
        for name, contents in expected.items():
            (root / name).write_bytes(contents)
        for workers, policy in [(2, 'FIFO'), (4, 'FIFO'), (2, 'SFF'), (4, 'SFF')]:
            transfers(executable, root, expected, workers, policy)
            print(f'PASS: {workers} workers, {policy}: files, counts, capacity 1, and shutdown', flush=True)
        overlap(executable, root, expected)
        print('PASS: overlapping transfers and a failed-client count', flush=True)
    print('Also test FIFO/SFF order, equal-size ties, and your own queue operations.')


if __name__ == '__main__':
    try:
        main()
    except Exception as error:
        raise SystemExit(f'FAIL: {type(error).__name__}: {error}')
