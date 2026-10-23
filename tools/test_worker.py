"""Windows native IPC integration tests. No Cinema, no renderer subprocess wrapper.

The client starts our Cycles-linked executable, receives RGBA32F through an
existing read-only Windows mapping, then STOP acknowledges completion of reading.
"""
import argparse
import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import time
import uuid
import zlib

K = C.WinDLL('kernel32', use_last_error=True)
K.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, W.LPVOID, W.DWORD, W.DWORD, W.HANDLE]
K.CreateFileW.restype = W.HANDLE
K.ReadFile.argtypes = [W.HANDLE, W.LPVOID, W.DWORD, C.POINTER(W.DWORD), W.LPVOID]
K.WriteFile.argtypes = K.ReadFile.argtypes
K.PeekNamedPipe.argtypes = [W.HANDLE, W.LPVOID, W.DWORD, W.LPVOID, C.POINTER(W.DWORD), W.LPVOID]
K.CloseHandle.argtypes = [W.HANDLE]
K.OpenFileMappingW.argtypes = [W.DWORD, W.BOOL, W.LPCWSTR]
K.OpenFileMappingW.restype = W.HANDLE
K.MapViewOfFile.argtypes = [W.HANDLE, W.DWORD, W.DWORD, W.DWORD, C.c_size_t]
K.MapViewOfFile.restype = W.LPVOID
K.UnmapViewOfFile.argtypes = [W.LPCVOID]
INVALID = C.c_void_p(-1).value
HEADER = struct.Struct('<4sHHIQI')


class Client:
    def __init__(self, args, output, name):
        self.pipe_name = r'\\.\pipe\cinecycles-' + uuid.uuid4().hex
        self.handle = None
        self.session = 42
        self.log = (output / (name + '.log')).open('wb')
        env = os.environ.copy()
        env['PATH'] = str(args.worker.parent) + os.pathsep + env.get('PATH', '')
        self.process = subprocess.Popen([str(args.worker), '--pipe', self.pipe_name,
            '--resources', str(args.resources), '--scene', str(args.scene)],
            stdout=self.log, stderr=subprocess.STDOUT, env=env,
            creationflags=subprocess.CREATE_NO_WINDOW)
        deadline = time.monotonic() + 20
        while time.monotonic() < deadline:
            handle = K.CreateFileW(self.pipe_name, 0xC0000000, 0, None, 3, 0, None)
            if handle != INVALID:
                self.handle = handle
                return
            if self.process.poll() is not None:
                self.log.close()
                raise RuntimeError(f'Worker exited during connection: {self.process.returncode}')
            time.sleep(.02)
        self.close(force=True)
        raise TimeoutError('Worker connection timeout')

    def write(self, data):
        n = W.DWORD()
        buf = C.create_string_buffer(data)
        if not K.WriteFile(self.handle, buf, len(data), C.byref(n), None) or n.value != len(data):
            raise OSError(C.get_last_error(), 'WriteFile')

    def send(self, kind, payload=b'', request=1, session=None):
        self.write(HEADER.pack(b'CCY1', 1, kind, len(payload),
            self.session if session is None else session, request) + payload)

    def read(self, size, timeout=90):
        deadline = time.monotonic() + timeout
        chunks = bytearray()
        while len(chunks) < size:
            if time.monotonic() > deadline:
                raise TimeoutError('IPC response deadline')
            available = W.DWORD()
            if not K.PeekNamedPipe(self.handle, None, 0, None, C.byref(available), None):
                raise EOFError('Worker disconnected')
            if available.value:
                count = min(available.value, size-len(chunks))
                buf = C.create_string_buffer(count)
                n = W.DWORD()
                if not K.ReadFile(self.handle, buf, count, C.byref(n), None) or not n.value:
                    raise EOFError('Worker read failed')
                chunks.extend(buf.raw[:n.value])
            else:
                time.sleep(.005)
        return bytes(chunks)

    def receive(self):
        magic, version, kind, length, session, request = HEADER.unpack(self.read(24))
        assert magic == b'CCY1' and version == 1 and length <= 16*1024*1024
        return kind, session, request, self.read(length)

    def hello(self):
        self.send(1, struct.pack('<HHI', 1, 1, 3))
        kind, session, request, data = self.receive()
        assert (kind, session, request) == (2, self.session, 1)
        assert struct.unpack('<HHI', data) == (1, 1, 7)

    def start(self, device, width=160, height=100, samples=8, snapshot=b''):
        self.send(3, struct.pack('<QIIII', 1, width, height, samples, device)+snapshot, request=2)

    def expect_error(self, code):
        kind, session, request, data = self.receive()
        assert kind == 10, (kind, data)
        actual, recoverable, reserved, length = struct.unpack('<HBBI', data[:8])
        assert actual == code and reserved == 0 and length == len(data)-8, data
        data[8:].decode('utf-8')

    def close(self, force=False):
        if self.handle:
            K.CloseHandle(self.handle)
            self.handle = None
        try:
            self.process.wait(timeout=25)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait(timeout=10)
            if not force:
                raise AssertionError('Worker required forced termination')
        finally:
            self.log.close()
        if not force:
            assert self.process.returncode == 0, self.process.returncode


def mapping_bytes(name, size):
    handle = K.OpenFileMappingW(4, False, name)
    assert handle, ('Mapping not found', C.get_last_error())
    try:
        view = K.MapViewOfFile(handle, 4, 0, 0, size)
        assert view, ('MapViewOfFile failed', C.get_last_error())
        try:
            return C.string_at(view, size)
        finally:
            K.UnmapViewOfFile(view)
    finally:
        K.CloseHandle(handle)


def png_preview(path, pixels, width, height):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind+data))
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for x in range(width):
            for value in pixels[(y*width+x)*4:(y*width+x)*4+3]:
                # Display-only exposure + Reinhard + sRGB; raw linear data preserved separately.
                v = max(0., value)
                v = v/(1.+v)
                v = 12.92*v if v <= .0031308 else 1.055*v**(1/2.4)-.055
                raw.append(round(min(1., v)*255))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB',width,height,8,2,0,0,0))
        + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND',b''))


def main():
    parser = argparse.ArgumentParser()
    repo = Path(__file__).resolve().parents[1]
    parser.add_argument('--worker', type=Path, default=repo/'build/cycles-install/cinecycles_worker.exe')
    parser.add_argument('--resources', type=Path, default=repo/'build/cycles-install')
    parser.add_argument('--scene', type=Path, default=repo/'third_party/cycles/examples/scene_monkey.xml')
    parser.add_argument('--output-dir', type=Path, required=True)
    args = parser.parse_args()
    args.worker = args.worker.resolve()
    output = args.output_dir.resolve()
    output.mkdir(parents=True, exist_ok=False)
    report = {'status':'ERROR','scope':'native_worker_ipc','c4d_verified':False,'tests':[]}
    started = time.monotonic()

    def case(name, action):
        client = Client(args, output, name)
        try:
            result = action(client)
            client.close()
            if result and 'mapping' in result:
                mapping_name = result.pop('mapping')
                handle = K.OpenFileMappingW(4, False, mapping_name)
                if handle:
                    K.CloseHandle(handle)
                    raise AssertionError('Frame mapping leaked after worker shutdown')
        except BaseException:
            client.close(force=True)
            raise
        report['tests'].append({'name':name,'status':'PASS', **(result or {})})
        print('PASS', name, flush=True)

    def frame(client, device, name, snapshot=b''):
        client.hello()
        client.start(device,snapshot=snapshot)
        kind, session, request, data = client.receive()
        if kind == 10:
            raise AssertionError(data[8:].decode('utf-8'))
        assert (kind,session,request) == (9,42,2)
        revision, frame_revision, width, height, stride, fmt, size, color, length = struct.unpack('<QQIIIIQII',data[:48])
        assert (revision,frame_revision,width,height,stride,fmt,color) == (1,1,160,100,2560,1,1)
        assert size == width*height*16 and length == len(data)-48
        mapping = data[48:].decode('ascii')
        raw = mapping_bytes(mapping,size)
        assert raw == mapping_bytes(mapping,size), 'Published buffer mutated'
        pixels = struct.unpack('<'+'f'*(size//4),raw)
        assert all(map(math.isfinite,pixels))
        rgb = [v for i,v in enumerate(pixels) if i%4 != 3]
        assert max(rgb) > .001 and max(rgb)-min(rgb) > .001, 'Black/constant frame'
        (output/(name+'.rgba32f')).write_bytes(raw)
        png_preview(output/(name+'.png'),pixels,width,height)
        client.send(7,struct.pack('<Q',1))
        return {'sha256':hashlib.sha256(raw).hexdigest(),'width':width,'height':height,'device':device,'mapping':mapping}

    try:
        case('cpu-frame',lambda c: frame(c,0,'cpu'))
        case('optix-frame',lambda c: frame(c,1,'optix'))
        def cancelled(c):
            c.hello(); c.start(1,width=800,height=500,samples=1048576)
            time.sleep(.3)
            c.send(6,struct.pack('<Q',1)); c.expect_error(9)
            c.send(7,struct.pack('<Q',1))
        case('cancel-active',cancelled)
        def disconnected(c):
            c.hello(); c.start(1,width=800,height=500,samples=1048576)
            time.sleep(.2)
        case('disconnect-active',disconnected)
        def stop_active(c):
            c.hello(); c.start(1,width=800,height=500,samples=1048576)
            time.sleep(.2); c.send(7,struct.pack('<Q',1))
            c.process.wait(timeout=25)
        case('stop-active',stop_active)
        def bad_start(c):
            c.hello(); c.start(0,width=0); c.expect_error(4)
            c.send(7,struct.pack('<Q',1))
        case('invalid-scene-size',bad_start)
        def bad_device(c):
            c.hello(); c.start(99); c.expect_error(4)
            c.send(7,struct.pack('<Q',1))
        case('invalid-device-no-fallback',bad_device)
        def overflow(c):
            c.hello(); c.start(0,width=0xffffffff,height=0xffffffff); c.expect_error(4)
            c.send(7,struct.pack('<Q',1))
        case('overflow-dimensions',overflow)
        def bad_revision(c):
            c.hello(); c.start(1,width=800,height=500,samples=1048576)
            c.send(6,struct.pack('<Q',99)); c.expect_error(3)
            c.send(6,struct.pack('<Q',1)); c.expect_error(9)
            c.send(7,struct.pack('<Q',1))
        case('cancel-revision-checked',bad_revision)
        def bad_session(c):
            c.hello(); c.send(7,struct.pack('<Q',1),session=99); c.expect_error(3)
            c.send(7,struct.pack('<Q',1))
        case('wrong-session',bad_session)
        def no_hello(c):
            c.start(0); c.expect_error(3)
        case('handshake-required',no_hello)
        def oversized(c):
            c.write(HEADER.pack(b'CCY1',1,3,16*1024*1024+1,42,2)); c.expect_error(3)
        case('oversized-header',oversized)
        def version(c):
            c.write(HEADER.pack(b'CCY1',99,1,0,42,1)); c.expect_error(3)
        case('unknown-version',version)
        def unsupported(c):
            c.send(1,struct.pack('<HHI',2,3,3)); c.expect_error(2)
        case('incompatible-handshake',unsupported)
        case('truncated-message',lambda c: c.write(b'CCY1\x01'))
        case('repeat-optix-frame',lambda c: frame(c,1,'optix-repeat'))
        identity = [1,0,0,0,0,1,0,0,0,0,1,0]
        def snapshot(shift=0):
            camera = identity.copy(); camera[11] = -4
            transform = identity.copy(); transform[3] = shift
            floats = camera+[.9]+transform+[.8,.1,.05]+[-2,2,-3]+[100,100,100]
            data = struct.pack('<IQ34fII',1,1001,*floats,4,2)
            assert len(data) == 156
            return data+struct.pack('<12f6I',-1,-1,0,1,-1,0,1,1,0,-1,1,0,0,2,1,0,3,2)
        case('snapshot-cpu',lambda c: frame(c,0,'snapshot-cpu',snapshot()))
        case('snapshot-optix',lambda c: frame(c,1,'snapshot-optix',snapshot()))
        case('snapshot-moved',lambda c: frame(c,1,'snapshot-moved',snapshot(.75)))
        def centroid(path):
            red=[rgba[0] for rgba in struct.iter_unpack('<4f',path.read_bytes())]
            return sum((i%160)*v for i,v in enumerate(red))/sum(red)
        # Compare geometry position, not hashes which can differ from sampling noise.
        assert centroid(output/'snapshot-moved.rgba32f')-centroid(output/'snapshot-optix.rgba32f') > 10
        def invalid_snapshot(c,data):
            c.hello(); c.start(0,snapshot=data); c.expect_error(4)
            c.send(7,struct.pack('<Q',1))
        case('snapshot-truncated',lambda c: invalid_snapshot(c,snapshot()[:-1]))
        bad=bytearray(snapshot()); struct.pack_into('<f',bad,60,float('nan'))
        case('snapshot-nan',lambda c: invalid_snapshot(c,bad))
        bad=bytearray(snapshot()); struct.pack_into('<I',bad,len(bad)-4,999)
        case('snapshot-invalid-index',lambda c: invalid_snapshot(c,bad))
        bad=bytearray(snapshot()); struct.pack_into('<I',bad,148,0xffffffff)
        case('snapshot-overflow-count',lambda c: invalid_snapshot(c,bad))
        report['status'] = 'PASS'
    except BaseException as error:
        report['error'] = repr(error)
        print('FAIL',repr(error),flush=True)
    finally:
        report['elapsed_seconds'] = time.monotonic()-started
        (output/'result.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    return 0 if report['status'] == 'PASS' else 1


if __name__ == '__main__':
    raise SystemExit(main())
