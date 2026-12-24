import sys
exec(open(sys.argv[1]+'/sheet.py').read().split('for k,p,n in')[0])
sheet([['PK-10','PK-11'],['PK-12','PK-13'],['PK-00','PK-01']],'pocket-flipped.png')
sheet([['PKc-0','PKc-1','PKc-2']],'pocket-flipped-colours.png')
sheet([['TR-0','TR-1'],['TR-2','TR-3']],'transit-melody.png')
