from PIL import Image; import sys
S=sys.argv[1]+'/'; I=lambda n:Image.open(S+n+'.bmp').convert('RGB'); g=16
def sheet(rows,out):
    w,h=640,480; o=Image.new('RGB',(len(rows[0])*(w+g)+g,len(rows)*(h+g)+g),(128,128,128))
    for r,row in enumerate(rows):
        for c,n in enumerate(row): o.paste(I(n),(g+c*(w+g),g+r*(h+g)))
    o.save(S+out)
for k,p,n in(('A','charcoal','look-A-line'),('B','clay','look-B-tiles'),('C','plum','look-C-field')):
    sheet([[f'{k}-{p}-song',f'{k}-{p}-phrase'],[f'{k}-{p}-inst',f'{k}-{p}-mixer']],n+'.png')
sheet([[f'{k}-{p}-{s}' for p in('charcoal','clay','plum','oat')] for k,s in(('A','phrase'),('B','song'),('C','phrase'))],'colours.png')
