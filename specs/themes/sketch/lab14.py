import sys
from PIL import Image,ImageDraw,ImageFont
d=sys.argv[1]+'/'
f=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',30)
for k,n in enumerate(['LINE','TILES','FIELD','POCKET','DESKTOP','TRANSIT']):
    L=[('square',f'SF{k}.bmp',960),('wide',f'WF{k}.bmp',1281)]
    if k==0: L=[('square, effects 1-3','SF0.bmp',960),('square, effects 4-5','SF0b.bmp',960),('wide','WF0.bmp',1281)]
    o=Image.new('RGB',(1361,795*len(L)),'#D9DBE0');q=ImageDraw.Draw(o)
    for i,(t,b,w) in enumerate(L):
        q.text((40,i*795+8),f'{n}   {t}',font=f,fill='#16181d');o.paste(Image.open(d+b).resize((w,720),Image.LANCZOS),(40,i*795+56))
    o.save(d+f'final16-{k+1}-{n.lower()}.png')
