from qa import *
for i,course in enumerate(['Golden Pines','Grand Rapids','Angel City','Oso Municipal']):
 with session('drp',uid=700+i,practice=False) as(p,s,r):
  t=Terminal(s);t.expect('Golf course')
  t.expect("Your status",b'y');t.expect('Golf course',b'q')
  t.expect('280 yds',b'd');t.expect('Golf course',b'q')
  t.expect('HOW TO PLAY',b'i');t.expect('Golf course',b'q')
  t.expect(course,b'g')
  t.expect(course,str(i+1).encode());assert 'On the tee' in t.screen()
  t.expect('Colors  Classic 16',b'm')
  t.expect('XTerm 256',b'm')
  a=t.expect('SCORECARD',b's');assert 'Par '+('70' if i==3 else '72') in a and course.upper() in a
  t.expect('Resume round',b'q');s.sendall(b'b');expect_exit(p)
 with session('drp',uid=700+i,practice=False) as(p,s,r):
  t=Terminal(s);a=t.expect("Welcome back");assert course in a
  t.expect(course,b'\r');t.expect('Resume round',b'q');s.sendall(b'b');expect_exit(p)
 print('PASS',course,'menus, card, color and resume')

