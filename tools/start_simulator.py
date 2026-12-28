"""Starts the Android simulator on Windows without the hooks of overlay programs, and waits until it ends.

Usage: python -B tools/start_simulator.py [name of the virtual device, or Twinleaf33]
Needs ANDROID_HOME and ANDROID_AVD_HOME. The simulator gets the serial emulator-5584 and has no window. The virtual
device itself is never changed: apps, settings and files that a session puts into it are gone at the next start.

Overlay programs such as RivaTuner Statistics Server put a DLL into every new program with graphics. The simulator
freezes with it, or ends with code 5. Windows can keep such hooks out of a single process ("extension point disable"),
so the other programs stay as they are. That has to be set when the process starts. emulator.exe would start the real
program without it, so this script does what emulator.exe does: it sets a few variables and starts the program itself.
"""
import ctypes
import os
import sys
from ctypes import wintypes as w

ATTRIBUTE_MITIGATION_POLICY = 0x20007
EXTENSION_POINT_DISABLE = 1 << 32
EXTENDED_STARTUP_INFO, BELOW_NORMAL_PRIORITY = 0x80000, 0x4000


class StartupInfo(ctypes.Structure):
    _fields_ = [('cb', w.DWORD), ('reserved', w.LPWSTR), ('desktop', w.LPWSTR), ('title', w.LPWSTR)] + [
        (name, w.DWORD) for name in ('x', 'y', 'width', 'height', 'columns', 'rows', 'fill', 'flags')] + [
        ('show', w.WORD), ('more', w.WORD), ('reserved2', ctypes.c_void_p),
        ('input', w.HANDLE), ('output', w.HANDLE), ('error', w.HANDLE), ('attributes', ctypes.c_void_p)]


class ProcessInfo(ctypes.Structure):
    _fields_ = [('process', w.HANDLE), ('thread', w.HANDLE), ('pid', w.DWORD), ('tid', w.DWORD)]


def main(device='Twinleaf33'):
    if not {'ANDROID_HOME', 'ANDROID_AVD_HOME'} <= os.environ.keys():
        sys.exit(__doc__)
    home = os.path.join(os.path.abspath(os.environ['ANDROID_HOME']), 'emulator')
    libraries = [os.path.join(home, *part) for part in
                 (('lib64', 'gles_swiftshader'), ('lib64', 'vulkan'), ('lib64', 'gles_angle'), ('lib64',))]
    os.environ.update(ANDROID_EMULATOR_LAUNCHER_DIR=home, ANDROID_EMULATOR_WRAPPER_PID=str(os.getpid()),
                      VK_LOADER_LAYERS_DISABLE='~implicit~', PATH=';'.join([home, *libraries, os.environ['PATH']]))
    program = os.path.join(home, 'qemu', 'windows-x86_64', 'qemu-system-x86_64-headless.exe')
    line = f'"{program}" -avd {device} -port 5584 -read-only -no-snapshot -no-window -no-audio -no-boot-anim -gpu host'

    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel.UpdateProcThreadAttribute.argtypes = [ctypes.c_void_p, w.DWORD, ctypes.c_size_t, ctypes.c_void_p,
                                                 ctypes.c_size_t, ctypes.c_void_p, ctypes.c_void_p]
    kernel.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]
    kernel.GetExitCodeProcess.argtypes = [w.HANDLE, ctypes.POINTER(w.DWORD)]

    def need(done):
        if not done:
            raise ctypes.WinError(ctypes.get_last_error())
    size = ctypes.c_size_t()
    kernel.InitializeProcThreadAttributeList(None, 1, 0, ctypes.byref(size))
    attributes = ctypes.create_string_buffer(size.value)
    need(kernel.InitializeProcThreadAttributeList(attributes, 1, 0, ctypes.byref(size)))
    policy = ctypes.c_uint64(EXTENSION_POINT_DISABLE)
    need(kernel.UpdateProcThreadAttribute(attributes, 0, ATTRIBUTE_MITIGATION_POLICY, ctypes.byref(policy), 8, None, None))
    start = StartupInfo(cb=ctypes.sizeof(StartupInfo), attributes=ctypes.addressof(attributes))
    info = ProcessInfo()
    need(kernel.CreateProcessW(program, ctypes.create_unicode_buffer(line), None, None, True,
                               EXTENDED_STARTUP_INFO | BELOW_NORMAL_PRIORITY, None, None, ctypes.byref(start), ctypes.byref(info)))
    print('The simulator has started, process', info.pid, flush=True)
    kernel.WaitForSingleObject(info.process, 0xffffffff)
    code = w.DWORD()
    kernel.GetExitCodeProcess(info.process, ctypes.byref(code))
    sys.exit(code.value)


if __name__ == '__main__':
    main(*sys.argv[1:])
