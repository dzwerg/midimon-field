#include "build_r6e_card.h"
extern "C" const Op1fCard op1f_card_midimon OP1F_NAMED("op1f_card_midimon");
static volatile unsigned visible, slot;
static unsigned stood;
static unsigned char held[128], latched[128];
static unsigned last_on, have_on;
// Track captured key identities, not the current octave on release.
static unsigned char captured_local[24], captured_midi[128];
static volatile unsigned seq_running;
struct Event { unsigned note, velocity, on, ms; };
static Event logbuf[16]; static unsigned head, count;
static const char* const names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
struct Chord { const char* name; unsigned n; unsigned steps[7]; unsigned mask; };
static const Chord chords[]={
 {"maj",3,{0,4,7},0x091u},
 {"m",3,{0,3,7},0x089u},
 {"7",4,{0,4,7,10},0x491u},
 {"maj7",4,{0,4,7,11},0x891u},
 {"m7",4,{0,3,7,10},0x489u},
 {"dim",3,{0,3,6},0x049u},
 {"aug",3,{0,4,8},0x111u},
 {"sus2",3,{0,2,7},0x085u},
 {"sus4",3,{0,5,7},0x0a1u},
 {"6",4,{0,4,7,9},0x291u},
 {"m6",4,{0,3,7,9},0x289u},
 {"9",5,{0,4,7,10,14},0x495u},
 {"m9",5,{0,3,7,10,14},0x48du},
 {"5",2,{0,7},0x081u},
 {"dim7",4,{0,3,6,9},0x249u},
 {"m7b5",4,{0,3,6,10},0x449u},
 {"mMaj7",4,{0,3,7,11},0x889u},
 {"7sus4",4,{0,5,7,10},0x4a1u},
 {"7sus2",4,{0,2,7,10},0x485u},
 {"add9",4,{0,4,7,14},0x095u},
 {"madd9",4,{0,3,7,14},0x08du},
 {"maj9",5,{0,4,7,11,14},0x895u},
 {"6/9",5,{0,4,7,9,14},0x295u},
 {"m6/9",5,{0,3,7,9,14},0x28du},
 {"11",6,{0,4,7,10,14,17},0x4b5u},
 {"m11",6,{0,3,7,10,14,17},0x4adu},
 {"maj11",6,{0,4,7,11,14,17},0x8b5u},
 {"13",7,{0,4,7,10,14,17,21},0x6b5u},
 {"m13",7,{0,3,7,10,14,17,21},0x6adu},
 {"maj13",7,{0,4,7,11,14,17,21},0xab5u},
 {"7b5",4,{0,4,6,10},0x451u},
 {"7#5",4,{0,4,8,10},0x511u},
 {"maj7b5",4,{0,4,6,11},0x851u},
 {"maj7#5",4,{0,4,8,11},0x911u},
 {"7b9",5,{0,4,7,10,13},0x493u},
 {"7#9",5,{0,4,7,10,15},0x499u},
 {"7#11",5,{0,4,7,10,18},0x4d1u},
 {"7b13",5,{0,4,7,10,20},0x591u},
 {"9b5",5,{0,4,6,10,14},0x455u},
 {"9#5",5,{0,4,8,10,14},0x515u},
 {"9#11",6,{0,4,7,10,14,18},0x4d5u},
 {"maj9#11",6,{0,4,7,11,14,18},0x8d5u},
 {"13b9",6,{0,4,7,10,13,21},0x693u},
 {"13#11",7,{0,4,7,10,14,18,21},0x6d5u},
 {"7b9b5",5,{0,4,6,10,13},0x453u},
 {"7b9#5",5,{0,4,8,10,13},0x513u},
 {"7#9b5",5,{0,4,6,10,15},0x459u},
 {"7#9#5",5,{0,4,8,10,15},0x519u},
 {"add11",4,{0,4,7,17},0x0b1u},
 {"madd11",4,{0,3,7,17},0x0a9u},
 {"add#11",4,{0,4,7,18},0x0d1u},
 {"mMaj9",5,{0,3,7,11,14},0x88du},
 {"9sus4",5,{0,5,7,10,14},0x4a5u},
 {"13sus4",6,{0,5,7,10,14,21},0x6a5u}
};
static const int chord_count=sizeof(chords)/sizeof(chords[0]);
static unsigned pc(unsigned n){while(n>=12)n-=12;return n;}
static unsigned oct(unsigned n){unsigned o=0;while(n>=12){n-=12;++o;}return o;}
static char* add(char* p,const char* s){while(*s)*p++=*s++;*p=0;return p;}
static char* num(char* p,unsigned n){unsigned h=0,t=0;while(n>=100){n-=100;++h;}while(n>=10){n-=10;++t;}if(h)*p++='0'+h;if(h||t)*p++='0'+t;*p++='0'+n;*p=0;return p;}
static char* note_name(char* p,unsigned n){p=add(p,names[pc(n)]);unsigned o=oct(n);if(!o)return add(p,"-1");return num(p,o-1);}
extern "C" void midimon_render(const Op1fVoiceBlock* b) OP1F_NAMED("midimon_render");
extern "C" void midimon_render(const Op1fVoiceBlock* b){for(unsigned i=0;i<b->frames;++i)b->out[i]=0;}
extern "C" void midimon_shown(unsigned where,unsigned how) OP1F_NAMED("midimon_shown");
extern "C" void midimon_shown(unsigned where,unsigned how){unsigned m=op1f_mask();slot=where;visible=(how&OP1F_SHOWN_UP)&&!(how&OP1F_SHOWN_OFF);if(!visible){for(unsigned i=0;i<128;++i)held[i]=0;have_on=0;}op1f_unmask(m);}
// Both T1 and T2 use one event recorder. Caller holds the interrupt mask.
static void record_note(unsigned n,unsigned velocity,bool on,unsigned t){
    logbuf[head].ms=t;logbuf[head].note=n;logbuf[head].velocity=velocity;logbuf[head].on=on;head=(head+1)&15;if(count<16)++count;
    if(on){
        bool any=false;for(unsigned i=0;i<128;++i)if(held[i]){any=true;break;}
        if(!have_on||!any||t-last_on>40){for(unsigned i=0;i<128;++i)latched[i]=held[i]!=0;}
        if(held[n]<255){++held[n];}latched[n]=1;last_on=t;have_on=1;
    }else if(held[n])--held[n];
}
extern "C" void midimon_note(const Op1fNote* e) OP1F_NAMED("midimon_note");
extern "C" void midimon_note(const Op1fNote* e){
    if(e->bytes<24||e->host!=0||e->note>127||!visible)return;
    unsigned t=op1f_ms(),m=op1f_mask();
    if(visible)record_note(e->note,e->velocity,e->what==OP1F_NOTE_BEGINS&&e->velocity,t);
    op1f_unmask(m);
}
// Optional Level 5 sequencer: take incoming notes BEFORE the instrument plays
// them. Taken keys do not call the ordinary note hook, so no duplicate events.
extern "C" int midimon_capture(const Op1fKey* e) OP1F_NAMED("midimon_capture");
extern "C" int midimon_capture(const Op1fKey* e){
    if(e->bytes<32||e->host!=0)return 0;
    int idx=e->key;unsigned char* entry=0;
    if(e->from==OP1F_FROM_KEYS && idx>=0 && idx<24)entry=&captured_local[idx];
    else if(e->from==OP1F_FROM_MIDI && idx>=-53 && idx<=74)entry=&captured_midi[idx+53];
    if(!entry)return 0;
    unsigned t=op1f_ms(),m=op1f_mask();int take=0;
    if(e->what==OP1F_UP && *entry){unsigned n=*entry-1;*entry=0;if(visible)record_note(n,0,false,t);take=1;}
    else if(e->what==OP1F_DOWN && visible && e->note<128 && e->velocity){
        if(*entry)record_note(*entry-1,0,false,t);
        *entry=(unsigned char)(e->note+1);record_note(e->note,e->velocity,true,t);take=1;
    }
    op1f_unmask(m);return take;
}
extern "C" void midimon_capture_run(unsigned host,unsigned how) OP1F_NAMED("midimon_capture_run");
extern "C" void midimon_capture_run(unsigned host,unsigned how){
    if(host!=0)return;
    unsigned m=op1f_mask();seq_running=how==OP1F_RUN_ON;
    if(!seq_running){for(unsigned i=0;i<24;++i)captured_local[i]=0;for(unsigned i=0;i<128;++i){captured_midi[i]=0;held[i]=0;}have_on=0;}
    op1f_unmask(m);
}
static const unsigned white=OP1F_COLOUR(230,230,230), grey=OP1F_COLOUR(100,110,120), blue=OP1F_COLOUR(60,190,240), gold=OP1F_COLOUR(240,190,80);
static void txt(void* c,int x,int y,const char* s,unsigned color=white,int scale=2){op1f_paint_text(c,x,y,s,color,scale);}
static unsigned text_len(const char* s){unsigned n=0;while(*s++){++n;}return n;}
static void chord_label(char* out,unsigned root,unsigned type,unsigned bass){char* p=add(out,names[root]);p=add(p,chords[type].name);if(root!=bass){p=add(p,"/");add(p,names[bass]);}}
static void chord_name(const unsigned char* notes,char* out){
    unsigned mask=0,bass=128;*out=0;
    for(unsigned i=0;i<128;++i)if(notes[i]){mask|=1u<<pc(i);if(bass==128)bass=i;}
    if(!mask||!(mask&(mask-1)))return;
    for(unsigned pass=0;pass<2;++pass)for(unsigned r=0;r<12;++r){
        if((pass==0)!=(r==pc(bass)))continue;
        unsigned rel=((mask>>r)|(mask<<(12-r)))&4095u;
        for(unsigned k=0;k<(unsigned)chord_count;++k)if(chords[k].mask==rel){chord_label(out,r,k,pc(bass));return;}
    }
}
static bool black_key(unsigned n){unsigned k=pc(n);return k==1||k==3||k==6||k==8||k==10;}
static volatile int page=0, zoom=3, octave_mode=0, library=0, chord_root=0, chord_type=0, chord_inv=0;
static int clamp(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static volatile int scroll_first=-1, displayed_first=21;
static const int key_sizes[]={25,49,61,88};
static int normalize_first(int first,int keys){
    first=clamp(first,0,128-keys);
    while(first>0&&black_key(first))--first;
    return first;
}
extern "C" int midimon_input(const Op1fInput* e) OP1F_NAMED("midimon_input");
extern "C" int midimon_input(const Op1fInput* e){
 if(e->bytes<40 || !visible || !e->mine || e->mode!=0 || e->thread!=OP1F_KEY_THREAD) return 0;
 if(e->key>=6 && e->key<=7 && !e->shift && e->what==OP1F_DOWN){page=e->key==6?0:2;return 1;}
 if(e->what!=OP1F_TURN || e->key>3)return 0;
 int d=e->turn>0?1:e->turn<0?-1:0;
 if(e->shift && library && page!=2){if(e->key==0)chord_root=clamp(chord_root+d,0,11);if(e->key==1){chord_type=clamp(chord_type+d,0,chord_count-1);chord_inv=clamp(chord_inv,0,(int)chords[chord_type].n-1);}if(e->key==2)chord_inv=clamp(chord_inv+d,0,(int)chords[chord_type].n-1);return 1;}
 if(e->shift && e->key==0 && page==0){
    int keys=key_sizes[zoom];
    if(keys!=88 && d){
        int first=scroll_first>=0?scroll_first:displayed_first;
        first=normalize_first(first,keys);
        int next=first+d;
        while(next>=0 && next<=128-keys && black_key(next))next+=d;
        if(next>=0 && next<=128-keys)first=next;
        scroll_first=first;
    }
    return 1;
 }
 if(e->key==0){zoom=clamp(zoom+d,0,3);if(scroll_first>=0 && zoom!=3)scroll_first=normalize_first(scroll_first,key_sizes[zoom]);}
 if(e->key==1)page=clamp(page+d,0,2);
 if(e->key==2){if(scroll_first>=0){scroll_first=-1;octave_mode=0;}else octave_mode=clamp(octave_mode+d,0,8);}
 if(e->key==3 && page!=2)library=d>0?1:0;
 return 1;
}
// Explicit unsigned binary division: no compiler runtime divide helper.
static unsigned divide(unsigned a,unsigned b,unsigned* remainder=0){
    unsigned q=0,r=0;
    for(unsigned bit=32;bit!=0;){--bit; r=(r<<1)|((a>>bit)&1u); if(r>=b){r-=b;q|=1u<<bit;}}
    if(remainder)*remainder=r;
    return q;
}
static void keyboard(void* c,const unsigned char* notes){
    const unsigned yellow=OP1F_COLOUR(255,235,0), red=OP1F_COLOUR(255,35,35), black=OP1F_COLOUR(8,8,8);
    int keys=key_sizes[zoom], first=21;
    if(keys!=88){int anchor=60;for(int n=0;n<128;++n)if(notes[n]){anchor=n;break;}first=octave_mode?12*octave_mode:12*(int)oct((unsigned)anchor)-12*(int)divide((unsigned)(keys-1),24);first=normalize_first(scroll_first>=0?scroll_first:first,keys);}
    displayed_first=first;
    int last=first+keys-1, whites=0;for(int n=first;n<=last;++n)if(!black_key(n))++whites;
    const int left=6, top=64, width=468, height=141;
    op1f_paint_box(c,left-1,top-1,width+2,height+2,black);
    int w=0;for(int n=first;n<=last;++n){if(black_key(n))continue;int x=left+divide(w*width,whites);int end=left+divide((w+1)*width,whites);op1f_paint_box(c,x,top,end-x-2,height,notes[n]?yellow:white);++w;}
    w=0;for(int n=first;n<=last;++n){if(!black_key(n)){++w;continue;}int bw=divide(divide(width,whites)*2,3);int x=left+divide(w*width,whites)-(bw>>1);if(x<left)x=left;if(x+bw>left+width)bw=left+width-x;if(bw>0)op1f_paint_box(c,x,top,bw,86,notes[n]?red:black);}
    w=0;for(int n=first;n<=last;++n){if(black_key(n))continue;if(pc(n)==0){char label[8];note_name(label,n);txt(c,clamp(left+divide(w*width,whites)-2,0,458),212,label,grey,1);}++w;}

}

// Staff view: all pitches are displayed simultaneously, without inventing rhythm.
static int abs_i(int a){return a<0?-a:a;}
static void ink_line(void* c,int x,int y,int x2,int y2,unsigned color){
    int dx=abs_i(x2-x), dy=-abs_i(y2-y), sx=x<x2?1:-1, sy=y<y2?1:-1, err=dx+dy;
    for(;;){if(x>=0&&x<480&&y>=0&&y<240)op1f_paint_box(c,x,y,1,1,color);if(x==x2&&y==y2)break;int e=err+err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}}
}
struct Point {int x,y;};
static void stroke(void* c,int x,int y,const Point* a,unsigned n){for(unsigned i=1;i<n;++i)ink_line(c,x+a[i-1].x,y+a[i-1].y,x+a[i].x,y+a[i].y,white);}
static void clefs(void* c){
    // Hand-drawn clefs, no dependency on music fonts.
    static const Point treble[]={{14,73},{9,72},{6,68},{7,64},{12,63},{16,66},{16,70},{12,75},{7,76},{3,73},{2,67},{5,61},{14,54},{23,45},{27,34},{27,24},{23,13},{18,8},{14,11},{12,21},{14,33},{21,46},{26,58},{26,65},{22,72},{14,74},{6,71},{2,65},{3,58},{8,52},{15,49},{22,51},{26,57},{24,64},{19,67},{14,66},{11,62},{13,57},{18,56}};
    stroke(c,24,28,treble,sizeof(treble)/sizeof(treble[0]));
    static const Point bass[]={{3,13},{4,7},{10,3},{19,3},{26,8},{29,15},{28,23},{23,31},{15,38},{5,43}};
    stroke(c,24,154,bass,sizeof(bass)/sizeof(bass[0]));
    op1f_paint_box(c,26,164,5,5,white);op1f_paint_box(c,57,161,4,4,white);op1f_paint_box(c,57,175,4,4,white);
}
static int diatonic(unsigned n){static const int degree[]={0,0,1,1,2,3,3,4,4,5,5,6};return (int)oct(n)*7+degree[pc(n)];}
static void score(void* c,const unsigned char* notes){
    const int left=16,right=468,treble=98,bass=196,step=6;
    for(int k=0;k<5;++k){op1f_paint_box(c,left,treble-k*12,right-left,1,grey);op1f_paint_box(c,left,bass-k*12,right-left,1,grey);}
    op1f_paint_box(c,left,treble-48,1,bass-treble+49,grey);
    clefs(c);
    unsigned total=0;for(unsigned i=0;i<128;++i)if(notes[i])++total;
    if(!total)return;
    // Space simultaneous noteheads in pitch order; no barlines or time axis.
    unsigned rank=0;
    for(unsigned n=0;n<128;++n)if(notes[n]){
        int x=86+(int)divide((rank+1)*360,total+1);++rank;
        bool upper=n>=60;unsigned drawn=n;int shift=0;
        // Keep extreme pitches readable using octave displacement with explicit labels.
        if(upper){while(drawn>89){drawn-=12;++shift;}}
        else{while(drawn<31){drawn+=12;--shift;}}
        int bottom=upper?treble:bass;
        int reference=diatonic(upper?64:43);
        int y=bottom-(diatonic(drawn)-reference)*step;
        for(int ly=bottom+12;ly<=y;ly+=12)op1f_paint_box(c,x-10,ly,21,1,white);
        for(int ly=bottom-60;ly>=y;ly-=12)op1f_paint_box(c,x-10,ly,21,1,white);
        unsigned color=black_key(n)?OP1F_COLOUR(255,35,35):OP1F_COLOUR(255,235,0);
        // Filled oval-like notehead, intentionally without a duration/stem.
        op1f_paint_box(c,x-5,y-3,11,7,color);op1f_paint_box(c,x-7,y-1,15,3,color);op1f_paint_box(c,x-3,y-4,7,9,color);
        if(black_key(n)){int ax=x-15;ink_line(c,ax,y-9,ax,y+7,white);ink_line(c,ax+4,y-10,ax+4,y+6,white);ink_line(c,ax-2,y-3,ax+6,y-5,white);ink_line(c,ax-2,y+2,ax+6,y,white);}
        if(shift){char label[12];char* q=label;if(shift<0){*q++='-';shift=-shift;}else *q++='+';q=num(q,(unsigned)shift);add(q,"oct");txt(c,clamp(x-15,0,435),upper?30:222,label,grey,1);}
    }
}

extern "C" void midimon_frame(const Op1fFrame* f) OP1F_NAMED("midimon_frame");
extern "C" void midimon_frame(const Op1fFrame* f){
 if(f->bytes<40)return;
 if(!stood&&op1f_page_stand_in(&op1f_card_midimon,0,0))stood=1;
 if(!visible||f->page!=&op1f_card_midimon||!f->canvas)return;
 void* c=f->canvas;unsigned char notes[128];Event events[16];unsigned h,n;unsigned m=op1f_mask();for(unsigned i=0;i<128;++i)notes[i]=latched[i];h=head;n=count;for(unsigned i=0;i<16;++i)events[i]=logbuf[i];op1f_unmask(m);
 int mode=page;
 if(mode==2){unsigned shown=n<10?n:10;for(unsigned i=0;i<shown;++i){Event e=events[(h+16-shown+i)&15];char s[64];char* p=s;unsigned t=e.ms;char digits[11];unsigned k=0;do{unsigned rem;t=divide(t,10,&rem);digits[k++]='0'+rem;}while(t&&k<10);while(k)*p++=digits[--k];*p=0;p=add(p,"ms  ");p=add(p,e.on?"ON  ":"OFF ");p=note_name(p,e.note);p=add(p,"  VEL ");num(p,e.velocity);txt(c,8,8+i*22,s,e.on?blue:grey,2);}return;}
 char chord[32];
 if(library){
    for(unsigned i=0;i<128;++i)notes[i]=0;
    unsigned root=chord_root,type=chord_type;const Chord& ch=chords[type];
    unsigned inv=chord_inv;if(inv>=ch.n)inv=ch.n-1;
    unsigned bass=60+root+ch.steps[inv];
    for(unsigned i=0;i<ch.n;++i){unsigned note=60+root+ch.steps[i];if(i<inv)while(note<bass)note+=12;notes[note]=1;}
    chord_label(chord,root,type,pc(bass));
 }else chord_name(notes,chord);
 char s[80];char* p=s;*p=0;
 // Same size for note names and chord. Keep actual octaves and duplicates.
 const int advance=12,right=468;
 int chord_x=right-(int)text_len(chord)*advance;
 int note_limit=(*chord?chord_x-12:right)-12;
 for(unsigned i=0;i<128;++i)if(notes[i]){
    char name[8];note_name(name,i);
    unsigned need=text_len(name)+(p!=s?1:0);
    if(((int)(p-s)+(int)need)*advance>note_limit){if(((int)(p-s)+3)*advance<=note_limit)add(p,"...");break;}
    if(p!=s){p=add(p," ");}p=add(p,name);
 }
 txt(c,12,8,s,white,2);if(*chord)txt(c,chord_x,8,chord,gold,2);
 if(mode==1){score(c,notes);return;}
 p=add(s,"ZOOM ");const unsigned sizes[]={25,49,61,88};p=num(p,sizes[zoom]);p=add(p,"  OCT ");if(scroll_first>=0 && zoom!=3){p=add(p,"MANUAL ");note_name(p,(unsigned)normalize_first(scroll_first,key_sizes[zoom]));}else if(octave_mode)num(p,octave_mode-1);else add(p,"AUTO");p=add(s+text_len(s),seq_running?"  POLY":"");txt(c,12,40,s,grey,1);keyboard(c,notes);
}
