#!/usr/bin/env python3
"""stack_frames.py BUILD_PATH [LIMIT]: the stack frame of every function of the sketch's own code (src/
and the .ino) that is in the firmware, read from the compiled code: Xtensa "entry a1, N" (classic ESP32)
or RISC-V "addi sp,sp,-N", for large frames plus "lui/addi t0 ... add sp,sp,t0" (ESP32-C6). Prints the
frames above LIMIT bytes (default 3072) and exits 1 if there is one.

Why (build 100): the web server, the JSON answers and the setup-mode redraw all run on the 8 KB loop task;
a 6.3 KB frame in the profile handler (plus 5.4 KB reading the profile file) overflowed it, and the
watchdog reset the board on every profile tap. tools/dev/build_all.sh runs this for each board."""
import glob
import os
import re
import subprocess
import sys

bp = sys.argv[1]
limit = int(sys.argv[2]) if len(sys.argv) > 2 else 3072
tools = glob.glob(os.path.expanduser('~/.arduino15/**/bin/*-elf-objdump'), recursive=True)
nms = glob.glob(os.path.expanduser('~/.arduino15/**/bin/*-elf-nm'), recursive=True)


def tool(kind, machine):
    want = 'riscv32-esp-elf-' if machine == 243 else 'xtensa-esp32-elf-'
    return next(t for t in (tools if kind == 'objdump' else nms) if os.path.basename(t).startswith(want))


def machine_of(path):
    return int.from_bytes(open(path, 'rb').read(20)[18:20], 'little')


elf = glob.glob(os.path.join(bp, '*.ino.elf'))[0]
linked = set(subprocess.run([tool('nm', machine_of(elf)), '-C', '--defined-only', elf], capture_output=True,
                            text=True).stdout.split('\n'))
linked = {line.split(' ', 2)[2] for line in linked if line.count(' ') >= 2}

num = r'(0x[0-9a-f]+|-?\d+)'
fn_re = re.compile(r'^[0-9a-f]+ <(.*)>:$')
frames = {}
for o in glob.glob(os.path.join(bp, 'sketch', '**', '*.o'), recursive=True):
    out = subprocess.run([tool('objdump', machine_of(o)), '-d', '-C', o], capture_output=True, text=True).stdout
    fn, small, t0, lines = None, 0, 0, 0
    for line in out.splitlines():
        m = fn_re.match(line)
        if m:
            fn, small, t0, lines = m.group(1), 0, 0, 0
            continue
        if fn is None or lines > 40:  # the prologue only
            continue
        lines += 1
        if (m := re.search(r'\bentry\s+a1,\s*' + num, line)):
            frames[(fn, o)] = int(m.group(1), 0)
            lines = 99
        elif (m := re.search(r'\baddi\s+sp,sp,-(\d+)', line)) and not small:
            small = int(m.group(1))
            frames[(fn, o)] = small
        elif (m := re.search(r'\blui\s+t0,' + num, line)):
            v = int(m.group(1), 0) << 12
            t0 = v - (1 << 32) if v & 0x80000000 else v
        elif (m := re.search(r'\baddi\s+t0,t0,' + num, line)) and t0:
            t0 += int(m.group(1), 0)
        elif re.search(r'\badd\s+sp,sp,t0', line) and t0 < 0:
            frames[(fn, o)] = small - t0
            lines = 99

big = sorted(((size, fn, o) for (fn, o), size in frames.items() if size > limit and fn in linked), reverse=True)
for size, fn, o in big:
    print(f'{size:6d}  {fn[:100]}  ({os.path.relpath(o, os.path.join(bp, "sketch"))})')
sys.exit(1 if big else 0)
