/* SPDX-License-Identifier: GPL-3.0-or-later
 * cc -std=c99 -O2 tests/engine/virtual_bass_test.c -lm -o build/vbass && build/vbass */
#include "../../exports/virtual_bass.h"
#include <stdio.h>
#include <assert.h>

static op_bass_erb erb;
static op_bass_sola sola;
static op_lowest_octave_hq low;
static op_bass_sim bass;
static float x[48000], ref[48000];

static void reset(int path, int sr)
{
    if (path == 0) {
        op_lowest_octave_hq_init(&low, sr);
        op_lowest_octave_hq_set(&low, 0, 50, 0, 0);
    } else if (path == 1) op_bass_erb_init(&erb, sr);
    else if (path == 2) op_bass_sola_init(&sola, sr);
    else op_bass_sim_init(&bass, sr);
}

static void process(int path, float *buf, int n)
{
    if (!path) op_lowest_octave_hq_process(&low, buf, n);
    else if (path == 1) op_bass_erb_process(&erb, buf, n);
    else if (path == 2) op_bass_sola_process(&sola, buf, n);
    else op_bass_sim_process(&bass, buf, n);
}

static double magnitude(int sr, double hz)
{
    double re = 0, im = 0;
    for (int i = sr/2; i < sr; i++) {
        double t = 6.283185307179586 * i / sr;
        double a = x[i] * (1.0 - cos(2*t));
        re += a*cos(hz*t);
        im += a*sin(hz*t);
    }
    return hypot(re, im)*4/sr;
}

/* Bundled mono 16-bit PCM fixture. Measure the shifted note, since
 * sympathetic ringing can leave substantial output even when it vanishes. */
static void check_lead(void)
{
    FILE *f = fopen("assets/loops/lead.wav", "rb");
    assert(f);
    unsigned char header[44], pcm[4410*2];
    size_t n = fread(header, 1, sizeof header, f);
    assert(n == sizeof header && !memcmp(header+36, "data", 4));
    reset(1, 44100);
    for (int frame=0; frame<=59; ++frame) {
        n = fread(pcm, 1, sizeof pcm, f);
        assert(n == sizeof pcm);
        for (int i=0; i<4410; ++i) {
            int sample = pcm[2*i] + 256*pcm[2*i+1];
            x[i] = (sample >= 32768 ? sample-65536 : sample) * (0.15f/32768);
        }
        process(1, x, 4410);
        if (frame != 34 && frame != 46 && frame != 59) continue;
        double hz = frame == 46 ? 219 : 246, re = 0, im = 0;
        for (int i=0; i<4410; ++i) {
            double phase = 6.283185307179586*i/4410;
            double v = x[i]*(1-cos(phase));
            re += v*cos(phase*hz/10);
            im += v*sin(phase*hz/10);
        }
        double db = 20*log10(hypot(re,im)/4410);
        printf("lead %.1fs %.0f Hz %.1f dBFS\n", frame/10.0, hz, db);
        assert(db > -65);
    }
    fclose(f);
}

int main(void)
{
    check_lead();
    printf("ERB %zu B, SOLA %zu B\n", sizeof erb, sizeof sola);
    for (int sr=44100; sr<=48000; sr+=3900) for (int path=0; path<4; path++) {
        reset(path, sr);
        memset(x, 0, sizeof x);
        process(path, x, sr/5);
        for (int i=0; i<sr/5; i++) assert(x[i]==0);
        for (int i=0; i<sr; i++) {
            double t = 6.283185307179586 * i / sr;
            x[i] = 0.1*sin(110*t)+0.1*sin(294*t);
        }
        memcpy(ref,x,sizeof x);
        process(path, ref, sr);
        /* Restart with the same amount of silence and variable block sizes. */
        reset(path,sr);
        float quiet[48000]={0};
        process(path,quiet,sr/5);
        for(int i=0; i<sr; ) {
            int n=1+(i%127);
            if (n>sr-i) n=sr-i;
            process(path,x+i,n);
            i+=n;
        }
        for(int i=0; i<sr; i++) assert(isfinite(x[i]) && fabs(x[i]-ref[i])<1e-5);
        double root=magnitude(sr,55);
        double leak=20*log10((magnitude(sr,147)+1e-12)/root);
        double harmonic=20*log10((magnitude(sr,110)+1e-12)/root);
        assert(root > 0.001);
        if (path < 3) {
            assert(leak < -20);
            assert(harmonic > -45);
        }
        reset(path,sr);
        for(int i=0;i<sr;i++) x[i]=i<sr/200 ? 0.1*sin(6.283185307179586*1200*i/sr) : 0;
        process(path,x,sr);
        double energy=0;
        for(int i=0;i<sr/50;i++) energy+=x[i]*x[i];
        if (path < 3) assert(energy/(sr/50) < 3e-5);
        printf("%d path %d root %.4f upper %.1f dBc H2 %.1f dBc pick %.1f dBFS\n",
               sr,path,root,leak,harmonic,10*log10(energy/(sr/50)+1e-20));
        for(int i=sr*9/10;i<sr;i++) assert(fabs(x[i])<1e-5);
    }
    return 0;
}
