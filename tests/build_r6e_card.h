#pragma once
#define OP1F_NAMED(x)
#define OP1F_COLOUR(r,g,b) ((r)<<16|(g)<<8|(b))
struct Op1fCard{};
struct Op1fKey{unsigned bytes,what,host;int key;unsigned note,velocity,shift,from;};
struct Op1fTick{unsigned bytes,host,pulse,count,tempo,us,clock,jumped;};
struct Op1fInput{unsigned bytes,what,key;int turn;unsigned mode,screen,shift,mine;const unsigned* record;unsigned thread;};
struct Op1fFrame{unsigned bytes;const Op1fCard* page;void* canvas;};
enum{OP1F_FROM_KEYS=0,OP1F_FROM_MIDI=1,OP1F_DOWN=1,OP1F_DOWN_SHIFT=2,OP1F_UP=3,OP1F_TURN=4,OP1F_KEY_THREAD=1,OP1F_RUN_ON=1,OP1F_RUN_STOP=0,OP1F_SHOWN_UP=1};
unsigned op1f_ms();unsigned op1f_mask();void op1f_unmask(unsigned);int op1f_note_on(const Op1fCard*,unsigned,unsigned,unsigned);int op1f_note_off(const Op1fCard*,unsigned,unsigned);int op1f_page_stand_in(const Op1fCard*,unsigned,void*);int op1f_paint_text(void*,int,int,const char*,unsigned,int);void op1f_paint_box(void*,int,int,int,int,unsigned);
// Host-test doubles only; not the real open-field ABI.
struct Op1fVoiceBlock { unsigned frames; int* out; };
struct Op1fNote { unsigned bytes, host, note, velocity, what; };
enum { OP1F_SHOWN_OFF=2, OP1F_NOTE_BEGINS=1 };
