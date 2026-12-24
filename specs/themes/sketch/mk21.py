s=open('nineteen_lib.cpp',encoding='utf-8').read()
a='return mix(th==PO?k.ink:tk(CT),k.bg,f);}';assert a in s
open('nineteen21_lib.cpp','w',encoding='utf-8',newline='\n').write(s.replace(a,'return mix(c,k.bg,f);}'))
t=open('twentieth.cpp',encoding='utf-8').read()
open('twentieth_lib.cpp','w',encoding='utf-8',newline='\n').write(t[:t.index('int main(')].replace('"nineteen_lib.cpp"','"nineteen21_lib.cpp"'))
