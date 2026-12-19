from native import *
from PIL import Image,ImageDraw,ImageFont
import OpenEXR
def scene(w=960,h=540):
    img=np.zeros((h,w,4),'f')
    img[:,:,3]=1
    img[:,:,:3]=[.0012,.003,.008]
    for j in range(5):
        for i in range(9):
            x=int(w*(i+.58)/9.16);y=int(h*(j+.55)/5.1);a=max(round(w/650),1)
            img[y-a:y+a+1,x-a:x+a+1,:3]=np.array([[1,.35,.08],[.1,.68,1],[.95,.84,.67],[1,.09,.04],[.08,.32,1]][(i+j)%5])*110
    return img
def preview(a):
    x=np.maximum(a[:,:,:3],0)
    return Image.fromarray((255*(x/(1+x))**(1/2.2)).astype('uint8'))
if __name__=='__main__':
    img=scene()
    for i in range(4):
        t=render(img,quality=3,focus=3.7,lens=i)
        preview(t).save(root/f'build/test{i}.png')
        v=render(img,quality=2,view=2,lens=i)
        print(i, v[:,:,0].min(),v[:,:,0].mean(),t[:,:,0].sum()/img[:,:,0].sum())
    for q in [0,1,2,4,5]:
        t=render(img,quality=q,focus=3.7)
        preview(t).save(root/f'build/q{q}.png')
