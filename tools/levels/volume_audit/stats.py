import csv,statistics as st,collections
from pathlib import Path
def data(n):return list(csv.DictReader(open(n+'.csv')))
r=data('detail');ex=data('extras')
def select(name,mode='default',condition='normal'):return [a for a in r if a['effect']==name and a['condition']==condition and a['voice']==mode]
def d(rows):return [float(x['delta']) for x in rows]
def pk(rows):return max(float(x['oversampledDB']) for x in rows)
m=st.mean
names={a['effect']:a['family'] for a in r if a['voice']=='default' and a['family'] not in ['BASE','GLOBAL']}
if __name__=='__main__':
 print(len(r),len(ex),len(names),min(float(a['lufs']) for a in r),sum(int(a['ge1']) for a in r))
 for name in names:
  a=select(name);z=d(a)
  if abs(m(z))>1 or max(map(abs,z))>3 or abs(m(z[5:]))>2:print(name,*[round(k,1) for k in [m(z),m(z[:5]),m(z[5:]),min(z),max(z),pk(a),m(d(select(name,condition='auto')))]])
 print('peak',max((float(a['oversampledDB']),a['effect'],a['condition']) for a in r if a['oversampledDB']))
 for a in r[:107]:
  if a['family']=='SYN' and a['voice']!='default':
   z=d(select(a['effect'],a['voice'])); print(a['voice'],round(m(z),1),round(m(z[5:]),1))
 print('crosscheck',max(abs(float(a['mean_db'])-m(d(select(a['name']))[:5])) for a in csv.DictReader(open('default.csv'))))
