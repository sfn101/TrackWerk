import sys
from PIL import Image,ImageDraw,ImageFont
d=sys.argv[1]+'/'
f=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',32);g=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',25)
def pic(n):
    im=Image.open(d+n+'.bmp').convert('RGB')
    if n[:3]=='P16':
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
sheet('size16-1-text-or-whole.png',[('P15Ssong1','X1: the default','16 rows, 8 tracks'),('P16text','Only the text X1.5','Same boxes: the letters fill them and run into each other'),('P16songM','Everything X1.5','12 rows, 8 tracks')])
sheet('size16-2-song.png',[('P15Ssong1','SONG X1','16 rows, 8 tracks'),('P16songM','SONG X1.5','12 rows, 8 tracks'),('P16songL','SONG X2','8 rows, 4 tracks')])
sheet('size16-3-instrument.png',[('P15Sinst3','INSTRUMENT X1','The whole page'),('P16instM','INSTRUMENT X1.5','Two values a line, scrolls'),('P16instL','INSTRUMENT X2','Two values a line, scrolls')])
sheet('size16-4-song-wide.png',[('P16wideM','SONG wide X1.5','12 rows, 8 tracks, and the chain under the cursor'),('P16wideL','SONG wide X2','8 rows, 8 tracks')],1281)
