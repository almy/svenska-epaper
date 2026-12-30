"""Build a RAM-only preview with the Arduino ESP32 tools installed on this Mac."""
from datetime import datetime,timedelta
from zoneinfo import ZoneInfo
from pathlib import Path
import os
import select
import struct
import subprocess
import sys
import termios
import time
import tty

os.chdir(Path(__file__).resolve().parent)
tools=Path.home()/'Library/Arduino15/packages/esp32/tools'
lib=tools/'esp32s3-libs/3.3.7'
cc=tools/'esp-x32/2511/bin/xtensa-esp32s3-elf-gcc'
esp=tools/'esptool_py/5.1.0/esptool'
if len(sys.argv)!=2 or not (sys.argv[1]=='--build' or sys.argv[1].startswith('/dev/cu.usbmodem')):
    raise SystemExit('Use --build or the USB serial port of the Waveshare ESP32-S3-ePaper-1.54 V2.')
port=sys.argv[1]
now=datetime.now(ZoneInfo('Europe/Stockholm'))
morning=now.replace(hour=6,minute=0,second=0,microsecond=0)
if morning <= now:
    morning+=timedelta(days=1)
seconds=round(morning.timestamp()-now.timestamp())
includes=['include/soc/esp32s3/include','include/soc/esp32s3/register','include/soc/include',
          'include/esp_common/include','qio_opi/include']
subprocess.run([cc,'-Os','-Wall','-Werror','-mlongcalls','-mtext-section-literals','-ffreestanding','-nostdlib',
    f'-DFIRST_MORNING={seconds}','-I../shared',*[f'-I{lib/p}' for p in includes],'-Tpreview.ld',
    *[f'-T{lib}/ld/esp32s3.rom{part}.ld' for part in ('','.libgcc','.libc')],
    'preview.c','-o','preview.elf'],check=True)
subprocess.run([esp,'--chip','esp32s3','elf2image','-o','preview.bin','preview.elf'],check=True)
data=Path('preview.bin').read_bytes()
if data[1]!=2:
    raise SystemExit('Unexpected segment count')
pos=24
for address,limit in [(0x3fca0000,0x20000),(0x40378000,0x4000)]:
    addr,n=struct.unpack_from('<II',data,pos)
    if addr!=address or n>limit or n==0:
        raise SystemExit('Unexpected memory region')
    if addr==0x3fca0000 and Path('deck.bin').read_bytes() not in data[pos+8:pos+8+n]:
        raise SystemExit('Missing card data')
    pos+=8+n
if not addr<=int.from_bytes(data[4:8],'little')<addr+n:
    raise SystemExit('Invalid RAM entry point')
print('RAM bytes:',len(data),'Next morning:',morning.isoformat(),flush=True)
if port=='--build':
    sys.exit(0)
subprocess.run([esp,'--chip','esp32s3','--port',port,'--no-stub','--after','no-reset-stub',
                'load-ram','preview.bin'],check=True)
fd=os.open(port,os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK)
old=termios.tcgetattr(fd)
try:
    tty.setraw(fd,termios.TCSANOW)
    output=b''
    end=time.monotonic()+18
    while time.monotonic()<end:
        if select.select([fd],[],[],0.4)[0]:
            block=os.read(fd,4096)
            if not block: break
            output+=block
            if b'ERROR' in output or b'BOOT armed' in output: break
    print(output[:500].decode(errors='replace'))
    if b'BOOT armed' not in output:
        raise SystemExit('Could not confirm preview startup')
finally:
    termios.tcsetattr(fd,termios.TCSANOW,old)
    os.close(fd)
