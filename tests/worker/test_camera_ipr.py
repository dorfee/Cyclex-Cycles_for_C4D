# SPDX-License-Identifier: GPL-3.0-or-later
"""Opt-in UpdateCamera worker regression; never launches Cinema.

Reuses the real persistent client, scene fixture, ACK and preview helpers.
Saves both rendered images before comparing them. Run only with user approval.
"""
import argparse
import csv
import json
import struct
import tempfile
import time
from pathlib import Path
from types import SimpleNamespace
from test_principled import snapshot, REPO, Client, png_preview
from test_persistent_ipr import frame


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--worker', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--device', type=int, choices=(0, 1), default=0)
    cli = parser.parse_args()
    cli.output_dir.mkdir(parents=True, exist_ok=False)
    args = SimpleNamespace(**vars(cli), resources=REPO/'build/cycles-install',
                           scene=REPO/'third_party/cycles/examples/scene_monkey.xml')
    report = {'status': 'FAIL', 'c4d_verified': False, 'cases': []}
    client = Client(args, args.output_dir, 'camera-ipr')
    seq = 0
    base = snapshot()
    values = bytearray(base[12:64] + struct.pack('<I', 0))
    struct.pack_into('<f', values, 12, .25)

    def command(revision, *, width=160, height=100, samples=8, flags=0, base_revision=1):
        return struct.pack('<QIIIIQII', revision, width, height, samples,
                           args.device, base_revision, 1, flags) + bytes(values)

    def full(revision, data, samples=8):
        client.send(3, struct.pack('<QIIII', revision, 160, 100, samples, args.device) + data, request=2)

    def complete(revision):
        nonlocal seq
        while True:
            seq, final, pixels = frame(client, revision, seq)
            if final:
                return pixels

    try:
        pid = client.process.pid
        client.send(1, struct.pack('<HHI', 1, 1, 4095))
        kind, _, _, ack = client.receive()
        assert kind == 2 and struct.unpack('<HHI', ack)[2] == 4095
        full(1, base)
        complete(1)
        # Invalid commands must be rejected without modifying the retained scene.
        bad = [command(2)[:-1], command(2, base_revision=9), command(2, width=161), command(2, flags=128)]
        nan = bytearray(command(2)); struct.pack_into('<I', nan, 40, 0x7fc00000); bad.append(nan)
        singular = bytearray(command(2)); struct.pack_into('<f', singular, 40, 0); bad.append(singular)
        for payload in bad:
            client.send(12, payload, request=2)
            client.expect_error(4)
        report['cases'].append('invalid camera bounds/flags/base/NaN/singular rejected')
        started = time.monotonic()
        client.send(12, command(2, width=80, height=50, samples=4, flags=1), request=2)
        complete(2)
        report['interactive_s'] = time.monotonic() - started
        client.send(12, command(2), request=2)
        client.expect_error(3)  # Stale, but otherwise valid against full base 1.
        client.send(12, command(3), request=2)
        camera_pixels = complete(3)
        png_preview(args.output_dir/'camera-settled.png', camera_pixels, 160, 100)
        updated = bytearray(base)
        updated[12:64] = values[:52]
        vertices = struct.unpack_from('<I', updated, 148)[0]
        for index in range(vertices):
            at = 156 + index * 12
            struct.pack_into('<f', updated, at, struct.unpack_from('<f', updated, at)[0] + .2)
        full(4, bytes(updated))
        updated_pixels = complete(4)
        png_preview(args.output_dir/'updated-full.png', updated_pixels, 160, 100)
        assert client.process.pid == pid and client.process.poll() is None
        client.send(7, struct.pack('<Q', 4), request=3)
        client.close()
        timing = Path(tempfile.gettempdir()) / f'Cinecycles-worker-{pid}.csv'
        events = list(csv.DictReader(timing.open()))
        for revision in (2, 3):
            stages = {event['stage'] for event in events if int(event['revision']) == revision}
            assert 'camera_update_applied' in stages and 'mesh_reused' in stages
            assert 'decode_begin' not in stages and 'mesh_uploaded' not in stages
        assert any(event['stage'] == 'mesh_uploaded' and event['revision'] == '4' for event in events)
        report['cases'].append('interaction/settle retain mesh; subsequent full scene updates geometry; idle Stop')
        fresh = Client(args, args.output_dir, 'camera-reference')
        try:
            fresh.send(1, struct.pack('<HHI', 1, 1, 247))
            assert fresh.receive()[0] == 2
            fresh.start(args.device, width=160, height=100, samples=8, snapshot=bytes(updated))
            _, _, reference = frame(fresh, 1, 0, streaming=False)
            png_preview(args.output_dir/'reference.png', reference, 160, 100)
            difference = [abs(a-b) * 10 for a, b in zip(updated_pixels, reference)]
            png_preview(args.output_dir/'difference-x10.png', difference, 160, 100)
            error = max(abs(a-b) for a, b in zip(updated_pixels, reference))
            report['max_pixel_difference'] = error
            assert len(updated_pixels) == len(reference) and error < .001
            fresh.send(7, struct.pack('<Q', 1))
            fresh.close()
        except BaseException:
            fresh.close(force=True)
            raise
        old = Client(args, args.output_dir, 'no-camera-feature')
        try:
            old.send(1, struct.pack('<HHI', 1, 1, 2047))
            kind, _, _, ack = old.receive()
            assert kind == 2 and struct.unpack('<HHI', ack)[2] == 2047
            old.send(12, command(2), request=2)
            old.expect_error(5)
            old.send(7, struct.pack('<Q', 0))
            old.close()
        except BaseException:
            old.close(force=True)
            raise
        report['cases'].append('old client feature set remains unchanged')
        report['status'] = 'PASS'
    except BaseException:
        client.close(force=True)
        raise
    finally:
        (args.output_dir/'result.json').write_text(json.dumps(report, indent=2), encoding='utf-8')


if __name__ == '__main__':
    main()
