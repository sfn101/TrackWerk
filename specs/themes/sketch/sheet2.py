import re,sys
src=open(sys.argv[1]+'/sheet.py').read().split('for k,p,n in')[0]; exec(src)
sc=('song','phrase','inst','mixer')
for f in('KEYS','DESKTOP','HORIZON'): sheet([[f'{f}-0-song',f'{f}-0-phrase'],[f'{f}-0-inst',f'{f}-0-mixer']],f'theme-{f}.png')
sheet([[f'{f}-{k}-phrase' if f!='HORIZON' else f'{f}-{k}-song' for k in range(3)] for f in('KEYS','DESKTOP','HORIZON')],'colours2.png')
sheet([['side-1','side-0']],'sidebar.png'); I('picker').save(S+'picker.png')
