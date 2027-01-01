from qa import *
import struct
def blank():return [[(32,7,0) for _ in range(80)] for _ in range(25)]
def save(name,grid):
 raw=bytes(c for row in grid for cell in row for c in cell)
 Path(name+'.tiles').write_bytes(raw)
class Screen:
 def __init__(self,s,cols=80,rows=25,utf=False):
  self.term=Terminal(s,cols,rows);self.s=s;self.grid=blank();self.utf=utf
 def frame(self,key=b'',clear=False):
  if key:self.s.sendall(key)
  raw=read(self.s,self.term.park,6)
  self.raw=raw
  self.size=len(raw)
  assert (b'\x1b[2J' in raw)==clear,(key,clear,raw[:90])
  if clear:self.grid=blank()
  data=raw[raw.index(b'\033['):].decode('utf8' if self.utf else 'cp437')
  x=y=0;fg=7;bg=0;bold=0
  for m in re.finditer(r'\x1b\[([0-9;]*)([HJm])|([^\033]+)',data):
   args,op,c=m.groups()
   if op=='H':
    y,x=[int(t)-1 for t in (args or '1;1').split(';')]
    y-=self.term.top;x-=self.term.left
   elif op=='m':
    codes=list(map(int,(args or '0').split(';')))
    while codes:
     n=codes.pop(0)
     if n==0:fg,bg,bold=7,0,0
     elif n==1:bold=8
     elif n in [38,48]:
      assert codes.pop(0)==5
      index=codes.pop(0);assert 16<=index<256
      if n==38:fg=index
      else:bg=index
     elif 30<=n<=37:fg=[0,4,2,6,1,5,3,7][n-30]+bold
     elif 40<=n<=47:bg=[0,4,2,6,1,5,3,7][n-40]
     else:raise AssertionError(n)
   elif c:
    for b in c.encode('cp437'):
     assert 0<=x<80 and 0<=y<23,(x,y,c)
     self.grid[y][x]=(b,fg,bg);x+=1
  assert (fg,bg)==(7,0)
  assert not self.line(22)[77:].strip()
  return self.snapshot()
 def line(self,y):return bytes(t[0] for t in self.grid[y]).decode('cp437')
 def snapshot(self):return tuple(tuple((32,7,0) if c==32 and b in (0,16) else (c,f,b) for c,f,b in row) for row in self.grid)
 def is256(self):return any(f>=16 or b>=16 for row in self.snapshot() for _,f,b in row)
 def check(self,flag):assert self.is256()==flag,[(x,y,c,f,b)for y,row in enumerate(self.snapshot()) for x,(c,f,b)in enumerate(row) if f>=16 or b>=16][:8]
def check_home(a,rich,auto=True):
 a.check(rich)
 hot,label,on,off=(213,70,203,244) if rich else (13,2,12,8)
 def check(y,x,text,ink):
  assert a.line(y)[x:x+len(text)]==text,(x,y,text,a.line(y))
  for ch,f,b in a.grid[y][x:x+len(text)]:
   if ch!=32:assert f==ink and b in (0,16),(text,ink,ch,f,b)
 for y,x,key,text in [(10,5,'G','Golf course'),(11,5,'D','Distances'),(12,5,'T','Practice'),
   (13,5,'C','Course top ten'),(14,5,'R','Rankings'),(10,26,'Y','Your status'),(11,26,'P','Prizes'),
   (12,26,'I','Instructions'),(16,5,'M','Display and Sound Options'),(17,5,'B','Back to BBS')]:
  check(y,x,key,hot)
  check(y,x+3,text,label)
 check(16,34,'XTerm 256' if rich else 'Auto (Classic 16)' if auto else 'Classic 16',on)
 if version>=21:assert 'Unicode' not in a.line(17)+a.line(22)
 assert not a.line(15)[5:41].strip()
version=int(sys.argv[2]) if len(sys.argv)>2 else 21
for h in (25,24):
 uid=int(sys.argv[3]) if len(sys.argv)>3 else 18100
 def open_home():
  return session('drp',uid=uid+h,rows=h,practice=False)
 with open_home() as(p,s,r):
  a=Screen(s,80,h)
  first=a.frame(clear=True);a.check(False)
  if version>=18:check_home(a,False)
  if h==25:save('club%d-16'%version,first)
  a.frame(b'm',clear=True);a.frame(b'\r');a.frame(b'\x1b[C')
  next_screen=a.frame(b'S',clear=True);a.check(True)
  if version>=18:check_home(a,True)
  if h==25:save('club%d-256'%version,next_screen)
  s.sendall(b'b');expect_exit(p)
 with open_home() as(p,s,r):
  a=Screen(s,80,h)
  a.frame(clear=True);a.check(True)
  if version>=18:check_home(a,True)
  a.frame(b'M',clear=True);a.frame(b'\x1b[D')
  a.frame(b's',clear=True);a.check(False)
  if version>=18:check_home(a,False,False)
  s.sendall(b'b');expect_exit(p)
 print('PASS 80x%d clubhouse, Classic, XTerm, Auto, M preview without clear and saved selection on reentry'%h)
