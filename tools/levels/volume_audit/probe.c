/* 0.27: the leveller needs a trained baseline (px_global_t.nl, np, lp); the leveller figures here are from before that and need one set to be made again */
#define main unused_main
#include "../level_audit.c"
#undef main
double probe(float*x,float*y,int n,int b,int t,int k,int v,int lev){
 px_preset_t p;px_preset_base(&p);memset(p.on,0,sizeof p.on);p.valve_on=0;p.patch_volume=50;
 if(b>=0){p.on[b]=1;p.type[b]=t;px_type_defaults(b,t,p.p[b]);if(k>=0)p.p[b][k]=v;
 if(k==-2)for(int j=0;j<PX_NPAR;j++)p.p[b][j]=50;}
 if(b==-2)p.valve_on=1;
 if(b==-3)px_preset_factory(&p,t);
 px_engine_init(&eng,44100);px_engine_set(&eng,&p);
 if(lev){px_global_t g;px_global_default(&g);g.lvl=1;px_engine_globals(&eng,&g);}
 for(int i=0;i<n;i+=64)px_engine_process(&eng,x+i,y+i,n-i<64?n-i:64);
 return lufs(y,n);
}
