#!/bin/sh
# sheet.sh [max]: all shots of the last arm64 run in one picture, out/run-arm64/sheet.png
cd "$(dirname "$0")/../out/run-arm64" && python3 - ${1:-9} <<'P'
import glob,struct,sys
fs=sorted((f for f in glob.glob('*.bmp') if f!='sheet.bmp'),key=lambda f:(len(f),f))[:int(sys.argv[1])]; W,H=640,360; cols=2; rows=(len(fs)+1)//2
out=bytearray(W*cols*H*rows*4)
for i,f in enumerate(fs):
  d=open(f,'rb').read()[54:]; x=(i%cols)*W; y=(i//cols)*H
  for r in range(H): o=((y+r)*W*cols+x)*4; out[o:o+W*4]=d[r*W*4:(r+1)*W*4]
open('sheet.bmp','wb').write(b'BM'+struct.pack('<IIIIiiHHIIIIII',54+len(out),0,54,40,W*cols,-H*rows,1,32,0,0,0,0,0,0)+out); print(fs)
P
sips -s format png sheet.bmp --out sheet.png >/dev/null; rm -f sheet.bmp
