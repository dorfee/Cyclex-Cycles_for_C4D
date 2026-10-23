"""Real-worker streaming checks, reusing the existing tested Python IPC client."""
import argparse
import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
from pathlib import Path
import struct
import sys
import time

repo=Path(__file__).resolve().parents[2] if Path(__file__).parent.name=='worker' else Path('E:/VIBECODE/Cinecycles')
sys.path.insert(0,str(repo/'tools'))
from test_worker import Client, K, mapping_bytes, png_preview

def hello(c):
    c.send(1,struct.pack('<HHI',1,1,15))
    kind,session,request,data=c.receive()
    assert (kind,session,request)==(2,c.session,1)
    assert struct.unpack('<HHI',data)==(1,1,15)

def frame(c):
    kind,session,request,data=c.receive()
    assert (kind,session,request)==(9,c.session,2),(kind,request,data)
    revision,sequence,width,height,stride,fmt,size,color,name_size=struct.unpack('<QQIIIIQII',data[:48])
    assert revision==1 and stride==width*16 and fmt==color==1 and size==width*height*16
    assert len(data)==60+name_size
    name=data[48:48+name_size].decode('ascii')
    final,samples,total=struct.unpack('<III',data[48+name_size:])
    assert final in (0,1) and samples<=total
    raw=mapping_bytes(name,size)
    return {'sequence':sequence,'width':width,'height':height,'name':name,'size':size,
            'final':bool(final),'samples':samples,'total':total,'hash':hashlib.sha256(raw).hexdigest()},raw

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--output-dir',type=Path,required=True)
    parser.add_argument('--worker',type=Path,default=repo/'build/cycles-install/cinecycles_worker_progressive.exe')
    args=parser.parse_args()
    output=args.output_dir
    output.mkdir(parents=True,exist_ok=False)
    args.resources=repo/'build/cycles-install'
    args.scene=repo/'third_party/cycles/examples/scene_monkey.xml'
    report={'status':'FAIL','scope':'standalone_streaming','c4d_verified':False,'cases':[]}
    try:
        for mode in ['cpu','cpu-long','optix','stale-ack','cancel-in-flight']:
            c=Client(args,output,mode)
            try:
                hello(c)
                width,height,samples=(640,400,512) if mode=='cpu-long' else (320,200,64)
                c.start(1 if mode=='optix' else 0,width=width,height=height,samples=1048576 if mode=='cancel-in-flight' else samples)
                first,raw=frame(c)
                assert first['sequence']==1 and not first['final'],first
                time.sleep(.35)
                assert mapping_bytes(first['name'],first['size'])==raw,'Published mapping changed before ACK'
                available=W.DWORD()
                assert K.PeekNamedPipe(c.handle,None,0,None,C.byref(available),None)
                assert available.value==0,'More than one frame in flight'
                if mode=='stale-ack':
                    c.send(11,struct.pack('<QQ',1,999),request=3)
                    c.expect_error(3)
                    c.send(11,struct.pack('<QQ',999,first['sequence']),request=3)
                    c.expect_error(3)
                    c.send(11,b'bad',request=3)
                    c.expect_error(3)
                    assert mapping_bytes(first['name'],first['size'])==raw
                if mode=='cancel-in-flight':
                    c.send(6,struct.pack('<Q',1),request=3)
                    c.expect_error(9)
                    c.send(7,struct.pack('<Q',1),request=4)
                    report['cases'].append({'case':mode,'status':'PASS','frames':1})
                    continue
                frames=[first]
                previous=first
                while not previous['final']:
                    c.send(11,struct.pack('<QQ',1,previous['sequence']),request=3)
                    next_frame,raw=frame(c)
                    assert next_frame['sequence']==previous['sequence']+1
                    old=K.OpenFileMappingW(4,False,previous['name'])
                    if old:
                        K.CloseHandle(old)
                        raise AssertionError('Old mapping retained after ACK')
                    frames.append(next_frame);previous=next_frame
                assert len(frames)>=2
                assert frames[-1]['total']==samples
                if mode=='cpu-long': assert len(frames)>=3,frames
                assert len({f['hash'] for f in frames})>=2,'Intermediate/final frames did not evolve'
                pixels=struct.unpack('<'+'f'*(len(raw)//4),raw)
                assert max(pixels[0::4])>0
                (output/(mode+'-final.rgba32f')).write_bytes(raw)
                png_preview(output/(mode+'-final.png'),pixels,width,height)
                c.send(7,struct.pack('<Q',1),request=3)
                report['cases'].append({'case':mode,'status':'PASS','frames':frames})
            finally:
                c.close(force=sys.exc_info()[0] is not None)
        report['status']='PASS'
    except BaseException as error:
        report['error']=repr(error)
        raise
    finally:
        (output/'result.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
        print(json.dumps({'status':report['status'],'cases':len(report['cases']),'error':report.get('error')}))

if __name__=='__main__': main()
