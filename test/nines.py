"""Exercise the public keyboard path in a disposable copy of the packaged door."""
from qa import *
import sqlite3,zipfile,qa
from contextlib import closing

with tempfile.TemporaryDirectory(dir='.') as folder:
    root=Path(folder).resolve()
    qa.exe=str(package(root))
    db=root/'data/golf.sqlite3'
    def query(sql,*args):
        with closing(sqlite3.connect(db)) as conn:return conn.execute(sql,args).fetchall()
    def leave(t,p,s):
        t.expect('Back to BBS',b'q')
        s.sendall(b'b');expect_exit(p)
    for uid,key,idx,label,holes in [(801,b'f',1,'Front nine','1-9'),(802,b'B',2,'Back nine','10-18')]:
        with session('drp',uid=uid,rows=24,practice=False) as (p,s,r):
            t=Terminal(s,80,24)
            t.expect('Play 18 holes')
            length=t.expect('Round fee',b'l')
            assert '$500' in length and '$1000' in length and 'Selected' in length,length
            t.expect('Play 18 holes',b'q')
            t.expect('Round length',b'l');t.expect('Play '+label.lower(),key)
            price=t.expect('Prizes and Prices',b'p')
            assert 'Round fee  $500' in price and 'Finish  $1000' in price and 'Birdie  $25' in price,price
            assert 'Round fee  $1000' in t.expect('Round fee  $1000',b'a')
            t.expect('Play '+label.lower(),b'q')
            if idx==2:
                course=t.expect('Choose a course',b'g')
                assert label in course and 'Angel City' in course and '35' in course,course
                t.expect('18 holes',b'a');t.expect('Choose a course   /   Back nine',key)
            start=t.expect('On the tee',b'3' if idx==2 else b'\r')
            assert ('Hole  10' if idx==2 else 'Hole  1 ') in start,start
            card=t.expect('SCORECARD',b's')
            assert ('Holes '+holes) in card and 'Through 0 of 9' in card and ('Par 35' if idx==2 else 'Par 36') in card,card
            t.expect('On the tee',b'\r')
            t.expect('Ready!',b'\r');time.sleep(.25)
            t.expect('POWER ',b' ');t.expect('Shot result',wait=15)
            leave(t,p,s)
        sql="select route,hole,rev,fees,cash,x,y,card,lie,wind,mph from rounds r join players p on p.id=r.player where p.account=?"
        acct='BBSDEV.DRP/User-'+str(uid)
        saved=query(sql,acct)
        assert saved[0][:5]==(idx,9 if idx==2 else 0,1,600,4400),saved
        with session('drp',uid=uid,practice=False) as (p,s,r):
            t=Terminal(s)
            assert label in t.expect('Welcome back')
            t.expect('Stroke',b'\r');card=t.expect('SCORECARD',b's')
            assert 'Through 0 of 9' in card
            t.expect('Resume round',b'q');t.expect('Abandon the saved',b'a')
            t.expect('Play 18 holes',b'y');s.sendall(b'b');expect_exit(p)
        assert query(sql,acct)==saved
        print('PASS',label,'80x24 menu, pricing, card, charge, mid-hole save, resume and 18 default')
    # Snapshot of completed scoreboards with distinct scores and personal bests.
    with closing(sqlite3.connect(db)) as conn:
        for route,score in [(1,36),(1,37),(2,43),(0,76)]:
            conn.execute("insert into rounds(player,course,route,total,status,updated,card) values(1,'GP',?,?,'done',datetime('now'),?)",(route,score,'4 0 1 '*18))
        conn.commit()
    with session('drp',uid=801,practice=False) as (p,s,r):
        t=Terminal(s);t.expect('Play 18 holes')
        for menu in (b'c',b'y'):
            for key,score in [(menu,'76'),(b'F','36'),(b'b','43'),(b'a','76')]:
                txt=t.expect(score,key)
                assert all(other not in txt for other in ['36','37','43','76'] if other!=score),txt
            t.expect('Play 18 holes',b'q')
        t.expect('Choose a course',b'g');t.expect('Front nine',b'f')
        t.expect('Oso Municipal',b'4')
        assert 'Holes 1-9' in t.expect('SCORECARD',b's')
        leave(t,p,s)
    print('PASS filtered status, course boards, best score and direct G selection')
