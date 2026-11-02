"""Read a saved minidump with Windows DbgEng; never attaches to a process."""
import ctypes as C
from pathlib import Path
import re
import sys
import uuid

dump = Path(sys.argv[1]).resolve()
assert dump.suffix == '.dmp' and dump.is_file()
header = Path(r'C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\DbgEng.h').read_text()

def methods(name):
    block = header.split(f'DECLARE_INTERFACE_({name}, IUnknown)', 1)[1].split('\n};', 1)[0]
    found = re.findall(r'STDMETHODV?(?:_\([^,]+,\s*(\w+)\)|\((\w+)\))\s*\(', block)
    return {a or b: i for i, (a, b) in enumerate(found)}

client_methods = methods('IDebugClient')
control_methods = methods('IDebugControl')
HRESULT = C.c_long

def check(hr, label):
    if hr < 0:
        raise RuntimeError(f'{label}: HRESULT {hr & 0xffffffff:08x}')

def call(ptr, method, table, args=(), values=()):
    vtable = C.cast(ptr, C.POINTER(C.POINTER(C.c_void_p))).contents
    function = C.WINFUNCTYPE(HRESULT, C.c_void_p, *args)(vtable[table[method]])
    result = function(ptr, *values)
    check(result, method)
    return result

engine = C.WinDLL('dbgeng')
engine.DebugCreate.argtypes = [C.c_void_p, C.POINTER(C.c_void_p)]
engine.DebugCreate.restype = HRESULT
client = C.c_void_p()
control = C.c_void_p()
client_iid = C.create_string_buffer(uuid.UUID('27fe5639-8407-4f47-8364-ee118fb08ac8').bytes_le)
control_iid = C.create_string_buffer(uuid.UUID('5182e668-105e-416e-ad92-24ef800424ba').bytes_le)
check(engine.DebugCreate(client_iid, C.byref(client)), 'DebugCreate')
try:
    call(client, 'QueryInterface', client_methods, (C.c_void_p, C.POINTER(C.c_void_p)), (control_iid, C.byref(control)))
    deep = '--deep' in sys.argv
    system_symbols = '--system-symbols' in sys.argv
    log = dump.with_suffix('.windows-symbols.txt' if system_symbols else '.deep.txt' if deep else '.stacks.txt')
    call(control, 'OpenLogFile', control_methods, (C.c_char_p, C.c_int), (str(log).encode(), 0))
    try:
        call(client, 'OpenDumpFile', client_methods, (C.c_char_p,), (str(dump).encode(),))
        call(control, 'WaitForEvent', control_methods, (C.c_ulong, C.c_ulong), (0, 10000))
        symbol_path = r'E:\VIBECODE\Cinecycles\build\c4d2026\bin\Release\plugins\plugin;E:\VIBECODE\Cinecycles\build\cycles-optix\cinecycles-worker\Release'
        if system_symbols:
            cache = dump.parent / 'windows-symbols'
            cache.mkdir(exist_ok=True)
            symbol_path += ''.join(';' + str(p.parent) for p in cache.rglob('*.pdb'))
        commands = ['.symopt+ 0x80200', '.sympath ' + symbol_path,
                    '.reload /f Cinecycles.xdl64', '.reload /f cinecycles_worker.exe', 'lm m Cinecycles']
        if system_symbols:
            commands.extend('.reload /f ' + name for name in
                            ('user32.dll', 'win32u.dll', 'dxgi.dll', 'ntdll.dll'))
        commands.append('~0s; k 200' if deep else '~* k 48')
        for command in commands:
            call(control, 'Execute', control_methods,
                 (C.c_ulong, C.c_char_p, C.c_ulong), (4, command.encode(), 0))
    finally:
        call(control, 'CloseLogFile', control_methods)
    print(str(log))
finally:
    if control.value:
        call(control, 'Release', control_methods)
    if client.value:
        call(client, 'Release', client_methods)
