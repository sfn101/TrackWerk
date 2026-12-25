import sys
from PIL import Image,ImageDraw,ImageFont
d=sys.argv[1]+'/'
f=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',30)
N=['LINE','TILES','FIELD','POCKET','DESKTOP','TRANSIT']
def put(o,q,t,b,x,y,w):
    q.text((x,y+8),t,font=f,fill='#16181d');o.paste(Image.open(d+b).resize((w,720),Image.LANCZOS),(x,y+56))
for k,n in enumerate(N):
    o=Image.new('RGB',(2361,795*3),'#D9DBE0');q=ImageDraw.Draw(o)
    for i,(s,t) in enumerate([('song','SONG'),('chain','CHAIN'),('inst','INSTRUMENT')]):
        put(o,q,f'{n}   {t}, square',f'P15S{s}{k}.bmp',40,i*795,960);put(o,q,f'{n}   {t}, wide',f'P15W{s}{k}.bmp',1040,i*795,1281)
    o.save(d+f'pages16-{k+1}-{n.lower()}.png')
o=Image.new('RGB',(3040,795*2),'#D9DBE0');q=ImageDraw.Draw(o)
for k,n in enumerate(N): put(o,q,f'{n}   SONG, square, tracks 9-16',f'P15Ssongb{k}.bmp',40+k%3*1000,k//3*795,960)
o.save(d+'pages16-7-song-9-16.png')
