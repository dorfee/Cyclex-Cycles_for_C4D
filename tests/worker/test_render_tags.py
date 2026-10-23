"""Render tag schema checks using the existing Cinecycles IPC test client."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import sys

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo/'tools'))
from test_worker import Client, mapping_bytes, png_preview

def snapshot(lights, projection=0, schema=3):
    identity = [1,0,0,0,0,1,0,0,0,0,1,0]
    camera = identity.copy(); camera[11] = -4
    floats = camera+[.9]+identity+[.8,.8,.8]+list(lights[0][:6])
    data = struct.pack('<IQ34fII', schema, 1001, *floats, 4, 2)
    data += struct.pack('<12f6I', -1,-1,0,1,-1,0,1,1,0,-1,1,0,0,2,1,0,3,2)
    if schema == 2:
        data += struct.pack('<I', len(lights)-1)
        data += b''.join(struct.pack('<6f', *light[:6]) for light in lights[1:])
    elif schema == 3:
        data += struct.pack('<I', len(lights))
        data += b''.join(struct.pack('<7f', *light) for light in lights)
        data += struct.pack('<I', projection)
    return data

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output-dir', type=Path, required=True)
    args = parser.parse_args()
    args.worker = repo/'build/cycles-install/cinecycles_worker_tags.exe'
    args.resources = args.worker.parent
    args.scene = repo/'third_party/cycles/examples/scene_monkey.xml'
    args.output_dir.mkdir(parents=True, exist_ok=False)
    cases = []
    def run(name, data, device=0, error=False, features=55):
        client = Client(args, args.output_dir, name)
        try:
            client.send(1, struct.pack('<HHI', 1,1,features))
            kind,session,request,payload = client.receive()
            assert kind == 2
            client.start(device, width=160, height=100, samples=64, snapshot=data)
            if error:
                client.expect_error(5 if features == 7 else 4)
                result = None
            else:
                kind,session,request,payload = client.receive()
                assert kind == 9, (kind,payload)
                rev,seq,w,h,stride,fmt,size,color,n = struct.unpack('<QQIIIIQII',payload[:48])
                assert (rev,seq,w,h,stride,fmt,color)==(1,1,160,100,2560,1,1)
                raw=mapping_bytes(payload[48:48+n].decode('ascii'),size)
                pixels=list(struct.iter_unpack('<4f',raw))
                assert all(math.isfinite(v) for p in pixels for v in p)
                energy=[sum(p[i] for p in pixels) for i in range(3)]
                result={'energy':energy,'hash':hashlib.sha256(raw).hexdigest(),
                        'coverage':sum(max(p[:3])>.001 for p in pixels)}
                png_preview(args.output_dir/(name+'.png'),[v for p in pixels for v in p],w,h)
            client.send(7,struct.pack('<Q',1))
            client.close()
        except BaseException:
            client.close(force=True)
            raise
        cases.append({'case':name,'status':'PASS',**(result or {})})
        print('PASS',name,flush=True)
        return result

    red=(-2,2,-3,100,0,0,.1)
    blue=(2,2,-3,0,0,100,.1)
    white=(-2,2,-3,100,100,100,.1)
    report={'status':'FAIL','c4d_verified':False,'cases':cases}
    try:
        for device in (0,1):
            first=run(f'one-red-{device}',snapshot([red],schema=1),device)
            both=run(f'two-red-blue-{device}',snapshot([red,blue],schema=2),device)
            assert first['energy'][2]<.001
            assert both['energy'][0]>.1 and both['energy'][2]>.1
            assert both['energy'][2]>first['energy'][2]+.1
        perspective=run('radius-small',snapshot([white]))
        large=run('radius-large',snapshot([(*white[:6],8.)]))
        ratio=large['energy'][0]/perspective['energy'][0]
        assert abs(ratio-1)>.02, ratio
        panorama=run('panorama',snapshot([white],projection=1))
        assert panorama['coverage'] < perspective['coverage']*.6
        zero=run('zero-power',snapshot([(*white[:3],0,0,0,.1)]))
        assert max(zero['energy'])<.001
        run('unnegotiated-tags',snapshot([white]),error=True,features=7)
        valid=snapshot([white])
        bad=bytearray(valid);struct.pack_into('<I',bad,228,4097)
        run('invalid-light-count',bad,error=True)
        run('truncated-tags',valid[:-1],error=True)
        bad=bytearray(valid);struct.pack_into('<f',bad,256,-1)
        run('negative-radius',bad,error=True)
        bad=bytearray(valid);struct.pack_into('<f',bad,256,float('nan'))
        run('nan-radius',bad,error=True)
        bad=bytearray(valid);struct.pack_into('<I',bad,len(bad)-4,2)
        run('invalid-projection',bad,error=True)
        report['status']='PASS'
        report['radius_energy_ratio']=ratio
    finally:
        (args.output_dir/'result.json').write_text(json.dumps(report,indent=2))

if __name__=='__main__':
    main()
