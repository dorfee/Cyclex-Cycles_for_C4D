# SPDX-License-Identifier: GPL-3.0-or-later
"""Opt-in real worker regression. Does not launch Cinema or run automatically.

Reuses the existing Client, scene fixture and mapping reader. Exercises final ACK,
cancel/restart, same-process scene edits, resize, and idle Stop. Compares the last
updated frame to a fresh offline render to detect stale geometry/material state.
"""
import argparse
import json
import math
import struct
import time
from types import SimpleNamespace
from pathlib import Path
from test_principled import snapshot, REPO, Client, mapping_bytes, png_preview


def frame(client, revision, previous_sequence, streaming=True):
    kind, _, request, data = client.receive()
    assert kind == 9 and request == 2, (kind, request, data)
    rev, seq, w, h, stride, fmt, size, color, n = struct.unpack('<QQIIIIQII', data[:48])
    assert rev == revision and seq == previous_sequence + 1
    assert stride == w * 16 and fmt == color == 1 and size == w * h * 16
    raw = mapping_bytes(data[48:48+n].decode('ascii'), size)
    pixels = struct.unpack('<' + 'f' * (size // 4), raw)
    assert all(map(math.isfinite, pixels))
    final = struct.unpack_from('<I', data, 48+n)[0] if streaming else 1
    if streaming:
        client.send(11, struct.pack('<QQ', rev, seq), request=3)
    return seq, final, pixels


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--worker', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--device', type=int, choices=(0, 1), default=0)
    cli = parser.parse_args()
    cli.output_dir.mkdir(parents=True, exist_ok=False)
    args = SimpleNamespace(**vars(cli), resources=REPO/'build/cycles-install',
                           scene=REPO/'third_party/cycles/examples/scene_monkey.xml')
    report = {'status': 'FAIL', 'c4d_verified': False, 'revisions': []}
    client = Client(args, args.output_dir, 'persistent')
    try:
        pid = client.process.pid
        client.send(1, struct.pack('<HHI', 1, 1, 2047))
        kind, _, _, ack = client.receive()
        assert kind == 2 and struct.unpack('<HHI', ack)[2] == 2047
        seq = 0
        base = snapshot()
        changed = bytearray(snapshot(metallic=.7, roughness=.6))
        # Move camera, mesh and light; keep topology and shader/light counts.
        struct.pack_into('<f', changed, 24, .25)
        vertices, triangles = struct.unpack_from('<II', changed, 148)
        for i in range(vertices):
            x = struct.unpack_from('<f', changed, 156 + 12*i)[0]
            struct.pack_into('<f', changed, 156 + 12*i, x + .2)
        light_at = 156 + vertices*12 + triangles*12 + 4
        struct.pack_into('<f', changed, light_at, -1.)
        for revision, data, samples, width in [(1, base, 8, 160),
                                                (2, base, 1048576, 160),
                                                (3, bytes(changed), 8, 128)]:
            started = time.monotonic()
            client.send(3, struct.pack('<QIIII', revision, width, 100, samples, args.device) + data, request=2)
            first = True
            while True:
                seq, final, pixels = frame(client, revision, seq)
                if first:
                    report['revisions'].append({'revision': revision, 'first_frame_s': time.monotonic()-started})
                    first = False
                    if revision == 2:
                        client.send(6, struct.pack('<Q', revision), request=3)
                        # ACK any frame already in flight before the cancellation terminal.
                        while True:
                            kind, _, _, payload = client.receive()
                            if kind == 10:
                                assert struct.unpack_from('<H', payload)[0] == 9
                                break
                            assert kind == 9
                            rev, new_seq = struct.unpack_from('<QQ', payload)
                            assert rev == revision and new_seq == seq + 1
                            seq = new_seq
                            client.send(11, struct.pack('<QQ', rev, seq), request=3)
                        break
                if final:
                    break
            assert client.process.pid == pid and client.process.poll() is None
        updated = pixels
        png_preview(args.output_dir/'updated.png', updated, 128, 100)
        (args.output_dir/'updated.rgba32f').write_bytes(struct.pack('<' + 'f'*len(updated), *updated))
        client.send(7, struct.pack('<Q', 3), request=3)  # Finished/idle session Stop.
        client.close()
        log = (args.output_dir/'persistent.log').read_text(encoding='utf-8', errors='replace')
        assert log.count('Cinecycles session: created') == 1
        assert log.count('Cinecycles session: reused') == 2
        fresh = Client(args, args.output_dir, 'fresh')
        try:
            fresh.send(1, struct.pack('<HHI', 1, 1, 247))
            assert fresh.receive()[0] == 2
            fresh.start(args.device, width=128, height=100, samples=8, snapshot=bytes(changed))
            _, _, reference = frame(fresh, 1, 0, streaming=False)
            # Save both images BEFORE comparison, including failed regressions.
            png_preview(args.output_dir/'reference.png', reference, 128, 100)
            (args.output_dir/'reference.rgba32f').write_bytes(struct.pack('<' + 'f'*len(reference), *reference))
            assert len(updated) == len(reference)
            error = max(abs(a-b) for a, b in zip(updated, reference))
            difference = [abs(a-b)*10 for a, b in zip(updated, reference)]
            png_preview(args.output_dir/'difference-x10.png', difference, 128, 100)
            report.update(max_pixel_difference=error, images=['updated.png', 'reference.png', 'difference-x10.png'])
            assert error < .001, error
            fresh.send(7, struct.pack('<Q', 1))
            fresh.close()
        except BaseException:
            fresh.close(force=True)
            raise
        report.update(status='PASS', pid=pid, max_pixel_difference=error)
    except BaseException:
        client.close(force=True)
        raise
    finally:
        (args.output_dir/'result.json').write_text(json.dumps(report, indent=2), encoding='utf-8')


if __name__ == '__main__':
    main()
