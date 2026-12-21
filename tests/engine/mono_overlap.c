/* Host experiment. From the repository root:
 * cc -O2 -w -fno-builtin -ffp-contract=off -DPX_RUNS=1 -Iengine tests/engine/mono_overlap.c firmware/px_math.c -lm -o /tmp/mono_overlap
 * /tmp/mono_overlap > /tmp/overlap.csv
 * Report sustained-note dropouts against the same string played alone.
 */
#include <stdio.h>
#include <math.h>
#include "px_dsp.c"

enum { SR = 44100, WINDOW = SR / 100, WINDOWS = 80, N = WINDOW * WINDOWS };
static float first[N], second[N], wet[N];
static double reference[WINDOWS];
static px_mono m;
static px_classic voice;

/* Plucked string model from mono_test.c, full fundamental. */
static double string_at(double f0, double t, double fund)      /* a plucked string, t seconds after the pick */
{
    double s = 0;
    for (int h = 1; h <= 30 && h * f0 < 9000; h++)
        s += (h == 1 ? fund : 1.0) * sin(M_PI * h * 0.14) / h * pow(10, -(6 + f0 / 100 + h * 1.5) * t / 20) * sin(2 * M_PI * f0 * h * sqrt(1 + 6e-5 * h * h) * t + 0.7 * h * h);
    return 0.12 * s * (1 - exp(-t / 0.0015));
}

static int render(double gain, int offset, int length, int control)
{
    const uint8_t params[] = {10,55,20,0,50};
    memset(&m,0,sizeof m);
    memset(&voice,0,sizeof voice);
    mo_set(&m,&voice,SR,params);
    int run=0, longest=0, muted=0, unlocked=0;
    for (int w=0; w<WINDOWS; w++) {
        float *block=wet+w*WINDOW;
        for (int i=0; i<WINDOW; i++) {
            int k=w*WINDOW+i, j=k-offset;
            double brush=0;
            if (j>=0 && j<length) {
                double fade=fmin(1.0,(length-j)/(double)WINDOW);
                brush=gain*second[j]*fade;
            }
            block[i]=first[k]+brush;
        }
        mo_run(&m,&voice,SR,block,WINDOW,1);
        double energy=0;
        for (int i=0; i<WINDOW; i++) energy+=block[i]*block[i];
        if (control) { reference[w]=energy; continue; }
        if (w*WINDOW < offset+length || reference[w]<WINDOW*1e-8) continue;
        if (energy < reference[w]*0.001) {
            if (++run>longest) longest=run;
            muted+=m.harm;
            unlocked+=!m.ok;
        } else run=0;
    }
    if (!control) printf("%d,%d,%d,%.1f\n",longest*10,muted*10,unlocked*10,m.ok?SR*0.25/m.T:0);
    return longest*10;
}

int main(void)
{
    int failures=0;
    const double pairs[][2]={{110,146.83},{82.41,110},{196,246.94},{110,165},{110,220},{110,116.54},{146.83,110},{220,110}};
    const int db[]={0,-6,-12,-20}, delay[]={0,10,40,150}, duration[]={80,300};
    puts("first_hz,brush_hz,db,delay_ms,length_ms,longest_dropout_ms,harm_during_dropout_ms,unlocked_during_dropout_ms,end_hz");
    for (unsigned p=0;p<sizeof pairs/sizeof pairs[0];p++) {
        for (int i=0;i<N;i++) {
            first[i]=string_at(pairs[p][0],i/(double)SR,1);
            second[i]=string_at(pairs[p][1],i/(double)SR,1);
        }
        render(0,0,0,1);
        for (int g=0;g<4;g++) for (int d=0;d<4;d++) for (int l=0;l<2;l++) {
            printf("%.2f,%.2f,%d,%d,%d,",pairs[p][0],pairs[p][1],db[g],delay[d],duration[l]);
            int gap=render(pow(10,db[g]/20.0),delay[d]*SR/1000,duration[l]*SR/1000,0);
            /* A faint octave below or a beating semitone must not latch mute. */
            if ((pairs[p][0]==220 && db[g]<=-12) || pairs[p][1]==116.54) {
                if (gap>=20 || !m.ok || m.harm || fabs(SR*0.25/m.T-pairs[p][0])>2) {
                    fprintf(stderr,"FAIL %.2f + %.2f dB %d offset %d length %d gap %d ms\n",
                            pairs[p][0],pairs[p][1],db[g],delay[d],duration[l],gap);
                    failures++;
                }
            }
        }
    }
    return failures != 0;
}
