/* Exercise production serialization, native ring boundaries and press cleanup. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>
typedef unsigned long DWORD;
typedef unsigned char BYTE;
typedef void *HANDLE;
#define WAIT_OBJECT_0 0
#define WAIT_ABANDONED 128
#define FALSE 0
#include "button_wire.h"
static int checks,failures;
static void check(int condition,int line,const char *expression) {
    checks++;if(!condition){failures++;fprintf(stderr,"FAIL line %d: %s\n",line,expression);}
}
#define CHECK(x) check((x),__LINE__,#x)
static DWORD queue[0x5040/4],original[0x5040/4],packet[12],clock_tick;
static int receiver_count,press_fail,release_fail,empty_fail,guard_busy,guard_abandoned;
static int submit_calls,release_calls,close_calls,mutex_released,trace_calls;
static DWORD press_tick,release_tick;
static void init_queue(DWORD read,DWORD write) {
    memset(queue,0xcc,sizeof(queue));queue[0]=0x503c;queue[1]=1;queue[2]=0x5034;
    queue[3]=0x5021;queue[4]=read;queue[5]=write;
}
static DWORD GetTickCount(void) {return clock_tick;}
static void Sleep(DWORD ms) {clock_tick+=ms;}
static HANDLE CreateMutex(void *security,int initial,const wchar_t *name) {
    (void)security;(void)initial;(void)name;return (HANDLE)1;
}
static DWORD WaitForSingleObject(HANDLE h,DWORD timeout) {
    (void)h;(void)timeout;return guard_abandoned?WAIT_ABANDONED:(guard_busy?258:WAIT_OBJECT_0);
}
static int ReleaseMutex(HANDLE h) {(void)h;mutex_released++;return 1;}
static int CloseHandle(HANDLE h) {(void)h;return 1;}
static int find_button_receivers(ButtonQueue *q) {
    int i;memset(q,0,sizeof(*q)*MAX_BUTTON_RECEIVERS);
    for(i=0;i<receiver_count;i++){q[i].owner=(DWORD)i+1;wcscpy(q[i].name,L"RECEIVER");}
    return receiver_count;
}
static void close_button_queues(ButtonQueue *q,int count) {(void)q;close_calls+=count;}
static void button_trace(const wchar_t *stage,DWORD key) {
    (void)stage;trace_calls++;if(key)press_tick=clock_tick;else release_tick=clock_tick;
}
static int submit_button(ButtonQueue *q,DWORD key) {
    submit_calls++;
    if(key){q->pressed=1;return (int)q->owner!=press_fail;}
    release_calls++;return (int)q->owner!=release_fail;
}
static int button_queues_empty(ButtonQueue *q,int count,DWORD timeout) {
    (void)q;(void)count;(void)timeout;return !empty_fail;
}
#include "button_lifecycle.h"
static void reset(void) {
    clock_tick=100;receiver_count=2;press_fail=release_fail=empty_fail=guard_busy=guard_abandoned=0;
    submit_calls=release_calls=close_calls=mutex_released=trace_calls=0;press_tick=release_tick=0;
}
static void wire_tests(void) {
    DWORD w,r,i,j,cap=0x5021;BYTE *data;DWORD start,end;int expected,ok;
    button_packet(packet,0x01020304,0x12345678,19);
    CHECK(packet[0]==0&&packet[1]==0&&packet[2]==0x01020304&&packet[3]==0&&packet[4]==0);
    CHECK(packet[5]==0x20&&packet[6]==8&&packet[7]==0x12345678&&packet[8]==19);
    CHECK(packet[9]==0&&packet[10]==0&&packet[11]==0);
    /* Every empty cursor position, including native prefix and payload wrapping. */
    for(w=0;w<cap;w++) {
        init_queue(w,w);memcpy(original,queue,sizeof(queue));
        ok=button_ring_write(queue,(BYTE*)packet,48);
        CHECK(ok);CHECK(queue[4]==w);
        data=(BYTE*)(queue+6);
        CHECK(data[w+1]==48&&data[w+2]==0&&data[w+3]==0&&data[w+4]==0);
        start=w+5;if(start>=cap)start=0;
        for(j=0;j<48;j++)CHECK(data[(start+j)%cap]==((BYTE*)packet)[j]);
        end=(start+47)%cap;CHECK(queue[5]==end);
        CHECK(queue[0]==original[0]&&queue[1]==original[1]&&queue[2]==original[2]&&queue[3]==original[3]);
        CHECK(((BYTE*)queue)[sizeof(queue)-1]==0xcc);
    }
    /* Free-space boundaries: there must be space for prefix and payload and one
       cursor position must remain distinguishable from an empty queue. */
    for(i=0;i<30000;i++) {
        w=(i*7919UL)%cap;r=(i*3571UL+13)%cap;
        init_queue(r,w);memcpy(original,queue,sizeof(queue));
        start=w+5;if(start>=cap)start=0;
        end=(start+47)%cap;
        expected=w>=r?(end>=w||end<r):(end>w&&end<r);
        ok=button_ring_write(queue,(BYTE*)packet,48);
        CHECK(ok==expected);
        if(!ok)CHECK(!memcmp(original,queue,sizeof(queue)));
    }
    init_queue(0,0);queue[1]=2;memcpy(original,queue,sizeof(queue));
    CHECK(!button_ring_write(queue,(BYTE*)packet,48)&&!memcmp(original,queue,sizeof(queue)));
    init_queue(0,cap);CHECK(!button_ring_layout(queue));
    init_queue(0,0);CHECK(!button_ring_write(queue,(BYTE*)packet,0));
    CHECK(!button_ring_write(queue,(BYTE*)packet,49));
    button_packet(packet,1,2,0);CHECK(packet[8]==0&&packet[7]==2);
}
static void lifecycle_tests(void) {
    reset();CHECK(native_button(200,1)==0&&submit_calls==0&&trace_calls==0&&close_calls==2);
    reset();CHECK(native_button(200,0)==0&&submit_calls==4&&release_calls==2);
    CHECK(release_tick-press_tick==200&&clock_tick==300&&mutex_released==1);
    reset();clock_tick=0xfffffff0UL;CHECK(native_button(200,0)==0&&release_tick-press_tick==200);
    reset();CHECK(native_button(1,0)==0&&release_tick-press_tick==1);
    reset();CHECK(native_button(10000,0)==0&&release_tick-press_tick==10000);
    reset();press_fail=1;CHECK(native_button(200,0)==4&&release_calls==2&&clock_tick==100);
    reset();press_fail=2;CHECK(native_button(200,0)==4&&release_calls==2);
    reset();release_fail=1;CHECK(native_button(200,0)==4&&release_calls>2&&close_calls==2);
    reset();empty_fail=1;CHECK(native_button(200,0)==4&&submit_calls==0);
    reset();receiver_count=0;CHECK(native_button(200,0)==3&&submit_calls==0&&mutex_released==1);
    reset();guard_busy=1;CHECK(native_button(200,0)==4&&submit_calls==0&&mutex_released==0);
    reset();guard_abandoned=1;CHECK(native_button(200,0)==4&&submit_calls==0&&mutex_released==1);
}
int main(void) {
    wire_tests();lifecycle_tests();printf("BUTTON_HOST_TESTS checks=%d failures=%d\n",checks,failures);
    return failures?1:0;
}
