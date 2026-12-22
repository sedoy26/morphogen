/* MORPHOGEN RFM1 host adapter. ABI layout follows the public fm1core ABI 6
 * as documented by h1's MIT-licensed RFM1 port (Jake Handy).
 * All sound and procedural graphics are produced by MORPHOGEN's shared C core. */
#include "../../app/core.h"
#include <stddef.h>
#include "font.h"
#define EX(n) __attribute__((used,visibility("default"),export_name(#n)))
#define FS 1048576u
#define NB 14
#define NK 27
#define NE 7
typedef struct {volatile uint32_t keys,buttons,keys_tap,buttons_tap;volatile int32_t enc[NE],master;volatile uint8_t key_vel[NK],key_lean[NK];uint8_t led[11][4],led_play_green;uint16_t lcd[240*240];volatile uint32_t lcd_writes;uint8_t btn_id[NB],enc_id[NE];int8_t enc_dir[NE];uint8_t ready;} Panel;
typedef struct {uint32_t abi_version;const char *id,*name,*version,*source_url,*family,*license,*gated;uint32_t flash_size;const char *button_names[NB];const void *params;uint32_t nparams;Panel *panel;const int8_t *keymap;void (*options)(const char*,int,int,int);int (*boot_options)(int,const char*,int);void (*init)(int);void (*tick)(uint32_t);void (*frame)(void);void (*idle)(void);void (*audio)(int16_t*,uint32_t);int (*midi_in)(uint32_t);int (*midi_out_take)(uint32_t*);void (*dump)(void);void (*stats)(uint32_t*,uint32_t*);void (*ui_info)(char*,uint32_t);void (*shutdown)(void);int (*halted)(void);int (*flash_stage)(const uint8_t*,uint32_t);uint8_t *(*flash)(void);uint32_t (*flash_dirty)(void);int (*flash_sync)(void);uint32_t (*param_epoch)(void);int32_t (*knob_target)(int);const char *credits;} Core;
static const int8_t matrix[6][11]={{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},{5,11,4,10,3,9,2,8,-1,-1,-1},{34,35,36,37,38,40,39,13,7,6,12},{23,24,25,26,27,28,29,30,31,32,33},{0,1,15,14,17,16,19,18,20,21,22},{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1}};
static const uint8_t buttons[14]={2,3,4,5,6,7,8,9,10,11,12,13,0,1},encoders[7]={0,1,6,2,3,4,5};
static const char *worlds[]={"TUNNEL","TERRAIN","STRUCTURE","PLOTTER","MATTER","SIGNAL","PLASMA","RECURSION","JULIA","MANDELBROT","IFS","BRANCH"};
static const char *gens[]={"EUCLIDEAN","TURING","WALK","ARP","CHORD","DRONE","CELL","MARKOV","COUNTERPOINT","CONVERGENCE"};
static const char *machines[]={"ACID","DUB","FRACTAL","DRIFT","GLITCH","RESONANCE","POLY","TEXTURE"};
static const char *notes[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static const char *scales[]={"DORIAN","MAJOR","MINOR","PHRYGIAN","MIXOLYD","PENTATONIC"};
static const char *modes[]={"FOLLOW","GENERATE","RESPOND","PERFORM"};
static const char *pageNames[]={"LIVE","CONVERGE","HARMONY","MIXER","SOUND","ENVELOPE","MOTION","SEQUENCE","SYSTEM","CAPTURE","TRANSFORM"};
static const int whites[]={0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26},blacks[]={1,3,5,8,10,13,15,17,20,22,25};
static const int scaleMap[6][7]={{0,2,3,5,7,9,10},{0,2,4,5,7,9,11},{0,2,3,5,7,8,10},{0,1,3,5,7,8,10},{0,2,4,5,7,9,10},{0,2,4,7,9,0,0}};
static Panel panel;static uint8_t flash[FS];static uint32_t ms,drawn,oldKeys,oldButtons,dirty,linkBytes;static int page,world,slot,oct,keyboard,capBars=4,capSolo=1,booted,heldNote[27],heldFx[27];
static void saveState(void);static void restoreState(void);
static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}static int wrap(int x,int n){return (x%n+n)%n;}
static void str(char *d,unsigned n,const char *s){if(!n)return;unsigned i=0;while(i+1<n&&s[i]){d[i]=s[i];i++;}d[i]=0;}
static void num(char *s,int v){if(v<0){str(s,16,"AUTO");return;}int a=v/100,b=v/10%10,c=v%10;unsigned i=0;if(a)s[i++]='0'+a;if(a||b)s[i++]='0'+b;s[i++]='0'+c;s[i]=0;}
static int focused(void){return morph_get(10);}static int cvmode(void){return morph_layer_get(focused(),1)==9;}
/* One encoder descriptor drives both real detents and the simulator's absolute slider API. */
typedef struct {const char *label;int id,local,lo,hi;} Ctrl;
#define G(n,i,a,b) {n,i,0,a,b}
#define L(n,i,a,b) {n,i,1,a,b}
static const Ctrl params[11][4]={
 {G("ACTIVITY",0,0,100),G("EVOLUTION",1,0,100),G("COLOR",2,0,100),G("SPACE",3,0,100)},
 {G("COHERENCE",50,-1,100),L("SPREAD",19,0,100),L("GLITCH",23,0,100),L("GLIDE",15,0,100)},
 {G("ROOT",5,0,11),G("SCALE",24,0,5),G("CHORD",25,0,6),G("PROFILE",32,0,3)},
 {L("LEVEL",3,0,100),L("PAN",4,0,100),L("DELAY",16,0,100),L("REVERB",17,0,100)},
 {L("MACHINE",0,0,7),L("INDEX",12,0,100),L("RATIO",13,1,8),L("FEEDBACK",14,0,100)},
 {L("ATTACK",10,0,100),L("RELEASE",11,0,100),L("HOLD",22,0,100),L("DETUNE",15,0,100)},
 {L("RATE",18,0,100),L("DEPTH",19,0,100),L("SHAPE",20,0,3),L("TARGET",21,0,3)},
 {L("LENGTH",5,1,32),L("HITS",6,0,32),L("ROTATE",7,0,31),L("PROB",8,0,100)},
 {G("EXT CLOCK",6,0,1),G("CHANNEL",14,0,15),G("COMMAND",15,0,1),G("TEMPO",4,40,240)},
 {G("BARS",100,1,16),G("SOLO",101,0,1),G("ROOT",5,0,11),G("SPACE",3,0,100)},
 {L("BARS",5,1,32),L("VOICES",6,2,6),L("HOLD",22,0,100),L("SPECTRUM",12,0,100)} };
static const Ctrl *active(int k){return &params[(page==0&&cvmode())?1:page][k];}
static int val(const Ctrl*c){return c->id==100?capBars:c->id==101?capSolo:c->local?morph_layer_get(focused(),c->id):morph_get(c->id);}
static void setval(const Ctrl*c,int v){v=clamp(v,c->lo,c->hi);if(c->id==100)capBars=v;else if(c->id==101)capSolo=v;else if(c->local)morph_layer_set(focused(),c->id,v);else morph_set(c->id,v);}
static void textval(const Ctrl*c,char*s){int v=val(c);if(!c->local&&c->id==5)str(s,32,notes[clamp(v,0,11)]);else if(!c->local&&c->id==24)str(s,32,scales[clamp(v,0,5)]);else if(c->local&&c->id==0)str(s,32,machines[clamp(v,0,7)]);else if(!c->local&&c->id==14)num(s,v+1);else num(s,v);}
static void encSet(int k,int v){if(k==0)morph_set(10,clamp(v,0,3));else if(k==1){if(oldButtons&(1u<<6))world=clamp(v,0,11);else morph_layer_set(focused(),1,clamp(v,0,9));}else if(k==2){v=clamp(v,0,8);slot=v;if(v==8){morph_convergence_preset();page=1;world=8;}else morph_scene(v,0);}else if(k>=3&&k<7)setval(active(k-3),v);}
static int encValue(int k){return k==0?focused():k==1?(oldButtons&(1u<<6)?world:morph_layer_get(focused(),1)):k==2?slot:val(active(k-3));}
static void detent(int k,int d){int v=encValue(k);d=clamp(d,-100,100);if(k<3){int n=k==0?4:k==1?(oldButtons&(1u<<6)?12:10):9;encSet(k,wrap(v+d,n));}else{const Ctrl*c=active(k-3);encSet(k,v+d*(c->hi-c->lo>=90?2:1));}}
static void key(int k,int down){if(!down){if(heldNote[k]>=0)morph_local(heldNote[k],0);if(heldFx[k]>=0)morph_fx(heldFx[k],0);heldNote[k]=heldFx[k]=-1;return;}int w=-1,b=-1;for(int i=0;i<16;i++)if(whites[i]==k)w=i;for(int i=0;i<11;i++)if(blacks[i]==k)b=i;
 if(oldButtons&(1u<<1)){if(w>=0&&w<4)morph_set(8,morph_get(8)^(1<<w));return;}
 if(keyboard==1&&w>=0){morph_set(25,w%7);return;}if(cvmode()&&keyboard!=2&&w>=0){if(w<7)morph_set(25,w);else morph_set(5,(w-7)%12);return;}
 if(keyboard!=2&&b>=0){if(cvmode()&&(b==4||b==10)){morph_set(50,b==4?100:0);return;}heldFx[k]=b;morph_fx(b,1);return;}
 int sc=morph_get(24),n=keyboard==2?53+k+12*oct:48+morph_get(5)+scaleMap[sc][w%(sc==5?5:7)]+12*(w/(sc==5?5:7)+oct);heldNote[k]=clamp(n,0,127);morph_local(heldNote[k],panel.key_vel[k]?panel.key_vel[k]:100);}
static void button(int b){int shift=!!(oldButtons&(1u<<1));switch(b){case 0:page=shift?10:3;break;case 1:break;case 2:page=5;break;case 3:page=6;break;case 4:page=4;break;case 5:page=shift?8:2;break;case 6:page=0;break;case 7:if(shift)morph_undo();else {if(slot<8)morph_scene(slot,1);saveState();}break;case 8:keyboard=(keyboard+1)%3;page=2;break;case 9:if(shift){morph_convergence_preset();slot=8;world=8;page=1;}else page=cvmode()?(page==10?1:10):7;break;case 10:if(shift)morph_panic();else if(morph_get(6))morph_set(26,!morph_get(26));else morph_set(7,!morph_get(7));break;case 11:if(page==9)morph_capture(capBars,capSolo);else page=9;break;case 12:oct=clamp(oct-1,-2,2);break;case 13:oct=clamp(oct+1,-2,2);break;}}
static void input(void){uint32_t raw=panel.buttons|panel.buttons_tap,now=0;for(int i=0;i<14;i++)if(raw&(1u<<buttons[i]))now|=1u<<i;uint32_t down=now&~oldButtons;oldButtons=now;for(int i=0;i<14;i++)if(down&(1u<<i))button(i);uint32_t k=panel.keys|panel.keys_tap;for(int i=0;i<27;i++)if((k^oldKeys)&(1u<<i))key(i,!!(k&(1u<<i)));for(int i=0;i<27;i++)if((panel.keys_tap&~panel.keys)&(1u<<i))key(i,0);oldKeys=panel.keys;panel.keys_tap=panel.buttons_tap=0;oldButtons=0;for(int i=0;i<14;i++)if(panel.buttons&(1u<<buttons[i]))oldButtons|=1u<<i;for(int i=0;i<7;i++){int d=panel.enc[encoders[i]];panel.enc[encoders[i]]=0;if(d)detent(i,d);}morph_set(11,clamp(panel.master,0,1023)*100/1023);}
static uint16_t be(uint16_t c){return (c>>8)|(c<<8);}static void rect(int x,int y,int w,int h,uint16_t c){c=be(c);for(int j=y;j<y+h&&j<240;j++)for(int i=x;i<x+w&&i<240;i++)if(i>=0&&j>=0)panel.lcd[j*240+i]=c;}
static void text(int x,int y,const char*s,uint16_t c){c=be(c);for(;*s&&x<235;s++,x+=6){int k=(unsigned char)*s-32;if(k<0||k>=95)continue;for(int j=0;j<9;j++)for(int i=0;i<6;i++)if((font[k][j]>>i)&1&&x+i>=0&&y+j>=0&&x+i<240&&y+j<240)panel.lcd[(y+j)*240+x+i]=c;}}
static void lights(void){for(int c=0;c<11;c++)for(int l=0;l<4;l++){int id=matrix[l+1][c];int on=0;if(id>=14)on=!!(oldKeys&(1u<<(id-14)));else if(id>=0){for(int b=0;b<14;b++)if(buttons[b]==id)on=!!(oldButtons&(1u<<b))||(b==10&&morph_get(7));}panel.led[c][l]=on?255:0;}panel.led_play_green=morph_get(7)?255:0;}
/* Save only on explicit SAVE; the host owns persistence. Fixed versioned image. */
static void put(uint32_t *p,int v){uint32_t x=(uint32_t)v;unsigned i=(*p)*4;for(int j=0;j<4;j++)flash[i+j]=(uint8_t)(x>>(8*j));(*p)++;}
static int get(uint32_t *p){unsigned i=(*p)*4;uint32_t v=0;for(int j=0;j<4;j++)v|=(uint32_t)flash[i+j]<<(8*j);(*p)++;return (int)v;}
static const int saveIds[]={0,1,2,3,4,5,6,8,9,10,12,14,15,24,25,29,32,50};
static void saveState(void){uint32_t p=0;put(&p,0x4d4f5231);put(&p,world);put(&p,slot);put(&p,page);put(&p,keyboard);put(&p,oct);for(unsigned j=0;j<sizeof saveIds/sizeof *saveIds;j++)put(&p,morph_get(saveIds[j]));for(int l=0;l<4;l++){for(int j=0;j<25;j++)put(&p,morph_layer_get(l,j));for(int j=0;j<32;j++)put(&p,morph_pattern_get(l,j));}for(int a=0;a<8;a++)for(int j=0;j<260;j++)put(&p,morph_scene_get(a,j));dirty++;}
static void restoreState(void){uint32_t p=0;if(get(&p)!=0x4d4f5231)return;world=clamp(get(&p),0,11);slot=clamp(get(&p),0,8);page=clamp(get(&p),0,10);keyboard=clamp(get(&p),0,2);oct=clamp(get(&p),-2,2);for(unsigned j=0;j<sizeof saveIds/sizeof *saveIds;j++)morph_set(saveIds[j],get(&p));for(int l=0;l<4;l++){for(int j=0;j<25;j++)morph_layer_set(l,j,get(&p));for(int j=0;j<32;j++)morph_pattern_set(l,j,get(&p));}for(int a=0;a<8;a++)for(int j=0;j<260;j++)morph_scene_set(a,j,get(&p));}
static void picture(void){if(drawn&&ms-drawn<75)return;drawn=ms?ms:1;for(int y=16;y<206;y++){uint16_t*r=morph_row(y,world,ms/30,morph_get(0),morph_get(2),morph_get(16),morph_get(17));for(int x=0;x<240;x++)panel.lcd[y*240+x]=be(r[x]);}rect(0,0,240,16,0);rect(0,206,240,34,0);text(4,3,cvmode()?"CONVERGENCE":gens[morph_layer_get(focused(),1)],0xffff);text(83,3,worlds[world],0x9e76);text(188,3,morph_get(6)?"EXT":"INT",0x9e76);char s[32];num(s,morph_get(4));text(213,3,s,0xffff);if(cvmode()){rect(4,17,232,13,0);text(5,19,notes[morph_get(5)],0xffff);num(s,morph_get(25)+1);text(26,19,s,0xffff);text(45,19,morph_get(50)<0?"AUTO":"MANUAL",0x9e76);num(s,morph_get(35)/10);text(106,19,s,0xffff);rect(132,22,101,3,0x2945);rect(132,22,morph_get(35)/10,3,0xf9a8);}for(int i=0;i<4;i++){const Ctrl*c=active(i);int x=3+i*60;text(x,210,c->label,0x9e76);textval(c,s);text(x,223,s,0xffff);int v=clamp(val(c),c->lo,c->hi);rect(x,235,54,2,0x2945);rect(x,235,54*(v-c->lo)/(c->hi-c->lo),2,0xf9a8);}panel.lcd_writes++;linkBytes=240*240*2;}
EX(rfm1_options) void rfm1_options(const char*p,int a,int b,int c){(void)p;(void)a;(void)b;(void)c;}
EX(rfm1_boot_options) int rfm1_boot_options(int a,const char*b,int c){(void)a;(void)b;(void)c;return 1;}
EX(rfm1_init) void rfm1_init(int demo){(void)demo;morph_init(44100);morph_convergence_preset();world=8;slot=8;page=1;oct=keyboard=0;capBars=4;capSolo=1;ms=drawn=oldKeys=oldButtons=0;dirty=0;restoreState();for(int i=0;i<27;i++)heldNote[i]=heldFx[i]=-1;for(int i=0;i<14;i++)panel.btn_id[i]=buttons[i];for(int i=0;i<7;i++){panel.enc_id[i]=encoders[i];panel.enc_dir[i]=1;panel.enc[i]=0;}if(!panel.master)panel.master=740;panel.ready=1;booted=1;picture();}
EX(rfm1_tick) void rfm1_tick(uint32_t t){ms=t;if(booted)input();}
EX(rfm1_frame) void rfm1_frame(void){if(booted){picture();lights();}}
EX(rfm1_idle) void rfm1_idle(void){}
EX(rfm1_audio) void rfm1_audio(int16_t*out,uint32_t n){while(n){unsigned k=n>256?256:n;morph_block(k);float*a=morph_audio();for(unsigned i=0;i<k*2;i++)out[i]=(int16_t)(a[i]*32767.f);out+=2*k;n-=k;}}
EX(rfm1_midi_in) int rfm1_midi_in(uint32_t p){morph_midi((p>>8)&255,(p>>16)&127,(p>>24)&127);return 1;}
EX(rfm1_midi_out_take) int rfm1_midi_out_take(uint32_t*p){(void)p;return 0;}
EX(rfm1_halted) int rfm1_halted(void){return 0;}
EX(rfm1_shutdown) void rfm1_shutdown(void){morph_panic();booted=0;}
EX(rfm1_flash_stage) int rfm1_flash_stage(const uint8_t*p,uint32_t n){for(uint32_t i=0;i<FS;i++)flash[i]=p&&i<n?p[i]:255;return 1;}
EX(rfm1_flash) uint8_t *rfm1_flash(void){return flash;}
EX(rfm1_flash_dirty) uint32_t rfm1_flash_dirty(void){return dirty;}
EX(rfm1_flash_sync) int rfm1_flash_sync(void){return 1;}
EX(rfm1_stats) void rfm1_stats(uint32_t*a,uint32_t*b){if(a)*a=0;if(b)*b=0;}
EX(rfm1_ui_info) void rfm1_ui_info(char*b,uint32_t n){str(b,n,cvmode()?"CONVERGENCE":gens[morph_layer_get(focused(),1)]);}
static void dump(void){}
static const Core core={6,"morphogen","MORPHOGEN","0.5.1","urn:morphogen:source:0.5.1","morphogen","MPL-2.0",0,FS,{"FX","SEL","ENV","LFO","EDIT","GLO","HOME","SAVE","ARP","SEQ","PLAY","REC","OCT-","OCT+"},0,0,&panel,&matrix[0][0],rfm1_options,rfm1_boot_options,rfm1_init,rfm1_tick,rfm1_frame,rfm1_idle,rfm1_audio,rfm1_midi_in,rfm1_midi_out_take,dump,rfm1_stats,rfm1_ui_info,rfm1_shutdown,rfm1_halted,rfm1_flash_stage,rfm1_flash,rfm1_flash_dirty,rfm1_flash_sync,0,0,"MORPHOGEN; ABI reference: h1 by Jake Handy (MIT)."};
EX(rfm1_version) int rfm1_version(void){return 1;}
EX(rfm1_get) const Core *rfm1_get(uint32_t a){return a==6?&core:0;}
#define P(f) offsetof(Panel,f)
#define C(f) offsetof(Core,f)
EX(rfm1_layout) int32_t rfm1_layout(int i){static const int32_t t[]={sizeof(Panel),P(keys),P(buttons),P(keys_tap),P(buttons_tap),P(enc),P(master),P(key_vel),P(key_lean),P(led),P(led_play_green),P(lcd),P(lcd_writes),P(btn_id),P(enc_id),P(enc_dir),P(ready),sizeof(Core),C(abi_version),C(id),C(name),C(version),C(source_url),C(family),C(license),C(gated),C(flash_size),C(button_names),C(params),C(nparams),C(panel),C(keymap),C(options),C(credits)};return i>=0&&i<(int)(sizeof t/sizeof*t)?t[i]:-1;}
extern unsigned char __heap_base;static uint32_t heap;
EX(rfm1_alloc) void *rfm1_alloc(uint32_t n){if(!heap)heap=((uint32_t)(uintptr_t)&__heap_base+15)&~15u;if(n>0xfffffff0u)return 0;n=(n+15)&~15u;uint32_t end=__builtin_wasm_memory_size(0)*65536u;if(!n||heap>end||n>end-heap)return 0;uint32_t p=heap;heap+=n;return (void*)(uintptr_t)p;}
EX(rfm1_free) void rfm1_free(void*p){(void)p;}
typedef struct{int32_t value,lo,hi;char name[32],text[32];} Sim;
EX(rfm1_sim1_version) int rfm1_sim1_version(void){return 1;}
EX(rfm1_sim1_ctl) int rfm1_sim1_ctl(int k,Sim*out){if(!booted||k<0||k>=7||!out)return 0;out->value=encValue(k);out->lo=0;out->hi=k==0?3:k==1?(oldButtons&(1u<<6)?11:9):8;const char*n=k==0?"LAYER":k==1?(oldButtons&(1u<<6)?"WORLD":"GENERATOR"):"PRESET";char t[32];if(k==0){t[0]='A'+out->value;t[1]=0;}else if(k==1)str(t,32,(oldButtons&(1u<<6)?worlds:gens)[out->value]);else if(k==2){if(slot==8)str(t,32,"CONVERGENCE");else num(t,slot+1);}else{const Ctrl*c=active(k-3);out->lo=c->lo;out->hi=c->hi;n=c->label;textval(c,t);}str(out->name,32,n);str(out->text,32,t);return 1;}
EX(rfm1_sim1_ctl_set) void rfm1_sim1_ctl_set(int k,int v){if(booted&&k>=0&&k<7)encSet(k,v);}
EX(rfm1_sim1_accent) int rfm1_sim1_accent(void){return 0x9ad8b3;}
EX(rfm1_sim1_link_bytes) int rfm1_sim1_link_bytes(void){return linkBytes;}
