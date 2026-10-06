/* Runs the production slide/parser functions against a simulated CE clock and queue. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

typedef unsigned long DWORD;
typedef long LONG;
typedef void *HANDLE;
#define WAIT_OBJECT_0 0
#define WAIT_ABANDONED 128
#include "queue_type.h"

typedef struct Sample {
    DWORD tick,count,id,active,x,y,raw_x,raw_y;
} Sample;
static Sample samples[3200];
static DWORD storage[6+30*119],clock_tick,initial_tick,fail_at;
static DWORD begin_tick,move_begin_tick,move_end_tick,release_tick;
static int sample_count,submit_calls,find_calls,close_calls,physical_contact,abi_ok;
static int failures,checks;

static void check(int condition,int line,const char *expression) {
    checks++;if(!condition){fprintf(stderr,"FAIL line %d: %s\n",line,expression);failures++;}
}
#define CHECK(expr) check((expr),__LINE__,#expr)

static DWORD GetTickCount(void) { return clock_tick; }
static void Sleep(DWORD ms) { clock_tick+=ms; }
static DWORD WaitForSingleObject(HANDLE handle,DWORD timeout) {
    (void)handle;(void)timeout;return WAIT_OBJECT_0;
}
static int ReleaseMutex(HANDLE handle) { (void)handle;return 1; }
static int find_queue(TouchQueue *q) {
    find_calls++;q->base=storage;q->width=768;q->height=1024;
    storage[5]=1;storage[6+29*119+15]=physical_contact?1:0;return 1;
}
static int verify_native_record_abi(TouchQueue *q) { (void)q;return abi_ok; }
static void close_queue(TouchQueue *q) { close_calls++;memset(q,0,sizeof(*q)); }
static void cleanup_log(const wchar_t *stage,DWORD elapsed) { (void)stage;(void)elapsed; }
static void trace(const wchar_t *stage,TouchQueue *q,DWORD x,DWORD y,DWORD active) {
    (void)q;(void)x;(void)y;(void)active;
    if(!wcscmp(stage,L"SLIDE_BEGIN"))begin_tick=clock_tick;
    if(!wcscmp(stage,L"MOVE_BEGIN"))move_begin_tick=clock_tick;
    if(!wcscmp(stage,L"MOVE_END"))move_end_tick=clock_tick;
    if(!wcscmp(stage,L"RELEASE"))release_tick=clock_tick;
}
static int submit_frame(TouchQueue *q,DWORD *frame) {
    Sample *s;
    (void)q;submit_calls++;
    if(sample_count>=3200){CHECK(0);return 0;}
    s=samples+sample_count++;
    s->tick=frame[16];s->count=frame[15];s->id=frame[20];s->active=frame[21];
    s->x=frame[22];s->y=frame[23];s->raw_x=frame[24];s->raw_y=frame[25];
    /* Simulate a queued frame whose subsequent event signal fails once. */
    return (DWORD)submit_calls!=fail_at;
}
static int native_tap(const char *position,DWORD x,DWORD y,DWORD hold,int dry) {
    (void)position;(void)x;(void)y;(void)hold;(void)dry;return 0;
}
#include "under_test.h"

static void reset(DWORD tick) {
    memset(samples,0,sizeof(samples));memset(storage,0,sizeof(storage));
    clock_tick=initial_tick=tick;fail_at=0;sample_count=submit_calls=find_calls=close_calls=0;
    physical_contact=0;abi_ok=1;begin_tick=move_begin_tick=move_end_tick=release_tick=0;
}
static void check_contact_path(DWORD x1,DWORD y1,DWORD x2,DWORD y2) {
    int i;Sample *s,*prev;
    CHECK(sample_count>=4);
    CHECK(samples[0].x==x1&&samples[0].y==y1);
    for(i=0;i<sample_count-2;i++) {
        s=samples+i;
        CHECK(s->count==1&&s->id==1&&s->active==1);
        CHECK(s->x<768&&s->y<1024&&s->tick<=65535);
        CHECK(s->raw_x==s->x&&s->raw_y==s->y);
        if(i) {
            prev=samples+i-1;
            CHECK(x2>=x1?s->x>=prev->x:s->x<=prev->x);
            CHECK(y2>=y1?s->y>=prev->y:s->y<=prev->y);
        }
    }
    s=samples+sample_count-3;CHECK(s->active==1&&s->x==x2&&s->y==y2);
    s=samples+sample_count-2;
    CHECK(s->count==1&&s->id==1&&s->active==0&&s->x==x2&&s->y==y2);
    s=samples+sample_count-1;
    CHECK(s->count==0&&s->id==0xffffffffUL&&s->active==0);
    CHECK(close_calls==1);
}
static void check_slide(DWORD x1,DWORD y1,DWORD x2,DWORD y2,DWORD duration,
                        DWORD before,DWORD after,DWORD start_tick) {
    reset(start_tick);CHECK(native_slide(x1,y1,x2,y2,duration,before,after,0)==0);
    check_contact_path(x1,y1,x2,y2);
    CHECK(move_begin_tick-begin_tick==before);
    CHECK(move_end_tick-move_begin_tick==duration);
    CHECK(release_tick-move_end_tick==after);
    CHECK(clock_tick-initial_tick==before+duration+after+10);
}
static int run_cli(const char *text) {
    char buffer[512],*argv[32],*p;int argc=0;
    strcpy(buffer,text);p=strtok(buffer," ");
    while(p&&argc<32){argv[argc++]=p;p=strtok(NULL," ");}
    return cli_main(argc,argv);
}
int main(void) {
    int i;DWORD number;
    static const char *invalid[]={
        "tool slide 384 900 384 300 0",
        "tool slide 384 900 384 300 -1",
        "tool slide 384 900 384 300 10001",
        "tool slide 384 900 384 300 99999999999999999999",
        "tool slide 384 900 384 300 abc",
        "tool slide 768 900 384 300",
        "tool slide 384 1024 384 300",
        "tool slide 384 900 -1 300",
        "tool slide 384 900 384 300 --hold-before",
        "tool slide 384 900 384 300 --hold-after -1",
        "tool slide 384 900 384 300 --hold-before 10001",
        "tool slide 384 900 384 300 --hold-before 0 --hold-before 1",
        "tool slide 384 900 384 300 --hold-after 0 --hold-after 1",
        "tool slide 384 900 384 300 --dry-run --dry-run",
        "tool slide 384 900 384 300 --unknown",
        "tool slide 384 900 384 300 600 1000"
    };
    CHECK(sizeof(DWORD)==4&&sizeof(LONG)==4);
    check_slide(384,900,384,300,600,1000,200,100);
    check_slide(0,0,767,1023,10000,0,0,100);
    check_slide(767,1023,0,0,500,0,0,100);
    check_slide(100,200,100,200,1,0,0,100);
    check_slide(384,900,384,300,600,1000,200,0xfffffff0UL);
    for(i=1;i<=3;i++) {
        reset(100);fail_at=i==1?1:5;
        CHECK(native_slide(384,900,384,300,600,i==3?1000:0,0,0)==4);
        CHECK(samples[sample_count-2].active==0);
        CHECK(samples[sample_count-2].x==samples[sample_count-3].x);
        CHECK(samples[sample_count-2].y==samples[sample_count-3].y);
        CHECK(samples[sample_count-1].count==0&&close_calls==1);
    }
    reset(100);fail_at=63;CHECK(native_slide(384,900,384,300,600,0,0,0)==0);
    CHECK(samples[sample_count-2].active==0&&samples[sample_count-1].count==0);
    reset(100);physical_contact=1;CHECK(native_slide(384,900,384,300,600,0,0,0)==4);
    CHECK(sample_count==0&&close_calls==1);
    reset(100);abi_ok=0;CHECK(native_slide(384,900,384,300,600,0,0,0)==3);
    CHECK(sample_count==0&&close_calls==1);
    reset(100);CHECK(run_cli("tool slide 384 900 384 300 600 --hold-before 1000 --hold-after 200")==0);
    CHECK(release_tick-begin_tick==1800);check_contact_path(384,900,384,300);
    reset(100);CHECK(run_cli("tool slide 384 900 384 300")==0);
    CHECK(release_tick-begin_tick==500);check_contact_path(384,900,384,300);
    reset(100);CHECK(run_cli("tool slide 384 900 384 300 --hold-after 20")==0);
    CHECK(release_tick-begin_tick==520);
    reset(100);CHECK(run_cli("tool slide 384 900 384 300 600 --hold-before 20")==0);
    CHECK(release_tick-begin_tick==620);
    reset(100);CHECK(run_cli("tool slide 0 0 767 1023 10000 --hold-after 10000 --dry-run --hold-before 10000")==0);
    CHECK(sample_count==0&&find_calls==1&&close_calls==1&&clock_tick==100);
    for(i=0;i<(int)(sizeof(invalid)/sizeof(invalid[0]));i++) {
        reset(100);CHECK(run_cli(invalid[i])==2);CHECK(find_calls==0&&sample_count==0);
    }
    CHECK(uint_arg("0",10000,&number)&&number==0);
    CHECK(uint_arg("10000",10000,&number)&&number==10000);
    printf("SLIDE_HOST_TESTS checks=%d failures=%d\n",checks,failures);
    return failures?1:0;
}
