/* Diag103: USB100 launcher (AOA handshake, accessory, VERSION, TLS) plus the encrypted
 * Android Auto session, H.264 capture to phone_video.haa and the Play103 run.
 * Retain process until reset. */
#include <windows.h>
#undef ExitProcess
#ifdef IX35_BRIDGE
#define ExitProcess(code) ((void)TerminateProcess((HANDLE)0x42,(code)))
#else
#define ExitProcess(code) ((void)TerminateProcess(GetCurrentProcess(),(code)))
#endif
#include "capture12.h"
#include "diag103_path.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))

static WCHAR report[8192];
static DWORD used, truncated;
#include "navctl.h"
static DWORD car_mode,quiet,car_end_seen,car_ending;static NAVCTL*ctl;
static void au_play(DWORD k,const BYTE*p,DWORD n);static void au_focus(DWORD type);static void mic_request(DWORD open);static void mic_ack(void);
static void car_tick(void);static void car_session_begin(void);static void car_session_end(void);
static void car_config(const BYTE*p,DWORD n);static void car_focus_setup(void);static void car_focus_request(DWORD mode);
static WCHAR path[MAX_PATH], outpath[MAX_PATH], capture_path[MAX_PATH];
static DWORD dirlen;
static BOOL activation_attempted;
static HANDLE logh=INVALID_HANDLE_VALUE;  static BOOL logok=TRUE;


static void ch(WCHAR c) {
    if(quiet)return;
    if(used<COUNT(report)-80) {report[used++]=c;report[used]=0;}
    else truncated=1;
}
static void add(const WCHAR *s){while(*s && !truncated) ch(*s++);}
static void nl(void){add(L"\r\n");}
static void dec(DWORD n){DWORD d=1000000000UL;while(d>1 && n<d)d/=10;do{ch((WCHAR)(L'0'+n/d));n%=d;d/=10;}while(d);}

static void field(const WCHAR *s,DWORD n){add(s);dec(n);nl();}

static WCHAR lower(WCHAR c){return c>=L'A' && c<=L'Z'?(WCHAR)(c+32):c;}
static BOOL same(const WCHAR *a,const WCHAR *b){while(*a && *b && lower(*a)==lower(*b)){a++;b++;}return *a==*b;}
static void cp(WCHAR *d,const WCHAR *s){while((*d++=*s++)!=0){} }

static BOOL checkpoint(void){
 DWORD n=0,bytes=used*2;
 if(car_mode){   /* a full card or a long report must never stop the session */
  if(bytes&&logok&&(!WriteFile(logh,report,bytes,&n,NULL)||n!=bytes||!FlushFileBuffers(logh)))logok=FALSE;
  used=truncated=0;report[0]=0;return TRUE;}
 if(!logok)return FALSE;
 if(truncated || (bytes && (!WriteFile(logh,report,bytes,&n,NULL)||n!=bytes)) || !FlushFileBuffers(logh))logok=FALSE;
 used=0;report[0]=0;return logok;
}
static void sibling(WCHAR *dest,const WCHAR *name){DWORD i;for(i=0;i<dirlen;i++)dest[i]=path[i];cp(dest+i,name);}
static BOOL startlog(void){
 DWORD n=0;static const WCHAR bom=0xfeff;
 {static WCHAR nn[]=L"HyundaiDiag103-report-2.txt";DWORD k,e;
  sibling(outpath,L"HyundaiDiag103-report.txt");
  logh=CreateFileW(outpath,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
  for(k=2;k<=9&&logh==INVALID_HANDLE_VALUE;k++){e=GetLastError();if(e!=80&&e!=183)break;
   nn[22]=(WCHAR)(L'0'+k);sibling(outpath,nn);
   logh=CreateFileW(outpath,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);}}
 if(logh==INVALID_HANDLE_VALUE)return FALSE;
 if(!WriteFile(logh,&bom,2,&n,NULL)||n!=2||!FlushFileBuffers(logh)){CloseHandle(logh);logh=INVALID_HANDLE_VALUE;return FALSE;}
 return TRUE;
}

static CAP_REPORT packet;
/* car mode: no dialogs; the text goes to the report */
static int hy_box(HWND w,const WCHAR*text,const WCHAR*title,UINT type){
 if(car_mode){add(L"[box] ");add(title);add(L": ");add(text);nl();return type==MB_YESNO?IDNO:IDOK;}
 return MessageBoxW(w,text,title,type);
}
#undef MessageBoxW
#define MessageBoxW hy_box

typedef struct {const WCHAR*dll,*prefix,*name,*keyprefix;WCHAR keypath[128];HANDLE active,dev;BOOL created;} UNIT;
static UNIT capture={capture_path,L"CAP",L"CAP1:",L"Software\\HyundaiDiag103Capture",{0},NULL,INVALID_HANDLE_VALUE,FALSE};
static void hex(DWORD v){int i;static const WCHAR digits[]=L"0123456789ABCDEF";add(L"0x");for(i=28;i>=0;i-=4)ch(digits[(v>>i)&15]);}
static void hf(const WCHAR*s,DWORD v){add(s);hex(v);nl();}
static DWORD slen(const WCHAR*s){DWORD n=0;while(s[n])n++;return n;}
static BOOL val(HKEY k,const WCHAR*name,DWORD type,const void*data,DWORD size){LONG rc;
 rc=RegSetValueExW(k,name,0,type,(const BYTE*)data,size);add(name);field(L" write status: ",rc);return checkpoint()&&rc==0;
}
static BOOL prefix_busy=FALSE;
static BOOL prefix_free(const WCHAR*name){
 HKEY root,k;LONG rc;DWORD i,n,t,b;WCHAR sub[128],value[128];BOOL free=TRUE;
 rc=RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"Drivers\\Active",0,0,&root);
 if(rc){field(L"Cannot check active device names: ",rc);checkpoint();return FALSE;}
 for(i=0;i<128;i++){
  n=COUNT(sub);rc=RegEnumKeyExW(root,i,sub,&n,NULL,NULL,NULL,NULL);
  if(rc==ERROR_NO_MORE_ITEMS)break;if(rc||n>=COUNT(sub)){free=FALSE;break;}sub[n]=0;
  rc=RegOpenKeyExW(root,sub,0,0,&k);if(rc){free=FALSE;break;}
  b=sizeof(value);t=0;rc=RegQueryValueExW(k,L"Name",NULL,&t,(LPBYTE)value,&b);RegCloseKey(k);
  if(rc==ERROR_FILE_NOT_FOUND)continue;
  if(rc||t!=REG_SZ||b<2||b>sizeof(value)||(b&1)){free=FALSE;break;}
  value[b/2-1]=0;if(same(value,name)){free=FALSE;prefix_busy=TRUE;break;}
 }
 if(i==128)free=FALSE;RegCloseKey(root);add(name);field(L" prefix available: ",free);checkpoint();return free;
}
static BOOL load_unit(UNIT*u){
 HKEY k=NULL;DWORD v,disp=0,err;LONG rc;BOOL result=FALSE;
 add(L"\r\nLoading ");add(u->dll);nl();if(!checkpoint())return FALSE;
 v=GetFileAttributesW(u->dll);if(v==0xffffffffUL||(v&0x10)){add(L"DLL missing/directory.\r\n");checkpoint();return FALSE;}
 if(!prefix_free(u->name))return FALSE;
 {DWORD t;for(t=1;t<=9;t++){
  cp(u->keypath,u->keyprefix);if(t>1){WCHAR s[2];s[0]=(WCHAR)(L'0'+t);s[1]=0;cp(u->keypath+slen(u->keypath),s);}
  rc=RegCreateKeyExW(HKEY_LOCAL_MACHINE,u->keypath,0,NULL,0,0x2001f,NULL,&k,&disp);field(L"Create registry status: ",rc);
  if(rc){k=NULL;goto done;}if(disp==1)break;
  add(L"Existing key from an earlier run, left untouched: ");add(u->keypath);nl();RegCloseKey(k);k=NULL;if(!checkpoint())goto done;}
  if(t>9){add(L"No free registry key name.\r\n");goto done;}}
 add(L"Registry key: ");add(u->keypath);nl();u->created=TRUE;
 if(!checkpoint())goto done;
 if(!val(k,L"Dll",REG_SZ,u->dll,(slen(u->dll)+1)*2)||!val(k,L"Prefix",REG_SZ,u->prefix,8))goto done;
 v=1;if(!val(k,L"Index",REG_DWORD,&v,4))goto done;v=0;if(!val(k,L"Flags",REG_DWORD,&v,4))goto done;
 RegCloseKey(k);k=NULL;add(L"Before ActivateDeviceEx\r\n");if(!checkpoint())goto done;
 activation_attempted=TRUE;u->active=ActivateDeviceEx(u->keypath,NULL,0,NULL);err=u->active?0:GetLastError();hf(L"Activation handle: ",(DWORD)u->active);field(L"Activation error: ",err);
 if(!u->active||!checkpoint())goto done;
 u->dev=CreateFileW(u->name,0xc0000000UL,0,NULL,OPEN_EXISTING,0,NULL);err=u->dev==INVALID_HANDLE_VALUE?GetLastError():0;field(L"Device open error: ",err);
 result=u->dev!=INVALID_HANDLE_VALUE&&checkpoint();
 done:if(k)RegCloseKey(k);checkpoint();return result;
}
/* No CloseHandle(capture.dev), DeactivateDevice or RegDeleteKey after activation,
 * even on missing/bad ARM reply. Process exit may invoke CAP_Close implicitly. */
static void byteshex(const WCHAR*label,const BYTE*p,DWORD n){DWORD i;static const WCHAR digits[]=L"0123456789ABCDEF";add(label);for(i=0;i<n;i++){ch(digits[p[i]>>4]);ch(digits[p[i]&15]);ch(L' ');}nl();}
static void diaglast(const WCHAR*label,const N55_DIAG*d){add(label);nl();field(L"Reason: ",d->reason);hf(L"Candidate node: ",d->node);hf(L"VID: ",d->vid);hf(L"PID: ",d->pid);hf(L"Interface: ",d->ifnum);hf(L"Config pointer: ",d->cfg);hf(L"Interface pointer: ",d->ifdesc);field(L"Descriptor flags: ",d->flags);if(d->flags&1)byteshex(L"Device: ",d->dev,18);if(d->flags&2)byteshex(L"Config: ",d->config,62);if(d->flags&4)byteshex(L"Interface bytes: ",d->iface,9);}
static void diagnostics(void){DWORD i;field(L"Diagnostic copy valid: ",packet.diag_valid);if(!packet.diag_valid)return;
 field(L"Probe calls: ",packet.probe_calls);field(L"Attach calls: ",packet.attach_calls);field(L"Callback gate misses: ",packet.gate_misses);
 for(i=0;i<N55_REASON_COUNT;i++){if(packet.probe_reason[i]||packet.attach_reason[i]){field(L"Reason index: ",i);field(L"Probe count: ",packet.probe_reason[i]);field(L"Attach count: ",packet.attach_reason[i]);}}
 diaglast(L"Last target probe",&packet.last_probe);diaglast(L"Last target attach",&packet.last_attach);
}

static DWORD step_input;
static void aoa_report(void){
 const CAP_AOA_REPORT*a=&packet.aoa;DWORD i;
 field(L"Last step request: ",a->last_request);field(L"Request status: ",a->request_status);field(L"Next step: ",a->next_step);
 field(L"Gate ranges: ",a->gate_ranges);field(L"Gate bytes: ",a->gate_bytes);hf(L"Gate RVA: ",a->gate_rva);
 hf(L"Semaphore A: ",a->semA);hf(L"Semaphore B: ",a->semB);hf(L"Queue2 thread: ",a->q2thread);hf(L"Queue2 flags: ",a->q2flags);
 hf(L"Queue2 thread id: ",a->q2tid);hf(L"Start thread id: ",a->start_tid);
 for(i=0;i<a->next_step&&i<S98_STEPS;i++){
  const CAP_STEP_REPORT*s=&a->step[i];
  field(L"Step: ",i);field(L" state: ",s->state);byteshex(L" setup: ",s->setup,8);
  field(L" create/enqueue rc: ",s->create_rc|s->enqueue_rc);field(L" guard gate: ",s->guard_gate);hf(L" guard thread id: ",s->guard_tid);
  hf(L" guard A wait: ",s->guard_a);hf(L" guard B wait: ",s->guard_b);field(L" check rc: ",s->check_rc);
  hf(L" submit rc: ",s->submit_rc);hf(L" transfer: ",s->xfer);hf(L" USB status: ",s->usb_status);
  field(L" length: ",s->actual);field(L" expected: ",s->length);if(!i)byteshex(L" reply: ",s->reply,2);
 }
 field(L"Other probes: ",a->other_probes);
 if(a->other_probes){hf(L"Other node: ",a->other_node);hf(L"Other VID: ",a->other_vid);hf(L"Other PID: ",a->other_pid);
  hf(L"Other interface: ",a->other_ifnum);hf(L"Other class/sub/proto/if: ",a->other_class);byteshex(L"Other device: ",a->other_device,18);}
 {const CAP_ACC_REPORT*c=&packet.acc;
  hf(L"ACC registration: ",c->reg);field(L"ACC register rc: ",c->reg_rc);field(L"ACC state: ",c->state);hf(L"ACC node: ",c->node);
  field(L"ACC attaches: ",c->attaches);field(L"ACC detaches: ",c->detaches);field(L"ACC probe calls: ",c->probe_calls);
  field(L"ACC probe matches: ",c->probe_match);field(L"ACC last reason: ",c->last_reason);
  if(c->attaches){byteshex(L"ACC interface: ",c->ifdesc,9);byteshex(L"ACC endpoints: ",c->epdesc,16);
   hf(L"ACC EP IN: ",c->ep_in);hf(L"ACC EP OUT: ",c->ep_out);field(L"ACC MPS IN: ",c->mps_in);field(L"ACC MPS OUT: ",c->mps_out);}
  field(L"ACC request status: ",c->request_status);
  if(c->request_status==140){field(L"ACC guard gate: ",c->guard_gate);hf(L"ACC guard thread id: ",c->guard_tid);
   hf(L"ACC guard A wait: ",c->guard_a);hf(L"ACC guard B wait: ",c->guard_b);
   field(L"ACC open IN rc: ",c->open_in_rc);field(L"ACC open OUT rc: ",c->open_out_rc);hf(L"ACC pipe IN: ",c->pipe_in);hf(L"ACC pipe OUT: ",c->pipe_out);
   field(L"ACC IN state: ",c->in_state);hf(L"ACC IN submit: ",c->in_submit);hf(L"ACC IN USB status: ",c->in_status);field(L"ACC IN length: ",c->in_actual);
   field(L"ACC OUT state: ",c->out_state);hf(L"ACC OUT submit: ",c->out_submit);hf(L"ACC OUT USB status: ",c->out_status);field(L"ACC OUT length: ",c->out_actual);
   byteshex(L"ACC reply: ",c->reply,c->in_actual<64?c->in_actual:64);}
  field(L"ACC pipes closed at detach: ",c->closed);}
}
/* A step is still in flight while queued, running or submitted. */
static BOOL step_busy(DWORD i){DWORD s=packet.aoa.step[i].state;return s==S98_QUEUED||s==S98_RUNNING||s==S98_SUBMITTED;}
static BOOL step_ok(DWORD i){const CAP_STEP_REPORT*s=&packet.aoa.step[i];return s->state==S98_DONE&&!s->usb_status&&s->actual==s->length;}
static BOOL fetch(DWORD code,const WCHAR *label,BOOL force){
 DWORD n=0,err;BOOL ok;
 add(L"\r\n=== ");add(label);add(L" ===\r\n");field(L"Tick before IOCTL: ",GetTickCount());
 if(!checkpoint()&&!force)return FALSE;
 ok=DeviceIoControl(capture.dev,code,code==CAP_ARM?(void*)capture_path:code==CAP_STEP?(void*)&step_input:NULL,code==CAP_ARM?(slen(capture_path)+1)*2:code==CAP_STEP?4:0,&packet,sizeof(packet),&n,NULL);
 err=ok?0:GetLastError();field(L"IOCTL success: ",ok);field(L"IOCTL error: ",err);field(L"Bytes returned: ",n);
 if(!ok||n!=sizeof(packet)||packet.magic!=CAP_MAGIC||packet.version!=CAP_VERSION||packet.size!=sizeof(packet)){add(L"Invalid or missing ABI11 reply.\r\n");checkpoint();return FALSE;}
 field(L"Status: ",packet.status);field(L"Signatures: ",packet.signature_count);hf(L"Registration: ",packet.registration);hf(L"Pin: ",packet.pinned);
 field(L"Armed: ",packet.armed);field(L"Retained: ",packet.retained);field(L"Halted: ",packet.halted);field(L"Stopped: ",packet.stopped);
 field(L"Sample valid: ",packet.sample_valid);field(L"Phase: ",packet.control_busy);field(L"Generation: ",packet.generation);
 field(L"Attaches: ",packet.attaches);field(L"Detaches: ",packet.detaches);hf(L"Node: ",packet.bound_node);field(L"Accepting: ",packet.accepting);field(L"Active callbacks: ",packet.active);
 diagnostics();
 field(L"Preflight status: ",packet.preflight_status);
 aoa_report();
 if(packet.preflight_status){
  hf(L"EP0 bus: ",packet.preflight.bus);hf(L"EP0 pipe: ",packet.preflight.pipe);
  hf(L"EP0 queue head: ",packet.preflight.queue_head);hf(L"EP0 queue tail: ",packet.preflight.queue_tail);
  field(L"Polling: ",packet.preflight.polling);field(L"Dead: ",packet.preflight.dead);
  hf(L"Power context: ",packet.preflight.power_context);hf(L"Power bus: ",packet.preflight.power_bus);
  field(L"Power state: ",packet.preflight.power_state);field(L"Bus suspended: ",packet.preflight.bus_suspended);
 }
 return checkpoint();
}
static DWORD gen0,round_no;
static BOOL bound_sample(DWORD reg,DWORD pin){
 return packet.status==10&&packet.signature_count==11&&packet.registration==reg&&reg&&packet.pinned==pin&&pin&&packet.armed==1&&packet.retained==1&&!packet.halted&&!packet.stopped&&packet.sample_valid==1&&packet.control_busy==2&&packet.generation==gen0+1&&packet.attaches==gen0+1&&packet.detaches==gen0&&packet.bound_node&&packet.accepting==1&&!packet.active;
}
static BOOL idle_sample(DWORD reg,DWORD pin){
 return packet.status==131&&packet.signature_count==11&&packet.registration==reg&&reg&&packet.pinned==pin&&pin&&packet.armed==1&&packet.retained==1&&packet.halted==1&&!packet.stopped&&packet.sample_valid==1&&!packet.control_busy&&!packet.bound_node&&!packet.accepting&&!packet.active&&packet.attaches==packet.detaches;
}
#ifndef IX35_BRIDGE
#include "tls103.c"
#include "aa103.c"
#include "round103.c"
#include "audio103.c"
#include "car103.c"
void WINAPI DiagEntry(void){
 DWORD len,i;
 len=GetModuleFileNameW(NULL,path,MAX_PATH);
 if(!len||len>=MAX_PATH||!path_valid(path,len,L"HyundaiDiag103.exe")){MessageBoxW(NULL,L"Invalid path. Use Storage Card\\Hyundai147 only.",L"Diag103 USB EXPERIMENT",MB_OK);ExitProcess(0);return;}
 dirlen=len;while(dirlen&&path[dirlen-1]!=L'\\')dirlen--;
 sibling(capture_path,L"HyundaiCapture103.dll");
 {const WCHAR*c=GetCommandLineW();if(c&&c[0]==L'c'&&c[1]==L'a'&&c[2]==L'r')car_mode=1;}
 /* USB103: every file the session needs, checked before anything is activated. */
 {static const WCHAR*need[]={L"HyundaiCapture103.dll",L"HyundaiTLS15.dll",L"HyundaiPlay103.exe",L"DecodeFilter.dll",L"VideoRenderer.dll",L"hu_cert.der",L"hu_key.der"};
  WCHAR q[MAX_PATH];DWORD j;
  for(j=0;j<sizeof(need)/sizeof(need[0]);j++){sibling(q,need[j]);if(GetFileAttributesW(q)==0xffffffffUL){MessageBoxW(NULL,need[j],L"Diag103: brak pliku obok EXE",MB_OK);ExitProcess(0);return;}}}
 if(car_mode){car_main();return;}
 volumes_at_start();
 if(MessageBoxW(NULL,L"EXPERIMENTAL. Park safely. Remove all USB devices. Phone disconnected. Android Auto session and video capture (about 1-2 min). Reset required. OK to proceed, Cancel to exit.",L"Diag103 setup",MB_OKCANCEL)!=IDOK){ExitProcess(0);return;}
 if(!startlog()){MessageBoxW(NULL,L"Cannot create report (report-9 already exists, or card not writable). Copy and delete old HyundaiDiag103-report*.txt.",L"Diag103",MB_OK);ExitProcess(0);return;}
 add(L"Diag103 EXPERIMENTAL - retained USB client, ABI11\r\nAOA, VERSION, TLS, Android Auto session, H.264 capture, Play103. First run on WinCE.\r\n");if(!checkpoint())goto finish;
 if(!load_unit(&capture))goto finish;
 /* Version gate before ARM; do not activate client with a stale packet. */
 if(!fetch(CAP_INFO,L"PRE ARM ABI",FALSE)||packet.registration||packet.pinned||packet.retained||packet.armed||packet.stopped)goto finish;
 attempted=TRUE;
 if(!fetch(CAP_ARM,L"ARM",FALSE)||packet.status!=10||packet.signature_count!=11||packet.armed!=1||packet.retained!=1||packet.halted||packet.stopped||!packet.registration||!packet.pinned)goto detach;
 reg=packet.registration;pin=packet.pinned;gen0=packet.generation;
 /* USB103 v3: up to 9 attempts with this one driver load. */
 for(round_no=1;;round_no++){
  if(round_no>1){
   for(;;){
    if(fetch(CAP_ROUND,L"NEXT ATTEMPT",FALSE)&&packet.status==10&&packet.attaches==packet.detaches)break;
    if(MessageBoxW(NULL,L"Telefon nie jest jeszcze odlaczony albo radio go jeszcze zwalnia. Odlacz telefon, odczekaj 10 s i nacisnij OK. Anuluj = koniec prob.",L"Diag103 - kolejna proba",MB_OKCANCEL)!=IDOK)goto stop_now;
   }
   gen0=packet.generation;session_reset();
   stable=accessory=acc_bound=acc_sent=aa_reply=FALSE;node=aoa_version=steps_sent=steps_ok=aa_major=aa_minor=aa_status=0;
  }
  add(L"\r\n######## ATTEMPT ");dec(round_no);add(L" ########\r\n");if(!checkpoint())goto stop_now;
  {static BYTE b[1024];hl_mode=read_sibling(L"PRZEKAZNIK.txt",b,sizeof(b))>0;}   /* v12: relay mode (read_sibling returns 0 when the file fills the buffer: v12 had 8 B -> never on) */
  cache_query(hl_mode?0x15:5);field(L"Relay mode (PRZEKAZNIK.txt, phone app Przekaznik AA): ",hl_mode);
  if(MessageBoxW(NULL,L"Connect phone directly (as for Diag67), unlocked, then OK after 10 seconds. Cancel aborts.",L"Diag103 connect",MB_OKCANCEL)!=IDOK){if(round_no==1)goto detach;goto stop_now;}
  stable=TRUE;t0=GetTickCount();
  /* Three consecutive bound samples with a passing read-only preflight. */
  for(i=0;i<3;i++){
   if(i)Sleep(2000);
   field(L"Sample index: ",i);
   if(!fetch(CAP_INFO,L"BOUND SAMPLE",FALSE)||!bound_sample(reg,pin)||packet.preflight_status!=1){stable=FALSE;break;}
   if(!i)node=packet.bound_node;
   if(node!=packet.bound_node){stable=FALSE;break;}
  }
  if(i!=3)stable=FALSE;
  if(stable){
   for(i=0;i<S98_STEPS;i++){
    DWORD k;step_input=i;
    if(!fetch(CAP_STEP,L"AOA STEP REQUEST",FALSE)||packet.aoa.request_status!=140)break;
    steps_sent=i+1;
    for(k=0;k<20;k++){
     Sleep(k?500:1500);
     if(!fetch(CAP_INFO,L"AOA STEP STATUS",FALSE))break;
     if(!step_busy(i)||(i==S98_STEPS-1&&k>=2))break;
    }
    if(i==S98_STEPS-1)break;            /* START: the phone leaves the bus */
    if(!step_ok(i))break;
    steps_ok=i+1;
    if(!i){aoa_version=packet.aoa.step[0].reply[0]|((DWORD)packet.aoa.step[0].reply[1]<<8);if(aoa_version!=1&&aoa_version!=2)break;}
   }
   if(steps_sent==S98_STEPS){
    for(i=0;i<30;i++){
     Sleep(500);
     if(!fetch(CAP_INFO,L"ACCESSORY WAIT",FALSE))break;
     if(packet.acc.state==ACC_BOUND)break;
    }
    accessory=packet.aoa.other_vid==0x18d1&&(packet.aoa.other_pid==0x2d00||packet.aoa.other_pid==0x2d01);
    acc_bound=packet.acc.state==ACC_BOUND;
    if(acc_bound){
     if(hl_mode){
      acc_sent=fetch(CAP_ACC,L"RELAY PIPES OPEN",FALSE)&&packet.acc.request_status==140;
      aa_reply=acc_sent&&hl_open_version(&aa_major,&aa_minor,&aa_status);
      field(L"Relay answered (HELLO): ",hl_up);field(L"Relay VERSION_RESPONSE: ",aa_reply);
      if(!aa_reply){hl_report();add(L"Relay: no answer - is Przekaznik AA installed, allowed for the accessory, and the head unit server running?\r\n");}
     }else{
     acc_sent=fetch(CAP_ACC,L"AA VERSION REQUEST",FALSE)&&packet.acc.request_status==140;
     for(i=0;acc_sent&&i<24;i++){
      Sleep(i?500:1000);
      if(!fetch(CAP_INFO,L"AA VERSION STATUS",FALSE))break;
      if(packet.acc.in_state!=S98_QUEUED&&packet.acc.in_state!=S98_RUNNING&&packet.acc.in_state!=S98_SUBMITTED)break;
     }
     {const BYTE*r=packet.acc.reply;
      aa_reply=acc_sent&&packet.acc.in_state==S98_DONE&&!packet.acc.in_status&&packet.acc.in_actual>=12&&
       r[0]==0&&r[4]==0&&r[5]==2;
      if(aa_reply){aa_major=((DWORD)r[6]<<8)|r[7];aa_minor=((DWORD)r[8]<<8)|r[9];aa_status=r[10]|((DWORD)r[11]<<8);}}
     }
     if(aa_reply&&aa_status!=0xffff)tls_stage();
    }
   }
  }
  MessageBoxW(NULL,L"Note what the phone shows. Then disconnect phone, wait 10 seconds, OK. Keep DLL and registry intact.",L"Diag103 disconnect",MB_OK);
  attempt_summary();
  if(round_no>=9||MessageBoxW(NULL,L"Sprobowac jeszcze raz, bez restartu radia?\r\n(telefon ma byc odlaczony)",L"Diag103 - kolejna proba",MB_YESNO)!=IDYES)break;
 }
 goto stop_now;
 detach:
 MessageBoxW(NULL,L"Note what the phone shows. Then disconnect phone, wait 10 seconds, OK. Keep DLL and registry intact.",L"Diag103 disconnect",MB_OK);
 stop_now:
 fetchok=fetch(CAP_STOP,L"RETAINED STOP",TRUE);idle=fetchok&&idle_sample(reg,pin)&&packet.generation==packet.attaches;
 finish:
 if(summarized!=round_no)attempt_summary();
 add(L"\r\n=== FINAL ===\r\n");field(L"ARM attempted: ",attempted);field(L"Attempts: ",round_no);
 field(L"Best attempt: ",best_round);field(L"Detached idle sample: ",idle);
 verdict_line(L"VERDICT=",best_rank,best_steps);
 field(L"Activation attempted: ",activation_attempted);field(L"Activation handle present: ",capture.active!=NULL);field(L"Retain process until restart: ",activation_attempted);
 add(L"No explicit driver close, deactivate or key deletion.\r\n[END OF REPORT]\r\n");saved=checkpoint();if(!CloseHandle(logh))saved=FALSE;
 if(saved)copy_reports();
 if(activation_attempted){
  /* Never intentionally exit after activation, even when it failed or logging failed. */
  for(;;){MessageBoxW(NULL,saved?L"Report saved. Unplug phone. Hold EJECT, press and turn VOLUME until radio restarts. Do not exit or rerun.":L"Report incomplete. Unplug phone. Hold EJECT, press and turn VOLUME until radio restarts. Do not rerun.",L"Diag103 RESET REQUIRED",MB_OK);Sleep(1000);}
 }
 if(prefix_busy)MessageBoxW(NULL,L"Poprzedni test jest nadal zaladowany w radiu (brak restartu). Nic nie uruchomiono. Zrestartuj radio: przytrzymaj EJECT, nacisnij i przekrec VOLUME. Potem uruchom HyundaiDiag103.exe ponownie.",L"Diag103 - najpierw restart radia",MB_OK);
 else MessageBoxW(NULL,saved?outpath:L"Incomplete report. No retry.",L"Diag103 - no activation",MB_OK);ExitProcess(0);
}
#endif
