import sys
from PIL import Image,ImageDraw,ImageFont
d=sys.argv[1]+'/'
f=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',30)
N=['LINE  (Charcoal)','TILES  (Clay)','FIELD  (Plum)','POCKET  (Pop)','DESKTOP  (Lagoon)','TRANSIT  (City)']
for out,g in (('wide-1.png',(0,1)),('wide-2.png',(2,3)),('wide-3.png',(4,5))):
    o=Image.new('RGB',(1361,1590),'#D9DBE0');q=ImageDraw.Draw(o)
    for i,k in enumerate(g):
        y=i*795;q.text((40,y+8),N[k]+'   wide',font=f,fill='#16181d');o.paste(Image.open(d+f'W{k}.bmp').resize((1281,720),Image.LANCZOS),(40,y+56))
    o.save(d+out)
