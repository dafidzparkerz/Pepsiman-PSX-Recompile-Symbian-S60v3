import sys,re,os
print('typedef struct { int lba; const char *n; } L; const L g_lba[] = {')
for l in sys.stdin:
    m=re.match(r'\s*(\d+)\s+\d+ sub=\S+ /CDDATA/./(\w{4})\.',l)
    if m and re.fullmatch('[2-9A-G]000|100[014-9]|1[1-5]00|0005',m[2]): print('{%s,"%s"},'%(m[1],'2000' if re.fullmatch('100[4-9]',m[2]) else m[2]))
print('{0,0}};')
