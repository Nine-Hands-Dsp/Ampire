# Filmstrip MixForm sans degrade au centre : reflet retire sur le centre (face unie), garde sur la couronne
from PIL import Image
import numpy as np
import os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
L=ROOT+'/assets/design/mixform/calques/'
cou=Image.open(L+'0_couronne.png').convert('RGBA'); cen=Image.open(L+'1_centre.png').convert('RGBA')
ref=Image.open(L+'2_reflet.png').convert('RGBA'); ind=Image.open(L+'3_indicateur.png').convert('RGBA')
N=128; frames=[]
for i in range(N):
    a=-135+270*i/(N-1)
    rot=lambda im: im.rotate(-a, resample=Image.BICUBIC, center=(400,400))
    c1,c2,c3=rot(cou),rot(cen),rot(ind)
    out=Image.new('RGBA',(800,800),(0,0,0,0))
    out.alpha_composite(c1); out.alpha_composite(c2)
    r=np.asarray(ref).copy(); ca=np.asarray(c2)[...,3].astype(np.float32)/255.0
    r[...,3]=(r[...,3].astype(np.float32)*(1-ca)).astype(np.uint8)          # pas de reflet sur la face du centre
    out.alpha_composite(Image.fromarray(r,'RGBA')); out.alpha_composite(c3)
    frames.append(out)
for size,name in ((256,'filmstrip_128x256@2x.png'),(128,'filmstrip_128x128.png')):
    strip=Image.new('RGBA',(size,size*N))
    for i,f in enumerate(frames): strip.paste(f.resize((size,size),Image.LANCZOS),(0,i*size))
    strip.save(name,optimize=True)
frames[64].save('apercu_centre_uni.png')
