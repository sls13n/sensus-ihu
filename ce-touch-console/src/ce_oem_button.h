/* Verified CE7 OEM remote-control event and NProcMsgSender wire format. */
#define MAX_BUTTON_RECEIVERS 8
typedef struct ButtonQueue {
    HANDLE map,mutex,event;
    DWORD *base,owner;
    int pressed;
    wchar_t name[32];
} ButtonQueue;

static int button_ring_layout(const DWORD *base) {
    return base[0]==0x503c&&base[1]==1&&base[2]==0x5034&&
           base[3]==0x5021&&base[4]<base[3]&&base[5]<base[3];
}
static void button_packet(DWORD *packet,DWORD sender,DWORD tick,DWORD key) {
    memset(packet,0,48);
    /* Async function 0; event 0x20; NRmtCtlHandler unpacker 8. */
    packet[2]=sender;packet[5]=0x20;packet[6]=8;
    packet[7]=tick;packet[8]=key;
    /* The OEM packer reserves 20 bytes but writes only tick/key/value. */
}
static int button_ring_write(DWORD *base,const BYTE *packet,DWORD length) {
    DWORD cap,r,w,start,end,remaining,i;BYTE *data;
    if(!button_ring_layout(base)||!length||length>48)return 0;
    cap=base[3];r=base[4];w=base[5];start=w+5;end=start+length-1;
    remaining=0;
    if(end>=cap) {
        if(r>w)return 0;
        if(start<cap)remaining=cap-start;
        end=length-remaining-1;
        if(end>=r)return 0;
    }else if(w<r&&end>=r)return 0;
    data=(BYTE*)(base+6);
    /* Native length prefixes are contiguous, including the reserved tail bytes. */
    for(i=0;i<4;i++)data[w+1+i]=(BYTE)(length>>(8*i));
    if(start+length<=cap)memcpy(data+start,packet,length);
    else {
        if(remaining)memcpy(data+start,packet,remaining);
        memcpy(data,packet+remaining,length-remaining);
    }
    base[5]=end;return 1;
}
static int button_memory(DWORD owner,DWORD address,void *buffer,DWORD size) {
    DWORD got=0;
    return Toolhelp32ReadProcessMemory(owner,(LPCVOID)address,buffer,size,&got)&&got==size;
}
static int verify_button_abi(DWORD owner) {
    static const struct {const wchar_t *name;DWORD base,size;} modules[]={
        {L"NDeviceLib.dll",0x42600000UL,0x1f9000UL},
        {L"NEventBaseLib.dll",0x42800000UL,0x1e000UL},
        {L"NStandardLib.dll",0x42820000UL,0x48000UL},
        {L"NSystemInfoLib.dll",0x428e0000UL,0x23000UL}
    };
    static const struct {DWORD address,size,hash;} fingerprints[]={
        {0x42655be0UL,64,0x8884dd93UL}, /* NRmtCtlEvent constructor: type 0x20. */
        {0x42655c64UL,164,0x32ea5c51UL}, /* Packer and 20-byte reservation. */
        {0x42808764UL,96,0x80eb2f3aUL}, /* Receiver dispatch by unpacker index. */
        {0x4280b048UL,64,0x7620b1a7UL}, /* NProcFuncStub envelope parser. */
        {0x4280b83cUL,64,0x1cc76cdcUL}, /* NProcFuncProxy async envelope. */
        {0x42834390UL,64,0xa8e65ccdUL} /* NProcMsgSender ring writer. */
    };
    HANDLE snapshot;MODULEENTRY32 module;DWORD found=0,i,j;BYTE code[164];
    snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPNOHEAPS,owner);
    if(snapshot==INVALID_HANDLE_VALUE)return 0;
    memset(&module,0,sizeof(module));module.dwSize=sizeof(module);
    if(Module32First(snapshot,&module))do {
        for(i=0;i<4;i++)if(!_wcsicmp(leaf(module.szExePath),modules[i].name)&&
            (DWORD)module.modBaseAddr==modules[i].base&&module.modBaseSize==modules[i].size)found|=1UL<<i;
    }while(Module32Next(snapshot,&module));
    CloseToolhelp32Snapshot(snapshot);
    if(found!=15)return 0;
    for(i=0;i<sizeof(fingerprints)/sizeof(fingerprints[0]);i++) {
        DWORD hash=2166136261UL;
        if(!button_memory(owner,fingerprints[i].address,code,fingerprints[i].size))return 0;
        for(j=0;j<fingerprints[i].size;j++)hash=(hash^code[j])*16777619UL;
        if(hash!=fingerprints[i].hash)return 0;
    }
    return 1;
}
static void close_button_queues(ButtonQueue *queues,int count) {
    int i;
    for(i=0;i<count;i++) {
        ButtonQueue *q=queues+i;
        if(q->base)UnmapViewOfFile(q->base);
        if(q->event)CloseHandle(q->event);
        if(q->mutex)CloseHandle(q->mutex);
        if(q->map)CloseHandle(q->map);
        memset(q,0,sizeof(*q));
    }
}
static int open_button_queue(ButtonQueue *q,DWORD owner,const wchar_t *target) {
    wchar_t object[96];DWORD err,wait;int valid;
    memset(q,0,sizeof(*q));q->owner=owner;
    wcscpy(q->name,target);
    wsprintf(object,L"NMSG_MEM_%s",target);SetLastError(0);
    q->map=CreateFileMapping(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,256,object);err=GetLastError();
    if(!q->map||err!=ERROR_ALREADY_EXISTS)goto fail;
    q->base=(DWORD*)MapViewOfFile(q->map,FILE_MAP_WRITE,0,0,0);
    if(!q->base)goto fail;
    wsprintf(object,L"NMSG_SYNC_%s",target);SetLastError(0);
    q->mutex=CreateMutex(NULL,FALSE,object);err=GetLastError();
    if(!q->mutex||err!=ERROR_ALREADY_EXISTS)goto fail;
    wsprintf(object,L"NMSG_WAIT_%s",target);SetLastError(0);
    q->event=CreateEvent(NULL,FALSE,FALSE,object);err=GetLastError();
    if(!q->event||err!=ERROR_ALREADY_EXISTS)goto fail;
    wait=WaitForSingleObject(q->mutex,100);
    if(wait!=WAIT_OBJECT_0){if(wait==WAIT_ABANDONED)ReleaseMutex(q->mutex);goto fail;}
    valid=button_ring_layout(q->base);ReleaseMutex(q->mutex);
    if(valid)return 1;
fail:
    close_button_queues(q,1);return 0;
}
static int find_button_receivers(ButtonQueue *queues) {
    HANDLE snapshot;PROCESSENTRY32 process;DWORD producer=0,route[2],i,j,seen=0;
    wchar_t names[32][32];int count=0,expected=0,valid=1;
    memset(queues,0,sizeof(*queues)*MAX_BUTTON_RECEIVERS);
    snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS|TH32CS_SNAPNOHEAPS,0);
    if(snapshot==INVALID_HANDLE_VALUE)return 0;
    memset(&process,0,sizeof(process));process.dwSize=sizeof(process);
    if(Process32First(snapshot,&process))do {
        if(!_wcsicmp(leaf(process.szExeFile),L"NEventWatcher.exe")) {
            if(producer){valid=0;break;}producer=process.th32ProcessID;
        }
    }while(Process32Next(snapshot,&process));
    if(!valid||!producer||!verify_button_abi(producer)||
       !button_memory(producer,0x428fe980UL,route,sizeof(route))||
       route[0]!=0x81||route[1]!=0x802||
       !button_memory(producer,0x428e4578UL,names,sizeof(names)))goto fail;
    for(i=0;i<32;i++)if(route[0]&(1UL<<i)) {
        expected++;
        for(j=0;j<32&&names[i][j];j++) {
            if(names[i][j]<32||names[i][j]>126)goto fail;
            if(names[i][j]>=L'a'&&names[i][j]<=L'z')names[i][j]-=L'a'-L'A';
        }
        if(!j||j==32)goto fail;
    }
    if(Process32First(snapshot,&process))do {
        for(i=0;i<32;i++)if((route[0]&(1UL<<i))&&
            !_wcsicmp(leaf(process.szExeFile),names[i])) {
            if((seen&(1UL<<i))||count>=MAX_BUTTON_RECEIVERS||!verify_button_abi(process.th32ProcessID)||
               !open_button_queue(queues+count,process.th32ProcessID,names[i]))goto fail;
            seen|=1UL<<i;count++;
        }
    }while(Process32Next(snapshot,&process));
    CloseToolhelp32Snapshot(snapshot);
    if(seen==route[0]&&count==expected&&count)return count;
    close_button_queues(queues,count);return 0;
fail:
    CloseToolhelp32Snapshot(snapshot);close_button_queues(queues,count);return 0;
}
static void button_trace(const wchar_t *stage,DWORD key) {
    wchar_t line[128];char text[128];
    wsprintf(line,L"[CE_OEM_BUTTON] %s tick=%lu key=%lu",stage,GetTickCount(),key);
    OutputDebugString(line);WideCharToMultiByte(CP_ACP,0,line,-1,text,sizeof(text),NULL,NULL);puts(text);
}
static int submit_button(ButtonQueue *q,DWORD key) {
    DWORD packet[12],wait=WaitForSingleObject(q->mutex,100);int written;
    if(wait!=WAIT_OBJECT_0){if(wait==WAIT_ABANDONED)ReleaseMutex(q->mutex);return 0;}
    button_packet(packet,GetCurrentProcessId(),GetTickCount(),key);
    written=button_ring_write(q->base,(BYTE*)packet,sizeof(packet));
    if(written&&key)q->pressed=1;
    ReleaseMutex(q->mutex);
    if(!written)return 0;
    /* Record a press before signaling: the receiver may drain it despite signal failure. */
    return SetEvent(q->event)!=0;
}
static int button_queues_empty(ButtonQueue *queues,int count,DWORD timeout) {
    DWORD start=GetTickCount();int i,empty;
    do {
        empty=1;
        for(i=0;i<count;i++) {
            ButtonQueue *q=queues+i;DWORD wait=WaitForSingleObject(q->mutex,100);
            if(wait!=WAIT_OBJECT_0){if(wait==WAIT_ABANDONED)ReleaseMutex(q->mutex);return 0;}
            if(!button_ring_layout(q->base)||q->base[4]!=q->base[5])empty=0;
            ReleaseMutex(q->mutex);
        }
        if(empty)return 1;Sleep(5);
    }while(GetTickCount()-start<timeout);
    return 0;
}
static int release_button(ButtonQueue *queues,int count) {
    int i,ok=1;
    for(i=0;i<count;i++)if(queues[i].pressed) {
        DWORD start=GetTickCount();int sent=0;
        do {
            if(submit_button(queues+i,0)){sent=1;queues[i].pressed=0;break;}
            Sleep(5);
        }while(GetTickCount()-start<500);
        if(!sent)ok=0;
    }
    return ok;
}
static int native_button(DWORD hold,int dry) {
    ButtonQueue queues[MAX_BUTTON_RECEIVERS];HANDLE guard;DWORD wait,start,elapsed;
    int count,i,ok=1,released,consumed;
    guard=CreateMutex(NULL,FALSE,L"CE_OEM_TOUCH_BUTTON_COMMAND");
    if(!guard)return 3;
    wait=WaitForSingleObject(guard,100);
    if(wait!=WAIT_OBJECT_0) {
        if(wait==WAIT_ABANDONED)ReleaseMutex(guard);
        CloseHandle(guard);puts("ERROR another button command is active or abandoned");return 4;
    }
    count=find_button_receivers(queues);
    if(!count) {
        ReleaseMutex(guard);CloseHandle(guard);
        puts("ERROR no complete verified native button route");return 3;
    }
    for(i=0;i<count;i++)printf("BUTTON_RECEIVER owner=%08lx name=%ls\n",queues[i].owner,queues[i].name);
    printf("NATIVE_BUTTON_TARGET key=19 action=home receivers=%d hold_ms=%lu\n",count,hold);
    if(dry)puts("NATIVE_BUTTON_PLAN press=19 release=0 injected=0");
    else if(!button_queues_empty(queues,count,500)) {
        puts("ERROR native button queue busy");ok=0;
    }else {
        button_trace(L"PRESS",19);start=GetTickCount();
        for(i=0;i<count;i++)if(!submit_button(queues+i,19))ok=0;
        if(ok)while((elapsed=GetTickCount()-start)<hold)Sleep(hold-elapsed);
        released=release_button(queues,count);
        button_trace(released?L"RELEASE":L"RELEASE_FAILED",0);
        consumed=button_queues_empty(queues,count,1000);
        if(!released||!consumed)ok=0;
        button_trace(ok?L"END_CONSUMED":L"END_FAILED",0);
        printf("NATIVE_BUTTON result=%d released=%d consumed=%d\n",ok,released,consumed);
    }
    close_button_queues(queues,count);ReleaseMutex(guard);CloseHandle(guard);
    return ok?0:4;
}
