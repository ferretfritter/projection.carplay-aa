#!/bin/bash
# screen.S + screen.c -> screen_gen.h -> bin/livepatch-screen (static ARM). Needs arm-linux-gnueabi-gcc and python3.
set -e
cd "$(dirname "$0")"; G=arm-linux-gnueabi; D=$(mktemp -d)
for va in 0x30120 0x7000120; do
  echo "SECTIONS { . = $va; .text : { *(.text.cave) *(.text*) *(.rodata*) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) *(.ARM.attributes) } }" > $D/ld
  $G-gcc -Os -mthumb -march=armv7-a -mfloat-abi=soft -fPIC -ffreestanding -fno-builtin -fno-jump-tables -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -fvisibility=hidden -Wall -Wextra -Werror -nostdlib -nostartfiles -Wl,--no-undefined -Wl,--build-id=none -Wl,--entry=0 -Wl,-T,$D/ld screen.S screen.c -o $D/$va.elf
  ! $G-readelf -r $D/$va.elf | grep -q "Relocation section"; $G-objcopy -O binary -j .text $D/$va.elf $D/$va.bin
done
cmp $D/0x30120.bin $D/0x7000120.bin
python3 - $D <<'PY'
import sys,subprocess
d=sys.argv[1]; b=open(d+'/0x30120.bin','rb').read()
s={p[2]:(int(p[0],16)&~1)-0x30120 for p in (l.split() for l in subprocess.check_output(['arm-linux-gnueabi-nm',d+'/0x30120.elf'],text=True).splitlines()) if len(p)==3}
t=s['table']; assert b[t:t+88]==bytes(88) and b[t+88:].startswith(b'cpscreen1\0')
open('screen_gen.h','w').write('#define SCREEN_ENTRY 0x%x\n#define SCREEN_TABLE 0x%x\nstatic const uint8_t screen_cave[%d] = {%s};\n'%(s['entry'],t,len(b),','.join(map(str,b))))
print('cave',len(b),'bytes',{k:hex(s[k]) for k in('entry','table','screen_info')})
PY
$G-gcc -march=armv7-a -mfloat-abi=soft -static -Os -s -Wall livepatch_screen.c -o ../../../bin/livepatch-screen
chmod 755 ../../../bin/livepatch-screen
