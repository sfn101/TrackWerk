import sys
from PIL import Image,ImageDraw,ImageFont
d=sys.argv[1]+'/'
f=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',34);g=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',25)
for out,a in (('size-text-only.png',[('S0','X1: the default','16 steps, 5 effects'),('S1','Only the text bigger (a third bigger)','Same layout: columns touch and names run into the edge')]),
 ('size-scaled.png',[('S2','X1.5','12 steps, 3 effects on the page, tracks as numbers'),('S3','X2','8 steps, 2 effects on the page, tracks as numbers')]),
 ('size-page2.png',[('S4','X1.5, page 2','The note stays, the rest of the effects follow'),('S5','X2, page 2','The note stays, the rest of the effects follow')])):
    o=Image.new('RGB',(2680,1100),'#D9DBE0');q=ImageDraw.Draw(o)
    for i,(n,t,u) in enumerate(a):
        x=40+i*1320;q.text((x,12),t,font=f,fill='#16181d');q.text((x,58),u,font=g,fill='#444');o.paste(Image.open(d+n+'.bmp').resize((1280,960),Image.NEAREST),(x,105))
    o.save(d+out)
