/* Experimental fm1-base adapter, based on the published API contract.
 * Not compiled against upstream in this environment. No project flash writes. */
#include "core.h"
static const char *const morph_worlds[]={"TUNNEL","TERRAIN","STRUCTURE","PLOTTER","MATTER","SIGNAL","PLASMA","RECURSION","JULIA","MANDELBROT","IFS","BRANCH"};
static const uint8_t morph_white[16]=PLAT_WHITE_KEYS,morph_black[11]=PLAT_BLACK_KEYS;
static const int morph_scale[6][7]={{0,2,3,5,7,9,10},{0,2,4,5,7,9,11},{0,2,3,5,7,8,10},{0,1,3,5,7,8,10},{0,2,4,5,7,9,10},{0,2,4,7,9,0,0}};
static int morph_keynotes[16],morph_bnotes[11],morph_oct,morph_world,morph_page,morph_slot,morph_harmony,morph_chromatic;
static uint32_t morph_buttons,morph_keys,morph_last_frame;
// Single producer (UI), single consumer (audio interrupt). Publish after filling.
// This barrier assumption must be checked on the actual JieLi compiler and CPU.
typedef struct {int kind,a,b;} morph_msg_t;
static morph_msg_t morph_q[64];static volatile unsigned morph_wr,morph_rd,morph_overflow;
static volatile int morph_snapshot[51],morph_ls[4][25];
static void morph_enqueue(int kind,int a,int b){unsigned w=morph_wr;if(w-morph_rd>=64){morph_overflow=1;return;}morph_q[w&63]=(morph_msg_t){kind,a,b};__asm__ volatile("":::"memory");morph_wr=w+1;}
static void morph_capture_state(void){for(int i=0;i<51;i++)morph_snapshot[i]=morph_get(i);for(int l=0;l<4;l++)for(int j=0;j<25;j++)morph_ls[l][j]=morph_layer_get(l,j);}
void app_init(void){morph_init(44100);morph_set(6,1);morph_capture_state();}
void app_render(int32_t *lr,uint32_t n,uint32_t master_q12){if(morph_overflow){morph_panic();morph_rd=morph_wr;morph_overflow=0;}while(morph_rd!=morph_wr){__asm__ volatile("":::"memory");morph_msg_t m=morph_q[morph_rd&63];morph_rd++;switch(m.kind){case 0:morph_set(m.a,m.b);break;case 1:morph_local(m.a,m.b);break;case 2:morph_fx(m.a,m.b);break;case 3:morph_panic();break;case 4:morph_layer_set(m.a/32,m.a%32,m.b);break;case 5:morph_scene(m.a,m.b);break;case 6:morph_capture(m.a,m.b);break;case 7:morph_undo();break;case 8:morph_convergence_preset();break;}}
 uint32_t pkt;int port;while(plat_midi_in(&pkt,&port)){morph_midi((pkt>>8)&255,(pkt>>16)&127,(pkt>>24)&127);}
 // The physical master is applied by the core; use only one gain stage.
 morph_set(11,(int)(master_q12*100/4096));for(uint32_t off=0;off<n;){int len=n-off>256?256:(int)(n-off);morph_block(len);float *a=morph_audio();for(int i=0;i<len*2;i++)lr[2*off+i]=(int32_t)(a[i]*8300000.f);off+=len;}morph_capture_state();}
void app_panic(void){morph_panic();}
void app_say(const char *a,const char *b){(void)a;(void)b;}
static int morph_wrap(int x,int n){return (x%n+n)%n;}
static void morph_input(void){uint32_t buttons=plat_buttons(),keys=plat_keys(),down=buttons&~morph_buttons,changed=keys^morph_keys;
 if(down&(1u<<B_HOME))morph_page=morph_ls[morph_snapshot[10]][1]==9?10:0;
 if(down&(1u<<B_SEQ)){if(buttons&(1u<<B_SEL)){morph_enqueue(8,0,0);morph_page=10;}else morph_page=morph_ls[morph_snapshot[10]][1]==9?9:1;}
 if(down&(1u<<B_GLO))morph_page=(buttons&(1u<<B_SEL))?8:2;
 if(down&(1u<<B_FX))morph_page=3;
 if(down&(1u<<B_EDIT))morph_page=4;
 if(down&(1u<<B_ARP)){if(buttons&(1u<<B_GLO))morph_enqueue(0,32,(morph_snapshot[32]+1)%4);else if(buttons&(1u<<B_SEL)){morph_chromatic^=1;morph_harmony=0;}else{morph_harmony^=1;morph_chromatic=0;}}
 if(down&(1u<<B_SAVE)){if(buttons&(1u<<B_SEL))morph_enqueue(7,0,0);else morph_enqueue(5,morph_slot,1);}
 if(down&(1u<<B_REC))morph_enqueue(6,4,!!(buttons&(1u<<B_SEL)));
 if(down&(1u<<B_ENV))morph_page=5;
 if(down&(1u<<B_LFO))morph_page=6;
 if((down&(1u<<B_SEL))&&!(buttons&(1u<<B_SEQ)))morph_page=7;
 if(down&(1u<<B_PLAY)){if(buttons&(1u<<B_SEL))morph_enqueue(3,0,0);else morph_enqueue(0,morph_snapshot[6]?26:7,!(morph_snapshot[6]?morph_snapshot[26]:morph_snapshot[7]));}
 if(down&(1u<<B_OCTDN))morph_oct=clamp(morph_oct-1,-2,2);
 if(down&(1u<<B_OCTUP))morph_oct=clamp(morph_oct+1,-2,2);
 for(int i=0;i<16;i++){unsigned k=morph_white[i];if(changed&(1u<<k)){if(keys&(1u<<k)){if(morph_harmony){morph_enqueue(0,25,i%7);morph_keynotes[i]=-1;}else{int n=clamp(morph_chromatic?53+k+12*morph_oct:48+morph_snapshot[5]+morph_scale[morph_snapshot[24]][i%(morph_snapshot[24]==5?5:7)]+12*(i/(morph_snapshot[24]==5?5:7)+morph_oct),0,127);morph_keynotes[i]=n;morph_enqueue(1,n,100);}}else if(morph_keynotes[i]>=0)morph_enqueue(1,morph_keynotes[i],0);}}
 for(int i=0;i<11;i++){unsigned k=morph_black[i];if(changed&(1u<<k)){if(keys&(1u<<k)){if(morph_chromatic){morph_bnotes[i]=clamp(53+k+12*morph_oct,0,127);morph_enqueue(1,morph_bnotes[i],100);}else{morph_bnotes[i]=-1;morph_enqueue(2,i,1);}}else{if(morph_bnotes[i]>=0)morph_enqueue(1,morph_bnotes[i],0);else morph_enqueue(2,i,0);}}}
 int e=plat_enc(EN_SELECT);if(e)morph_enqueue(0,10,morph_wrap(morph_snapshot[10]+e,4));
 e=plat_enc(EN_ALGO);if(e){if(buttons&(1u<<B_HOME))morph_world=morph_wrap(morph_world+e,12);else{int f=morph_snapshot[10];morph_enqueue(4,f*32+1,morph_wrap(morph_ls[f][1]+e,10));}}
 e=plat_enc(EN_PRESET);if(e){morph_slot=morph_wrap(morph_slot+e,8);morph_enqueue(5,morph_slot,0);morph_world=(int[]){0,0,3,1,5,6,2,4}[morph_slot];}
 static const int ids[11][4]={{0,1,2,3},{5,6,7,8},{5,24,25,29},{16,17,14,12},{0,12,13,14},{10,11,22,15},{18,19,20,21},{3,4,16,17},{6,14,15,26},{5,6,19,23},{50,19,23,15}};
 int f=morph_snapshot[10];for(int i=0;i<4;i++){e=plat_enc(EN_K1+i);if(!e)continue;int id=ids[morph_page][i];if(id==50)morph_enqueue(0,50,morph_snapshot[50]+e);else if(morph_page==0||morph_page==2||morph_page==8){morph_enqueue(0,id,morph_snapshot[id]+e*(morph_page==0?2:1));}else morph_enqueue(4,f*32+id,morph_ls[f][id]+e*(id==0||id==13||id==5||id==6||id==7||id==20||id==21?1:2));}
 morph_buttons=buttons;morph_keys=keys;plat_leds(buttons|(morph_snapshot[7]?(1u<<B_PLAY):0),keys);}
void app_input_only(void){morph_input();}
void app_ui_init(void){lcd_fill(0,0,240,240,C_BLACK);}
static void morph_num(char *s,int v){if(v<0)v=0;if(v>999)v=999;s[0]='0'+v/100;s[1]='0'+v/10%10;s[2]='0'+v%10;s[3]=0;}
void app_frame(void){morph_input();uint32_t now=plat_ms();if(now-morph_last_frame<90)return;morph_last_frame=now;int t=(int)(now/30),a=morph_snapshot[0],c=morph_snapshot[2],s=morph_snapshot[16],f=morph_snapshot[17];
 // Strip DMA: no full framebuffer; panel byte order via gfx's canvas.
 for(int y=12;y<216;y+=12){cv_begin(240,12,C_BLACK);for(int j=0;j<12;j++){uint16_t *p=morph_row(y+j,morph_world,t,a,c,s,f);for(int x=0;x<240;x++)cv_px[j*240+x]=swap16(p[x]);}cv_blit(0,y);}
 cv_begin(240,12,C_BLACK);cv_text(3,1,&FONT_XS,morph_worlds[morph_world],C_WHITE);cv_text(100,1,&FONT_XS,morph_snapshot[6]?(morph_snapshot[18]?"EXT":"WAIT"):"INT",RGB(125,220,150));char num[4];morph_num(num,morph_snapshot[4]);cv_text(151,1,&FONT_XS,num,C_WHITE);cv_text(195,1,&FONT_XS,morph_snapshot[7]?"RUN":"STOP",RGB(255,87,45));cv_blit(0,0);
 static const char *const labels[11][4]={{"ACT","EVOLVE","COLOR","SPACE"},{"LEN","HITS","ROT","PROB"},{"ROOT","SCALE","CHORD","SWING"},{"DLY","REV","FDBK","INDEX"},{"MACH","INDEX","RATIO","FDBK"},{"ATT","REL","GATE","DET"},{"RATE","DEPTH","SHAPE","TARGET"},{"LEVEL","PAN","DLY","REV"},{"EXT","CHAN","CMD","ARM"},{"BARS","VOICES","SPREAD","GLITCH"},{"COHER","SPREAD","GLITCH","GLIDE"}};static const int ids[11][4]={{0,1,2,3},{5,6,7,8},{5,24,25,29},{16,17,14,12},{0,12,13,14},{10,11,22,15},{18,19,20,21},{3,4,16,17},{6,14,15,26},{5,6,19,23},{50,19,23,15}};
 for(int rowi=0;rowi<2;rowi++){cv_begin(240,12,C_BLACK);for(int i=0;i<4;i++){if(!rowi)cv_text(3+i*60,1,&FONT_XS,labels[morph_page][i],C_WHITE);else{morph_num(num,(ids[morph_page][i]==50||morph_page==0||morph_page==2||morph_page==8)?morph_snapshot[ids[morph_page][i]]:morph_ls[morph_snapshot[10]][ids[morph_page][i]]);cv_text(3+i*60,1,&FONT_XS,num,RGB(165,220,155));}}cv_blit(0,216+rowi*12);}}
