#!/usr/bin/env python3
"""Touches, keys and screenshots for the running emulator, through QEMU's QMP.

pebble-tool cannot simulate touch. Start the emulator with a wrapper as
PEBBLE_QEMU_PATH that adds a QMP port to the real qemu-pebble:
    exec <sdk>/toolchain/bin/qemu-pebble "$@" -qmp tcp:127.0.0.1:45991,server,nowait
(port 45992 for gabbro). Then:
    P=emery OUT=/tmp python3 tools/drive.py tap:100,140 wait:500 shot:name

Commands: tap:x,y  down:x,y  move:x,y  up  drag:x0,y0,x1,y1[,steps]
          key:up|down|select|back  wait:ms  shot:name
For a long press use `pebble emu-button push select` and `release`.
"""
import json,socket,sys,time,subprocess,os
from PIL import Image
SIZE=(200,228) if os.environ.get('P','emery')=='emery' else (260,260)
s=socket.create_connection(('127.0.0.1',45991 if os.environ.get('P','emery')=='emery' else 45992)); f=s.makefile('rw')
f.readline()
def q(c,**a):
    f.write(json.dumps({'execute':c,'arguments':a})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
        if 'error' in r: print(c,r); return None
q('qmp_capabilities')
def ab(x,y): return [{'type':'abs','data':{'axis':'x','value':int(x*32767/SIZE[0])}},{'type':'abs','data':{'axis':'y','value':int(y*32767/SIZE[1])}}]
def bt(d): return [{'type':'btn','data':{'down':d,'button':'left'}}]
def ev(e): q('input-send-event',events=e)
OUT=os.environ.get('OUT','.')
def shot(n):
    p=f'{OUT}/{n}.ppm'; q('screendump',filename=p); time.sleep(.12); Image.open(p).save(f'{OUT}/{n}.png'); os.unlink(p)
KEY={'back':'left','up':'up','select':'right','down':'down'}
def key(k,d): ev([{'type':'key','data':{'down':d,'key':{'type':'qcode','data':KEY[k]}}}])
for c in sys.argv[1:]:
    n,_,a=c.partition(':'); v=[int(i) for i in a.split(',')] if n in('tap','down','move','drag') else None
    if n=='tap': ev(ab(*v)); ev(bt(True)); time.sleep(.09); ev(bt(False)); time.sleep(.05)
    elif n=='down': ev(ab(*v)); ev(bt(True))
    elif n=='move': ev(ab(*v))
    elif n=='up': ev(bt(False))
    elif n=='drag':
        k=v[4] if len(v)>4 else 12
        ev(ab(v[0],v[1])); ev(bt(True))
        for i in range(k+1): ev(ab(v[0]+(v[2]-v[0])*i/k,v[1]+(v[3]-v[1])*i/k)); time.sleep(.035)
        ev(bt(False))
    elif n=='key': key(a,True); time.sleep(.09); key(a,False); time.sleep(.09)
    elif n=='wait': time.sleep(int(a)/1000)
    elif n=='shot': shot(a)
