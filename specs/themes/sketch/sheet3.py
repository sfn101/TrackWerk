import sys
exec(open(sys.argv[1]+'/sheet.py').read().split('for k,p,n in')[0])
for f in('POCKET','TRANSIT'): sheet([[f'{f}-0-song',f'{f}-0-phrase'],[f'{f}-0-inst',f'{f}-0-mixer']],f'theme-{f}.png')
sheet([['POCKET-t0','POCKET-t1','POCKET-t2'],['TRANSIT-c0','TRANSIT-c1','TRANSIT-c2']],'colours3.png')
sheet([['PT-1','PT-2'],['PT-3','PT-4'],['PT-5','PT-6'],['PT-7','PT-8']],'patterns.png')
sheet([['BG-0','BG-1','BG-2'],['BG-3','BG-4','BG-5']],'patterns-themes.png'); I('picker').save(S+'picker.png')
from PIL import ImageDraw,ImageFont
m=Image.open(S+'patterns.png').convert('RGB');g=ImageDraw.Draw(m);w,h=m.size;f=ImageFont.truetype('arial.ttf',20)
for i,n in enumerate('DOTS GRID DIAGONAL WAVES CONTOUR WEAVE STARS RINGS'.split()):
  x=16+(i%2)*656+250;y=16+(i//2)*496+(442 if i<4 else 440);g.rectangle((x,y,x+130,y+28),fill='#22252b');g.text((x+10,y+3),n,fill='#f5d77e',font=f)
m.save(S+'patterns.png')
