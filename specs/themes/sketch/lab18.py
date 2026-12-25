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
grid('scroll18-1-themes.png','The new sign, in all six themes','The tab names the next track. Its faded edge shows behind it. The bar beside the track list marks the tracks you see.',[('P18'+'caacca'[i]+str(i),N[i]+(', scrolled by one track' if 'caacca'[i]=='c' else ', at the start')) for i in range(6)],3)
grid('scroll18-2-moving.png','How it moves: one track at a time (top), or a whole page (bottom)','Pressing right on track 8.',[('P18b1','One track: cursor on track 8, the last one'),('P18c1','Press right: 1 leaves, 9 comes in, the rest stay in view'),('P18b1','Whole page: cursor on track 8, the last one'),('P18e1','Press right: every column changes at once')],2,800)
grid('scroll18-3-sizes.png','The same sign at the bigger sizes','Sideways and down use the same tab.',[('P18songM','SONG X1.5, at the start'),('P18songN','SONG X1.5, scrolled by one track'),('P18songL','SONG X2'),('P18phrM','PHRASE X1.5: effects 1 and 2'),('P18phrN','PHRASE X1.5, scrolled: effects 2 and 3'),('P18phrK','PHRASE X2, scrolled: effect 2'),('P18instM','INSTRUMENT X1.5: more below'),('P18instL','INSTRUMENT X2: more below')],3)
