/* USB99: Diag88 client, AOA handshake (USB98) and an accessory client that
 * sends the Android Auto VERSION_REQUEST over bulk, all from queue-2 tasks. */
#define N57_MODEL_ONLY 1
#include <windows.h>
#include "capture12.h"
#include "diag103_path.h"
#ifdef IX35_CARLINK_PIPE_TEST
#include "carlink_usb.h"
#endif
#ifdef IX35_CARLINK_EXCHANGE
#include "carlink_exchange.h"
#endif
#include "n39_snapshot.c"
#include "n51_view.c"
#include "rom_hashes.h"
HMODULE LoadKernelLibrary(const WCHAR*);
/* Not in the CE5 SDK import library: resolved from coredll at CAP_Init. */
typedef BOOL (*HY_COPY)(void*,const void*,DWORD);typedef DWORD (*HY_TID)(HANDLE);
typedef void (*HY_CRF)(void*,DWORD,DWORD);static HY_CRF hy_crf;
static volatile DWORD crf_mode,crf_checked,crf_stale,crf_late,crf_flushes,crf_stale_len,pool_mode;
static DWORD dsum(const BYTE*p,DWORD n){DWORD s=0x12345UL,i;for(i=0;i<n;i++)s=((s<<5)|(s>>27))^p[i];return s;}
static HY_COPY hy_copy;static HY_TID hy_tid;
static BOOL hy_safe_copy(void*d,const void*s,DWORD n){return hy_copy&&hy_copy(d,s,n);}
#define CeSafeCopyMemory hy_safe_copy
#define ILCX(p,x,c) InterlockedCompareExchange((LONG*)(p),(x),(c))
static void other_note(DWORD node);
typedef DWORD (*REGISTER)(DWORD,const DWORD*,const BYTE*,DWORD,DWORD*);
typedef void (*UNREGISTER)(DWORD);
static DWORD observer_probe(DWORD);
#ifdef N57_MODEL_ONLY
#include "n49_match.c"
#include "n50_lifecycle.c"
#include "n52_commit.c"
#include "n55_candidate.c"
/* Namespace private helpers in this single-TU CE build. */
#define rd p77_rd
#define ptr p77_ptr
#define eq p77_eq
#define one p77_one
#include "preflight103.c"
#undef rd
#undef ptr
#undef eq
#undef one
static N50 model_lifecycle;
static volatile LONG probe_calls,attach_calls,gate_misses;
static DWORD probe_reason[N55_REASON_COUNT],attach_reason[N55_REASON_COUNT];
static N55_DIAG last_probe,last_attach;
static void record_diag(N55_DIAG*d,DWORD*counts,N55_DIAG*last){
 DWORD i;BYTE*o=(BYTE*)last,*p=(BYTE*)d;
 if(d->reason<N55_REASON_COUNT)counts[d->reason]++;
 if(d->vid&&d->ifnum!=0xffffffffUL&&(d->reason==14||last->reason!=14||d->vid!=last->vid||d->pid!=last->pid)){for(i=0;i<sizeof(*d);i++)o[i]=p[i];}
}
/* Sticky after native REGISTER is attempted: never unregister or free. */
static DWORD session_retained,session_halted;
/* Independent of the native semaphore. Never wait inside a callback.
 * Loss of a detach notification is a sticky diagnostic fault, not success.
 * Close/powerdown may revoke admission even while an IOCTL holds control. */
static volatile LONG model_gate,model_fault,model_revoked;
static BOOL model_enter(void){return ILCX(&model_gate,1,0)==0;}
static void model_leave(void){ILCX(&model_gate,0,1);}
static BOOL model_is_revoked(void){return ILCX(&model_revoked,1,1)==1;}
static BOOL model_is_faulted(void){return ILCX(&model_fault,1,1)==1;}
static void model_revoke(void){ILCX(&model_revoked,1,0);}
static void model_fail(void){ILCX(&model_fault,1,0);model_revoke();}
static DWORD model_probe(DWORD);
static DWORD model_attach(DWORD);
static DWORD model_detach(DWORD);
static const DWORD ops[9]={(DWORD)&model_probe,(DWORD)&model_attach,(DWORD)&model_detach,0,0,0,0,0,0};
static const BYTE observer_name[]="hy_model_client";
#else
static const DWORD ops[9]={(DWORD)&observer_probe,0,0,0,0,0,0,0,0};
static const BYTE observer_name[]="hy_diag_observer";
#endif
typedef struct {CAP_REPORT r;volatile LONG enabled,ring_busy,seen,dropped;CAP_PROFILE scratch;} STATE;
static STATE *state;static HMODULE instance;
static volatile LONG control,active_callbacks;
/* Sticky failure: no further native list operations or freeing resources after
 * a failed release of the stack semaphore. Protected by control, never reset
 * within a loaded image. Does not prove native callback serialization. */
static DWORD stack_poisoned;
static BOOL allowed(DWORD p,DWORD n){return p>=0xc0000000UL&&p<0xf0000000UL&&n<=0x1000&&p+n>=p&&p+n<=0xf0000000UL;}
static BOOL rd(DWORD p,void*out,DWORD n){return allowed(p,n)&&CeSafeCopyMemory(out,(const void*)p,n);}
static uint32_t ep_read(void*ctx,uint32_t a,void*out,uint32_t n){(void)ctx;return rd(a,out,n);}
static void zero(void*p,DWORD n){DWORD i;BYTE*b=(BYTE*)p;for(i=0;i<n;i++)b[i]=0;}
static BOOL equal_bytes(const BYTE*a,const BYTE*b,DWORD n){DWORD i;for(i=0;i<n;i++)if(a[i]!=b[i])return FALSE;return TRUE;}
static void config_profile(STATE*s,CAP_EVENT*e){
 DWORD ptr,cfg,i,n;BYTE head[9];CAP_PROFILE*t=&s->scratch,*saved;
 ptr=e->ivars[6];if(!ptr||ptr>0xffffffabUL)return;
 if(!rd(ptr+0x54,&cfg,4)){e->flags|=64;s->r.profile_drops++;return;}
 if(!cfg)return; /* Not cached yet at this selection stage. */
 zero(t,sizeof(*t));t->first_tick=t->last_tick=e->tick;t->observations=1;t->node=e->node;t->usb=ptr;t->config_ptr=cfg;
 for(i=0;i<20;i++)t->device[i]=e->device[i];
 if(!rd(cfg,head,9)){e->flags|=64;s->r.profile_drops++;return;}
 t->total=(DWORD)head[2]|((DWORD)head[3]<<8);
 if(head[0]<9||head[1]!=2||t->total<9||t->total>4096){
  t->flags=16;t->copied=9;for(i=0;i<9;i++)t->config[i]=head[i];
 }else{
  t->flags=1;n=t->total;if(n>CAP_CONFIG_MAX){n=CAP_CONFIG_MAX;t->flags|=4;}else t->flags|=2;
  if(!rd(cfg,t->config,n)){t->flags|=8;t->copied=0;e->flags|=64;s->r.profile_drops++;}
  else{t->copied=n;if(!equal_bytes(head,t->config,9)){t->flags|=16;t->flags&=~2UL;s->r.profile_drops++;}}
 }
 for(i=0;i<s->r.profiles;i++){
  saved=&s->r.profile[i];
  if(saved->total==t->total&&saved->copied==t->copied&&saved->flags==t->flags&&equal_bytes(saved->device,t->device,18)&&equal_bytes(saved->config,t->config,t->copied)){
   saved->observations++;saved->last_tick=t->last_tick;return;
  }
 }
 if(s->r.profiles>=CAP_PROFILE_MAX){s->r.profile_drops++;e->flags|=64;return;}
 saved=&s->r.profile[s->r.profiles++];
 /* Both addresses are our allocated memory, not USBware-owned objects. */
 for(i=0;i<sizeof(*t);i++)((BYTE*)saved)[i]=((BYTE*)t)[i];
}
static DWORD observer_probe(DWORD node){
 STATE*s;CAP_EVENT*e;DWORD ptr;
 InterlockedIncrement((LONG*)&active_callbacks);s=state;
 if(!s||!s->enabled)goto done;
 InterlockedIncrement((LONG*)&s->seen);
 if(ILCX(&s->ring_busy,1,0)){InterlockedIncrement((LONG*)&s->dropped);goto done;}
 if(s->r.events>=CAP_MAX){InterlockedIncrement((LONG*)&s->dropped);goto unlock;}
 e=&s->r.event[s->r.events++];zero(e,sizeof(*e));e->tick=GetTickCount();e->node=node;
 if(!rd(node,e->raw,68)){e->flags|=32;goto unlock;}e->flags|=1;
 if(e->raw[6]!=1||!e->raw[9]||(e->raw[9]&3))goto unlock;
 if(!rd(e->raw[9],e->ivars,48)){e->flags|=32;goto unlock;}e->flags|=2;
 ptr=e->ivars[6];
 if(ptr&&!(ptr&3)&&ptr<=0xffffffbfUL){
  if(rd(ptr+0x40,e->device,18)){
   e->flags|=4;
   if(e->device[0]==18&&e->device[1]==1&&e->ivars[3]<=65535&&e->ivars[4]<=65535&&
      e->ivars[3]==(DWORD)(e->device[8]|((DWORD)e->device[9]<<8))&&
      e->ivars[4]==(DWORD)(e->device[10]|((DWORD)e->device[11]<<8)))e->flags|=8;
  }else e->flags|=32;
 }
 /* Original interface descriptor getter eaa0 returns *(interface+8). */
 if(e->flags&8){
  config_profile(s,e);
  if(e->ivars[3]==0x2717&&e->ivars[4]==0xff48){
   DWORD k=s->r.events-1;N39_READER reader={0,ep_read};BYTE check[18];N39_SNAPSHOT snap;
   s->r.ep0[k].status=1;
   if(rd(e->ivars[6]+0x40,check,18)&&equal_bytes(check,e->device,18)&&
      N39_Capture(&reader,e->ivars[6],&snap)&&
      rd(e->ivars[6]+0x40,check,18)&&equal_bytes(check,e->device,18)){
    {DWORD j;BYTE*dst=(BYTE*)&s->r.ep0[k].snap;const BYTE*src=(const BYTE*)&snap;for(j=0;j<sizeof(snap);j++)dst[j]=src[j];}s->r.ep0[k].status=2;
   }
  }
 }
 ptr=e->ivars[7];
 if(ptr&&!(ptr&3)&&ptr<=0xfffffff7UL){
  if(rd(ptr+8,&ptr,4)&&rd(ptr,e->interface,9)){
   if(e->interface[0]>=9&&e->interface[1]==4)e->flags|=16;
  }else e->flags|=32;
 }
 unlock:ILCX(&s->ring_busy,0,1);
 done:InterlockedDecrement((LONG*)&active_callbacks);return 0; /* NEVER claims a device. */
}
/* CRC-32 (nibble table) and FNV-1a of a ROM range; FALSE = unreadable. */
static BOOL rom_hash(DWORD base,const ROM_HASH*h,BOOL*ok){
 static const DWORD t[16]={0,0x1db71064UL,0x3b6e20c8UL,0x26d930acUL,0x76dc4190UL,0x6b6b51f4UL,0x4db26158UL,0x5005713cUL,
  0xedb88320UL,0xf00f9344UL,0xd6d6a3e8UL,0xcb61b38cUL,0x9b64c2b0UL,0x86d3d2d4UL,0xa00ae278UL,0xbdbdf21cUL};
 BYTE block[64];DWORD i,k,n,c=0xffffffffUL,f=0x811c9dc5UL;
 for(i=0;i<h->size;i+=n){n=h->size-i;if(n>sizeof(block))n=sizeof(block);if(!rd(base+h->rva+i,block,n))return FALSE;
  for(k=0;k<n;k++){c^=block[k];c=(c>>4)^t[c&15];c=(c>>4)^t[c&15];f=(f^block[k])*0x01000193UL;}}
 *ok=(c^0xffffffffUL)==h->crc&&f==h->fnv;return TRUE;
}
static BOOL verify(STATE*s){
 HMODULE module;DWORD i;BOOL ok;
 s->r.status=100;
 s->r.aoa.gate_ranges=s->r.aoa.gate_bytes=s->r.aoa.gate_rva=0;
 if(s->r.driver_code<0x80000000UL)return FALSE;
 module=GetModuleHandleW(L"USBware.dll");s->r.module_handle=(DWORD)module;
 if(!module)return FALSE;
 s->r.export_address=(DWORD)GetProcAddressW(module,L"UWD_IOControl");
 if(s->r.export_address!=0xc0942dd8UL)return FALSE;
 s->r.base=0xc0940000UL;s->r.signature_count=0;
 for(i=0;i<sizeof(signatures)/sizeof(signatures[0]);i++){
  if(!rom_hash(s->r.base,&signatures[i],&ok)){s->r.status=101;return FALSE;}
  if(!ok){s->r.status=102;return FALSE;}s->r.signature_count++;
 }
 for(i=0;i<sizeof(ranges97)/sizeof(ranges97[0]);i++){
  s->r.aoa.gate_rva=ranges97[i].rva;
  if(!rom_hash(s->r.base,&ranges97[i],&ok)){s->r.status=101;return FALSE;}
  if(!ok){s->r.status=108;return FALSE;}s->r.aoa.gate_bytes+=ranges97[i].size;s->r.aoa.gate_ranges++;
 }
 s->r.aoa.gate_rva=0;
 s->r.list_address=0xc0980be8UL;s->r.sem_address=0xc0980bd4UL;
 if(!rd(s->r.sem_address,&s->r.semaphore,4)||!s->r.semaphore){s->r.status=103;return FALSE;}
 s->r.register_code=0xc094c080UL;s->r.unregister_code=0xc094ba40UL;return TRUE;
}
static BOOL lock_stack(STATE*s,DWORD status){
 s->r.last_wait=WaitForSingleObject((HANDLE)s->r.semaphore,2000);
 if(s->r.last_wait!=0){s->r.last_error=s->r.last_wait==0xffffffffUL?GetLastError():0;s->r.status=status;return FALSE;}return TRUE;
}
static BOOL unlock_stack(STATE*s){
 if(!ReleaseSemaphore((HANDLE)s->r.semaphore,1,NULL)){stack_poisoned=1;s->enabled=0;s->r.last_error=GetLastError();s->r.status=123;return FALSE;}return TRUE;
}
/* 0=found, 1=absent, 2=unreadable/cyclic/too long. Caller holds stack semaphore. */
static DWORD find_registration(STATE*s,DWORD target,DWORD*out){
 DWORD p,seen[16],i,n=0,row[8];
 if(!rd(s->r.list_address,&p,4))return 2;
 while(p){
  if(n>=16||(p&3))return 2;
  for(i=0;i<n;i++)if(seen[i]==p)return 2;seen[n++]=p;
  if(!rd(p,row,32))return 2;
  if(p==target){if(out)for(i=0;i<8;i++)out[i]=row[i];return 0;}
  p=row[4];
 }return 1;
}
static BOOL baseline(STATE*s){
 static const DWORD expected_ops[]={0xc09807f8,0xc09807d4,0xc09807ac,0xc0980788,0xc0980764,0xc0980380,0xc0980350,0xc098032c};
 DWORD head[4],row[8],p,i;
 if(!rd(s->r.list_address,head,16)){s->r.status=104;return FALSE;}
 /* Registrar would automatically reprobe all unmatched devices: do not trigger it. */
 if(head[2]){s->r.status=105;return FALSE;}
 p=head[0];
 for(i=0;i<8;i++){
  if(!rd(p,row,32)||row[0]!=expected_ops[i]||row[1]!=(i>=2)){s->r.status=106;return FALSE;}p=row[4];
 }
 if(p){s->r.status=106;return FALSE;}return TRUE;
}
static BOOL unpin(STATE*s){
 if(stack_poisoned||s->r.registration||active_callbacks)return FALSE;
 if(s->r.pinned){s->r.unpin_result=FreeLibrary((HMODULE)s->r.pinned);if(!s->r.unpin_result){s->r.last_error=GetLastError();s->r.status=124;return FALSE;}s->r.pinned=0;}
 return TRUE;
}
#ifdef N57_MODEL_ONLY
/* Serialize our lifecycle independently, but native node/list ownership
 * still depends on Jungo's synchronization. No waiting inside callbacks. */
static DWORD model_probe(DWORD node){DWORD result=0;N39_READER r={0,ep_read};N55_DIAG d;
 InterlockedIncrement((LONG*)&active_callbacks);InterlockedIncrement((LONG*)&probe_calls);other_note(node);
 if(model_enter()){
  clear55(&d,node);
#ifndef IX35_CARLINK_PIPE_TEST
  if(!model_is_revoked()&&!model_is_faulted()&&state&&ILCX(&state->enabled,1,1)==1)result=N55_MatchNodeDiag(&r,node,state->r.signature_count==11,&model_lifecycle,&d);
#else
  (void)r; /* This registration only observes. The dedicated client matches the Carlinkit. */
#endif
  if((model_is_revoked()||model_is_faulted())&&result){result=0;d.reason=15;}
  record_diag(&d,probe_reason,&last_probe);model_leave();
 }else InterlockedIncrement((LONG*)&gate_misses);
 InterlockedDecrement((LONG*)&active_callbacks);return result;
}
static DWORD model_attach(DWORD node){DWORD result=8;N39_READER r={0,ep_read};N55_DIAG d;
 InterlockedIncrement((LONG*)&active_callbacks);InterlockedIncrement((LONG*)&attach_calls);
 if(model_enter()){
  clear55(&d,node);
  if(!model_is_revoked()&&!model_is_faulted()&&state&&ILCX(&state->enabled,1,1)==1&&N55_AttachNodeDiag(&r,node,state->r.signature_count==11,&model_lifecycle,&d))result=0;
  record_diag(&d,attach_reason,&last_attach);model_leave();
 }else InterlockedIncrement((LONG*)&gate_misses);
 InterlockedDecrement((LONG*)&active_callbacks);return result;
}
static DWORD model_detach(DWORD node){DWORD result=8;
 InterlockedIncrement((LONG*)&active_callbacks);
 if(model_enter()){
  if(N50_Detach(&model_lifecycle,node))result=0;else model_fail();
  model_leave();
 }else model_fail(); /* native detach can ignore our return; never report idle */
 InterlockedDecrement((LONG*)&active_callbacks);return result;
}
static void sample_lifecycle(STATE*s){
 s->r.control_busy=model_lifecycle.phase;s->r.generation=model_lifecycle.generation;
 s->r.attaches=model_lifecycle.attaches;s->r.detaches=model_lifecycle.detaches;
 s->r.bound_node=model_lifecycle.node;s->r.accepting=model_lifecycle.accepting;
}
static void model_info(STATE*s){
 N51_Input in={0,ep_read,s->r.registration,(DWORD)ops,(DWORD)observer_name,0};N50_View view;
 if(stack_poisoned){s->r.status=123;return;}
 if(!s->r.registration)return;
 if(!lock_stack(s,200))return;
 in.active_callbacks=(DWORD)active_callbacks;
 s->r.status=135;
 if(model_enter()){
  if(!in.active_callbacks&&!model_is_faulted()&&!model_is_revoked()&&N51_View(&in,&view)){
   if(N52_Observe(&model_lifecycle,&view)==N52_CONFIRMED){s->r.sample_valid=1;s->r.status=10;}
   sample_lifecycle(s);
   if(s->r.sample_valid && model_lifecycle.phase==N50_BOUND)
    s->r.preflight_status=P77_Check(&in,&model_lifecycle,s->r.signature_count==11,model_lifecycle.generation,&s->r.preflight);
  }
  model_leave();
 }
 if(!unlock_stack(s))s->r.sample_valid=0;
 if(model_is_faulted()){s->r.status=136;s->r.sample_valid=0;}
 else if(model_is_revoked()){s->r.status=137;s->r.sample_valid=0;}
}

/* ---- USB98: AOA handshake, one request per Jungo queue-2 task -------------
 * Contract (USB96, on the radio): queue-2 tasks run on that queue's own thread
 * with semaphores A (C0980BD4) and B (C0980BD0) held; every known EP0 close
 * of a phone on a root port needs B. Each task re-checks thread identity,
 * A, B and our model gate, then P77 before and after allocating X. */
typedef DWORD (*NATIVE_ALLOC)(DWORD);
typedef void (*NATIVE_CB)(DWORD,DWORD,DWORD);
typedef void (*NATIVE_PREP)(DWORD,DWORD,DWORD,DWORD,const BYTE*,DWORD,DWORD,DWORD,NATIVE_CB);
typedef DWORD (*NATIVE_SUBMIT)(DWORD);
typedef DWORD (*TASK_CREATE)(void**,DWORD);
typedef DWORD (*TASK_ENQUEUE)(void*,DWORD,void (*)(void*),void*);
typedef void (*TASK_FREE)(void*);
typedef struct {
 volatile LONG state;DWORD index,create_rc,enqueue_rc,guard_gate,guard_tid,guard_a,guard_b;
 DWORD check_rc,submit_rc,xfer,usb_status,actual,length;
 DWORD wrapper[3];BYTE setup[8];BYTE data[64];
} STEP98;
static STEP98 s98[S98_STEPS];
static const char *const s98_strings[6]={"Android","Android Auto","Android Auto","2.0.1",
 "https://www.android.com/auto/","HU-AAAAAA001"};
static const char *const relay_strings[6]={"Hyundai i40","AA Relay","Android Auto przez przekaznik w telefonie","1",
 "https://example.invalid/hyundai-relay","HU-AAAAAA001"};
static volatile DWORD relay_mode;
static DWORD aoa_semA,aoa_semB,aoa_q2tid,aoa_ready;
static volatile LONG other_probes;
static DWORD other_node,other_vid,other_pid,other_ifnum,other_class,other_tick;
static BYTE other_device[20];
static DWORD W98(DWORD p){return *(const volatile DWORD*)p;}
static void s98_input(N51_Input*in){
 STATE*s=state;
 in->ctx=0;in->read=ep_read;in->registration=s?s->r.registration:0;
 in->ops=(uint32_t)ops;in->name=(uint32_t)observer_name;in->active_callbacks=(uint32_t)active_callbacks;
}
static STEP98*s98_find(DWORD p){DWORD i;for(i=0;i<S98_STEPS;i++)if(p==(DWORD)&s98[i])return &s98[i];return 0;}
/* EHCI completion (F878), possibly inline during F0F8 or after a detach. */
static void s98_callback(DWORD x,DWORD ctx,DWORD status){
 STEP98*st=s98_find(ctx);LONG now;
 if(!st)return;
 now=ILCX(&st->state,0,0);
 if(now!=S98_RUNNING&&now!=S98_SUBMITTED)return;          /* late duplicate */
 if(x!=st->xfer||W98(x+4)!=ctx||W98(x+0xc)!=(DWORD)st->wrapper||W98(x+0x10)!=st->length||
    W98(x+0x20)!=status||*(const volatile BYTE*)(x+0x28)!=1||W98(x+0x14)>st->length||W98((DWORD)st->wrapper)!=(DWORD)st->data){
  ILCX(&st->state,S98_BAD_CALLBACK,now);return;
 }
 st->usb_status=status;st->actual=W98(x+0x14);
 ILCX(&st->state,S98_DONE,now);
}
static uint32_t s98_guard(STEP98*st){
 DWORD a,b,tid;
 tid=hy_tid?hy_tid(GetCurrentThread()):0;st->guard_tid=tid;
 a=WaitForSingleObject((HANDLE)aoa_semA,0);if(a==WAIT_OBJECT_0)ReleaseSemaphore((HANDLE)aoa_semA,1,NULL);
 b=WaitForSingleObject((HANDLE)aoa_semB,0);if(b==WAIT_OBJECT_0)ReleaseSemaphore((HANDLE)aoa_semB,1,NULL);
 st->guard_a=a;st->guard_b=b;
 if(!tid||tid!=aoa_q2tid||a!=WAIT_TIMEOUT||b!=WAIT_TIMEOUT){st->guard_gate=3;return 0;}
 if(stack_poisoned||model_is_revoked()||model_is_faulted()||!state){st->guard_gate=4;return 0;}
 if(!model_enter()){st->guard_gate=2;return 0;}
 st->guard_gate=1;return 1;
}
static void s98_task(void*ctx){
 STEP98*st=s98_find((DWORD)ctx);N51_Input in;P77_Report a,b;DWORD x,rc;
 if(!st||ILCX(&st->state,0,0)!=S98_QUEUED)return;
 if(!s98_guard(st)){ILCX(&st->state,S98_GUARD_FAIL,S98_QUEUED);return;}
 s98_input(&in);
 st->check_rc=P77_Check(&in,&model_lifecycle,state->r.signature_count==11,model_lifecycle.generation,&a);
 if(st->check_rc!=P77_OK){ILCX(&st->state,S98_CHECK_FAIL,S98_QUEUED);model_leave();return;}
 x=((NATIVE_ALLOC)0xc094e780UL)(a.usb);
 if(!x){ILCX(&st->state,S98_ALLOC_FAIL,S98_QUEUED);model_leave();return;}
 st->xfer=x;
 st->check_rc=P77_Check(&in,&model_lifecycle,state->r.signature_count==11,model_lifecycle.generation,&b);
 if(st->check_rc!=P77_OK){ILCX(&st->state,S98_CHECK_FAIL,S98_QUEUED);model_leave();return;}
 if(a.node!=b.node||a.usb!=b.usb||a.pipe!=b.pipe||a.bus!=b.bus||a.config!=b.config||a.iface!=b.iface||a.power_context!=b.power_context){
  ILCX(&st->state,S98_CHANGED,S98_QUEUED);model_leave();return;
 }
 st->wrapper[0]=(DWORD)st->data;
 ILCX(&st->state,S98_RUNNING,S98_QUEUED);
 ((NATIVE_PREP)0xc094e978UL)(x,b.usb,(DWORD)st,0,st->setup,(DWORD)st->wrapper,st->length,0,s98_callback);
 rc=((NATIVE_SUBMIT)0xc094f0f8UL)(x);st->submit_rc=rc;
 ILCX(&st->state,(rc==0||rc==2)?S98_SUBMITTED:S98_SUBMIT_FAIL,S98_RUNNING);
 model_leave();
}
static void other_note(DWORD node){
 DWORD raw[10],iv[12],ifp,i;BYTE dev[18],ifd[9];
 if(!rd(node,raw,40)||raw[6]!=1||!raw[9]||(raw[9]&3)||!rd(raw[9],iv,48))return;
 if(iv[3]==0x2717&&iv[4]==0xff48)return;           /* the phone before START */
 InterlockedIncrement((LONG*)&other_probes);
 if(other_vid==0x18d1&&(other_pid==0x2d00||other_pid==0x2d01))return;   /* keep the accessory record */
 other_node=node;other_vid=iv[3];other_pid=iv[4];other_ifnum=iv[2];other_tick=GetTickCount();other_class=0xffffffffUL;
 if(iv[6]&&!(iv[6]&3)&&rd(iv[6]+0x40,dev,18))for(i=0;i<18;i++)other_device[i]=dev[i];
 if(iv[7]&&!(iv[7]&3)&&rd(iv[7]+8,&ifp,4)&&ifp&&rd(ifp,ifd,9)&&ifd[1]==4)other_class=ifd[5]|((DWORD)ifd[6]<<8)|((DWORD)ifd[7]<<16)|((DWORD)ifd[2]<<24);
}
static void s98_prepare(STEP98*st,DWORD i){
 DWORD k,n=0;const char*p;
 st->index=i;st->create_rc=st->enqueue_rc=st->guard_gate=st->guard_tid=st->check_rc=st->submit_rc=st->xfer=0;
 for(k=0;k<8;k++)st->setup[k]=0;for(k=0;k<sizeof(st->data);k++)st->data[k]=0;
 if(i==0){st->setup[0]=0xc0;st->setup[1]=0x33;n=2;st->data[0]=0xa5;st->data[1]=0x5a;}
 else if(i<=6){p=relay_mode?relay_strings[i-1]:s98_strings[i-1];while(p[n]){st->data[n]=(BYTE)p[n];n++;}n++;
  st->setup[0]=0x40;st->setup[1]=0x34;st->setup[4]=(BYTE)(i-1);}
 else{st->setup[0]=0x40;st->setup[1]=0x35;}
 st->setup[6]=(BYTE)n;st->length=n;
}
/* Previous step complete with status 0 and full length; step 0 must be AOA 1/2. */
static BOOL s98_prev_ok(DWORD i){
 STEP98*p;DWORD v;
 if(!i)return TRUE;
 p=&s98[i-1];
 if(ILCX(&p->state,0,0)!=S98_DONE||p->usb_status||p->actual!=p->length)return FALSE;
 if(i==1){v=p->data[0]|((DWORD)p->data[1]<<8);if(v!=1&&v!=2)return FALSE;}
 return TRUE;
}
static DWORD s98_prepare_queue(STATE*s){
 CAP_AOA_REPORT*a=&s->r.aoa;DWORD flags;
 if(!aoa_ready){
  if(!hy_tid)return 145;
  if(!rd(0xc0980bd4UL,&aoa_semA,4)||!rd(0xc0980bd0UL,&aoa_semB,4)||!rd(0xc0980bc8UL,&a->q2thread,4)||!rd(0xc0980bccUL,&flags,4))return 143;
  a->semA=aoa_semA;a->semB=aoa_semB;a->q2flags=flags&255;
  if(aoa_semA!=s->r.semaphore||!aoa_semB||aoa_semA==aoa_semB||!a->q2thread||(a->q2flags&0xE)!=6)return 143;
  aoa_q2tid=hy_tid((HANDLE)a->q2thread);a->q2tid=aoa_q2tid;a->start_tid=hy_tid(GetCurrentThread());
  if(!aoa_q2tid||aoa_q2tid==a->start_tid)return 145;
  aoa_ready=1;
 }
 return 0;
}
static void s98_request(STATE*s,DWORD i){
 CAP_AOA_REPORT*a=&s->r.aoa;STEP98*st;N51_Input in;N50_View view;P77_Report pre;DWORD queue;void*task=0;
 a->last_request=i;a->request_status=150;
 if(i>=S98_STEPS)return;
 a->request_status=152;if(i!=a->next_step)return;
 a->request_status=153;if(!s98_prev_ok(i))return;
 a->request_status=141;
 if(stack_poisoned||!s->r.registration||!s->r.armed||session_halted||model_is_revoked()||model_is_faulted())return;
 queue=s98_prepare_queue(s);
 if(queue){a->request_status=queue;return;}
 if(!lock_stack(s,146)){a->request_status=146;return;}
 if(model_enter()){
  s98_input(&in);
  if(!in.active_callbacks&&N51_View(&in,&view)&&N52_Observe(&model_lifecycle,&view)==N52_CONFIRMED&&
     model_lifecycle.phase==N50_BOUND&&P77_Check(&in,&model_lifecycle,s->r.signature_count==11,model_lifecycle.generation,&pre)==P77_OK){
   st=&s98[i];s98_prepare(st,i);
   ILCX(&st->state,S98_QUEUED,ILCX(&st->state,0,0));
   /* 87E8/8EC4 entered holding A, as USB96 did on the radio. The task cannot
    * run before A is released below, and needs our gate, released first. */
   st->create_rc=((TASK_CREATE)0xc09487e8UL)(&task,2);
   if(st->create_rc||!task){ILCX(&st->state,S98_IDLE,S98_QUEUED);a->request_status=144;}
   else{
    st->enqueue_rc=((TASK_ENQUEUE)0xc0948ec4UL)(task,0,s98_task,st);
    if(st->enqueue_rc){ILCX(&st->state,S98_IDLE,S98_QUEUED);((TASK_FREE)0xc0949818UL)(task);a->request_status=144;}
    else{a->next_step=i+1;a->request_status=140;}
   }
  }
  model_leave();
 }
 if(!unlock_stack(s))a->request_status=147;
}
/* Copies under A (each task holds A while it runs). */
static void s98_sample(STATE*s){
 CAP_AOA_REPORT*a=&s->r.aoa;DWORD i,k;
 if(stack_poisoned||!s->r.registration||!s->r.semaphore||!lock_stack(s,148))return;
 for(i=0;i<S98_STEPS;i++){
  CAP_STEP_REPORT*r=&a->step[i];STEP98*st=&s98[i];
  r->state=(DWORD)st->state;r->create_rc=st->create_rc;r->enqueue_rc=st->enqueue_rc;r->guard_gate=st->guard_gate;
  r->guard_tid=st->guard_tid;r->guard_a=st->guard_a;r->guard_b=st->guard_b;r->check_rc=st->check_rc;
  r->submit_rc=st->submit_rc;r->xfer=st->xfer;r->usb_status=st->usb_status;r->actual=st->actual;r->length=st->length;
  for(k=0;k<8;k++)r->setup[k]=st->setup[k];for(k=0;k<4;k++)r->reply[k]=st->data[k];
 }
 a->other_probes=(DWORD)other_probes;a->other_node=other_node;a->other_vid=other_vid;a->other_pid=other_pid;
 a->other_ifnum=other_ifnum;a->other_class=other_class;a->other_tick=other_tick;
 for(k=0;k<18;k++)a->other_device[k]=other_device[k];
 unlock_stack(s);
}

/* ---- USB99: accessory client ------------------------------------------- */
typedef DWORD (*NATIVE_OPEN)(DWORD,DWORD,DWORD,DWORD*);
typedef void (*NATIVE_BULK)(DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,NATIVE_CB);
typedef void (*NATIVE_PIPE)(DWORD);
static DWORD acc_probe(DWORD);static DWORD acc_attach(DWORD);static DWORD acc_detach(DWORD);
static const DWORD acc_ops[9]={(DWORD)&acc_probe,(DWORD)&acc_attach,(DWORD)&acc_detach,0,0,0,0,0,0};
#ifdef IX35_CARLINK_PIPE_TEST
static const BYTE acc_name[]="hy_carlink_test";
#else
static const BYTE acc_name[]="hy_aoa_accessory";
#endif
static volatile LONG acc_gate,acc_active;
static DWORD acc_reg,acc_reg_rc,acc_state,acc_node,acc_usb,acc_iface,acc_attaches,acc_detaches;
static DWORD acc_probe_calls,acc_probe_match,acc_last_reason,acc_ep_in,acc_ep_out,acc_mps_in,acc_mps_out;
static DWORD acc_request_status,acc_guard_gate,acc_guard_tid,acc_guard_a,acc_guard_b;
static DWORD acc_open_in_rc,acc_open_out_rc,acc_pipe_in,acc_pipe_out,acc_closed,acc_requested;
static BYTE acc_ifdesc[12],acc_epdesc[16];
typedef struct {volatile LONG state;DWORD xfer,submit,status,actual,length,seq,cb_sum,xi,xp[4];DWORD wrapper[3];BYTE*buf;void*task;BYTE data[16384];} ACC_XFER;
static volatile LONG acc_tasks_made,acc_tasks_freed;
#ifdef IX35_CARLINK_EXCHANGE
static DWORD carlink_reading_body,carlink_read_size=16,carlink_message_type,carlink_reads;
static void carlink_body_task(void*);
static DWORD acc_enqueue(ACC_XFER*,void (*)(void*));
#endif
static __declspec(align(4096)) BYTE acc_in_page[4096];static __declspec(align(4096)) BYTE acc_out_page[4096];
static volatile DWORD page_mode,cross_in,cross_out,endal_mode,endal_shifted,endal_noroom;
static ACC_XFER acc_in,acc_out;
#ifdef IX35_CARLINK_VIDEO
static ACC_XFER carlink_beat;
static __declspec(align(4096)) BYTE carlink_beat_page[4096];
static DWORD carlink_body_remaining,carlink_body_offset;
#endif
/* AA control channel, plain single frame: VERSION_REQUEST v1.1 (aasdk). */
static const BYTE aa_version_request[10]={0x00,0x03,0x00,0x06,0x00,0x01,0x00,0x01,0x00,0x01};
static BOOL acc_enter(void){return ILCX(&acc_gate,1,0)==0;}
static void acc_leave(void){ILCX(&acc_gate,0,1);}
/* Read-only match of the AOA interface: 18D1:2D00/2D01, IF0, FF/FF/00, two bulk endpoints. */
static DWORD acc_match(DWORD node,DWORD owner,DWORD*usb,DWORD*iface,DWORD*in,DWORD*out,DWORD*mi,DWORD*mo){
 DWORD raw[17],iv[12],ifp,ent[4],i,dir;BYTE d[9],e[7];
#ifdef IX35_CARLINK_PIPE_TEST
 BYTE dev[18],config[CAP_CONFIG_MAX];
 DWORD config_ptr,config_size;
 CarlinkEndpoints endpoints;
#endif
 acc_last_reason=1;if(!rd(node,raw,sizeof(raw))||raw[0]!=owner||raw[6]!=1||!raw[9]||(raw[9]&3)||!rd(raw[9],iv,sizeof(iv)))return 0;
#ifdef IX35_CARLINK_PIPE_TEST
 acc_last_reason=2;if(iv[0]!=2||iv[1]!=1||iv[2]!=0||iv[3]!=0x1314||iv[4]!=0x1521)return 0;
 if(!iv[6]||(iv[6]&3)||!rd(iv[6]+0x40,dev,sizeof(dev))||
    !rd(iv[6]+0x54,&config_ptr,4)||!rd(config_ptr,config,9))return 0;
 config_size=config[2]|((DWORD)config[3]<<8);
 if(config_size<32||config_size>sizeof(config)||!rd(config_ptr,config,config_size)||
    !CarlinkSelectEndpoints(dev,sizeof(dev),config,config_size,&endpoints))return 0;
#else
 acc_last_reason=2;if(iv[0]!=2||iv[1]!=1||iv[2]!=0||iv[3]!=0x18d1||(iv[4]!=0x2d00&&iv[4]!=0x2d01))return 0;
#endif
 acc_last_reason=3;if(!iv[6]||(iv[6]&3)||!iv[7]||(iv[7]&3)||!rd(iv[7]+8,&ifp,4)||!ifp||!rd(ifp,d,9))return 0;
 if(d[0]!=9||d[1]!=4||d[2]!=0||d[3]!=0||d[4]!=2||d[5]!=0xff||d[7]!=0)return 0;
#ifdef IX35_CARLINK_PIPE_TEST
 if(d[6]!=0xf0)return 0;
#else
 if(d[6]!=0xff)return 0;
#endif
 acc_last_reason=4;if(!rd(iv[7]+20,&ent[0],4)||!ent[0]||(ent[0]&3)||!rd(ent[0],ent,16))return 0;
 *in=*out=0;
 for(i=0;i<2;i++){
  if(!ent[2*i]||ent[2*i+1]||!rd(ent[2*i],e,7)||e[0]!=7||e[1]!=5||(e[3]&3)!=2)return 0;
  dir=e[2]&0x80;if(dir){*in=e[2];*mi=e[4]|((DWORD)e[5]<<8);}else{*out=e[2];*mo=e[4]|((DWORD)e[5]<<8);}
  for(dir=0;dir<7;dir++)acc_epdesc[8*i+dir]=e[dir];
 }
 acc_last_reason=5;if(!*in||!*out||!*mi||*mi>512||!*mo)return 0;
#ifdef IX35_CARLINK_PIPE_TEST
 if(*in!=endpoints.input||*out!=endpoints.output||
    *mi!=endpoints.input_packet||*mo!=endpoints.output_packet)return 0;
#endif
 for(i=0;i<9;i++)acc_ifdesc[i]=d[i];
 *usb=iv[6];*iface=iv[7];acc_last_reason=6;return 1;
}
/* Only after START was accepted by the phone's EP0 (USB98 step 7). */
static BOOL acc_expected(void){
#ifdef IX35_CARLINK_PIPE_TEST
 return state&&state->r.armed&&state->r.registration&&!session_halted;
#else
 LONG st=ILCX(&s98[S98_STEPS-1].state,0,0);return st==S98_SUBMITTED||st==S98_DONE;
#endif
}
static DWORD acc_probe(DWORD node){
 DWORD r=0,u,f,i,o,a,b;
 InterlockedIncrement((LONG*)&acc_active);acc_probe_calls++;
 if(acc_enter()){
  if(acc_state==ACC_IDLE&&acc_expected()&&!stack_poisoned&&acc_match(node,0,&u,&f,&i,&o,&a,&b)){r=1;acc_probe_match++;}
  acc_leave();
 }
 InterlockedDecrement((LONG*)&acc_active);return r;
}
static DWORD acc_attach(DWORD node){
 DWORD r=8,u,f,i,o,a,b;
 InterlockedIncrement((LONG*)&acc_active);
 if(acc_enter()){
  if(acc_state==ACC_IDLE&&acc_expected()&&!stack_poisoned&&acc_match(node,0,&u,&f,&i,&o,&a,&b)){
   acc_node=node;acc_usb=u;acc_iface=f;acc_ep_in=i;acc_ep_out=o;acc_mps_in=a;acc_mps_out=b;
   acc_attaches++;acc_state=ACC_BOUND;r=0;
  }
  acc_leave();
 }
 InterlockedDecrement((LONG*)&acc_active);return r;
}
/* Native detach (queue 2, A and B held): abort and close our pipes like 1BC10. */
static DWORD acc_detach(DWORD node){
 InterlockedIncrement((LONG*)&acc_active);
 if(acc_enter()){
  if(acc_state==ACC_BOUND&&node==acc_node){
   if(acc_pipe_in)((NATIVE_PIPE)0xc094fdf8UL)(acc_pipe_in);
   if(acc_pipe_out)((NATIVE_PIPE)0xc094fdf8UL)(acc_pipe_out);
   if(acc_pipe_in)((NATIVE_PIPE)0xc094e23cUL)(acc_pipe_in);
   if(acc_pipe_out)((NATIVE_PIPE)0xc094e23cUL)(acc_pipe_out);
#ifdef IX35_CARLINK_PIPE_TEST
   acc_closed|=(acc_pipe_in?1:0)|(acc_pipe_out?2:0)|4;
#else
   acc_closed=(acc_pipe_in?1:0)|(acc_pipe_out?2:0)|4;
#endif
   acc_pipe_in=acc_pipe_out=0;
   acc_detaches++;acc_state=ACC_GONE;
  }else acc_state=ACC_FAULT;
  acc_leave();
 }else acc_state=ACC_FAULT;
 InterlockedDecrement((LONG*)&acc_active);return 0;
}
static ACC_XFER*acc_find(DWORD ctx){
#ifdef IX35_CARLINK_VIDEO
 if(ctx==(DWORD)&carlink_beat)return &carlink_beat;
#endif
 return ctx==(DWORD)&acc_in?&acc_in:ctx==(DWORD)&acc_out?&acc_out:0;
}
static void acc_callback(DWORD x,DWORD ctx,DWORD status){
 ACC_XFER*t=acc_find(ctx);LONG now;
 if(!t)return;
 now=ILCX(&t->state,0,0);
 if(now!=S98_RUNNING&&now!=S98_SUBMITTED)return;
 if(x!=t->xfer||W98(x+4)!=ctx||W98(x+0xc)!=(DWORD)t->wrapper||W98(x+0x10)!=t->length||W98(x+0x20)!=status||
    *(const volatile BYTE*)(x+0x28)!=1||W98(x+0x14)>t->length||W98((DWORD)t->wrapper)!=(DWORD)t->buf){ILCX(&t->state,S98_BAD_CALLBACK,now);return;}
 t->status=status;t->actual=W98(x+0x14);t->cb_sum=relay_mode?0:dsum(t->buf,t->actual<=sizeof(t->data)?t->actual:0);ILCX(&t->state,S98_DONE,now);
}
/* Registrar row of our accessory client still names exactly our node. */
static BOOL acc_registered(void){
 DWORD row[8];STATE*s=state;
 return s&&acc_reg&&find_registration(s,acc_reg,row)==0&&row[0]==(DWORD)acc_ops&&row[1]==1&&(row[3]&255)==1&&row[6]==acc_node;
}
/* One X per direction, reused: re-prepared only inside a queue-2 task, i.e.
 * under A, after F878 (which runs under A) has finished with it. */
static void acc_submit(ACC_XFER*t,DWORD pipe,DWORD len,DWORD flags){
 DWORD x,rc,slot=t->xi&3;
 if(pool_mode){x=t->xp[slot]?t->xp[slot]:((NATIVE_ALLOC)0xc094e780UL)(acc_usb);if(x){t->xp[slot]=x;t->xi++;}}
 else x=t->xfer?t->xfer:((NATIVE_ALLOC)0xc094e780UL)(acc_usb);
 if(!x){ILCX(&t->state,S98_ALLOC_FAIL,S98_QUEUED);return;}
 t->seq++;
 if(t==&acc_in){t->buf=page_mode?acc_in_page:t->data;if(page_mode&&len>4096)len=4096;}
 else if(!t->buf)t->buf=t->data;
 if(t!=&acc_in&&((DWORD)t->buf&4095)+len>4096)cross_out++;
 t->xfer=x;t->length=len;t->wrapper[0]=(DWORD)t->buf;
 if(crf_mode&&hy_crf){hy_crf(t->buf,len,1);crf_flushes++;}   /* v8: write back + invalidate before the controller uses it */
 ILCX(&t->state,S98_RUNNING,S98_QUEUED);
 ((NATIVE_BULK)0xc094e92cUL)(x,pipe,(DWORD)t,(DWORD)t->wrapper,len,flags,0,acc_callback);
 rc=((NATIVE_SUBMIT)0xc094f0f8UL)(x);t->submit=rc;
 ILCX(&t->state,(rc==0||rc==2)?S98_SUBMITTED:S98_SUBMIT_FAIL,S98_RUNNING);
}
#ifdef IX35_CARLINK_PIPE_TEST
static int carlink_native_open(void*context,uint8_t address,uintptr_t*pipe){
 DWORD handle=0,rc;
 rc=((NATIVE_OPEN)0xc094ef48UL)(*(DWORD*)context,address,1,&handle);
 if(address&0x80)acc_open_in_rc=rc;
 else acc_open_out_rc=rc;
 *pipe=handle;
 return rc==0&&handle!=0;
}
static void carlink_native_close(void*context,uintptr_t pipe){
 (void)context;
 ((NATIVE_PIPE)0xc094e23cUL)((DWORD)pipe);
}
#endif
static void acc_task(void*ctx){
 DWORD a,b,tid;
#ifndef IX35_CARLINK_PIPE_TEST
 DWORD k;
#endif
 if(ctx!=(void*)&acc_in)return;
 tid=hy_tid?hy_tid(GetCurrentThread()):0;acc_guard_tid=tid;
 a=WaitForSingleObject((HANDLE)aoa_semA,0);if(a==WAIT_OBJECT_0)ReleaseSemaphore((HANDLE)aoa_semA,1,NULL);
 b=WaitForSingleObject((HANDLE)aoa_semB,0);if(b==WAIT_OBJECT_0)ReleaseSemaphore((HANDLE)aoa_semB,1,NULL);
 acc_guard_a=a;acc_guard_b=b;
 if(!tid||tid!=aoa_q2tid||a!=WAIT_TIMEOUT||b!=WAIT_TIMEOUT){acc_guard_gate=3;ILCX(&acc_in.state,S98_GUARD_FAIL,S98_QUEUED);return;}
 if(stack_poisoned||!acc_enter()){acc_guard_gate=2;ILCX(&acc_in.state,S98_GUARD_FAIL,S98_QUEUED);return;}
 acc_guard_gate=1;
 if(acc_state!=ACC_BOUND||acc_active||!acc_registered()){acc_guard_gate=5;ILCX(&acc_in.state,S98_CHECK_FAIL,S98_QUEUED);acc_leave();return;}
#ifdef IX35_CARLINK_PIPE_TEST
 {
  DWORD usb=0,iface=0,in=0,out=0,mi=0,mo=0;
  CarlinkEndpoints endpoints;
  CarlinkPipes pipes={0,0};
  CarlinkPipeOps ops={&iface,carlink_native_open,carlink_native_close};
  BOOL opened=FALSE;
  if(acc_expected()&&acc_match(acc_node,acc_reg,&usb,&iface,&in,&out,&mi,&mo)&&
     usb==acc_usb&&iface==acc_iface&&in==acc_ep_in&&out==acc_ep_out&&mi==acc_mps_in&&mo==acc_mps_out){
   endpoints.input=(uint8_t)in;endpoints.output=(uint8_t)out;
   endpoints.input_packet=(uint16_t)mi;endpoints.output_packet=(uint16_t)mo;
   acc_open_in_rc=acc_open_out_rc=0xffffffffUL;
   opened=CarlinkOpenPipes(&ops,&endpoints,&pipes);
   if(opened){
#ifdef IX35_CARLINK_EXCHANGE
    DWORD i;
    acc_pipe_in=(DWORD)pipes.input;acc_pipe_out=(DWORD)pipes.output;
    page_mode=1;crf_mode=hy_crf!=0;
    acc_out.buf=acc_out_page;
    for(i=0;i<sizeof(carlink_open_request);i++)acc_out.buf[i]=carlink_open_request[i];
    acc_submit(&acc_in,acc_pipe_in,16,4);
    if(acc_in.state==S98_SUBMITTED||acc_in.state==S98_DONE){
     ILCX(&acc_out.state,S98_QUEUED,S98_IDLE);
     acc_submit(&acc_out,acc_pipe_out,sizeof(carlink_open_request),0);
    }
#else
    CarlinkClosePipes(&ops,&pipes);acc_closed|=3;
#endif
   }
  }
  ILCX(&acc_in.state,opened?S98_DONE:S98_CHECK_FAIL,S98_QUEUED);
 }
#else
 acc_open_in_rc=((NATIVE_OPEN)0xc094ef48UL)(acc_iface,acc_ep_in,1,&acc_pipe_in);
 if(acc_open_in_rc){acc_pipe_in=0;ILCX(&acc_in.state,S98_CHECK_FAIL,S98_QUEUED);acc_leave();return;}
 acc_open_out_rc=((NATIVE_OPEN)0xc094ef48UL)(acc_iface,acc_ep_out,1,&acc_pipe_out);
 if(acc_open_out_rc){acc_pipe_out=0;ILCX(&acc_in.state,S98_CHECK_FAIL,S98_QUEUED);acc_leave();return;}
 /* Read first (short reply accepted: flags 4), then the 10-byte request. */
 acc_submit(&acc_in,acc_pipe_in,relay_mode?sizeof(acc_in.data):512,4);
 if(ILCX(&acc_in.state,0,0)==S98_SUBMITTED||ILCX(&acc_in.state,0,0)==S98_DONE){
  acc_out.buf=acc_out.data;
  if(relay_mode)ILCX(&acc_out.state,S98_DONE,S98_IDLE);   /* v12: nothing sent here, CAP_SEND may start */
  else{for(k=0;k<sizeof(aa_version_request);k++)acc_out.data[k]=aa_version_request[k];
  ILCX(&acc_out.state,S98_QUEUED,S98_IDLE);
  acc_submit(&acc_out,acc_pipe_out,sizeof(aa_version_request),0);}
 }
#endif
 acc_leave();
}
static void acc_request(STATE*s){
 void*task=0;DWORD rc;
 acc_request_status=160;
#ifdef IX35_CARLINK_PIPE_TEST
 if(!acc_expected())return;
#endif
#ifdef IX35_CARLINK_EXCHANGE
 if(acc_requested){
#ifdef IX35_CARLINK_VIDEO
#ifdef IX35_CARLINK_DISPLAY
  if(carlink_reads>=384||stack_poisoned||!lock_stack(s,162))return;
#else
  if(carlink_reads>=192||stack_poisoned||!lock_stack(s,162))return;
#endif
#else
  if(carlink_reads>=24||stack_poisoned||!lock_stack(s,162))return;
#endif
  if(acc_enter()){
   if(acc_state==ACC_BOUND&&acc_registered()&&acc_pipe_in&&acc_pipe_out&&
      acc_in.state==S98_DONE&&!acc_in.status&&acc_out.state==S98_DONE&&
      !acc_out.status&&acc_out.actual==sizeof(carlink_open_request)){
    BOOL advance=FALSE;
    if(carlink_reading_body){
#ifdef IX35_CARLINK_VIDEO
     if(acc_in.actual==carlink_read_size&&carlink_read_size<=carlink_body_remaining){
      carlink_body_remaining-=carlink_read_size;
      carlink_body_offset+=carlink_read_size;
      carlink_reading_body=carlink_body_remaining!=0;
      carlink_read_size=carlink_reading_body?
       (carlink_body_remaining>4096?4096:carlink_body_remaining):16;
      advance=TRUE;
     }
#else
     if(acc_in.actual==carlink_read_size&&carlink_message_type!=1){
      carlink_reading_body=0;carlink_read_size=16;advance=TRUE;
     }
#endif
    }else{
     if(crf_mode&&acc_in.actual==16)hy_crf(acc_in.buf,16,1);
     if(carlink_message_header(acc_in.buf,acc_in.actual)){
      DWORD length=carlink_word(acc_in.buf+4);
      carlink_message_type=carlink_word(acc_in.buf+8);
      if(carlink_message_type!=1||length==28){
       carlink_reading_body=length!=0;carlink_read_size=length?length:16;advance=TRUE;
#ifdef IX35_CARLINK_VIDEO
       carlink_body_remaining=length;carlink_body_offset=0;
       if(carlink_read_size>4096)carlink_read_size=4096;
#endif
      }
     }
    }
    if(advance){
     ILCX(&acc_in.state,S98_QUEUED,S98_DONE);
     acc_request_status=acc_enqueue(&acc_in,carlink_body_task);
     if(acc_request_status==140)carlink_reads++;
     else ILCX(&acc_in.state,S98_CHECK_FAIL,S98_QUEUED);
    }
   }
   acc_leave();
  }
  if(!unlock_stack(s))acc_request_status=147;
  return;
 }
#else
 if(acc_requested)return;
#endif
#ifdef IX35_CARLINK_PIPE_TEST
 rc=s98_prepare_queue(s);
 if(rc){acc_request_status=rc;return;}
#endif
 acc_request_status=161;if(acc_state!=ACC_BOUND||!aoa_ready||stack_poisoned||!s->r.registration)return;
 acc_requested=1;
 if(!lock_stack(s,162)){acc_request_status=162;return;}
 acc_request_status=163;
 if(acc_enter()){
  if(!acc_active&&acc_registered()){
   ILCX(&acc_in.state,S98_QUEUED,S98_IDLE);
   rc=((TASK_CREATE)0xc09487e8UL)(&task,2);
   if(rc||!task){ILCX(&acc_in.state,S98_IDLE,S98_QUEUED);acc_request_status=164;}
   else if(((TASK_ENQUEUE)0xc0948ec4UL)(task,0,acc_task,&acc_in)){ILCX(&acc_in.state,S98_IDLE,S98_QUEUED);((TASK_FREE)0xc0949818UL)(task);acc_request_status=164;}
   else acc_request_status=140;
  }
  acc_leave();
 }
 if(!unlock_stack(s))acc_request_status=147;
}
static void acc_register(STATE*s,DWORD*row){
 acc_reg_rc=((REGISTER)s->r.register_code)(1,acc_ops,acc_name,0,&acc_reg);
 if(acc_reg_rc||!acc_reg||find_registration(s,acc_reg,row)!=0||row[0]!=(DWORD)acc_ops||row[1]!=1||row[2]!=(DWORD)acc_name||row[3]||row[6]){
  s->r.status=125;s->r.armed=0;
 }
}
/* ---- USB100: bulk channel for the launcher (AA frames carrying TLS records) ----
 * CAP_SEND: one OUT transfer at a time, after the previous one completed.
 * CAP_RECV: returns a completed IN transfer (copied under A) and re-arms the
 * read from a new queue-2 task. Same guard and binding checks as acc_task. */
typedef struct {DWORD magic,result,state,status,actual,seq;} ACC_IO_HEAD;
#define ACC_IO_MAGIC 0x41434331UL
static DWORD acc_out_len;
static BOOL acc_guard_ok(ACC_XFER*t){
 DWORD a,b,tid;
 tid=hy_tid?hy_tid(GetCurrentThread()):0;
 a=WaitForSingleObject((HANDLE)aoa_semA,0);if(a==WAIT_OBJECT_0)ReleaseSemaphore((HANDLE)aoa_semA,1,NULL);
 b=WaitForSingleObject((HANDLE)aoa_semB,0);if(b==WAIT_OBJECT_0)ReleaseSemaphore((HANDLE)aoa_semB,1,NULL);
 if(!tid||tid!=aoa_q2tid||a!=WAIT_TIMEOUT||b!=WAIT_TIMEOUT||stack_poisoned||!acc_enter()){ILCX(&t->state,S98_GUARD_FAIL,S98_QUEUED);return FALSE;}
 if(acc_state!=ACC_BOUND||acc_active||!acc_registered()||!acc_pipe_in||!acc_pipe_out){ILCX(&t->state,S98_CHECK_FAIL,S98_QUEUED);acc_leave();return FALSE;}
 return TRUE;
}
static void acc_send_task(void*ctx){
 void*tk;
 if(ctx!=(void*)&acc_out)return;
 tk=acc_out.task;acc_out.task=0;
 if(ILCX(&acc_out.state,0,0)==S98_QUEUED&&acc_guard_ok(&acc_out)){acc_submit(&acc_out,acc_pipe_out,acc_out_len,0);acc_leave();}
 if(tk){((TASK_FREE)0xc0949818UL)(tk);InterlockedIncrement(&acc_tasks_freed);}
}
static void acc_recv_task(void*ctx){
 void*tk;
 if(ctx!=(void*)&acc_in)return;
 tk=acc_in.task;acc_in.task=0;
 if(ILCX(&acc_in.state,0,0)==S98_QUEUED&&acc_guard_ok(&acc_in)){acc_submit(&acc_in,acc_pipe_in,sizeof(acc_in.data),4);acc_leave();}
 if(tk){((TASK_FREE)0xc0949818UL)(tk);InterlockedIncrement(&acc_tasks_freed);}
}
#ifdef IX35_CARLINK_EXCHANGE
static void carlink_body_task(void*ctx){
 void*task;
 if(ctx!=(void*)&acc_in)return;
 task=acc_in.task;acc_in.task=0;
 if(acc_in.state==S98_QUEUED&&acc_guard_ok(&acc_in)){
  acc_submit(&acc_in,acc_pipe_in,carlink_read_size,4);
  acc_leave();
 }
 if(task){((TASK_FREE)0xc0949818UL)(task);InterlockedIncrement((LONG*)&acc_tasks_freed);}
}
#endif
/* Caller holds A. */
static DWORD acc_enqueue(ACC_XFER*t,void (*fn)(void*)){
 void*task=0;
 if(((TASK_CREATE)0xc09487e8UL)(&task,2)||!task)return 164;
 t->task=task;InterlockedIncrement(&acc_tasks_made);
 if(((TASK_ENQUEUE)0xc0948ec4UL)(task,0,fn,t)){t->task=0;((TASK_FREE)0xc0949818UL)(task);InterlockedIncrement(&acc_tasks_freed);return 164;}
 return 140;
}
#ifdef IX35_CARLINK_VIDEO
static void carlink_heartbeat_task(void *ctx){
 void *task;
 if(ctx!=(void*)&carlink_beat)return;
 task=carlink_beat.task;carlink_beat.task=0;
 if(carlink_beat.state==S98_QUEUED&&acc_guard_ok(&carlink_beat)){
  acc_submit(&carlink_beat,acc_pipe_out,sizeof(carlink_heartbeat),0);
  acc_leave();
 }
 if(task){((TASK_FREE)0xc0949818UL)(task);InterlockedIncrement((LONG*)&acc_tasks_freed);}
}

static void carlink_request_heartbeat(STATE *s){
 DWORD i;
 LONG previous;
 if(!acc_expected()||stack_poisoned||!lock_stack(s,162))return;
 if(acc_enter()){
  previous=carlink_beat.state;
  if(acc_state==ACC_BOUND&&acc_pipe_out&&acc_registered()&&acc_out.state==S98_DONE&&
     (previous==S98_IDLE||previous==S98_DONE)){
   carlink_beat.buf=carlink_beat_page;
   for(i=0;i<sizeof(carlink_heartbeat);i++)carlink_beat.buf[i]=carlink_heartbeat[i];
   ILCX(&carlink_beat.state,S98_QUEUED,previous);
   if(acc_enqueue(&carlink_beat,carlink_heartbeat_task)!=140)
    ILCX(&carlink_beat.state,S98_CHECK_FAIL,S98_QUEUED);
  }
  acc_leave();
 }
 unlock_stack(s);
}
#endif
/* USB103 v8, CAP_CACHE: data integrity of the accessory bulk buffers (radio v7:
 * TLS records arrive whole and in order, yet some fail the GCM tag -> payload
 * corrupted between the USB controller and our copy). The MIPS caches are not
 * DMA coherent. Mode 1: before each submit the buffer is written back and
 * invalidated (CacheRangeFlush, CACHE_SYNC_DISCARD), and before the IN copy
 * again, so the CPU reads memory, not stale cache lines. Every completed IN
 * is checksummed in the completion callback and again before the copy (late
 * writes) and, in mode 1, after the invalidate (stale cache). Input: DWORD mode
 * (0/1, sets and clears counters; 0xFFFFFFFF = query). Output 7 DWORDs:
 * available, mode, checked, stale, late, flushes, last stale length. */
static DWORD cache_io(DWORD ctx,void*input,DWORD inbytes,void*output,DWORD outbytes,DWORD*returned){
 DWORD m=0,o[16],n=sizeof(o);
 if(ctx!=CAP_MAGIC||!input||inbytes!=4||!output||outbytes<sizeof(o)||!returned||!CeSafeCopyMemory(&m,input,4)){SetLastError(87);return FALSE;}
 if(m!=0xffffffffUL){crf_mode=m&1;pool_mode=(m>>1)&1;page_mode=(m>>2)&1;endal_mode=(m>>3)&1;relay_mode=(m>>4)&1;endal_shifted=endal_noroom=0;cross_in=cross_out=0;crf_checked=crf_stale=crf_late=crf_flushes=crf_stale_len=0;}
 o[0]=hy_crf!=0;o[1]=crf_mode|(pool_mode<<1)|(page_mode<<2)|(endal_mode<<3)|(relay_mode<<4);o[2]=crf_checked;o[3]=crf_stale;o[4]=crf_late;o[5]=crf_flushes;o[6]=crf_stale_len;o[7]=(DWORD)acc_in.data;o[8]=(DWORD)acc_out.data;o[9]=(DWORD)acc_in_page;o[10]=cross_in;o[11]=cross_out;o[12]=endal_shifted;o[13]=endal_noroom;o[14]=(DWORD)acc_tasks_made;o[15]=(DWORD)acc_tasks_freed;
 if(!CeSafeCopyMemory(output,o,sizeof(o)))return FALSE;
 return CeSafeCopyMemory(returned,&n,4);
}
static BOOL acc_io(DWORD ctx,DWORD code,void*input,DWORD inbytes,void*output,DWORD outbytes,DWORD*returned){
 static BYTE staging[4096];ACC_IO_HEAD h;STATE*s;DWORD n=0,copy=0;BOOL ok=TRUE;ACC_XFER*t;LONG st;
 h.magic=ACC_IO_MAGIC;h.result=150;h.state=h.status=h.actual=h.seq=0;
 if(ctx!=CAP_MAGIC||!output||outbytes<sizeof(h)||!returned){SetLastError(87);return FALSE;}
 if(code==CAP_SEND&&(!input||!inbytes||inbytes>sizeof(staging)||!CeSafeCopyMemory(staging,input,inbytes))){SetLastError(87);return FALSE;}
 if(code==CAP_RECV&&(inbytes||outbytes<sizeof(h)+sizeof(acc_in.data))){SetLastError(87);return FALSE;}
 if(ILCX(&control,1,0)){SetLastError(170);return FALSE;}
 s=state;t=code==CAP_SEND?&acc_out:&acc_in;
 if(s&&!stack_poisoned&&s->r.registration&&s->r.semaphore&&aoa_ready&&lock_stack(s,165)){
  h.result=161;
  if(acc_enter()){
   st=ILCX(&t->state,0,0);h.state=st;h.status=t->status;h.actual=t->actual;h.seq=t->seq;
   if(acc_state==ACC_BOUND&&acc_pipe_in&&acc_pipe_out&&!acc_active&&acc_registered()){
    if(code==CAP_SEND){
     if(st!=S98_DONE)h.result=166;
     else{t->buf=page_mode?acc_out_page:t->data;
      if(endal_mode&&(inbytes&3)){if(page_mode&&inbytes+3>4096)endal_noroom++;else{t->buf+=(4-(inbytes&3))&3;endal_shifted++;}}
      for(n=0;n<inbytes;n++)t->buf[n]=staging[n];acc_out_len=inbytes;ILCX(&t->state,S98_QUEUED,S98_DONE);
      h.result=acc_enqueue(t,acc_send_task);if(h.result!=140)ILCX(&t->state,S98_DONE,S98_QUEUED);}
    }else if(st==S98_DONE){
     copy=t->actual<=sizeof(t->data)?t->actual:0;
     if(copy&&relay_mode){crf_checked++;if(((DWORD)t->buf&4095)+copy>4096)cross_in++;if(crf_mode&&hy_crf){hy_crf(t->buf,copy,1);crf_flushes++;}}
     else if(copy){DWORD s0=dsum(t->buf,copy);if(((DWORD)t->buf&4095)+copy>4096)cross_in++;crf_checked++;if(s0!=t->cb_sum)crf_late++;
      if(crf_mode&&hy_crf){hy_crf(t->buf,copy,1);crf_flushes++;if(dsum(t->buf,copy)!=s0){crf_stale++;crf_stale_len=copy;}}}
     /* Copy before re-arming: the next read reuses this buffer. */
     ok=CeSafeCopyMemory((BYTE*)output+sizeof(h),t->buf?t->buf:t->data,copy);
     ILCX(&t->state,S98_QUEUED,S98_DONE);h.result=acc_enqueue(t,acc_recv_task);if(h.result!=140)ILCX(&t->state,S98_DONE,S98_QUEUED);
    }else h.result=167;
   }else if(code==CAP_RECV&&st==S98_DONE&&t->seq&&acc_state!=ACC_BOUND){
    /* Detached: hand out the final read once (aborted reads report 0x13). */
    copy=t->actual<=sizeof(t->data)?t->actual:0;ok=CeSafeCopyMemory((BYTE*)output+sizeof(h),t->buf?t->buf:t->data,copy);
    ILCX(&t->state,S98_IDLE,S98_DONE);h.result=168;
   }
   acc_leave();
  }
  unlock_stack(s);
 }
 if(ok)ok=CeSafeCopyMemory(output,&h,sizeof(h));
 n=ok?sizeof(h)+copy:0;
 ILCX(&control,0,1);
 if(!ok){SetLastError(170);return FALSE;}
 return CeSafeCopyMemory(returned,&n,4);
}
static void acc_sample(STATE*s){
 CAP_ACC_REPORT*r=&s->r.acc;DWORD k;
 if(stack_poisoned||!s->r.registration||!s->r.semaphore||!lock_stack(s,149))return;
 r->reg=acc_reg;r->reg_rc=acc_reg_rc;r->state=acc_state;r->node=acc_node;r->usb=acc_usb;r->iface=acc_iface;
 r->attaches=acc_attaches;r->detaches=acc_detaches;r->probe_calls=acc_probe_calls;r->probe_match=acc_probe_match;r->last_reason=acc_last_reason;
 r->ep_in=acc_ep_in;r->ep_out=acc_ep_out;r->mps_in=acc_mps_in;r->mps_out=acc_mps_out;r->request_status=acc_request_status;
 r->guard_gate=acc_guard_gate;r->guard_tid=acc_guard_tid;r->guard_a=acc_guard_a;r->guard_b=acc_guard_b;
 r->open_in_rc=acc_open_in_rc;r->open_out_rc=acc_open_out_rc;r->pipe_in=acc_pipe_in;r->pipe_out=acc_pipe_out;
 r->xin=acc_in.xfer;r->xout=acc_out.xfer;r->in_state=(DWORD)acc_in.state;r->in_submit=acc_in.submit;r->in_status=acc_in.status;r->in_actual=acc_in.actual;
 r->out_state=(DWORD)acc_out.state;r->out_submit=acc_out.submit;r->out_status=acc_out.status;r->out_actual=acc_out.actual;r->closed=acc_closed;
 for(k=0;k<12;k++)r->ifdesc[k]=acc_ifdesc[k];for(k=0;k<16;k++)r->epdesc[k]=acc_epdesc[k];
#ifdef IX35_CARLINK_EXCHANGE
 for(k=0;k<64;k++)r->reply[k]=0;
 if(acc_in.state==S98_DONE&&!acc_in.status&&acc_in.actual==carlink_read_size&&
    (!carlink_reading_body||(carlink_message_type==1&&carlink_read_size==28)
#ifdef IX35_CARLINK_VIDEO
     ||(!carlink_body_offset&&(carlink_message_type==2||carlink_message_type==6))
#endif
    )){
  if(crf_mode)hy_crf(acc_in.buf,acc_in.actual,1);
  for(k=0;k<acc_in.actual&&k<64;k++)r->reply[k]=acc_in.buf[k];
 }
#else
 for(k=0;k<64;k++)r->reply[k]=(acc_in.buf?acc_in.buf:acc_in.data)[k];
#endif
 unlock_stack(s);
}
/* USB103 v3, CAP_ROUND: prepare the next attempt with the same driver load
 * (no radio reset). Allowed only between attempts: the phone is gone (model
 * lifecycle IDLE after a confirmed drain, attaches == detaches, still
 * accepting), the accessory client is not bound (GONE or IDLE) and no
 * callback runs. Under A (as the queue-2 tasks and native detach), the AOA
 * steps and the accessory transfers go back to IDLE. Transfer objects of the
 * previous USB device are abandoned, never reused (they belong to that
 * device); a late completion for one finds IDLE and is ignored. Registrations,
 * pin and the queue-2 identity stay. Status: 10 ready, 170 not armed/halted,
 * 171 phone not gone yet, 172 accessory still bound or busy, 173 lock. */
static void next_round(STATE*s){
 DWORD i;
 s->r.status=170;
 if(stack_poisoned||!s->r.registration||!s->r.armed||session_halted||!aoa_ready||model_is_revoked()||model_is_faulted())return;
 model_info(s);
 if(!s->r.sample_valid||model_lifecycle.phase!=N50_IDLE||model_lifecycle.node||!model_lifecycle.accepting||
    model_lifecycle.attaches!=model_lifecycle.detaches||active_callbacks){s->r.status=171;return;}
 if(!lock_stack(s,173)){s->r.status=173;return;}
 s->r.status=172;
 if(acc_enter()){
  if(!acc_active&&(acc_state==ACC_GONE||acc_state==ACC_IDLE)){
   for(i=0;i<S98_STEPS;i++){s98_prepare(&s98[i],i);s98[i].usb_status=s98[i].actual=s98[i].length=0;ILCX(&s98[i].state,S98_IDLE,ILCX(&s98[i].state,0,0));}
   s->r.aoa.next_step=s->r.aoa.last_request=s->r.aoa.request_status=0;
   other_node=other_vid=other_pid=other_ifnum=other_class=other_tick=0;
   acc_state=ACC_IDLE;acc_node=acc_usb=acc_iface=acc_ep_in=acc_ep_out=acc_mps_in=acc_mps_out=0;
   acc_requested=acc_pipe_in=acc_pipe_out=acc_closed=acc_open_in_rc=acc_open_out_rc=acc_request_status=acc_out_len=0;
   acc_in.xfer=acc_in.submit=acc_in.status=acc_in.actual=acc_in.length=acc_in.xi=acc_in.xp[0]=acc_in.xp[1]=acc_in.xp[2]=acc_in.xp[3]=0;ILCX(&acc_in.state,S98_IDLE,ILCX(&acc_in.state,0,0));
   acc_out.xfer=acc_out.submit=acc_out.status=acc_out.actual=acc_out.length=acc_out.xi=acc_out.xp[0]=acc_out.xp[1]=acc_out.xp[2]=acc_out.xp[3]=0;ILCX(&acc_out.state,S98_IDLE,ILCX(&acc_out.state,0,0));
   s->r.status=10;
  }
  acc_leave();
 }
 if(!unlock_stack(s))s->r.status=173;
}
#endif
static void arm(STATE*s,const WCHAR*pin_path){
 DWORD row[8],len;HMODULE pin;WCHAR loaded_path[MAX_PATH];
 if(stack_poisoned){s->r.status=123;return;}
 #ifdef N57_MODEL_ONLY
 if(session_retained||model_is_revoked()){s->r.status=107;return;}
#endif
 if(s->r.registration){s->r.status=107;return;}
 if(s->r.pinned){s->r.status=112;return;}
 if(!verify(s))return;
 /* Never load a caller-selected DLL: establish the actual loaded module path first. */
 len=GetModuleFileNameW(instance,loaded_path,MAX_PATH);
 if(!len||len>=MAX_PATH||!path_valid(loaded_path,len,HY_CAPTURE_DLL)||!path_eq(loaded_path,pin_path)){s->r.status=113;return;}
 pin=LoadKernelLibrary(loaded_path);
 if(!pin){s->r.status=110;s->r.last_error=GetLastError();return;}
 if(pin!=instance){FreeLibrary(pin);s->r.status=111;return;}
 s->r.pinned=(DWORD)pin;
 if(!lock_stack(s,120)){unpin(s);return;}
 if(!baseline(s)){if(unlock_stack(s))unpin(s);return;}
 zero(s->r.ep0,sizeof(s->r.ep0));zero(s->r.event,sizeof(s->r.event));zero(s->r.profile,sizeof(s->r.profile));s->r.profiles=s->r.profile_drops=0;s->r.arm_tick=GetTickCount();s->r.stop_tick=0;s->r.events=0;s->seen=s->dropped=0;s->enabled=1;s->r.stopped=0;
 #ifdef N57_MODEL_ONLY
 N50_Init(&model_lifecycle);s->r.control_busy=N50_IDLE;session_retained=1;
#endif
 s->r.reg_result=((REGISTER)s->r.register_code)(1,ops,observer_name,0,&s->r.registration);
 if(s->r.reg_result||!s->r.registration){s->enabled=0;s->r.status=121;}
 else if(find_registration(s,s->r.registration,row)!=0||row[0]!=(DWORD)ops||row[1]!=1||row[2]!=(DWORD)observer_name||row[3]||row[6]){s->enabled=0;s->r.status=122;}
 else{s->r.armed=1;s->r.status=10;acc_register(s,row);}
 if(!unlock_stack(s)){s->enabled=0;return;}
 #ifndef N57_MODEL_ONLY
 if(!s->r.registration)unpin(s);
#endif
}
#ifdef N57_MODEL_ONLY
/* A stopped session is NOT an unloaded session. Status 131 is only an idle
 * snapshot, not a proof of native quiescence. Close/Deinit deliberately fail. */
static BOOL retained_stop(STATE*s){
 N51_Input input={0,ep_read,s->r.registration,(DWORD)ops,(DWORD)observer_name,0}; N50_View view;
 session_halted=1;model_revoke();ILCX(&s->enabled,0,1);
 if(stack_poisoned){s->r.status=123;return FALSE;}
 s->r.status=132;
 if(!s->r.registration)return FALSE;
 if(!lock_stack(s,200))return FALSE;
 input.active_callbacks=(DWORD)active_callbacks;
 if(input.active_callbacks)s->r.status=130;
 else if(model_enter()){
  if(!model_is_faulted()&&N51_View(&input,&view)){
   N50_StopAccepting(&model_lifecycle);
   N52_Observe(&model_lifecycle,&view);s->r.control_busy=model_lifecycle.phase;
   if(N50_CanUnregister(&model_lifecycle,&view)){s->r.status=131;s->r.sample_valid=1;}
   else s->r.status=model_lifecycle.phase==N50_FAULT?132:130;
   sample_lifecycle(s);
  }
  model_leave();
 }else s->r.status=130;
 if(!unlock_stack(s))s->r.sample_valid=0;
 if(model_is_faulted()){s->r.status=136;s->r.sample_valid=0;}
 return FALSE;
}
#endif
static BOOL stop(STATE*s){
 DWORD row[8],found;BOOL ok;
#ifdef N57_MODEL_ONLY
 if(session_retained)return retained_stop(s);
#endif
 s->enabled=0;
 if(stack_poisoned){s->r.status=123;return FALSE;}
 if(!s->r.registration){if(active_callbacks){s->r.status=202;return FALSE;}if(!unpin(s))return FALSE;s->r.armed=0;s->r.stopped=1;s->r.stop_tick=GetTickCount();s->r.status=20;return TRUE;}
 if(!lock_stack(s,200))return FALSE;
 found=find_registration(s,s->r.registration,row);
 if(found==2){s->r.status=201;unlock_stack(s);return FALSE;}
 if(active_callbacks){s->r.status=202;unlock_stack(s);return FALSE;}
 #ifdef N57_MODEL_ONLY
 /* Absence is not a valid release token for an active registration. */
 if(found!=0){s->r.status=205;unlock_stack(s);return FALSE;}
#endif
 if(found==0){
  N51_Input input={0,ep_read,s->r.registration,(DWORD)ops,(DWORD)observer_name,(DWORD)active_callbacks}; N50_View view;
  #ifdef N57_MODEL_ONLY
  N50_StopAccepting(&model_lifecycle);
  if(!N51_View(&input,&view)){s->r.status=203;unlock_stack(s);return FALSE;}
  N52_Observe(&model_lifecycle,&view);s->r.control_busy=model_lifecycle.phase;
  if(!N50_CanUnregister(&model_lifecycle,&view)){s->r.status=203;unlock_stack(s);return FALSE;}
#else
  if(!N51_View(&input,&view)||view.nodes!=0){s->r.status=203;unlock_stack(s);return FALSE;}
#endif
  ((UNREGISTER)s->r.unregister_code)(s->r.registration);
  if(find_registration(s,s->r.registration,NULL)!=1){s->r.status=204;unlock_stack(s);return FALSE;}
 }
 s->r.registration=0;s->r.armed=0;
 ok=unlock_stack(s);if(!ok||!unpin(s))return FALSE;
 s->r.stopped=1;s->r.stop_tick=GetTickCount();s->r.status=20;return TRUE;
}
BOOL WINAPI CAP_IOControl(DWORD,DWORD,void*,DWORD,void*,DWORD,DWORD*);
#ifdef IX35_CARLINK_DISPLAY
static BOOL carlink_copy_video(void *output,DWORD size,DWORD *returned){
 BOOL ok=FALSE;
 DWORD length=0;
 if(!output||!returned||!state||!acc_expected()||ILCX(&control,1,0))return FALSE;
 if(lock_stack(state,149)){
  if(acc_state==ACC_BOUND&&carlink_reading_body&&carlink_message_type==6&&
     acc_in.state==S98_DONE&&!acc_in.status&&acc_in.actual==carlink_read_size&&
     acc_in.actual<=4096&&size>=acc_in.actual&&acc_in.buf==acc_in_page){
   length=acc_in.actual;
   if(crf_mode)hy_crf(acc_in.buf,length,1);
   ok=CeSafeCopyMemory(output,acc_in.buf,length);
  }
  if(!unlock_stack(state))ok=FALSE;
 }
 ILCX(&control,0,1);
 return ok&&CeSafeCopyMemory(returned,&length,4);
}
#endif
BOOL WINAPI DllMain(HMODULE h,DWORD reason,void*reserved){(void)reserved;if(reason==1)instance=h;return TRUE;}
DWORD WINAPI CAP_Init(DWORD reg,DWORD bus){STATE*s;DWORD result=0;(void)reg;(void)bus;
 if(ILCX(&control,1,0))return 0;
 {HMODULE core=GetModuleHandleW(L"coredll.dll");
  if(core&&!hy_copy){hy_copy=(HY_COPY)GetProcAddressW(core,L"CeSafeCopyMemory");hy_tid=(HY_TID)GetProcAddressW(core,L"GetThreadId");hy_crf=(HY_CRF)GetProcAddressW(core,L"CacheRangeFlush");}}
 if(!hy_copy){ILCX(&control,0,1);return 0;}
 if(!state&&!stack_poisoned){
  s=(STATE*)LocalAlloc(0x40,sizeof(STATE));
  if(s){s->r.magic=CAP_MAGIC;s->r.version=CAP_VERSION;s->r.size=sizeof(CAP_REPORT);s->r.driver_code=(DWORD)&CAP_IOControl;s->r.probe_code=(DWORD)&observer_probe;s->r.ops_address=(DWORD)ops;s->r.instance=(DWORD)instance;state=s;result=CAP_MAGIC;}
 }
 ILCX(&control,0,1);return result;
}
BOOL WINAPI CAP_Deinit(DWORD ctx){STATE*s;BOOL ok=FALSE;
 if(ctx!=CAP_MAGIC)return FALSE;
#ifdef N57_MODEL_ONLY
 model_revoke();
#endif
 if(ILCX(&control,1,0))return FALSE;
 s=state;
#ifdef N57_MODEL_ONLY
 if(session_retained){ILCX(&control,0,1);return FALSE;}
#endif
 if(s){ok=stop(s);
  if(ok&&!s->r.registration&&!s->r.pinned&&!active_callbacks&&!stack_poisoned){state=NULL;LocalFree(s);}else ok=FALSE;
 }
 ILCX(&control,0,1);return ok;
}
DWORD WINAPI CAP_Open(DWORD ctx,DWORD a,DWORD b){DWORD result;(void)a;(void)b;
 if(ctx!=CAP_MAGIC||ILCX(&control,1,0))return 0;
 result=state&&!stack_poisoned?CAP_MAGIC:0;ILCX(&control,0,1);return result;
}
BOOL WINAPI CAP_Close(DWORD ctx){STATE*s;BOOL ok=FALSE;
 if(ctx!=CAP_MAGIC)return FALSE;
#ifdef N57_MODEL_ONLY
 model_revoke();
 /* No stack wait on implicit Close. Resources retained until reset. */
 return FALSE;
#endif
 if(ILCX(&control,1,0))return FALSE;
 s=state;if(s)ok=stop(s);ILCX(&control,0,1);return ok;
}
DWORD WINAPI CAP_Read(DWORD ctx,void*b,DWORD n){(void)ctx;(void)b;(void)n;SetLastError(50);return (DWORD)-1;}
DWORD WINAPI CAP_Write(DWORD ctx,const void*b,DWORD n){(void)ctx;(void)b;(void)n;SetLastError(50);return (DWORD)-1;}
DWORD WINAPI CAP_Seek(DWORD ctx,LONG d,DWORD o){(void)ctx;(void)d;(void)o;SetLastError(50);return (DWORD)-1;}
void WINAPI CAP_PowerUp(DWORD ctx){(void)ctx;}
void WINAPI CAP_PowerDown(DWORD ctx){
#ifdef N57_MODEL_ONLY
 if(ctx==CAP_MAGIC)model_revoke();
#else
 (void)ctx;
#endif
}
BOOL WINAPI CAP_IOControl(DWORD ctx,DWORD code,void*input,DWORD inbytes,void*output,DWORD outbytes,DWORD*returned){
 STATE*s;DWORD n=0,step_req=0;BOOL ok=FALSE;WCHAR pin_path[MAX_PATH];
 if(returned&&!CeSafeCopyMemory(returned,&n,4)){SetLastError(87);return FALSE;}
#ifdef IX35_CARLINK_DISPLAY
 if(code==CAP_CARLINK_VIDEO_CHUNK)return ctx==CAP_MAGIC&&!inbytes&&carlink_copy_video(output,outbytes,returned);
#endif
#ifdef IX35_CARLINK_PIPE_TEST
 if(code!=CAP_INFO&&code!=CAP_ARM&&code!=CAP_STOP&&code!=CAP_ACC
#ifdef IX35_CARLINK_VIDEO
    &&code!=CAP_CARLINK_HEARTBEAT
#endif
   ){SetLastError(87);return FALSE;}
#endif
 if(code==CAP_SEND||code==CAP_RECV)return acc_io(ctx,code,input,inbytes,output,outbytes,returned);
 if(code==CAP_CACHE)return cache_io(ctx,input,inbytes,output,outbytes,returned);
 if(ctx!=CAP_MAGIC||!(code==CAP_INFO||code==CAP_ARM||code==CAP_STOP||code==CAP_STEP||code==CAP_ACC||code==CAP_ROUND
#ifdef IX35_CARLINK_VIDEO
    ||code==CAP_CARLINK_HEARTBEAT
#endif
   )){SetLastError(87);return FALSE;}
 if(code==CAP_ARM){
  if(!input||inbytes<4||inbytes>sizeof(pin_path)||(inbytes&1)||!CeSafeCopyMemory(pin_path,input,inbytes)||!path_valid(pin_path,inbytes/2-1,HY_CAPTURE_DLL)){SetLastError(87);return FALSE;}
 }else if(code==CAP_STEP){if(!input||inbytes!=4||!CeSafeCopyMemory(&step_req,input,4)){SetLastError(87);return FALSE;}}
 else if(inbytes){SetLastError(87);return FALSE;}
 if(!output||outbytes<sizeof(CAP_REPORT)||!returned){SetLastError(122);return FALSE;}
 if(ILCX(&control,1,0)){SetLastError(170);return FALSE;}
 s=state;if(!s){ILCX(&control,0,1);SetLastError(87);return FALSE;}
 s->r.sample_valid=0;
 s->r.preflight_status=0;zero(&s->r.preflight,sizeof(s->r.preflight));
 if(code==CAP_ARM)arm(s,pin_path);else if(code==CAP_STOP)stop(s);
 else if(code==CAP_STEP)s98_request(s,step_req);
 else if(code==CAP_ACC)acc_request(s);
#ifdef IX35_CARLINK_VIDEO
 else if(code==CAP_CARLINK_HEARTBEAT)carlink_request_heartbeat(s);
#endif
 else if(code==CAP_ROUND)next_round(s);
#ifdef N57_MODEL_ONLY
 else if(session_halted||(session_retained&&model_is_revoked()))retained_stop(s);else model_info(s);
 s98_sample(s);acc_sample(s);
 if(model_is_faulted()){s->r.status=136;s->r.sample_valid=0;}
 s->r.retained=session_retained;s->r.halted=session_halted;
 s->r.diag_valid=0;
 if(model_enter()){
  DWORD i;BYTE *a=(BYTE*)&s->r.last_probe,*b=(BYTE*)&s->r.last_attach;
  s->r.probe_calls=(DWORD)ILCX(&probe_calls,0,0);
  s->r.attach_calls=(DWORD)ILCX(&attach_calls,0,0);
  s->r.gate_misses=(DWORD)ILCX(&gate_misses,0,0);
  for(i=0;i<N55_REASON_COUNT;i++){s->r.probe_reason[i]=probe_reason[i];s->r.attach_reason[i]=attach_reason[i];}
  for(i=0;i<sizeof(N55_DIAG);i++){a[i]=((BYTE*)&last_probe)[i];b[i]=((BYTE*)&last_attach)[i];}
  s->r.diag_valid=1;model_leave();
 }
 if(!s->r.sample_valid||model_is_faulted()||model_is_revoked()||active_callbacks){s->r.preflight_status=0;zero(&s->r.preflight,sizeof(s->r.preflight));}
#endif
 if(!ILCX(&s->ring_busy,1,0)){
  s->r.seen=(DWORD)s->seen;s->r.dropped=(DWORD)s->dropped;s->r.active=(DWORD)active_callbacks;
  ok=CeSafeCopyMemory(output,&s->r,sizeof(s->r));ILCX(&s->ring_busy,0,1);
 }
 ILCX(&control,0,1);
 if(!ok){SetLastError(170);return FALSE;}n=sizeof(CAP_REPORT);
 if(!CeSafeCopyMemory(returned,&n,4)){SetLastError(87);return FALSE;}return TRUE;
}

