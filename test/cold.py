"""Race first board entry on a new day with a killed lock owner (isolated test)."""
from qa import *
import concurrent.futures as ct,zipfile,threading,shutil
import qa
with tempfile.TemporaryDirectory(dir='.') as folder:
    root=Path(folder).resolve()
    qa.exe=str(package(root))
    def visit(i):
        with session('drp',node=i,uid=i+500,practice=False,via='env') as (p,s,r):
            read(s,b'Play 18 holes',13)
            close.wait(14)
            s.sendall(b'b');expect_exit(p)
    close=threading.Event();close.set()
    visit(20)
    stamp=root/'data/last-maint.txt'
    stamp.unlink()
    with sp.Popen([sys.executable,'-u','-c',
         ('import msvcrt,time;h=open("data/maint.loc","r+b");msvcrt.locking(h.fileno(),msvcrt.LK_NBLCK,1);print("held");time.sleep(25)' if os.name=='nt' else
          'import fcntl,time;h=open("data/maint.loc","r+b");fcntl.flock(h,fcntl.LOCK_EX);print("held");time.sleep(25)')],
         cwd=root,stdout=sp.PIPE,creationflags=getattr(sp,'CREATE_NO_WINDOW',0)) as owner:
        assert owner.stdout.readline().strip()==b'held'
        assert sp.run([qa.exe,'--maint'],env=env,capture_output=True).returncode==3
        owner.kill();owner.wait()
    close.clear()
    with ct.ThreadPoolExecutor(max_workers=8) as pool:
        jobs=[pool.submit(visit,i+1) for i in range(8)]
        end=time.monotonic()+12
        while len(list((root/'data').glob('*.playing')))<8 and time.monotonic()<end:time.sleep(.04)
        active=len(list((root/'data').glob('*.playing')))
        close.set()
        for job in jobs:job.result()
    assert active==8,active
    assert len(list((root/'backups/daily').glob('golf-*/complete.txt')))==1
    assert stamp.exists()
    logs=''.join(x.read_text() for x in (root/'logs').glob('*.log'))
    assert logs.count('Maintenance complete')==2
    print('PASS terminated lock owner, eight concurrent arrivals and a single daily snapshot')
