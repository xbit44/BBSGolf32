"""Run against an extracted game in a fresh, private directory."""
from qa import *
import sqlite3
from contextlib import closing
db=Path(exe).parent/"data/golf.sqlite3"
def query(sql):
    with closing(sqlite3.connect(db)) as con:return con.execute(sql).fetchall()
def leave(p,s,r):
    s.sendall(b'b');read(s,b'returning to the BBS.');expect_exit(p)
    r.sendall(b'HOST_READY');read(s,b'HOST_READY')
    s.sendall(b'K');r.settimeout(1);assert r.recv(1)==b'K'
with tempfile.TemporaryDirectory() as td:
    node=Path(td)
    path=node/'doordrop.ini'
    path.write_text('FILE_TIME=2027-01-01T00:00:00\nSYS_NAME=Board\nSYS_OP=Admin\nSYS_SOFTWARE=Host\nSYS_NODE_NUM=1\nCOMM_TYPE=socket\nCOMM_HANDLE=1234\nCOMM_CHARSET=CP437\nUSER_ALIAS=Test\nUSER_NUMBER=42\nUSER_KEY=test\nTERM_TYPE=ansi\nTERM_COLS=80\nTERM_ROWS=25\nTIME_LEFT=0\n')
    original=path.read_bytes()
    def deny(*args,**extra):
        r=sp.run([exe,*args],env={**env,**extra},cwd=node,capture_output=True,timeout=4)
        assert r.returncode!=0 and len(r.stderr+r.stdout)>0,(args,r)
    for cmd in ('--check','--editor','--maint','--sync','--check-hub'):
        deny(cmd,DOORDROP_INI=str(path))
    deny(DOORDROP_INI=str(path),BBSDEV_DRP=str(path))
    second=node/'other.ini';second.write_bytes(original)
    deny('--drop',str(second),DOORDROP_INI=str(path))
    for before,after in [(b'0\n',b'0\n'),(b'socket',b'stdio'),(b'USER_KEY=test',b'USER_KEY=../x'),(b'TERM_COLS=80',b'TERM_COLS=79'),(b'CP437',b'unsupported'),(b'COMM_HANDLE=1234',b'COMM_HANDLE=0'),(b'USER_ALIAS=Test',b'USER_ALIAS='),(b'USER_NUMBER=42',b'USER_NUMBER=-1'),(b'ansi',b'dumb'),(b'Admin',b'A\0B'),(b'USER_KEY=test',b'OTHER=test')]:
        data=original if before==after else original.replace(b'TIME_LEFT=0',b'TIME_LEFT=600').replace(before,after)
        path.write_bytes(data)
        deny('--drop',str(path));assert path.read_bytes()==data
    assert not db.exists()
print('PASS invalid launches, expired time, conflicting paths and hosted Sysop commands rejected')
with session('drp',uid=71,name='OldName',practice=False,forced=True) as(p,s,r):
    t=Terminal(s);t.expect('Play 18 holes')
    t.expect('On the tee',b'\r');t.expect('Ready!',b'\r')
    time.sleep(.25);t.expect('POWER',b' ');time.sleep(1.72)
    t.expect('SNAP',b' ');time.sleep(.9);t.expect('In flight',b' ')
    saved=query('select * from rounds')
    assert saved[0][3]==1
    p.kill()
with session('sfxini',uid=71,node=2,name='Café',via='both',practice=False,rows=24) as(p,s,r):
    t=Terminal(s,80,24);a=t.expect('Welcome back')
    assert 'Café' in a and 'Strokes' in a and saved==query('select * from rounds'),a
    assert query("select account from players")==[('BBSDEV.DRP/User-71',)]
    with session('drp',uid=71,node=3,practice=False) as(p2,s2,r2):read(s2,b'already playing')
    t.expect('Stroke',b'\r');t.expect('SCORECARD',b's');t.expect('Resume round',b'q')
    leave(p,s,r)
print('PASS SFX saved stroke, account, alias change, duplicate session guard, scorecard and socket return')
with session('door32',uid=71,practice=False) as(p,s,r):
    t=Terminal(s);t.expect('Golfer profile');t.expect('Play 18 holes',b'r');leave(p,s,r)
with session('syncini',uid=71,practice=False) as(p,s,r):
    t=Terminal(s);a=t.expect('Play 18 holes')
    assert 'Hidden Name' in a and len(query('select * from players'))==2,a
    leave(p,s,r)
print('PASS Synchronet DOOR32 account and display preference carried forward with separate SFX identity')
for uid,via,utf,wire in [(80,'env',True,'CP437'),(81,'dir',False,'UTF-8'),(82,'envdir',True,'UTF-8'),(83,'file',False,'CP437')]:
    with session('sfxini',uid=uid,name='André',via=via,practice=False,file_utf=utf,charset=wire,fields={'TIME_LEFT':None if uid==83 else 1740}) as(p,s,r):
        t=Terminal(s,charset=wire);a=t.expect('Play 18 holes')
        assert 'André' in a and ('No set limit' if uid==83 else 'min') in a,a
        leave(p,s,r)
assert query('pragma integrity_check')==[('ok',)] and not query('pragma foreign_key_check')
print('PASS environment, node directory, explicit path, CP437 and UTF-8 independently, timed and unlimited, SQLite integrity')
