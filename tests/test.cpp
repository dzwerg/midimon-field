#include <cassert>
#include <cstring>
#include <cstdio>
#include <string>
#include "../midimon.cpp"
extern "C" const Op1fCard op1f_card_midimon = {};
static unsigned now;
unsigned op1f_ms(){return now;}
unsigned op1f_mask(){return 0;}
void op1f_unmask(unsigned){}
int op1f_page_stand_in(const Op1fCard*,unsigned,void*){return 1;}
int op1f_paint_text(void*,int,int,const char*,unsigned,int){return 1;}
void op1f_paint_box(void*,int,int,int,int,unsigned){}
static void key(int id,unsigned pitch,unsigned what){Op1fKey k={};k.bytes=sizeof(k);k.host=0;k.key=id;k.from=OP1F_FROM_KEYS;k.what=what;k.note=pitch;k.velocity=100;assert(midimon_capture(&k)==1);}
int main(){
 assert(chord_count==54);
 for(unsigned t=0;t<54;++t){unsigned mask=0;for(unsigned i=0;i<chords[t].n;++i)mask|=1u<<pc(chords[t].steps[i]);assert(mask==chords[t].mask);for(unsigned r=0;r<12;++r){unsigned char n[128]={};for(unsigned i=0;i<chords[t].n;++i)n[48+r+chords[t].steps[i]]=1;char label[32];chord_name(n,label);assert(*label);}}
 unsigned char n[128]={};n[60]=n[64]=n[67]=1;char label[32];chord_name(n,label);assert(!strcmp(label,"Cmaj"));n[64]=0;n[63]=1;chord_name(n,label);assert(!strcmp(label,"Cm"));n[60]=0;n[63]=0;chord_name(n,label);assert(!*label);
 int out[8]={1,2,3,4,5,6,7,8};Op1fVoiceBlock b={8,out};midimon_render(&b);for(int x:out)assert(x==0);
 midimon_shown(0,OP1F_SHOWN_UP);midimon_capture_run(0,OP1F_RUN_ON);key(0,60,OP1F_DOWN);key(1,64,OP1F_DOWN);key(2,67,OP1F_DOWN);assert(held[60]&&held[64]&&held[67]);key(0,72,OP1F_UP);key(1,64,OP1F_UP);key(2,67,OP1F_UP);assert(!held[60]&&latched[60]);assert(count==6);now+=50;key(0,62,OP1F_DOWN);assert(latched[62]&&!latched[60]);key(0,62,OP1F_UP);
 Op1fFrame f={40,&op1f_card_midimon,(void*)1};for(int p=0;p<3;++p){page=p;midimon_frame(&f);}midimon_capture_run(0,OP1F_RUN_STOP);assert(!seq_running);
 puts("PASS: MIDI-MON 54 chord masks x 12 roots, major/minor, silent render, poly capture/release/latch, 3 display pages (host doubles)");
}
