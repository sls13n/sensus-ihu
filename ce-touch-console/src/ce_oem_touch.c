#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_DEPRECATE
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static const wchar_t *leaf(const wchar_t *p) {
    const wchar_t *q=wcsrchr(p,L'\\'); return q?q+1:p;
}
typedef struct TouchQueue {
    HANDLE map,mutex,event;
    DWORD *base,tid,owner,width,height,fresh;
    struct TouchQueue *next;
} TouchQueue;
#define MAX_TOUCH_RECEIVERS 8
static int verify_native_record_abi(TouchQueue *q);
/* Fixed layout of the verified live OEM record, containing no owning pointers. */
static void init_record(DWORD *frame) {
    DWORD i;
    memset(frame,0,476);
    frame[0]=0x426fd3d4UL;frame[1]=0x426fd3bcUL;
    for(i=3;i<13;i++)frame[i]=0xffffffffUL;
    for(i=0;i<10;i++) {
        frame[19+i*10]=0x426fd3c4UL;
        frame[20+i*10]=0xffffffffUL;
    }
}
/* A new queue contains zeroed storage until the first hardware touch. */
static int queue_geometry(const DWORD *base,DWORD *width,DWORD *height) {
    const DWORD *last;DWORD i;
    if(base[0]!=0x37dc||base[2]!=30||base[3]>=30||base[4]>=30||base[5]>1)return 0;
    last=base+6+((base[4]+29)%30)*119;
    if(last[0]==0x426fd3d4&&last[1]==0x426fd3bc&&last[19]==0x426fd3c4&&
       last[17]==768&&last[18]==1024) {
        *width=last[17];*height=last[18];return 1;
    }
    if(base[3]||base[4]||base[5]!=1)return 0;
    for(i=6;i<6+30*119;i++)if(base[i])return 0;
    *width=768;*height=1024;return 2;
}
static void cleanup_log(const wchar_t *stage,DWORD elapsed) {
    wchar_t line[160];char text[160];
    wsprintf(line,L"[CE_OEM_TOUCH] %s tick=%lu elapsed_ms=%lu",stage,GetTickCount(),elapsed);
    OutputDebugString(line);WideCharToMultiByte(CP_ACP,0,line,-1,text,sizeof(text),NULL,NULL);puts(text);
}
static void close_queue(TouchQueue *q) {
    while(q) {
        TouchQueue *next=q->next;
        if(q->base)UnmapViewOfFile(q->base);
        if(q->event)CloseHandle(q->event);
        if(q->mutex)CloseHandle(q->mutex);
        if(q->map)CloseHandle(q->map);
        memset(q,0,sizeof(*q));q=next;
    }
}
static int open_queue(DWORD tid,DWORD owner,TouchQueue *q) {
    wchar_t name[64];DWORD err,wait;int geometry;
    memset(q,0,sizeof(*q));q->tid=tid;q->owner=owner;
    wsprintf(name,L"TPDataSharedMem%lu",tid);SetLastError(0);
    q->map=CreateFileMapping(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,256,name);err=GetLastError();
    if(!q->map||err!=ERROR_ALREADY_EXISTS)goto fail;
    q->base=(DWORD*)MapViewOfFile(q->map,FILE_MAP_WRITE,0,0,0);
    if(!q->base)goto fail;
    wsprintf(name,L"TPDataSharedMemSync%lu",tid);SetLastError(0);
    q->mutex=CreateMutex(NULL,FALSE,name);err=GetLastError();
    if(!q->mutex||err!=ERROR_ALREADY_EXISTS)goto fail;
    wsprintf(name,L"TPDataSharedMemEv%lu",tid);SetLastError(0);
    q->event=CreateEvent(NULL,FALSE,FALSE,name);err=GetLastError();
    if(!q->event||err!=ERROR_ALREADY_EXISTS)goto fail;
    wait=WaitForSingleObject(q->mutex,100);
    if(wait!=WAIT_OBJECT_0){if(wait==WAIT_ABANDONED)ReleaseMutex(q->mutex);goto fail;}
    geometry=queue_geometry(q->base,&q->width,&q->height);
    ReleaseMutex(q->mutex);
    if(!geometry)goto fail;
    q->fresh=geometry==2;
    /* Fresh storage has no record fingerprint; verify the receiver's ROM ABI instead. */
    if(q->fresh&&!verify_native_record_abi(q))goto fail;
    return 1;
fail:
    close_queue(q);return 0;
}
static int find_receivers(TouchQueue *q) {
    HANDLE s;THREADENTRY32 t;
    int count=0,overflow=0,i;TouchQueue candidate;
    static TouchQueue peers[MAX_TOUCH_RECEIVERS-1];
    memset(peers,0,sizeof(peers));
    s=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD|TH32CS_SNAPNOHEAPS,0);
    if(s==INVALID_HANDLE_VALUE)return 0;
    memset(&t,0,sizeof(t));t.dwSize=sizeof(t);
    if(Thread32First(s,&t))do {
        /* Physical input is delivered to every registered receiver, including projection. */
        if(open_queue(t.th32ThreadID,t.th32OwnerProcessID,&candidate)) {
            if(!verify_native_record_abi(&candidate)){close_queue(&candidate);continue;}
            if(!count){*q=candidate;count++;}
            else if(count<MAX_TOUCH_RECEIVERS)peers[count++-1]=candidate;
            else {overflow=1;close_queue(&candidate);}
        }
    }while(Thread32Next(s,&t));
    CloseToolhelp32Snapshot(s);
    if(!count||overflow) {
        if(count)close_queue(q);
        for(i=0;i<count-1;i++)close_queue(peers+i);
        if(overflow)puts("ERROR too many native touch receivers");
        return 0;
    }
    for(i=0;i<count-1;i++)peers[i].next=i+1<count-1?peers+i+1:NULL;
    q->next=count>1?peers:NULL;return 1;
}
static void announce_receivers(TouchQueue *q) {
    DWORD count=0;
    for(;q;q=q->next) {
        count++;
        printf("NATIVE_RECEIVER owner=%08lx tid=%08lx width=%lu height=%lu fresh=%lu\n",
               q->owner,q->tid,q->width,q->height,q->fresh);
        if(q->fresh)puts("NATIVE_BOOTSTRAP virgin_queue=1 firmware_verified=1 geometry=768x1024");
    }
    printf("NATIVE_RECEIVERS count=%lu\n",count);
}
static void trace(const wchar_t *stage,TouchQueue *q,DWORD x,DWORD y,DWORD active) {
    wchar_t msg[192];char text[192];
    for(;q;q=q->next) {
        wsprintf(msg,L"[CE_OEM_TOUCH] %s tick=%lu owner=%08lx tid=%08lx x=%lu y=%lu active=%lu",stage,GetTickCount(),q->owner,q->tid,x,y,active);
        OutputDebugString(msg);WideCharToMultiByte(CP_ACP,0,msg,-1,text,sizeof(text),NULL,NULL);puts(text);
    }
}
static int submit_one(TouchQueue *q,DWORD *frame) {
    DWORD w,wait=WaitForSingleObject(q->mutex,100);
    if(wait!=WAIT_OBJECT_0){if(wait==WAIT_ABANDONED)ReleaseMutex(q->mutex);return 0;}
    if(q->base[0]!=0x37dc||q->base[2]!=30||q->base[3]>=30||q->base[4]>=30||q->base[5]>1||
       (q->base[3]==q->base[4]&&!q->base[5])) {ReleaseMutex(q->mutex);return 0;}
    w=q->base[4];memcpy(q->base+6+w*119,frame,476);
    q->base[4]=(w+1)%30;q->base[5]=0;
    ReleaseMutex(q->mutex);return SetEvent(q->event)!=0;
}
static int submit_frame(TouchQueue *q,DWORD *frame) {
    int ok=1;
    for(;q;q=q->next)if(!submit_one(q,frame))ok=0;
    return ok;
}
static int submit_release(TouchQueue *q,DWORD *frame) {
    DWORD start=GetTickCount();int ok=1;
    for(;q;q=q->next) {
        int submitted=0;
        do {
            frame[16]=GetTickCount()&0xffffUL;
            if(submit_one(q,frame)){submitted=1;break;}
            Sleep(5);
        }while(GetTickCount()-start<500);
        if(!submitted)ok=0;
    }
    return ok;
}
static int await_empty(TouchQueue *q,DWORD timeout) {
    DWORD start=GetTickCount();
    do {
        TouchQueue *p;int empty=1;
        for(p=q;p;p=p->next) {
            DWORD wait=WaitForSingleObject(p->mutex,100);
            if(wait==WAIT_OBJECT_0) {
                if(p->base[5]!=1||p->base[3]!=p->base[4])empty=0;
                ReleaseMutex(p->mutex);
            }else {
                if(wait==WAIT_ABANDONED)ReleaseMutex(p->mutex);
                return 0;
            }
        }
        if(empty)return 1;Sleep(5);
    }while(GetTickCount()-start<timeout);return 0;
}
static int contacts_idle(TouchQueue *q) {
    for(;q;q=q->next) {
        DWORD *last,wait=WaitForSingleObject(q->mutex,100);int idle;
        if(wait!=WAIT_OBJECT_0){if(wait==WAIT_ABANDONED)ReleaseMutex(q->mutex);return 0;}
        last=q->base+6+((q->base[4]+29)%30)*119;
        idle=last[15]==0;ReleaseMutex(q->mutex);
        if(!idle)return 0;
    }
    return 1;
}
static int verify_native_record_abi(TouchQueue *q) {
    HANDLE s;MODULEENTRY32 m;BYTE code[64];DWORD i,got=0,fnv=2166136261UL;int found=0;
    /* Inspect the receiver's loaded ROM module; don't load SDK services here. */
    s=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPNOHEAPS,q->owner);
    if(s==INVALID_HANDLE_VALUE)return 0;
    memset(&m,0,sizeof(m));m.dwSize=sizeof(m);
    if(Module32First(s,&m))do {
        if(!_wcsicmp(leaf(m.szExePath),L"NDeviceLib.dll")&&
           (DWORD)m.modBaseAddr==0x42600000UL&&m.modBaseSize==0x001f9000UL)found++;
    }while(Module32Next(s,&m));
    CloseToolhelp32Snapshot(s);
    if(found!=1||!Toolhelp32ReadProcessMemory(q->owner,(LPCVOID)0x42658c14UL,code,sizeof(code),&got)||got!=sizeof(code))return 0;
    for(i=0;i<sizeof(code);i++)fnv=(fnv^code[i])*16777619UL;
    if(fnv!=0x82fe3762UL){printf("ERROR constructor fingerprint=%08lx\n",fnv);return 0;}
    return 1;
}
static int native_tap(const char *position,DWORD x,DWORD y,DWORD hold,int dry) {
    TouchQueue q;DWORD frame[119],start,cleanup_start;
    int ok=1,pressed=0;
    memset(&q,0,sizeof(q));
    if(!find_receivers(&q)){puts("ERROR no verified native touch receivers available");return 3;}
    announce_receivers(&q);
    if(!strcmp(position,"center")){x=(q.width-1)/2;y=(q.height-1)/2;}
    printf("NATIVE_TARGET owner=%08lx tid=%08lx width=%lu height=%lu position=%s hold_ms=%lu\n",q.owner,q.tid,q.width,q.height,position,hold);
    if(x>=q.width||y>=q.height){close_queue(&q);puts("ERROR coordinate outside native geometry");return 2;}
    if(dry){printf("NATIVE_PLAN contact=1 x=%lu y=%lu hold_ms=%lu confidence=100 frames_10ms=1 injected=0\n",x,y,hold);close_queue(&q);return 0;}
    if(!await_empty(&q,500)){puts("ERROR native queue busy");close_queue(&q);return 4;}
    if(!contacts_idle(&q)){puts("ERROR physical contact still present or receiver locked");close_queue(&q);return 4;}
    init_record(frame);
    frame[15]=1;frame[17]=q.width;frame[18]=q.height;
    frame[20]=1;frame[21]=1;frame[22]=x;frame[23]=y;frame[24]=x;frame[25]=y;
    frame[26]=13;frame[27]=21;frame[28]=100;
    trace(L"BEGIN",&q,x,y,1);start=GetTickCount();
    do {
        frame[16]=GetTickCount()&0xffffUL;
        /* A frame might be queued even if signaling subsequently fails. */
        pressed=1;
        if(!submit_frame(&q,frame)){ok=0;break;}
        Sleep(10);
    }while(GetTickCount()-start<hold);
    frame[21]=0;frame[16]=GetTickCount()&0xffffUL;
    if(pressed&&!submit_release(&q,frame))ok=0;
    trace(L"RELEASE",&q,x,y,0);Sleep(10);
    /* Hardware ends with a newly initialized zero-contact record. */
    init_record(frame);
    frame[17]=q.width;frame[18]=q.height;frame[16]=GetTickCount()&0xffffUL;
    if(pressed&&!submit_release(&q,frame))ok=0;
    if(!await_empty(&q,1000))ok=0;
    trace(ok?L"END_CONSUMED":L"END_FAILED",&q,x,y,0);
    printf("NATIVE_TAP result=%d consumed=%d\n",ok,ok);
    cleanup_start=GetTickCount();close_queue(&q);
    cleanup_log(L"CLEANUP_DONE",GetTickCount()-cleanup_start);return ok?0:4;
}
static void contact_position(DWORD *frame,DWORD x,DWORD y) {
    frame[22]=x;frame[23]=y;frame[24]=x;frame[25]=y;
}
static int hold_contact(TouchQueue *q,DWORD *frame,DWORD duration) {
    DWORD start=GetTickCount(),elapsed,remaining;
    while((elapsed=GetTickCount()-start)<duration) {
        remaining=duration-elapsed;Sleep(remaining<10?remaining:10);
        if(GetTickCount()-start>=duration)break;
        frame[16]=GetTickCount()&0xffffUL;
        if(!submit_frame(q,frame))return 0;
    }
    return 1;
}
static int native_slide(DWORD x1,DWORD y1,DWORD x2,DWORD y2,DWORD duration,
                        DWORD before,DWORD after,int dry) {
    TouchQueue q;DWORD frame[119],start,elapsed,remaining,cleanup_start;
    DWORD x=x1,y=y1;int ok=1,pressed=0,consumed;
    memset(&q,0,sizeof(q));
    if(!find_receivers(&q)){puts("ERROR no verified native touch receivers available");return 3;}
    announce_receivers(&q);
    printf("NATIVE_TARGET owner=%08lx tid=%08lx width=%lu height=%lu gesture=slide "
           "x1=%lu y1=%lu x2=%lu y2=%lu duration_ms=%lu hold_before_ms=%lu hold_after_ms=%lu\n",
           q.owner,q.tid,q.width,q.height,x1,y1,x2,y2,duration,before,after);
    if(x1>=q.width||x2>=q.width||y1>=q.height||y2>=q.height) {
        close_queue(&q);puts("ERROR coordinate outside native geometry");return 2;
    }
    if(dry) {
        printf("NATIVE_PLAN contact=1 active_during_move=1 interpolation=linear "
               "frame_interval_ms=10 total_ms=%lu injected=0\n",before+duration+after);
        close_queue(&q);return 0;
    }
    if(!await_empty(&q,500)){puts("ERROR native queue busy");close_queue(&q);return 4;}
    if(!contacts_idle(&q)){puts("ERROR physical contact still present or receiver locked");close_queue(&q);return 4;}
    init_record(frame);
    frame[15]=1;frame[17]=q.width;frame[18]=q.height;
    frame[20]=1;frame[21]=1;contact_position(frame,x,y);
    frame[26]=13;frame[27]=21;frame[28]=100;
    trace(L"SLIDE_BEGIN",&q,x,y,1);frame[16]=GetTickCount()&0xffffUL;
    /* A frame might be queued even if signaling subsequently fails. */
    pressed=1;ok=submit_frame(&q,frame);
    if(ok)ok=hold_contact(&q,frame,before);
    if(ok) {
        trace(L"MOVE_BEGIN",&q,x,y,1);start=GetTickCount();
        for(;;) {
            elapsed=GetTickCount()-start;if(elapsed>duration)elapsed=duration;
            /* Signed deltas preserve upward/leftward motion. Bounds keep products in LONG. */
            x=(DWORD)((LONG)x1+((LONG)x2-(LONG)x1)*(LONG)elapsed/(LONG)duration);
            y=(DWORD)((LONG)y1+((LONG)y2-(LONG)y1)*(LONG)elapsed/(LONG)duration);
            contact_position(frame,x,y);frame[16]=GetTickCount()&0xffffUL;
            if(!submit_frame(&q,frame)){ok=0;break;}
            if(elapsed==duration)break;
            remaining=duration-elapsed;Sleep(remaining<10?remaining:10);
        }
        if(ok) {
            trace(L"MOVE_END",&q,x,y,1);
            ok=hold_contact(&q,frame,after);
        }
    }
    /* On failure, release at the last attempted point instead of jumping to the endpoint. */
    frame[21]=0;
    if(pressed&&!submit_release(&q,frame))ok=0;
    trace(L"RELEASE",&q,x,y,0);Sleep(10);
    init_record(frame);frame[17]=q.width;frame[18]=q.height;
    if(pressed&&!submit_release(&q,frame))ok=0;
    consumed=await_empty(&q,1000);if(!consumed)ok=0;
    trace(ok?L"END_CONSUMED":L"END_FAILED",&q,x,y,0);
    printf("NATIVE_SLIDE result=%d consumed=%d\n",ok,consumed);
    cleanup_start=GetTickCount();close_queue(&q);
    cleanup_log(L"CLEANUP_DONE",GetTickCount()-cleanup_start);return ok?0:4;
}
#include "ce_oem_button.h"
static int uint_arg(const char *s,DWORD max,DWORD *out) {
    DWORD n=0;const char *p;
    if(!s||!*s)return 0;
    for(p=s;*p;p++) {
        DWORD d;
        if(*p<'0'||*p>'9')return 0;d=(DWORD)(*p-'0');
        if(n>max/10||(n==max/10&&d>max%10))return 0;n=n*10+d;
    }
    *out=n;return 1;
}
int main(int argc,char **argv) {
    if(argc>=2&&!strcmp(argv[1],"button")) {
        DWORD hold=200;
        int dry=!strcmp(argv[argc-1],"--dry-run"),n=argc-dry;
        if(n==2||(n==3&&uint_arg(argv[2],10000,&hold)&&hold>=1))
            return native_button(hold,dry);
    }
    if(argc>=2&&!strcmp(argv[1],"tap-center")) {
        DWORD hold=120;
        int dry=!strcmp(argv[argc-1],"--dry-run"),n=argc-dry;
        if((n==2||(n==3&&uint_arg(argv[2],10000,&hold)&&hold>=1)))
            return native_tap("center",0,0,hold,dry);
    }
    if(argc>=4&&!strcmp(argv[1],"tap")) {
        DWORD x,y,hold=120;
        int dry=!strcmp(argv[argc-1],"--dry-run"),n=argc-dry;
        if((n==4||(n==5&&uint_arg(argv[4],10000,&hold)&&hold>=1))&&
           uint_arg(argv[2],767,&x)&&uint_arg(argv[3],1023,&y))
            return native_tap("pixel",x,y,hold,dry);
    }
    if(argc>=6&&!strcmp(argv[1],"slide")) {
        DWORD x1=0,y1=0,x2=0,y2=0,duration=500,before=0,after=0;
        int i=6,dry=0,seen_before=0,seen_after=0,valid;
        valid=uint_arg(argv[2],767,&x1)&&uint_arg(argv[3],1023,&y1)&&
              uint_arg(argv[4],767,&x2)&&uint_arg(argv[5],1023,&y2);
        if(i<argc&&argv[i][0]!='-') {
            if(!uint_arg(argv[i],10000,&duration)||duration<1)valid=0;i++;
        }
        while(valid&&i<argc) {
            if(!strcmp(argv[i],"--dry-run")&&!dry){dry=1;i++;}
            else if(!strcmp(argv[i],"--hold-before")&&!seen_before&&i+1<argc) {
                valid=uint_arg(argv[i+1],10000,&before);seen_before=1;i+=2;
            }
            else if(!strcmp(argv[i],"--hold-after")&&!seen_after&&i+1<argc) {
                valid=uint_arg(argv[i+1],10000,&after);seen_after=1;i+=2;
            }
            else valid=0;
        }
        if(valid)return native_slide(x1,y1,x2,y2,duration,before,after,dry);
    }
    puts("ce-oem-touch.exe button [hold_ms] [--dry-run]\n"
         "ce-oem-touch.exe tap-center [hold_ms] [--dry-run]\n"
         "ce-oem-touch.exe tap X Y [hold_ms] [--dry-run]\n"
         "ce-oem-touch.exe slide X1 Y1 X2 Y2 [duration_ms] [--hold-before MS] [--hold-after MS] [--dry-run]\n"
         "Native screen coordinates: width 768, height 1024.\n"
         "Button hold: 1..10000 ms; default 200 ms.\n"
         "Tap hold: 1..10000 ms; default 120 ms.\n"
         "Slide duration: 1..10000 ms; default 500 ms. Optional holds: 0..10000 ms; default 0 ms.");return 2;
}
