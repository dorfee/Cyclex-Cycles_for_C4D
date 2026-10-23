# SPDX-License-Identifier: GPL-3.0-or-later
"""Focused mixed flat/Phong regression using the existing native worker client.

No Cinema control. This checks Cycles corner-normal handling, not C4D export/UI.
"""
import argparse
import json
import math
from pathlib import Path
import struct
import sys
from types import SimpleNamespace

REPO = (Path(__file__).resolve().parents[2] if Path(__file__).parent.name == 'worker'
        else Path('E:/VIBECODE/Cinecycles'))
sys.path.insert(0, str(REPO / 'tools'))
from test_worker import Client, mapping_bytes, png_preview


def snapshot(mixed):
    identity = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0]
    camera = identity.copy()
    camera[11] = -4
    vertices = [(-1.8,-1,0), (-.2,-1,0), (-.2,1,0), (-1.8,1,0),
                (.2,-1,0), (1.8,-1,0), (1.8,1,0), (.2,1,0)]
    triangles = [(0,2,1), (0,3,2), (4,6,5), (4,7,6)]
    floats = camera + [.9] + identity + [.8,.8,.8] + [0,2,-3,100,100,100]
    data = struct.pack('<IQ34fII', 4, 1, *floats, len(vertices), len(triangles))
    data += b''.join(struct.pack('<3f', *v) for v in vertices)
    data += b''.join(struct.pack('<3I', *t) for t in triangles)
    data += struct.pack('<I7fII6f', 1, 0,2,-3,100,100,100,.1, 0,1, .8,.8,.8,0,0,0)
    for i in range(4):
        smooth = mixed and i >= 2
        # Zero flat normals are legal in schema4; worker must supply Ng when
        # another face creates ATTR_STD_CORNER_NORMAL for the shared mesh.
        normals = [0,0,-1] * 3 if smooth else [0] * 9
        data += struct.pack('<II9f', 0, int(smooth), *normals)
    return data


def render(args, name, data, device):
    client = Client(args, args.output_dir, name)
    try:
        client.send(1, struct.pack('<HHI', 1,1,119))
        assert client.receive()[0] == 2
        client.start(device, width=160, height=100, samples=64, snapshot=data)
        kind, _, _, payload = client.receive()
        assert kind == 9, (kind, payload)
        _, _, w, h, stride, fmt, size, color, n = struct.unpack('<QQIIIIQII', payload[:48])
        assert (w,h,stride,fmt,color) == (160,100,2560,1,1)
        raw = mapping_bytes(payload[48:48+n].decode('ascii'), size)
        pixels = struct.unpack('<' + 'f' * (size//4), raw)
        assert all(map(math.isfinite, pixels))
        rgb = [v for i,v in enumerate(pixels) if i % 4 != 3]
        assert sum(rgb) > 1
        png_preview(args.output_dir / (name + '.png'), pixels, w, h)
        client.send(7, struct.pack('<Q',1))
        client.close()
        return rgb
    except BaseException:
        client.close(force=True)
        raise


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--worker', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--optix', action='store_true')
    cli = parser.parse_args()
    cli.output_dir.mkdir(parents=True, exist_ok=False)
    args = SimpleNamespace(**vars(cli), resources=REPO/'build/cycles-install',
                           scene=REPO/'third_party/cycles/examples/scene_monkey.xml')
    report = {'status':'FAIL', 'c4d_verified':False, 'cases':[]}
    try:
        for device in ([0,1] if cli.optix else [0]):
            flat = render(args, f'flat-{device}', snapshot(False), device)
            mixed = render(args, f'mixed-{device}', snapshot(True), device)
            relative_l1 = sum(abs(a-b) for a,b in zip(flat,mixed)) / sum(flat)
            # Same geometry/material/Ng should give the same lighting. Allow
            # packed-normal rounding; a whole dark panel fails decisively.
            assert relative_l1 < .02, relative_l1
            case = {'device':'OptiX' if device else 'CPU', 'status':'PASS',
                    'relative_l1':relative_l1}
            report['cases'].append(case)
            print(case, flush=True)
        report['status'] = 'PASS'
    finally:
        (cli.output_dir/'result.json').write_text(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
