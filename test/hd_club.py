"""Exercise the packaged APC clubhouse with a simulated cache and no hub.
Usage: python hd_club.py path/to/package.zip (set GOLF_TEST_NODES to a short test path).
"""
import base64
import hashlib
import re
import select
import tempfile
from pathlib import Path

import qa

END = b'\x1b\\'
APC = re.compile(rb'\x1b_SyncTERM:(.*?)\x1b\\', re.S)


def frame(sock, cache, key=b''):
    if key:
        sock.sendall(key)
    data = bytearray()
    start = 0
    # Never treat a pause during an image transfer as a complete frame.
    while select.select([sock], [], [], 6 if not data or data.find(b'\x1b_', start) >= 0 else .45)[0]:
        part = sock.recv(65536)
        assert part, 'door ended during frame'
        data.extend(part)
        while (end := data.find(END, start)) >= 0:
            command = bytes(data[start:end]).rsplit(b'\x1b_SyncTERM:', 1)[-1]
            start = end + len(END)
            if command.startswith(b'C;S;'):
                _, _, name, encoded = command.split(b';', 3)
                image = base64.b64decode(encoded, validate=True)
                assert image.startswith(b'P6\n')
                cache[name] = hashlib.md5(image).hexdigest().encode()
            elif command.startswith(b'C;L;'):
                name = command[4:]
                entry = name + b'\t' + cache[name] + b'\n' if name in cache else b''
                sock.sendall(b'\x1b_SyncTERM:C;L\n' + entry + END)
    return bytes(data)


def enter(sock, cache):
    qa.read(sock, b'\x1b[c')
    sock.sendall(b'\x1b[=67;84;101;114;109;2;3c')
    qa.read(sock, b'\x1b[<c')
    sock.sendall(b'\x1b[<0;4;6;7c')
    qa.read(sock, b'bg4_probe.ppm' + END)
    sock.sendall(b'\x1b[6;16;8t\x1b_SyncTERM:C;L\n' + END)
    qa.read(sock, b'Q;libsndfile' + END)
    sock.sendall(b'\x1b[=7;100;0n')
    return frame(sock, cache)


def check_club(data, stage):
    # Reassemble positioned ANSI runs, including any text beyond the label.
    assert b'P;Paste' in data and b'LoadPPM' in data, (stage, data[-80:])
    text = APC.sub(b'', data).split(b'\x1b[2J')[-1]
    cells = [bytearray(b' ' * 80) for _ in range(24)]
    row = col = 0
    for m in re.finditer(rb'\x1b\[([0-9;]*)([Hm])|([^\x1b]+)', text):
        values, op, chunk = m.groups()
        if op == b'H':
            row, col = [int(v) - 1 for v in values.split(b';')]
        elif chunk:
            assert 0 <= row < 24 and 0 <= col <= 80 - len(chunk), (stage, row, col, chunk[:40])
            cells[row][col:col+len(chunk)] = chunk
            col += len(chunk)
    menu = [bytes(line[:34]).rstrip() for line in cells]
    idx = menu.index(b'  N  Network Golf')
    assert menu[idx+1] == b'  M  Display and Sound Options', menu
    back = menu[idx+2]
    print(stage, repr(back), flush=True)
    assert back == b'  B  Back to BBS', ('extra exit-row text', back)
    assert sum(line.count(b'Networ') for line in menu) == 1, menu
    assert b'38;2;82;97;117' in text  # Disabled option uses gray.


with tempfile.TemporaryDirectory(dir='.') as directory:
    root = Path(directory).resolve()
    qa.exe = str(qa.package(root))
    assert b'Enabled=No' in Path(qa.exe).with_suffix('.ini').read_bytes().split(b'[Network]')[1]
    for case, (rows, charset) in enumerate([(24, 'UTF-8'), (25, 'IBM437'), (24, 'IBM437'), (25, 'UTF-8')]):
        prefix = f'80x{rows} {charset} '
        cache = {}
        with qa.session('drp', rows=rows, uid=700+case, practice=False, charset=charset) as (p,s,r):
            check_club(enter(s, cache), prefix+'entry')
            check_club(frame(s, cache, b'\x0c'), prefix+'redraw')
            assert b'P;Paste' in frame(s, cache, b't')
            check_club(frame(s, cache, b'q'), prefix+'practice return')
            assert b'On the tee' in frame(s, cache, b'\r')
            saved = frame(s, cache, b'q')
            assert b'Resume round' in saved
            check_club(saved, prefix+'round return')
            check_club(frame(s, cache, b'\x0c'), prefix+'saved redraw')
            s.sendall(b'b')
            qa.expect_exit(p)
    print('PASS single Network Golf entry and clean exit row')
