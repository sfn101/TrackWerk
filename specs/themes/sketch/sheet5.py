import sys
exec(open(sys.argv[1]+'/sheet.py').read().split('for k,p,n in')[0])
sheet([['T5-0','T5-3'],['T5-1','T5-2'],['P5-0','P5-1']],'five-effects.png')
