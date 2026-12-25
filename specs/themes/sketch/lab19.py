import sys
from PIL import Image,ImageDraw,ImageFont
d=sys.argv[1]+'/'
f=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',32);g=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',25)
def pic(n):
    im=Image.open(d+n+'.bmp').convert('RGB')
    if __import__('os').path.exists(d+n+'.txt'):
        q=ImageDraw.Draw(im)
        for ln in open(d+n+'.txt'):
            x,y,z,cell,c,s=ln.rstrip('\n').split('\t');x,y,z,cell=int(x),int(y),int(z),int(cell)
            t=ImageFont.truetype('C:/Windows/Fonts/arial.ttf',z);b=y+round(z*.87)
            if cell:
                for i,ch in enumerate(s):q.text((x+i*cell+cell/2,b),ch,font=t,fill='#'+c,anchor='ms')
            else:q.text((x,b),s,font=t,fill='#'+c,anchor='ls')
        im.save(d+n+'.png')
    return im
def sheet(out,a,w=960):
    o=Image.new('RGB',(40+(w+40)*len(a),860),'#D9DBE0');q=ImageDraw.Draw(o)
    for i,(n,t,u) in enumerate(a):
        x=40+i*(w+40);q.text((x,10),t,font=f,fill='#16181d');q.text((x,54),u,font=g,fill='#444');o.paste(pic(n).resize((w,720),Image.LANCZOS),(x,105))
    o.save(d+out)
import numpy as np
def grid(out,title,note,items,cols,w=640,foot=()):
    h=w*3//4;rows=-(-len(items)//cols);W=40+cols*(w+40);H=130+rows*(h+75)+44*len(foot)+10
    o=Image.new('RGB',(W,H),'#D9DBE0');q=ImageDraw.Draw(o);q.text((40,14),title,font=f,fill='#16181d');q.text((40,62),note,font=g,fill='#444')
    for i,(n,t) in enumerate(items):
        x=40+i%cols*(w+40);y=120+i//cols*(h+75);q.text((x,y),t,font=g,fill='#16181d');o.paste(pic(n).resize((w,h),Image.LANCZOS),(x,y+38))
    for i,s in enumerate(foot):q.text((40,H-44*len(foot)-6+i*44),s,font=g,fill='#16181d')
    o.save(d+out)
N=['LINE','TILES','FIELD','POCKET','DESKTOP','TRANSIT']
grid('screens19-1-studio-simple.png','Synth Studio, simple','Three knobs, then the part every synth shares.',[('P19simple'+str(i),N[i]) for i in range(6)],3)
grid('screens19-2-studio-advanced.png','Synth Studio, advanced','Every control of the synth, twelve to a page. This is a full page.',[('P19adv'+str(i),N[i]) for i in range(6)],3)
grid('screens19-3-mixer.png','Mixer','Eight tracks in view, the tab says track 9 is next.',[('P19mixer'+str(i),N[i]) for i in range(6)],3)
grid('screens19-4-sampler.png','Sampler','A break cut into nine slices, slice 02 chosen.',[('P19sampler'+str(i),N[i]) for i in range(6)],3)
grid('screens19-5-sounds.png','Sound browser','Where you pick a preset.',[('P19sounds'+str(i),N[i]) for i in range(6)],3)
