import subprocess as sp,os,sys,socket,contextlib,time,tempfile,pathlib,re,datetime
from pathlib import Path
exe=str(Path(sys.argv[1]).resolve())
env=dict(os.environ)
for k in ('DOORDROP_INI','BBSDEV_DRP','OPENDOORS_LOCAL_DISPLAY','TASK','DOOR','DORINFO','PCBOARD','RA','BBS','SBBSNNUM'):env.pop(k,None)
def read(s,token,t=5):
    data=b''
    end=time.monotonic()+t
    while token not in data and time.monotonic()<end:
        try:
            s.settimeout(max(.01,end-time.monotonic())); a=s.recv(16384)
        except socket.timeout: break
        if not a: break
        data+=a
    if token not in data:raise AssertionError((token,repr(data[-400:])))
    return data
@contextlib.contextmanager
def session(mode='door32',node=7,charset='IBM437',deadline='',via='file',ansi=True,name='Xbit',columns=80,rows=25,practice=True,uid=42,forced=False,real_name='Hidden Name',account=None,file_utf=False,fields=None):
    with tempfile.TemporaryDirectory(dir=os.getenv('GOLF_TEST_NODES','.'),prefix='n ') as sub,socket.create_server(('127.0.0.1',0)) as listen,socket.create_connection(listen.getsockname()) as peer:
        folder=Path(sub).resolve()
        remote,_=listen.accept()
        with remote:
            remote.set_inheritable(True)
            handle=remote.fileno()
            peer.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
            args=[exe]; e=env.copy()
            named=mode in ('sfxini','syncini')
            if named:
                sync=mode=='syncini'
                file=folder/('doordrop.ini' if sync else 'DOORDROP.INI')
                items=dict(FILE_TIME="2027-01-01T12:00:00-08:00",SYS_SOFTWARE="Synchronet" if sync else "Spitfire-X BBS 1.0",
                    SYS_NAME="Example",SYS_OP="Operator",SYS_NODE_NUM=node,SYS_VENDOR="SBBS" if sync else "SFX",
                    COMM_TYPE="socket",COMM_HANDLE=handle,COMM_CHARSET="CP437" if charset=="IBM437" else charset,
                    USER_ALIAS=name,USER_NUMBER=uid,USER_KEY=account or (f"{uid}-1234" if sync else f"User-{uid}"),
                    TERM_TYPE="ansi" if ansi else "dumb",TERM_COLS=columns,TERM_ROWS=rows,TIME_LEFT=1740)
                if sync:items["USER_REALNAME"]=real_name
                if file_utf:items["FILE_UTF8"]=1
                items.update(fields or {})
                data="; test\r\n[file]\r\n"
                for k,v in items.items():
                    if v is None:continue
                    if k in ('SYS_SOFTWARE','COMM_TYPE','USER_ALIAS','TERM_TYPE','TIME_LEFT'):data+='['+k.split('_')[0].lower()+']\r\n'
                    data+=f"{k}={v}\r\n"
                data+="[x-sfx]\r\nX_SFX_LEVEL=999\r\nUSER_ALIAS=Ignored\r\n\x1a\r\n"
                file.write_bytes(data.encode("utf8" if file_utf else "cp437"))
            elif mode=='door32':
                file=folder/'DOOR32.SYS'
                file.write_text(f'2\n{handle}\n38400\nTest BBS\n{uid}\n{real_name}\n{name}\n42\n29\n{int(ansi)}\n{node}\n',encoding='cp437')
            else:
                file=folder/'BBSDEV.DRP'
                if account is None:account=f'User-{uid}'
                file.write_text(f'1.0\nsocket\n{handle}\n{name}\n{account}\n{columns}\n{rows}\n{"Y" if ansi else "N"}\nN\n1.332\n{deadline}\n{charset}\nen-US\nTest BBS\nExample\nOperator\n42\n{node}\nN\n',encoding='utf8')
            if via in ('env','both','envdir'):e['DOORDROP_INI' if named else 'BBSDEV_DRP']=str(file)
            if via!='env':args+=['--drop',str(folder if via in ('dir','envdir') else file)]
            original=file.read_bytes()
            p=sp.Popen(args,cwd=folder,env=e,stdin=sp.DEVNULL,stdout=sp.PIPE,stderr=sp.PIPE,**(dict(close_fds=False,creationflags=sp.CREATE_NO_WINDOW)
                       if os.name=='nt' else dict(pass_fds=(handle,))))
            try:
                if practice and ansi and columns>=80 and rows>=24:
                    read(peer,Terminal(peer,columns,rows).park,5)
                    peer.sendall(b't')
                yield p,peer,remote
                out,err=p.communicate(timeout=6)
                assert p.returncode==((1 if os.name=='nt' else -9) if forced else 0),(p.returncode,out[-200:],err[-200:])
                assert file.read_bytes()==original
                if named:assert list(folder.iterdir())==[file]
            finally:
                if p.poll()==None:p.kill()
                out,err=p.communicate()
                if p.returncode and not forced:print('child status',p.returncode,repr(out[-140:]),repr(err[-180:]))

def expect_exit(p,t=6):
    status=p.wait(t);assert status==0,(status,p.stderr.read()[:180])
def quit(p,s,r):
    s.sendall(b'q')
    read(s,b'progress.')
    s.sendall(b'b')
    read(s,b'returning to the BBS.')
    expect_exit(p)
    r.sendall(b'HOST_READY')
    read(s,b'HOST_READY')
    s.sendall(b'K')
    r.settimeout(1)
    assert r.recv(1)==b'K'

import select,shutil
class Terminal:
    def __init__(self,s,cols=80,rows=25,charset='cp437'):
        self.s=s;self.cols=cols;self.rows=rows;self.charset=charset
        self.reset()
        self.clears=0;self.bytes=0
        self.left=(cols-80)//2;self.top=(rows-24)//2
        self.park=f'\033[{self.top+23};{self.left+78}H'.encode()
    def reset(self):
        self.data=[[' ']*self.cols for _ in range(self.rows)]
        self.x=self.y=0
    def step(self):
        b=read(self.s,self.park,4)
        self.bytes+=len(b)
        a=re.sub(rb'\xff\xfd\x05',b'',b).decode(self.charset)
        for m in re.finditer(r'\x1b\[([0-9;]*)([HJm])|([^\033]+)',a):
            vals,op,chunk=m.groups()
            if op=='J':
                self.reset();self.clears+=1
            elif op=='H':
                self.y,self.x=[int(x)-1 for x in vals.split(';')]
            elif chunk:
                assert 0<=self.y<self.rows and 0<=self.x<self.cols and len(chunk)+self.x<=self.cols,(self.x,self.y,chunk)
                self.data[self.y][self.x:self.x+len(chunk)]=list(chunk)
                self.x+=len(chunk)
        return self.screen()
    def screen(self):return '\n'.join(''.join(l[self.left:self.left+80]) for l in self.data[self.top:self.top+23])
    def expect(self,what,key=b'',wait=4):
        if key:self.s.sendall(key)
        end=time.monotonic()+wait
        while time.monotonic()<end:
            text=self.step()
            if what in text:return text
        raise AssertionError((what,text[-350:]))

def package(root):
    import tarfile,zipfile
    if zipfile.is_zipfile(sys.argv[1]):
        with zipfile.ZipFile(sys.argv[1]) as z:
            z.extractall(root)
            if os.name=='nt':return root/'BBSGOLF32.exe'
            assert (z.getinfo('bbsgolf32').external_attr>>16)&0o111==0o111
            (root/'bbsgolf32').chmod(0o755)
            return root/'bbsgolf32'
    with tarfile.open(sys.argv[1]) as z:
        for entry in z:
            assert (entry.isfile() or entry.isdir()) and '..' not in Path(entry.name).parts and not entry.name.startswith('/')
            z.extract(entry,root)
    return root/'bbsgolf32'
