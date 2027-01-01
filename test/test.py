from qa import *
import sqlite3
from contextlib import closing
db=Path(exe).parent/"data/golf.sqlite3"
def query(sql):
 with closing(sqlite3.connect(db)) as con:return con.execute(sql).fetchall()
def home(t):
 x=t.expect('Play 18 holes')
 assert 'Classic 16' in x
def leave(p,s):
 s.sendall(b'b');read(s,b'returning to the BBS.');expect_exit(p)
def start(t):
 t.expect('On the tee',b'\r')
 t.expect('Ready!',b'\r')
 time.sleep(.25)
 t.expect('POWER',b' ')
 time.sleep(1.72)
 t.expect('SNAP',b' ')
 time.sleep(.9)
 t.expect('In flight',b' ')
with session('drp',rows=24,practice=False,forced=True) as (p,s,r):
 t=Terminal(s,80,24);home(t)
 with session('drp',node=2,practice=False) as (p2,s2,r2):
  read(s2,b'already playing')
  with session('drp',node=3,practice=False,uid=100) as (p3,s3,r3):
   u=Terminal(s3);home(u);u.expect('On the tee',b'\r');u.expect('Resume round',b'q');leave(p3,s3)
 t.expect('>1 Colors',b'm')
 t.expect('Preview  Classic 16',b'1')
 t.expect('Preview  XTerm 256',b'\r')
 t.expect('XTerm 256',b's')
 t.expect('TEE PRACTICE',b't');t.expect('Play 18 holes',b'q')
 assert query('select count(*) from rounds')==[(1,)]
 start(t)
 saved=query("select * from rounds where player=1")
 assert saved[0][3]==1,saved
 p.kill()
print("PASS duplicate rejection, simultaneous different ID, practice isolation, terminated during animation")
with session('drp',node=8,name='NewHandle',practice=False) as(p,s,r):
 t=Terminal(s)
 a=t.expect('Welcome back')
 assert 'NewHandle' in a and ('Strokes 1' in a or 'Strokes 2' in a)
 assert saved==query("select * from rounds where player=1")
 t.expect('Abandon the saved',b'a');t.expect('XTerm 256',b'\r')
 t.expect('Stroke',b'\r');t.expect('SCORECARD',b's');t.expect('Resume round',b'q')
 leave(p,s)
with session('drp',node=9,practice=False) as(p,s,r):
 t=Terminal(s);t.expect('Welcome back');t.expect('Abandon the saved',b'a');t.expect('Play 18 holes',b'y')
 assert query("select status from rounds where player=1")==[('abandoned',)]
 leave(p,s)
print("PASS new node, renamed handle, scorecard, color, save, default No, confirmed abandon")
with session(practice=False) as(p,s,r):
 t=Terminal(s);t.expect('Golfer profile');assert 'Hidden Name' not in t.expect('Play 18 holes',b'\r')
 leave(p,s)
with session(practice=False,uid=28) as(p,s,r):
 t=Terminal(s);t.expect('Golfer profile');assert 'Hidden Name' in t.expect('Play 18 holes',b'r')
 leave(p,s)
with session(practice=False,uid=28) as(p,s,r):
 t=Terminal(s);assert 'Hidden Name' in t.expect('Play 18 holes');leave(p,s)
assert query('pragma integrity_check')==[('ok',)] and not query('pragma foreign_key_check')
print("PASS DOOR32 handle and real-name selection, SQLite integrity and foreign keys")
