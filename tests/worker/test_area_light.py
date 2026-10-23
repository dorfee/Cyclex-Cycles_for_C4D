# SPDX-License-Identifier: GPL-3.0-or-later
"""Focused area-light fixtures reusing the existing Principled worker harness."""
import argparse, json, math, struct
from pathlib import Path
from types import SimpleNamespace
from test_principled import snapshot, render, REPO

def area_snapshot(shape):
    source=bytearray(snapshot())
    vertices,triangles=struct.unpack_from('<II',source,148)
    end=156+12*vertices+12*triangles
    struct.pack_into('<I',source,0,6)
    normal=[2/math.sqrt(17),-2/math.sqrt(17),3/math.sqrt(17)]
    u=[3/math.sqrt(13),0,-2/math.sqrt(13)]
    v=[normal[1]*u[2]-normal[2]*u[1],normal[2]*u[0]-normal[0]*u[2],normal[0]*u[1]-normal[1]*u[0]]
    record=struct.pack('<7fI12fI',-2,2,-3,100,100,100,.1,shape,*u,*v,*normal,2,2,math.pi,0)
    return bytes(source[:end])+struct.pack('<I',1)+record+struct.pack('<I',0)+bytes(source[end+36:])

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--worker',type=Path,required=True);parser.add_argument('--output-dir',type=Path,required=True)
    args=parser.parse_args();args.output_dir.mkdir(parents=True,exist_ok=False)
    args=SimpleNamespace(**vars(args),resources=REPO/'build/cycles-install',scene=REPO/'third_party/cycles/examples/scene_monkey.xml')
    results=[render(args,'rectangle',area_snapshot(1),features=759),render(args,'disc',area_snapshot(2),features=759)]
    results.append(render(args,'area-unnegotiated',area_snapshot(1),features=247,error=True))
    (args.output_dir/'result.json').write_text(json.dumps(results,indent=2),encoding='utf-8')
if __name__=='__main__':main()
