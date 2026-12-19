import csv,ctypes as c,numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly
lib=c.CDLL('./probe.dylib')
lib.probe.argtypes=[c.c_void_p]*2+[c.c_int]*6
lib.probe.restype=c.c_double
for fn in ['px_type_name','px_block_label']:getattr(lib,fn).restype=c.c_char_p
rows=[('BASE','Bypass','default',-1,0,-1,0),('GLOBAL','Valve','default',-2,0,-1,0)]
for b in range(10):
 for t in range(lib.px_ntypes(b)):
  if lib.px_type_retired(b,t) or lib.px_type_canonical(b,t)!=t:continue
  name=lib.px_type_name(b,t).decode();group=lib.px_block_label(b).decode()
  if not name:continue
  rows.append((group,name,'default',b,t,-1,0))
  if group=='SYN' and name!='ARCADE':
   last=''
   for v in range(101):
    buf=c.create_string_buffer(32)
    if lib.px_param_text(b,t,0,v,buf) and buf.value.decode()!=last:
     last=buf.value.decode();rows.append((group,name,last,b,t,0,v))
for i in range(26):rows.append(('PATCH',str(i+1),'preset',-3,i,-1,0))
inputs={}
for f in ('arpeggio','chords','chug','lead','riff','Dry','Dry 2','untitled'):
 sr,x=wavfile.read('../../../assets/'+('loops/' if f.islower() and f!='untitled' else 'My Sounds/')+f+'.wav')
 assert x.dtype==np.int16 and x.ndim==1
 x=x/32768.
 inputs[f]=resample_poly(x,147,160) if sr==48000 else x*.15
with open('detail.csv','w') as fp:
 w=csv.writer(fp);w.writerow('family effect voice source condition lufs delta sampleDB oversampledDB ge1'.split())
 for condition,gain,lev in [('normal',1,0),('soft',.5,0),('hot',2,0),('auto',1,1),('noon',1,0)]:
  for f,input in inputs.items():
   x=np.ascontiguousarray(input*gain,dtype='f');y=np.empty_like(x)
   for group,name,mode,b,t,k,v in rows:
    if condition!='normal' and (mode!='default' or (condition=='noon' and b==-2)):continue
    a=lib.probe(x.ctypes.data,y.ctypes.data,len(x),b,t,-2 if condition=='noon' else k,v,lev)
    assert np.isfinite(y).all()
    if group=='BASE':ref=a
    pk=lambda z:20*np.log10(abs(z).max()+1e-12)
    os=pk(resample_poly(y,4,1)) if condition in ('normal','hot') else ''
    w.writerow([group,name,mode,f,condition,a,a-ref,pk(y),os,int((abs(y)>=1).sum())])
   fp.flush()
  print(condition,flush=True)
