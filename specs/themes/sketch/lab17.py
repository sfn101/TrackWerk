import sys
from PIL import Image,ImageDraw,ImageFont
d=sys.argv[1]+'/'
f=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',32);g=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',25)
def pic(n):
    im=Image.open(d+n+'.bmp').convert('RGB')
    if n[:3]=='P17':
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
X='X1: the default'
sheet('size17-1-song.png',[('P15Ssong1','SONG '+X,'16 rows, 8 tracks'),('P17songM','SONG X1.5','10 rows, 6 tracks'),('P17songL','SONG X2','8 rows, 4 tracks')])
sheet('size17-2-phrase.png',[('SF5','PHRASE '+X,'16 steps, 5 effects'),('P17phrM','PHRASE X1.5','9 steps, 2 effects, the arrow leads to the others'),('P17phrL','PHRASE X2','8 steps, 1 effect, the arrow leads to the others')])
sheet('size17-3-instrument.png',[('P15Sinst3','INSTRUMENT '+X,'The whole page'),('P17instM','INSTRUMENT X1.5','Two values a line, scrolls'),('P17instL','INSTRUMENT X2','Two values a line, scrolls')])
sheet('size17-4-song-wide.png',[('P17wideM','SONG wide X1.5','10 rows, 8 tracks'),('P17wideL','SONG wide X2','8 rows, 6 tracks')],1281)
