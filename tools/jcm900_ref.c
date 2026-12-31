/* SPDX-License-Identifier: GPL-3.0-only
 * JCM900 B: the lead channel (B) of the Marshall JCM900 Dual Reverb 4500, from the component values on Marshall's drawings CD0189 issue 2 (preamp) and
 * 4500-60-02 issue 10 (power amp). The offline reference, and the source of the pedal's curves (engine/px_jcm900_tab.h).
 *   cc -O2 tools/jcm900_ref.c -lm -o build/jcm900_ref
 *   build/jcm900_ref -t > engine/px_jcm900_tab.h
 *   build/jcm900_ref in.f32 out.f32 FS GAIN BASS MID TREBLE PRESENCE MASTER      (in: volts at the jack, at FS, 352.8 kHz say)
 * From the drawings: the resistors, capacitors and pots. Chosen here: the valves are Koren's 12AX7, the supply voltages, the LEDs' 1.65 V, the effects
 * loop as unity, the master volume (fixed at 0.1), and the power amp, a soft limit at 1.8 V for the phase splitter, the 5881s and the transformer. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#define NT 4001
typedef struct{double lo,hi,y[NT];}tab;
static double at(const tab*t,double x){double p=(x-t->lo)/(t->hi-t->lo)*(NT-1);if(p<=0)return t->y[0];if(p>=NT-1)return t->y[NT-1];int i=(int)p;p-=i;return t->y[i]+(t->y[i+1]-t->y[i])*p;}
/* 12AX7, Koren */
static double ip(double vgk,double vpk){if(vpk<=0)return 0;double e=vpk/600*log1p(exp(600*(1./100+vgk/sqrt(300+vpk*vpk))));return e>0?pow(e,1.4)*2/1060:0;}
static double ig(double vgk){return vgk>-.3?2e-4*pow(vgk+.3,1.5):0;}   /* the grid's current: about 0.2 mA at +0.7 V */
typedef struct{double B,Rp,Rk,Rl,Rs;double vk0,vp0,i0;}stage;
/* anode voltage for a grid and cathode voltage: the anode load to B and, for the signal, Rl from the quiescent point */
static double anode(const stage*s,double vg,double vk,int dc){double a=0,b=s->B;for(int n=0;n<60;n++){double v=.5*(a+b),i=ip(vg-vk,v-vk),il=(s->B-v)/s->Rp-(dc?0:(v-s->vp0)/s->Rl);if(i>il)b=v;else a=v;}return .5*(a+b);}
static void bias(stage*s){double a=0,b=20;for(int n=0;n<60;n++){double vk=.5*(a+b),i=(s->B-anode(s,0,vk,1))/s->Rp;if(i*s->Rk>vk)a=vk;else b=vk;}s->vk0=.5*(a+b);s->vp0=anode(s,0,s->vk0,1);s->i0=s->vk0/s->Rk;}
/* unbypassed cathode: stepped by the grid-to-cathode voltage, so everything else follows without searching; led: V1b's input network and LEDs in front */
static void curve(const stage*s,tab*t,int led){enum{M=6000};static double E[M],Y[M];
 for(int k=0;k<M;k++){double g=-14+15.5*k/(M-1),a=0,b=s->B/(s->Rk);for(int n=0;n<60;n++){double i=.5*(a+b),vk=i*s->Rk,v=(s->B/s->Rp+s->vp0/s->Rl-i)/(1/s->Rp+1/s->Rl);if(ip(g,v-vk)>i)a=i;else b=i;}
  double i=.5*(a+b),vk=(i+ig(g))*s->Rk,v=(s->B/s->Rp+s->vp0/s->Rl-i)/(1/s->Rp+1/s->Rl),vg=g+vk,o=v-s->vp0;Y[k]=o;
  if(led){double l=vg+10e3*(vg/220e3+(vg-o)/470e3+ig(g)),il=2e-3*exp((fabs(l)-1.65)/.075);if(l<0)il=-il;E[k]=l+10e3*(il+(l-vg)/10e3);}else E[k]=vg+s->Rs*ig(g);}
 int k=0;for(int j=0;j<NT;j++){double e=t->lo+(t->hi-t->lo)*j/(NT-1);while(k<M-2&&E[k+1]<e)k++;double w=(e-E[k])/(E[k+1]-E[k]+1e-30);w=w<0?0:w>1?1:w;t->y[j]=Y[k]+(Y[k+1]-Y[k])*w;}}
typedef struct{double b0,b1,b2,b3,a1,a2,a3,x1,x2,x3,y1,y2,y3;}f3;
static double run(f3*f,double x){double y=f->b0*x+f->b1*f->x1+f->b2*f->x2+f->b3*f->x3-f->a1*f->y1-f->a2*f->y2-f->a3*f->y3;f->x3=f->x2;f->x2=f->x1;f->x1=x;f->y3=f->y2;f->y2=f->y1;f->y1=y;return y;}
static f3 bil(double fs,const double*B,const double*A){double k=2*fs,k2=k*k,k3=k2*k;double n[4],d[4];const double*P[2]={B,A};double*O[2]={n,d};
 for(int j=0;j<2;j++){const double*p=P[j];double p0=p[0],p1=p[1]*k,p2=p[2]*k2,p3=p[3]*k3;O[j][0]=p0+p1+p2+p3;O[j][1]=3*p0+p1-p2-3*p3;O[j][2]=3*p0-p1-p2+3*p3;O[j][3]=p0-p1+p2-p3;}
 f3 f={0};f.b0=n[0]/d[0];f.b1=n[1]/d[0];f.b2=n[2]/d[0];f.b3=n[3]/d[0];f.a1=d[1]/d[0];f.a2=d[2]/d[0];f.a3=d[3]/d[0];return f;}
static f3 hp(double fs,double tau){double B[4]={0,tau},A[4]={1,tau};return bil(fs,B,A);}
static void table(const char*n,const tab*t,double lo,double hi,const char*what){printf("static const float %s[JB_N + 1] = {   /* %g .. %g V: %s */\n   ",n,lo,hi,what);for(int i=0;i<=256;i++)printf(" %#.6gf,%s",at(t,lo+(hi-lo)*i/256),i%12==11?"\n   ":"");printf("\n};\n");}
int main(int c,char**v){const int dump=c>1&&v[1][0]=='-';static char*dv[]={"","","","176400","50","50","50","50","50",".1"};if(dump)v=dv;double fs=atof(v[3]),g=atof(v[4])/100,ba=atof(v[5])/100,mi=atof(v[6])/100,tr=atof(v[7])/100,pr=atof(v[8])/100,ma=atof(v[9]);
 FILE*f;long n=0;float*x=0;if(!dump){f=fopen(v[1],"rb");if(!f)return 1;fseek(f,0,SEEK_END);n=ftell(f)/4;rewind(f);x=malloc(n*4);n=fread(x,4,n,f);fclose(f);}
 /* V1a: 100k, 2k7 with 0.68u (its voltage a state), B about 260 V */
 double RL=g*220e3+1,Rw=(1-g)*220e3+1,Ln=dump?80e3:1/(1/(220e3+RL)+1/110e3);
 stage a={260,100e3,2700,10e3+Ln,1};bias(&a);
 tab ta={-9,6};for(int i=0;i<NT;i++)ta.y[i]=anode(&a,ta.lo+(ta.hi-ta.lo)*i/(NT-1)+a.vk0,a.vk0,0)-a.vp0;   /* against the grid-to-cathode voltage */
 f3 h1=hp(fs,10e-9*(38e3+10e3+Ln));double div=Ln/(Ln+10e3)*RL/(220e3+RL);
 /* the op-amp: 1 + (470k||220p) / (Rw + 22k||(12k + 0.1u)) */
 double Tf=470e3*220e-12,T3=34e3*1e-7,T1=12e3*1e-7,N0=Rw+22e3,N1=Rw*T3+22e3*T1;
 double A[4]={N0,N1+N0*Tf,N1*Tf,0},B[4]={N0+470e3,N1+N0*Tf+470e3*T3,N1*Tf,0};f3 op=bil(fs,B,A);
 /* two LEDs behind 10k, 10k, V1b (47k, 470R, 470k back from its anode, 220k down): one curve */
 stage b={260,47e3,470,101e3,1};bias(&b);tab tb={-14,14};
 curve(&b,&tb,1);
 double z=at(&tb,0);for(int i=0;i<NT;i++)tb.y[i]-=z;
 f3 h2=hp(fs,1e-7*(101e3+30e3));
 /* tone stack (Yeh): R1 treble 220k, R2 bass 1M audio, R3 mid 22k, R4 56k, C1 220p, C2 C3 22n */
 double R1=220e3,R2=1e6,R3=22e3,R4=56e3,C1=220e-12,C2=22e-9,C3=22e-9,t=tr,m=mi,l=(pow(81,ba)-1)/80;
 double TB[4]={0,t*C1*R1+m*C3*R3+l*(C1*R2+C2*R2)+(C1*R3+C2*R3),t*(C1*C2*R1*R4+C1*C3*R1*R4)-m*m*(C1*C3*R3*R3+C2*C3*R3*R3)+m*(C1*C3*R1*R3+C1*C3*R3*R3+C2*C3*R3*R3)+l*(C1*C2*R1*R2+C1*C2*R2*R4+C1*C3*R2*R4)+l*m*(C1*C3*R2*R3+C2*C3*R2*R3)+(C1*C2*R1*R3+C1*C2*R3*R4+C1*C3*R3*R4),
  l*m*(C1*C2*C3*R1*R2*R3+C1*C2*C3*R2*R3*R4)-m*m*(C1*C2*C3*R1*R3*R3+C1*C2*C3*R3*R3*R4)+m*(C1*C2*C3*R1*R3*R3+C1*C2*C3*R3*R3*R4)+t*C1*C2*C3*R1*R3*R4-t*m*C1*C2*C3*R1*R3*R4+t*l*C1*C2*C3*R1*R2*R4},
 TA[4]={1,(C1*R1+C1*R3+C2*R3+C2*R4+C3*R4)+m*C3*R3+l*(C1*R2+C2*R2),m*(C1*C3*R1*R3-C2*C3*R3*R4+C1*C3*R3*R3+C2*C3*R3*R3)+l*m*(C1*C3*R2*R3+C2*C3*R2*R3)-m*m*(C1*C3*R3*R3+C2*C3*R3*R3)+l*(C1*C2*R2*R4+C1*C2*R1*R2+C1*C3*R2*R4+C2*C3*R2*R4)+(C1*C2*R1*R4+C1*C3*R1*R4+C1*C2*R3*R4+C1*C2*R1*R3+C1*C3*R3*R4+C2*C3*R3*R4),
  l*m*(C1*C2*C3*R1*R2*R3+C1*C2*C3*R2*R3*R4)-m*m*(C1*C2*C3*R1*R3*R3+C1*C2*C3*R3*R3*R4)+m*(C1*C2*C3*R3*R3*R4+C1*C2*C3*R1*R3*R3-C1*C2*C3*R1*R3*R4)+l*C1*C2*C3*R1*R2*R4+C1*C2*C3*R1*R3*R4};
 f3 ts=bil(fs,TB,TA);
 /* V2a: 100k, 1k, presence 0.22u + 10k pot across the cathode: a shelf in front of the curve (gain with Zk against 1k) */
 stage d={280,100e3,1000,390e3,1e3};bias(&d);tab td={-20,20};curve(&d,&td,0);
 double Rx=(1-pr)*10e3+50,D0=80e3+62e3,Cp=.22e-6;/* D0+101*1k over D0+101*Zk, Zk=1k(1+sCRx)/(1+sC(Rx+1k)) */
 double PB[4]={D0+101e3,(D0+101e3)*Cp*(Rx+1e3)},PA[4]={D0+101e3,D0*Cp*(Rx+1e3)+101e3*Cp*Rx};f3 ps=bil(fs,PB,PA);
 f3 h3=hp(fs,47e-9*400e3);
 stage e={280,100e3,4700,220e3,388e3};bias(&e);tab te={-30,30};curve(&e,&te,0);
 f3 h4=hp(fs,1e-7*200e3),h5=hp(fs,22e-9*1e6);
 if(dump){for(int i=0;i<NT;i++)tb.y[i]*=33/101.;
  printf("/* SPDX-License-Identifier: GPL-3.0-only\n * made by tools/jcm900_ref.c -t: JCM900 B's valve stages, each a curve (volts in, volts out). Part of px_dsp.c. */\n#pragma once\n#define JB_N 256\n#define JB_VK0 %.5ff   /* V1a's resting cathode voltage */\n#define JB_I0 %.6gf   /* and current */\n",a.vk0,a.i0);
  table("JB_V1A",&ta,-9,6,"V1a's anode, by its grid to cathode voltage");table("JB_V1B",&tb,-13,13,"the op-amp's output (its rails) through the LEDs and V1b, to the divider in front of the tone controls");
  table("JB_V2A",&td,-12,12,"V2a, by the tone controls' output after the presence shelf");table("JB_V2B",&te,-26,26,"V2b, by its divider's output");return 0;}
 if(getenv("DC"))fprintf(stderr,"V1a vk %.2f vp %.0f  V1b %.2f %.0f  V2a %.2f %.0f  V2b %.2f %.0f | small-signal V1a %.1f F1 %.2f V2a %.1f V2b %.1f | F1 at +-14 %.1f %.1f\n",a.vk0,a.vp0,b.vk0,b.vp0,d.vk0,d.vp0,e.vk0,e.vp0,(at(&ta,-a.vk0+.05)-at(&ta,-a.vk0-.05))/.1,(at(&tb,.05)-at(&tb,-.05))/.1,(at(&td,.05)-at(&td,-.05))/.1,(at(&te,.05)-at(&te,-.05))/.1,tb.y[0],tb.y[NT-1]);
 double vk=a.vk0,pk[5]={0};
 #define PK(i,q) if(fabs(q)>pk[i])pk[i]=fabs(q)
 #define CL(q,m) ((q)>(m)?(m):(q)<-(m)?-(m):(q))
 for(long i=0;i<n;i++){double y=at(&ta,x[i]-vk);double cur=a.i0-y*(1/100e3+1/(10e3+Ln));vk+=(cur-vk/2700)/(.68e-6*fs);
  y=run(&h1,y)*div;y=CL(y,15.6);y=run(&op,y);PK(0,y);y=CL(y,13.);y=at(&tb,y);PK(1,y);y=run(&h2,y)*33/101.;y=CL(y,13.);y=run(&ts,y);PK(2,y);
  y=at(&td,run(&ps,y));PK(3,y);y=run(&h3,y)*.176;y=at(&te,y);PK(4,y);y=run(&h4,y)*ma;y=CL(y,13.);y=run(&h5,y);
  x[i]=tanh(y/1.8+.02)-tanh(.02);}   /* the power amp: full power at about 1.8 V, a little uneven */
 if(getenv("DC"))fprintf(stderr,"peaks: op-amp %.1f  V1b %.1f  stack out %.2f  V2a %.0f  V2b %.0f V\n",pk[0],pk[1],pk[2],pk[3],pk[4]);
 f=fopen(v[2],"wb");fwrite(x,4,n,f);return 0;}
