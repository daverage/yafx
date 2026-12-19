from pathlib import Path
import subprocess
src=Path('probe.c').read_text().replace('if(lev){px_global_t g;px_global_default(&g);g.lvl=1;', '''if(lev>1){px_global_t g;px_global_default(&g);g.ir=lev==2||lev==4;g.rv=lev==3||lev==4;g.hum=lev>=5?lev-4:0;''').replace('for(int i=0;i<n;i+=64)px_engine_process(&eng,x+i,y+i,n-i<64?n-i:64);','''int at=0;if(lev==1){at=((n/3)/64)*64;p.on[b]=0;px_engine_set(&eng,&p);}
 for(int i=0;i<n;i+=64){if(at && i==at){p.on[b]=1;px_engine_knobs(&eng,&p);}px_engine_process(&eng,x+i,y+i,n-i<64?n-i:64);}
 if(at||lev==-1)return lufs(y+((n/3)/64)*64,44100);''')
Path('extra.c').write_text(src)
subprocess.run('cc -O2 -ffp-contract=off -fno-builtin -I../../../engine -dynamiclib extra.c ../../../engine/px_dsp.c ../../../firmware/px_math.c -lm -o extra.dylib',shell=True,check=True)
exec(Path('audit.py').read_text().split("with open('detail.csv'")[0].replace('probe.dylib','extra.dylib'))
with open('extras.csv','w') as fp:
 w=csv.writer(fp);w.writerow('effect setting source delta oversampledDB'.split())
 for f,input in inputs.items():
  x=np.ascontiguousarray(input,dtype='f');y=np.empty_like(x)
  def run(b=-1,t=0,k=-1,v=0,l=0):return lib.probe(x.ctypes.data,y.ctypes.data,len(x),b,t,k,v,l)
  ref=run()
  def add(name,mode,a):w.writerow([name,mode,f,a-ref,20*np.log10(abs(resample_poly(y,4,1)).max()+1e-12)])
  for lev,label in enumerate(['IR','Room','IR + Room','50 Hz','60 Hz','Auto'],2):add('Output' if lev<5 else 'Hum',label,run(l=lev))
  for b,name,mode,i,t,k,v in rows:
   if mode!='default':continue
   if name=='ARCADE':
    for pos,label in zip([10,40,90],['Square','Pulse 25%','Pulse 12.5%']):add(name,label,run(i,t,0,pos))
   if name=='CHOIR':
    for pos in [0,13,25,38,50,63,75,88,100]:
     buf=c.create_string_buffer(32);lib.px_param_text(i,t,0,pos,buf);add(name,buf.value.decode(),run(i,t,0,pos))
   if name in ['TALK BOX','BASS SIM','ACOUSTIC SIM','EP BOOST','DIMENSION','ROTARY','SLICER','WHAMMY','HARMONIZER']:
    idx={'ACOUSTIC SIM':1,'EP BOOST':1,'SLICER':2}.get(name,0);last=''
    for pos in range(101):
     buf=c.create_string_buffer(32)
     if lib.px_param_text(i,t,idx,pos,buf) and buf.value.decode()!=last:
      last=buf.value.decode()
      if name=="WHAMMY" and pos not in (0,98):continue
      add(name,last,run(i,t,idx,pos))
  ref=run(l=-1)
  for b,name,mode,i,t,k,v in rows:
   if mode=='default' and i>=0:w.writerow([name,'toggle',f,run(i,t,l=1)-ref,''])
  fp.flush()
