#!/usr/bin/env python3
"""art.py: icon and launcher pictures from the game's own title sequence, taken with the PC test program from the user's disc (bash pc/run.sh art SCRIPT with shots at 780, 820 and 1400).
The results in symbian/data are the game's art: only for the user's own package, never to be published with the code."""
import os, struct
from PIL import Image, ImageDraw
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'); D=R+'/symbian/data/'; shot=lambda n:Image.open(R+'/build/run/art/s%05d.ppm'%n).convert('RGB')
def save565(im,name):
    w,h=im.size; p=[[float(v) for v in c] for c in im.getdata()]; out=bytearray()
    for y in range(h):
        for x in range(w):
            c=p[y*w+x]; q=[]
            for k,n in enumerate((31,63,31)):
                v=max(0,min(255,c[k])); i=int(v*n/255+.5); q.append(i); e=v-i*255/n
                for dx,dy,f in ((1,0,7/16),(-1,1,3/16),(0,1,5/16),(1,1,1/16)):
                    if 0<=x+dx<w and y+dy<h: p[(y+dy)*w+x+dx][k]+=e*f
            out+=struct.pack('<H',q[0]<<11|q[1]<<5|q[2])
    open(D+name,'wb').write(out)
def shade(im,f):
    im=im.copy(); p=im.load(); w,h=im.size
    for y in range(h):
        for x in range(w): k=f(x/w,y/h); p[x,y]=tuple(int(v*k) for v in p[x,y])
    return im
t=shot(1400).crop((0,30,320,124)); m=Image.new('L',t.size); T,M=t.load(),m.load()
for y in range(t.height):
    for x in range(t.width): M[x,y]=255 if max(T[x,y])>40 else 0
logo=t.convert('RGBA'); logo.putalpha(m); logo=logo.crop(m.getbbox()); small=lambda w:logo.convert('RGBa').resize((w,round(logo.height*w/logo.width)),Image.LANCZOS).convert('RGBA')
run=shot(820); a=Image.new('RGB',(320,240)); a.paste(run,(-84,14)); a=shade(a,lambda x,y:1 if x<.42 else max(0,1-(x-.42)*3.4)); q=small(144); a.paste(q,(4,6),q); b=shade(run,lambda x,y:.30)
save565(a,'ui0.bin'); save565(b,'ui1.bin'); a.save(R+'/build/ui0.png'); b.save(R+'/build/ui1.png')
n=68; S=4; ic=shade(shot(780).crop((50,55,235,240)).resize((n,n),Image.LANCZOS),lambda x,y:1); q=small(62); ic.paste(q,(3,n-q.height-5),q)
m=Image.new('L',(n*S,n*S)); ImageDraw.Draw(m).rounded_rectangle((S,S,(n-1)*S-1,(n-1)*S-1),11*S,fill=255); m=m.resize((n,n),Image.LANCZOS)
ic.save(D+'icon.bmp'); m.save(D+'icon_mask.bmp'); ic.resize((240,240),Image.NEAREST).save(R+'/build/icon.png')
