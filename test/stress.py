from qa import *
import sqlite3,hashlib
from contextlib import closing,ExitStack
db=Path(exe).parent/'data/golf.sqlite3'
def rows(sql):
 with closing(sqlite3.connect(db)) as c:return c.execute(sql).fetchall()
def exits(p,s):
 s.sendall(b'b');read(s,b'returning to the BBS.');expect_exit(p)
with ExitStack() as calls:
 nodes=[]
 for i in range(8):
  p,s,r=calls.enter_context(session('drp',uid=9000+i,node=50+i,practice=False,rows=24))
  t=Terminal(s,80,24);t.expect('Play 18 holes')
  t.expect('On the tee',b'\r')
  t.expect('Ready!',b'\r')
  nodes.append((p,s,t))
 time.sleep(.2)
 for p,s,t in nodes:s.sendall(b' ')
 for p,s,t in nodes:t.expect('POWER ')
 for p,s,t in nodes:t.expect('Shot result',wait=14)
 for p,s,t in nodes:
  a=t.expect('Resume round',b'q');assert '$3900' in a
  exits(p,s)
assert rows("SELECT count(*) FROM rounds r JOIN players p ON p.id=r.player WHERE p.account LIKE '%User-900_' AND r.rev=1 AND r.fees=1100 AND p.cash=3900")==[(8,)]
print('PASS 8 simultaneous processes, automatic shot resolution, first-stroke fees, saved rows')
with session('drp',uid=9004,practice=False) as(p,s,r):
 t=Terminal(s);t.expect('Welcome back');t.expect('Resume round',b'm')
 t.expect('Overall rankings',b'r');t.expect('Resume round',b'q')
 t.expect('One personal best',b'c');t.expect('Oso Municipal',b'4');t.expect('Resume round',b'q')
 t.expect('Prizes and Prices',b'p');t.expect('Resume round',b'q')
 t.expect('Stroke',b'\r');t.expect('Ready!',b'\r');time.sleep(.2)
 t.expect('POWER ',b' ');s.close();expect_exit(p)
assert rows("SELECT rev FROM rounds r JOIN players p ON p.id=r.player WHERE p.account LIKE '%User-9004'")==[(1,)]
assert rows('pragma integrity_check')==[('ok',)] and not rows('pragma foreign_key_check')
print('PASS standings, prizes, course records, disconnect during meter, integrity and FK checks')
