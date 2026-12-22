#include "../app/core.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
static float b[512];
static double run(int n){double a=0;while(n){int k=n>256?256:n;morph_render(b,k);for(int j=0;j<2*k;j++){assert(isfinite(b[j])&&fabsf(b[j])<=1);a+=fabsf(b[j]);}n-=k;}return a;}
int main(void){morph_init(44100);morph_convergence_preset();assert(morph_layer_get(3,1)==9&&morph_get(8)==8&&morph_get(32)==0);morph_set(4,120);morph_set(7,1);assert(run(44100*2)>10);int d0=0;for(int j=0;j<6;j++)d0+=abs(morph_get(38+j)-morph_get(44+j));assert(d0>60);run(44100*6);assert(morph_get(35)>950);int d1=0;for(int j=0;j<6;j++)d1+=abs(morph_get(38+j)-morph_get(44+j));assert(d1<35);run(44100*7);assert(morph_get(35)<50);morph_set(34,1);run(44100*3);assert(morph_get(35)>990);morph_set(34,2);run(44100*2);assert(morph_get(35)<10);morph_set(34,0);morph_scene(7,1);morph_set(7,0);morph_layer_set(3,1,1);morph_scene(7,0);assert(morph_layer_get(3,1)==9);morph_panic();assert(run(44100)==0);puts("PASS: six continuous pitches converge within 35 total cents, dissolve, override, scene recall, panic");morph_init(48000);morph_convergence_preset();morph_set(6,1);morph_set(15,1);morph_midi(0xfa,0,0);for(int i=0;i<96;i++){morph_midi(0xf8,0,0);run(1000);}assert(morph_get(37)==3);morph_midi(0x90,84,100);assert(morph_get(34)==1);morph_midi(0x80,84,0);assert(!morph_get(34));morph_midi(0xfc,0,0);run(48000*3);assert(morph_get(37)==-1);puts("PASS: external transport, command 84 release, graceful stop");}
