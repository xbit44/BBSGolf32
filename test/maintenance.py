"""Run against a package in an isolated working directory."""
from qa import *
from contextlib import closing
import sqlite3, hashlib, shutil, zipfile
if os.name=='nt':import msvcrt
else:import fcntl
from datetime import date
with tempfile.TemporaryDirectory(dir='.') as folder:
    import qa
    root=Path(folder).resolve()
    app=qa.exe=str(package(root))
    ini=root/('BBSGOLF32.ini' if os.name=='nt' else 'bbsgolf32.ini')
    config=ini.read_text()
    def cmd(arg,rc=0,e=env):
        p=sp.run([app,arg],env=e,stdin=sp.DEVNULL,capture_output=True,timeout=10)
        assert p.returncode==rc,(arg,rc,p.returncode,p.stdout,p.stderr)
        return p.stdout
    def files():
        return {f.relative_to(root):hashlib.sha256(f.read_bytes()).hexdigest() for f in root.rglob('*') if f.is_file()}
    def closegame(p,s):
        s.sendall(b'b');expect_exit(p)
    before=files()
    assert b'13 passed' in cmd('--check') and files()==before
    ini.unlink()
    before=files();assert b'WARN' in cmd('--check',1) and files()==before
    cmd('--maint');assert ini.read_text()==config
    for invalid in ['AutoMaint=Oops','BackupKeep=0','BackupPath=data','DataPath=local','SwingSpeed=12']:
        ini.write_text(config.replace(next(x for x in config.splitlines() if x.startswith(invalid.split('=')[0]+'=')),invalid))
        before=files()
        assert b'FAIL' in cmd('--check',2) and files()==before
    cmd('--editor',2,dict(env,BBSDEV_DRP='missing.drp'))
    cmd('--maint',2,dict(env,BBSDEV_DRP='missing.drp'))
    cmd('--setup',2);cmd('--daily',2)
    ini.write_text(config.replace('DataPath=data','DataPath=board saves').replace('BackupPath=backups','BackupPath=backup sets').replace('BackupKeep=7','BackupKeep=2'))
    print('PASS read-only checks, missing INI generation, invalid settings, overlap, BBS context, removed switches')
    data=root/'board saves';db=data/'golf.sqlite3'
    stamp=data/'last-maint.txt'
    daily=root/'backup sets/daily'
    def query(sql,file=db):
        with closing(sqlite3.connect(file)) as c:return c.execute(sql).fetchall()
    with session('drp',via='env',practice=False) as(p,s,r):
        t=Terminal(s);t.expect('Play 18 holes')
        t.expect('On the tee',b'\r')
        assert stamp.read_text().strip()==date.today().isoformat()
        assert b'Node' in cmd('--maint',3)
        assert b'Node' in cmd('--editor',3)
        stamp.write_text('2000-01-01')
        with session('drp',uid=588,practice=False) as(p2,s2,r2):
            Terminal(s2).expect('Play 18 holes')
            assert stamp.read_text()=='2000-01-01'
            closegame(p2,s2)
        s.sendall(b'q');t.expect('Resume round');closegame(p,s)
    with session('drp',uid=588,practice=False) as(p,s,r):
        Terminal(s).expect('Play 18 holes')
        assert stamp.read_text().strip()==date.today().isoformat()
        closegame(p,s)
    print('PASS live --maint and --editor exclusion, automatic first caller, deferred midnight retry, custom paths')
    ini.write_text(ini.read_text().replace('AutoMaint=Yes','AutoMaint=No'))
    stamp.unlink()
    with session('drp',uid=588,practice=False) as(p,s,r):
        Terminal(s).expect('Play 18 holes');assert not stamp.exists();closegame(p,s)
    timing=[]
    for i in range(4):
        stamp.unlink(missing_ok=True)
        begin=time.monotonic();cmd('--maint');timing.append(round(1000*(time.monotonic()-begin)))
        assert len(list(daily.iterdir()))==2
        assert b'already complete' in cmd('--maint')
    for folder in daily.iterdir():
        assert (folder/'complete.txt').exists() and query('pragma integrity_check',folder/'board.sqlite3')==[('ok',)]
    print('PASS scheduled mode, rotation and once per day. wall ms',timing)
    with open(data/'maint.loc','r+b') as lock:
        msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1) if os.name=='nt' else fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        with session('drp',practice=False) as(p,s,r):
            read(s,b'Q returns');start=time.monotonic();s.sendall(b'q');expect_exit(p)
            assert time.monotonic()-start<3
        with session('drp',practice=False) as(p,s,r):
            read(s,b'Q returns');start=time.monotonic()
            read(s,b'contact your Sysop',36)
            elapsed=time.monotonic()-start
            assert 29<elapsed<32,elapsed
            expect_exit(p)
        with session('drp',practice=False) as(p,s,r):
            read(s,b'Q returns');start=time.monotonic()
            msvcrt.locking(lock.fileno(),msvcrt.LK_UNLCK,1) if os.name=='nt' else fcntl.flock(lock,fcntl.LOCK_UN)
            read(s,b'Welcome back',7)
            assert 4<time.monotonic()-start<7
            s.sendall(b'q');read(s,b'Resume round');closegame(p,s)
    print('PASS Q exit, 30s timeout and five second admission. Measured timeout',round(elapsed,2))
    stamp.unlink()
    previous=files()
    db.rename(data/'saved')
    db.write_bytes(b'corrupt')
    assert b'FAIL' in cmd('--check',2)
    cmd('--maint',2)
    assert not stamp.exists()
    assert all(files().get(k)==v for k,v in previous.items() if k.is_relative_to(daily.relative_to(root)))
    db.unlink();(data/'saved').rename(db)
    cmd('--maint')
    logs=''.join(x.read_text() for x in (root/'logs').glob('*.log'))
    assert 'timed out' in logs and 'deferred' in logs
    print('PASS corrupt source rejected, previous snapshots retained and failure retried')
