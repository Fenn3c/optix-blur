"""Synthetic HDR test chart for every look. Native linear OFX output, FFmpeg sRGB preview."""
from native import root,render,np
import subprocess as sp
import sys
w,h=1320,600
y,x=np.indices((h,w),dtype='f')
src=np.zeros((h,w,4),'f')
src[:,:,3]=1
# OFX coordinates start at the lower left. Keep emitters separate to reveal the pupil.
for dx,dy,col in [
    (-548,185,(160,63,12)), (-278,158,(19,82,160)), (0,180,(165,155,134)),
    (278,158,(19,82,160)), (548,185,(160,63,12)),
    (-485,0,(160,16,5)),(-235,0,(135,87,26)),(0,0,(110,150,185)),
    (235,0,(135,87,26)), (485,0,(160,16,5)),
    (-548,-185,(24,125,94)),(-278,-158,(155,40,9)),(0,-180,(130,47,105)),
    (278,-158,(155,40,9)),(548,-185,(24,125,94))]:
    spot=np.exp(-.5*((x-w//2-dx)**2+(y-h//2-dy)**2)/3.2)
    src[:,:,:3]+=spot[:,:,None]*col/45.
folder=root/'build'/'Lights'
folder.mkdir(exist_ok=True,parents=True)
for i in list(map(int,sys.argv[1:])) or range(1,37):
    out=render(src,look=i,quality=5,engine=1,focus=3.45)
    assert np.isfinite(out).all()
    # FFmpeg's floating point planar RGB input is in G B R order.
    sp.run(['ffmpeg','-v','error','-y','-f','rawvideo','-s',f'{w}x{h}','-pix_fmt','gbrpf32le','-i','-',
        '-vf','vflip,zscale=transferin=linear:transfer=iec61966-2-1:primariesin=709:primaries=709:matrixin=gbr:matrix=gbr:rangein=full:range=full:dither=ordered,format=gbrp,format=rgb24',
        '-frames:v','1',folder/f'{i:02}.png'],input=out[:,:,[1,2,0]].transpose(2,0,1).tobytes(),check=True)
