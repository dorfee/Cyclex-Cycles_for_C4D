# SPDX-License-Identifier: GPL-3.0-or-later
"""Small real-Cycles material checks, reusing Cinecycles' existing IPC client.

Does not control Cinema or prove Node Space/UI integration.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import sys
from types import SimpleNamespace

REPO=(Path(__file__).resolve().parents[2] if Path(__file__).parent.name=='worker'
      else Path('E:/VIBECODE/Cinecycles'))
sys.path.insert(0,str(REPO/'tools'))
from test_worker import Client, mapping_bytes, png_preview

def snapshot(metallic=0., roughness=.3, emitting=False):
    vertices=[(0.,1.,0.)]
    rings,segments=16,24
    for y in range(1,rings):
        theta=math.pi*y/rings
        for x in range(segments):
            phi=2*math.pi*x/segments
            vertices.append((math.sin(theta)*math.cos(phi),math.cos(theta),math.sin(theta)*math.sin(phi)))
    bottom=len(vertices);vertices.append((0.,-1.,0.))
    triangles=[]
    def add(a,b,c):
        pa,pb,pc=(vertices[i] for i in (a,b,c))
        u=[pb[i]-pa[i] for i in range(3)];v=[pc[i]-pa[i] for i in range(3)]
        n=(u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0])
        if sum(n[i]*(pa[i]+pb[i]+pc[i]) for i in range(3))<0: b,c=c,b
        triangles.append((a,b,c))
    for x in range(segments):
        nxt=(x+1)%segments
        add(0,1+x,1+nxt)
        for y in range(rings-2):
            a=1+y*segments+x;b=1+y*segments+nxt
            add(a,b,b+segments);add(a,b+segments,a+segments)
        add(1+(rings-2)*segments+x,bottom,1+(rings-2)*segments+nxt)
    identity=[1,0,0,0,0,1,0,0,0,0,1,0]
    camera=identity.copy();camera[11]=-4
    light=[-2,2,-3]+([0,0,0] if emitting else [100,100,100])
    values=camera+[.8]+identity+[.5,.2,.06]+light
    data=struct.pack('<IQ34fII',5,1,*values,len(vertices),len(triangles))
    data+=b''.join(struct.pack('<3f',*v) for v in vertices)
    data+=b''.join(struct.pack('<3I',*t) for t in triangles)
    data+=struct.pack('<I7fI',1,*light,.1,0)
    emission=[3,.6,.15] if emitting else [0,0,0]
    data+=struct.pack('<II12f',1,1,.5,.2,.06,*emission,roughness,metallic,1.5,.5,0.,1.)
    for t in triangles:
        data+=struct.pack('<II9f',0,1,*(component for i in t for component in vertices[i]))
    return data

def render(args,name,data,device=0,features=247,error=False):
    client=Client(args,args.output_dir,name)
    try:
        client.send(1,struct.pack('<HHI',1,1,features))
        kind,_,_,ack=client.receive();assert kind==2
        if not error: assert struct.unpack('<HHI',ack)[2]&128
        client.start(device,width=160,height=100,samples=64,snapshot=data)
        if error:
            client.expect_error(5)
            result={'case':name,'status':'PASS'}
        else:
            kind,_,_,payload=client.receive();assert kind==9,(kind,payload)
            _,_,w,h,stride,fmt,size,color,n=struct.unpack('<QQIIIIQII',payload[:48])
            assert (w,h,stride,fmt,color)==(160,100,2560,1,1)
            raw=mapping_bytes(payload[48:48+n].decode('ascii'),size)
            pixels=struct.unpack('<'+'f'*(size//4),raw)
            assert all(map(math.isfinite,pixels))
            energy=[sum(pixels[channel::4]) for channel in range(3)]
            assert sum(energy)>1
            png_preview(args.output_dir/(name+'.png'),pixels,w,h)
            result={'case':name,'status':'PASS','energy':energy,'sha256':hashlib.sha256(raw).hexdigest()}
        client.send(7,struct.pack('<Q',1));client.close()
        print(result,flush=True)
        return result
    except BaseException:
        client.close(force=True);raise

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--worker',type=Path,required=True)
    parser.add_argument('--output-dir',type=Path,required=True)
    cli=parser.parse_args();cli.output_dir.mkdir(parents=True,exist_ok=False)
    args=SimpleNamespace(**vars(cli),resources=REPO/'build/cycles-install',scene=REPO/'third_party/cycles/examples/scene_monkey.xml')
    report={'status':'FAIL','c4d_verified':False,'cases':[]}
    try:
        def run(*a,**kw):
            result=render(args,*a,**kw);report['cases'].append(result);return result
        dielectric=run('dielectric',snapshot())
        metal=run('metal-smooth',snapshot(1.,.05))
        rough=run('metal-rough',snapshot(1.,.8))
        emitter=run('emission-no-lights',snapshot(emitting=True))
        assert dielectric['sha256']!=metal['sha256']!=rough['sha256']
        assert abs(sum(metal['energy'])-sum(rough['energy']))/max(sum(metal['energy']),sum(rough['energy']))>.1
        assert emitter['energy'][0]>emitter['energy'][1]*3
        gpu=run('metal-optix',snapshot(1.,.05),device=1)
        assert abs(sum(gpu['energy'])/sum(metal['energy'])-1)<.2
        run('unnegotiated-principled',snapshot(),features=119,error=True)
        report['status']='PASS'
    finally:
        (args.output_dir/'result.json').write_text(json.dumps(report,indent=2))

if __name__=='__main__':main()
