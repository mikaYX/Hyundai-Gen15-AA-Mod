/* Report the installed Hyundai147 client's USBware probe observations.
 * The diagnostic never requests AOA, opens a USB pipe or transfers payloads. */
#define IX35_BRIDGE
#include "ui.h"
#define IDOK 1
#define IDNO 7
#define MB_OKCANCEL 1
BOOL DeviceIoControl(HANDLE,DWORD,void*,DWORD,void*,DWORD,DWORD*,void*);
HANDLE ActivateDeviceEx(const WCHAR*,void*,DWORD,void*);
LONG RegCreateKeyExW(HKEY,const WCHAR*,DWORD,WCHAR*,DWORD,DWORD,void*,HKEY*,DWORD*);
LONG RegSetValueExW(HKEY,const WCHAR*,DWORD,DWORD,const BYTE*,DWORD);
DWORD GetFileSize(HANDLE,DWORD*);
HANDLE CreateThread(void*,DWORD,DWORD (*)(void*),void*,DWORD,DWORD*);
BOOL CopyFileW(const WCHAR*,const WCHAR*,BOOL);
void Sleep(DWORD);
#include "HyundaiDiag103.c"
#undef MessageBoxW

#ifdef IX35_CARLINK_PIPE_TEST
#define TRACE_EXE L"IX35CarlinkPipes.exe"
#ifdef IX35_CARLINK_EXCHANGE
#include "carlink_exchange.h"
#ifdef IX35_CARLINK_VIDEO
#ifdef IX35_CARLINK_DISPLAY
#define TRACE_REPORT L"CarlinkDisplay-report-00.txt"
#define TRACE_END L"END CARLINK DISPLAY\r\n"
#include "carlink_display_probe.h"
static const WCHAR trace_title[]=L"ix35 - Affichage CarPlay";
#else
#define TRACE_REPORT L"CarlinkVideo-report-00.txt"
#define TRACE_END L"END CARLINK VIDEO\r\n"
static const WCHAR trace_title[]=L"ix35 - Reception video CarPlay";
#endif
#else
#define TRACE_REPORT L"CarlinkExchange-report-00.txt"
#define TRACE_END L"END CARLINK EXCHANGE\r\n"
static const WCHAR trace_title[]=L"ix35 - Echange USB Carlinkit";
#endif
#else
#define TRACE_REPORT L"CarlinkPipes-report-00.txt"
#define TRACE_END L"END CARLINK PIPES\r\n"
static const WCHAR trace_title[]=L"ix35 - Test des canaux Carlinkit";
#endif
#else
#define TRACE_EXE L"IX35USBwareTrace.exe"
#define TRACE_REPORT L"USBwareTrace-report-00.txt"
#define TRACE_END L"END USBWARE TRACE\r\n"
static const WCHAR trace_title[]=L"ix35 - Trace USBware";
#endif
static WCHAR external_path[MAX_PATH];
static volatile DWORD trace_stop;
static DWORD trace_start,trace_samples,trace_failures,trace_last,trace_models;
static DWORD trace_carlink,trace_control;

static BOOL stock_capture(void){
#ifdef IX35_CARLINK_PIPE_TEST
 static BYTE data[IX35_CARLINK_DLL_SIZE];
 const DWORD expected_crc=IX35_CARLINK_DLL_CRC;
#else
 static BYTE data[67072];
 const DWORD expected_crc=0x512d26fdUL;
#endif
 DWORD n=0,i,j,crc=0xffffffffUL;
 HANDLE f=CreateFileW(capture_path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 BOOL valid;
 if(f==INVALID_HANDLE_VALUE)return FALSE;
 valid=GetFileSize(f,0)==sizeof(data)&&ReadFile(f,data,sizeof(data),&n,0)&&n==sizeof(data);
 CloseHandle(f);
 if(!valid)return FALSE;
 for(i=0;i<n;i++){
  crc^=data[i];
  for(j=0;j<8;j++)crc=(crc>>1)^(crc&1?0xedb88320UL:0);
 }
 return (crc^0xffffffffUL)==expected_crc;
}

static BOOL trace_file(void){
 static WCHAR filename[]=L"\\Temp\\" TRACE_REPORT;
 const DWORD digit=COUNT(filename)-7;
 const WCHAR bom=0xfeff;
 DWORD i,written;
 for(i=0;i<100;i++){
  filename[digit]=(WCHAR)(L'0'+i/10);
  filename[digit+1]=(WCHAR)(L'0'+i%10);
  logh=CreateFileW(filename,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
  if(logh!=INVALID_HANDLE_VALUE)break;
  if(GetLastError()!=80&&GetLastError()!=183)return FALSE;
 }
 if(logh==INVALID_HANDLE_VALUE)return FALSE;
 cp(outpath,filename);
 return WriteFile(logh,&bom,2,&written,0)&&written==2;
}

static BOOL trace_usb_copy(void){
 WIN32_FIND_DATAW f;
 HANDLE files=FindFirstFileW(L"\\*",&f);
 BOOL saved=FALSE;
 if(files==INVALID_HANDLE_VALUE)return FALSE;
 do{
  WCHAR *end;
  if(!(f.dwFileAttributes&0x10)||f.cFileName[0]==L'.'||slen(f.cFileName)>190)continue;
  cp(external_path,L"\\");
  cp(external_path+1,f.cFileName);
  cp(external_path+slen(external_path),L"\\IX35Diag\\");
  end=external_path+slen(external_path);
  cp(end,TRACE_EXE);
  if(GetFileAttributesW(external_path)==0xffffffffUL)continue;
  for(DWORD i=0;i<100;i++){
   cp(end,TRACE_REPORT);
   DWORD n=slen(end);
   end[n-6]=(WCHAR)(L'0'+i/10);
   end[n-5]=(WCHAR)(L'0'+i%10);
   if(CopyFileW(outpath,external_path,TRUE)){saved=TRUE;break;}
   if(GetLastError()!=80&&GetLastError()!=183)break;
  }
 }while(!saved&&FindNextFileW(files,&f));
 FindClose(files);
 return saved;
}

static BOOL trace_fetch(DWORD code){
 DWORD n=0;
 return DeviceIoControl(capture.dev,code,0,0,&packet,sizeof(packet),&n,0)&&
  n==sizeof(packet)&&packet.magic==CAP_MAGIC&&packet.version==CAP_VERSION&&packet.size==sizeof(packet);
}
static BOOL trace_read(void){return trace_fetch(CAP_INFO);}

static BOOL trace_sample(void){
 const CAP_AOA_REPORT *a=&packet.aoa;
 trace_samples++;
 if(!trace_read()){trace_failures++;return FALSE;}
 trace_models=packet.probe_calls;
 if(a->other_probes==trace_last)return TRUE;
 trace_last=a->other_probes;
 field(L"t_ms=",GetTickCount()-trace_start);
 field(L"observer_probes=",trace_models);
 field(L"other_probes=",trace_last);
 hf(L"vid=",a->other_vid);hf(L"pid=",a->other_pid);
 field(L"interface=",a->other_ifnum);hf(L"class_subclass_protocol_interface=",a->other_class);
 if(a->other_device[0]==18&&a->other_device[1]==1&&
    a->other_vid==(DWORD)(a->other_device[8]|(a->other_device[9]<<8))&&
    a->other_pid==(DWORD)(a->other_device[10]|(a->other_device[11]<<8))){
  byteshex(L"device_descriptor=",a->other_device,18);
  if(a->other_vid==0x1314&&(a->other_pid==0x1520||a->other_pid==0x1521))trace_carlink++;
 }
 if((a->other_class&0xffffff)==0x500608)trace_control++;
 checkpoint();
 return TRUE;
}

static DWORD trace_monitor(void *unused){
 DWORD i;
 (void)unused;
 for(i=0;i<720&&!trace_stop;i++){trace_sample();Sleep(250);}
 return 0;
}

static BOOL trace_phase(const WCHAR *name,const WCHAR *prompt){
 HANDLE worker;
 DWORD result;
 add(L"\r\nPHASE ");add(name);nl();checkpoint();
 trace_stop=0;
 worker=CreateThread(0,0,trace_monitor,0,0,0);
 if(!worker){field(L"Thread error=",GetLastError());return FALSE;}
 result=MessageBoxW(0,prompt,trace_title,MB_OKCANCEL);
 trace_stop=1;
 /* The report buffer is owned by the worker until it returns. */
 if(WaitForSingleObject(worker,10000)!=0){
  MessageBoxW(0,L"Capture bloquee. Le rapport partiel reste dans Temp. Redemarrez le poste.",trace_title,0);
  for(;;)Sleep(60000);
 }
 CloseHandle(worker);
 trace_sample();
 return result==IDOK;
}

#ifdef IX35_CARLINK_PIPE_TEST
#ifdef IX35_CARLINK_EXCHANGE
#ifdef IX35_CARLINK_VIDEO
static BOOL carlink_video_waiting;
static DWORD carlink_last_heartbeat;
#endif
static BOOL carlink_transfer_active(DWORD state){
 return state==S98_QUEUED||state==S98_RUNNING||state==S98_SUBMITTED;
}

static DWORD carlink_timeout(void){
#ifdef IX35_CARLINK_VIDEO
 if(carlink_video_waiting)return 45000;
#endif
 return 20000;
}

static BOOL carlink_wait_reply(DWORD started){
 while(GetTickCount()-started<carlink_timeout()){
#ifdef IX35_CARLINK_DISPLAY
  display_heartbeat();
#endif
#ifdef IX35_CARLINK_VIDEO
  DWORD now=GetTickCount();
  if(carlink_video_waiting&&now-carlink_last_heartbeat>=2000){
   if(trace_fetch(CAP_CARLINK_HEARTBEAT))carlink_last_heartbeat=now;
  }
#endif
  if(!trace_read()||packet.acc.state!=ACC_BOUND)return FALSE;
  if(packet.acc.in_state==S98_DONE&&packet.acc.out_state==S98_DONE)
   return !packet.acc.in_status&&!packet.acc.out_status&&
          packet.acc.out_actual==sizeof(carlink_open_request);
  if(packet.acc.in_state!=S98_DONE&&!carlink_transfer_active(packet.acc.in_state))return FALSE;
  if(packet.acc.out_state!=S98_DONE&&packet.acc.out_state!=S98_IDLE&&
     !carlink_transfer_active(packet.acc.out_state))return FALSE;
  Sleep(20);
 }
 return FALSE;
}

static BOOL carlink_read_next(DWORD started){
 return GetTickCount()-started<carlink_timeout()&&trace_fetch(CAP_ACC)&&
        packet.acc.request_status==140&&carlink_wait_reply(started);
}

#ifdef IX35_CARLINK_VIDEO
static BOOL carlink_drain_video_message(DWORD started,DWORD size,DWORD type){
 DWORD remaining=size;
 while(remaining){
  DWORD expected=remaining>4096?4096:remaining;
  if(!carlink_read_next(started)||packet.acc.in_actual!=expected){
   field(L"Payload bytes received before failure=",size-remaining);
   return FALSE;
  }
#ifdef IX35_CARLINK_DISPLAY
  if(type==6){
   DWORD received=0;
   if(size>sizeof(display_unit)||
      !DeviceIoControl(capture.dev,CAP_CARLINK_VIDEO_CHUNK,0,0,
                       display_unit+size-remaining,expected,&received,0)||received!=expected){
    add(L"Could not copy the full video chunk.\r\n");
    return FALSE;
   }
  }
#endif
  if(remaining==size&&type==2&&expected>=4)
   field(L"Phone type=",carlink_word(packet.acc.reply));
  if(remaining==size&&type==6&&expected>=20){
   DWORD i,shown=expected<64?expected:64;
   field(L"Video width=",carlink_word(packet.acc.reply));
   field(L"Video height=",carlink_word(packet.acc.reply+4));
   field(L"Video declared bytes=",carlink_word(packet.acc.reply+12));
   for(i=20;i+3<shown;i++)
    if(packet.acc.reply[i]==0&&packet.acc.reply[i+1]==0&&packet.acc.reply[i+2]==1)
     field(L"H264 NAL type in prefix=",packet.acc.reply[i+3]&31);
  }
  remaining-=expected;
 }
#ifdef IX35_CARLINK_DISPLAY
 if(type==6)display_submit(size);
#endif
 return TRUE;
}

static DWORD carlink_video_test(void){
 DWORD started=GetTickCount(),count=0,i;
 carlink_video_waiting=TRUE;
 carlink_last_heartbeat=started-2000;
 add(L"\r\nPHASE IPHONE VIDEO\r\n");
 checkpoint();
#ifdef IX35_CARLINK_DISPLAY
 for(i=0;i<100&&count<30;i++){
#else
 for(i=0;i<60&&count<3;i++){
#endif
  DWORD type,size;
  if(!carlink_read_next(started)){add(L"Video phase read stopped or timed out.\r\n");break;}
  if(!carlink_message_header(packet.acc.reply,packet.acc.in_actual)){
   add(L"Invalid or oversized message in video phase.\r\n");break;
  }
  type=carlink_word(packet.acc.reply+8);
  size=carlink_word(packet.acc.reply+4);
  field(L"Stream message type=",type);
  field(L"Stream payload announced=",size);
  if(!carlink_drain_video_message(started,size,type))break;
  if(type==6&&size>20){count++;field(L"Complete video messages=",count);}
  checkpoint();
 }
#ifdef IX35_CARLINK_DISPLAY
 display_finish();
#endif
 field(L"Video received=",count!=0);
 return count;
}
#endif

static BOOL carlink_start_when_connected(void){
 DWORD started=GetTickCount();
 add(L"\r\nPHASE CARLINK AUTOMATIC\r\n");
 checkpoint();
 while(GetTickCount()-started<45000){
  if(trace_sample()){
   if(packet.acc.state==ACC_BOUND){
    BOOL queued=trace_fetch(CAP_ACC)&&packet.acc.request_status==140;
    field(L"Automatic Open queued=",queued);
    field(L"Request status=",packet.acc.request_status);
    return queued;
   }
   if(packet.acc.state==ACC_GONE){
    add(L"Carlinkit disconnected before Open could be queued.\r\n");
    return FALSE;
   }
  }
  Sleep(100);
 }
 add(L"No Carlinkit detected within 45 seconds.\r\n");
 return FALSE;
}

static BOOL carlink_pipe_test(void){
 BOOL queued,reply=FALSE;
 DWORD i,started;
#ifdef IX35_CARLINK_VIDEO
 if(MessageBoxW(0,L"Appuyez sur OK, branchez le Carlinkit au poste, puis connectez l'iPhone au Carlinkit comme d'habitude. Gardez les deux branches jusqu'au prochain message.",trace_title,MB_OKCANCEL)!=IDOK)return FALSE;
#else
 if(MessageBoxW(0,L"Appuyez sur OK, puis branchez le Carlinkit seul. Laissez-le branche jusqu'au prochain message. Le test demarre automatiquement.",trace_title,MB_OKCANCEL)!=IDOK)return FALSE;
#endif
 queued=carlink_start_when_connected();
 started=GetTickCount();
 if(queued&&carlink_wait_reply(started)){
  for(i=0;i<12;i++){
   DWORD length,type;
   if(!carlink_message_header(packet.acc.reply,packet.acc.in_actual)){
    add(L"Invalid or oversized header.\r\n");break;
   }
   length=carlink_word(packet.acc.reply+4);
   type=carlink_word(packet.acc.reply+8);
   field(L"Message index=",i+1);
   field(L"Message type=",type);
   field(L"Payload announced=",length);
   if(type==1&&length!=28){add(L"Unexpected Open payload length.\r\n");break;}
   if(length){
    if(!carlink_read_next(started)){add(L"Payload read failed or timed out.\r\n");break;}
    field(L"Payload received=",packet.acc.in_actual);
    if(packet.acc.in_actual!=length)break;
   }
   if(type==1){
    reply=TRUE;
    field(L"Reply width=",carlink_word(packet.acc.reply));
    field(L"Reply height=",carlink_word(packet.acc.reply+4));
    field(L"Reply fps=",carlink_word(packet.acc.reply+8));
    field(L"Reply format=",carlink_word(packet.acc.reply+12));
    field(L"Reply packet maximum=",carlink_word(packet.acc.reply+16));
    break;
   }
   if(i+1<12&&!carlink_read_next(started)){add(L"Next header read failed or timed out.\r\n");break;}
  }
 }
 field(L"Exchange passed=",reply);
#ifdef IX35_CARLINK_VIDEO
 if(reply)carlink_video_test();
#else
 fetch(CAP_INFO,L"EXCHANGE RESULT",TRUE);
#endif
 checkpoint();
 return trace_phase(L"DETACH",L"Retirez le Carlinkit, remettez la cle USB et attendez 10 secondes avant OK.");
}
#else
static BOOL carlink_pipe_test(void){
 DWORD i;
 BOOL passed=FALSE;
 if(!trace_phase(L"CARLINK",L"Branchez seulement le Carlinkit. Attendez 10 secondes puis OK."))return FALSE;
 if(trace_read()&&packet.acc.state==ACC_BOUND&&fetch(CAP_ACC,L"OPEN AND CLOSE ONLY",FALSE)&&
    packet.acc.request_status==140){
  for(i=0;i<40;i++){
   if(!trace_read())break;
   if(packet.acc.in_state!=S98_QUEUED&&packet.acc.in_state!=S98_RUNNING){
    passed=packet.acc.in_state==S98_DONE&&packet.acc.guard_gate==1&&
           !packet.acc.open_in_rc&&!packet.acc.open_out_rc&&(packet.acc.closed&3)==3;
    break;
   }
   Sleep(250);
  }
 }
 field(L"Pipe test passed=",passed);
 field(L"Open IN status=",packet.acc.open_in_rc);field(L"Open OUT status=",packet.acc.open_out_rc);
 field(L"Pipe close flags=",packet.acc.closed);field(L"Task state=",packet.acc.in_state);
 field(L"Request status=",packet.acc.request_status);field(L"Last matcher reason=",packet.acc.last_reason);
 hf(L"Endpoint IN=",packet.acc.ep_in);hf(L"Endpoint OUT=",packet.acc.ep_out);
 field(L"IN max packet=",packet.acc.mps_in);field(L"OUT max packet=",packet.acc.mps_out);
 checkpoint();
 return trace_phase(L"DETACH",L"Retirez le Carlinkit, remettez la cle USB et attendez 10 secondes avant OK.");
}
#endif
#endif

void WINAPI DiagEntry(void){
 BOOL armed=FALSE,complete=FALSE,saved=FALSE;
 DWORD n=GetModuleFileNameW(0,path,MAX_PATH);
 if(!n||n>=MAX_PATH||!path_eq(path,L"\\Temp\\" TRACE_EXE)){
  MessageBoxW(0,L"Copiez " TRACE_EXE L" dans My Device > Temp et lancez la copie.",trace_title,0);
  goto finish;
 }
 cp(capture_path,L"\\Storage Card\\" HY_FOLDER L"\\" HY_CAPTURE_DLL);
 if(!stock_capture()){
  MessageBoxW(0,L"Pilote attendu absent ou different. Aucun pilote active.",trace_title,0);
  goto finish;
 }
 if(MessageBoxW(0,L"Poste redemarre, sans MAP. Retirez la cle. Aucun Samsung ni iPhone. OK pour observer USBware. Redemarrage apres le test.",trace_title,MB_OKCANCEL)!=IDOK)goto finish;
 if(!trace_file()){
  if(logh!=INVALID_HANDLE_VALUE)CloseHandle(logh);
  MessageBoxW(0,L"Impossible de creer le rapport dans Temp.",trace_title,0);goto finish;
 }
 trace_start=GetTickCount();
#ifdef IX35_CARLINK_PIPE_TEST
#ifdef IX35_CARLINK_EXCHANGE
#ifdef IX35_CARLINK_VIDEO
 add(L"IX35 Carlinkit startup and video receive ABI11\r\n");
 capture.keyprefix=L"Software\\IX35CarlinkVideo";
#else
 add(L"IX35 Carlinkit startup messages and Open reply ABI11\r\n");
 capture.keyprefix=L"Software\\IX35CarlinkExchange";
#endif
#else
 add(L"IX35 Carlinkit open and close only ABI11\r\nNo USB payload transfers.\r\n");
 capture.keyprefix=L"Software\\IX35CarlinkPipes";
#endif
#else
 add(L"IX35 USBware trace ABI11\r\nSource: Hyundai147 probe callback. No USB requests sent by diagnostic.\r\n");
 capture.keyprefix=L"Software\\IX35USBwareTrace";
#endif
 if(load_unit(&capture)&&trace_read()&&!packet.registration&&!packet.pinned&&!packet.armed){
  armed=fetch(CAP_ARM,L"ARM",FALSE)&&packet.status==10&&packet.signature_count==11&&
   packet.armed==1&&packet.retained==1&&!packet.halted&&!packet.stopped&&packet.registration&&packet.pinned;
  if(armed){
#ifdef IX35_CARLINK_PIPE_TEST
   complete=carlink_pipe_test();
#else
   complete=trace_phase(L"EMPTY",L"Laissez la prise vide pendant 5 secondes, puis OK.")
    &&trace_phase(L"CARLINK",L"Branchez le Carlinkit seul. Attendez 20 secondes puis OK.")
    &&trace_phase(L"CONTROL",L"Retirez le Carlinkit et remettez la cle USB. Attendez 10 secondes puis OK.");
#endif
  }
  if(packet.registration)fetch(CAP_STOP,L"RETAINED STOP",TRUE);
 }
 field(L"Armed=",armed);field(L"Complete=",complete);field(L"Samples=",trace_samples);
 field(L"Observer probes=",trace_models);field(L"Foreign probes=",trace_last);
 field(L"Read failures=",trace_failures);field(L"Carlink descriptor samples=",trace_carlink);
 field(L"Storage class samples=",trace_control);
 add(TRACE_END);
 saved=checkpoint();
 if(!CloseHandle(logh))saved=FALSE;
 while(saved&&!trace_usb_copy()){
  if(MessageBoxW(0,L"Remettez la cle du diagnostic dans la prise puis OK pour copier le rapport. Annuler conserve le rapport dans Temp.",trace_title,MB_OKCANCEL)!=IDOK){saved=FALSE;break;}
 }
#ifdef IX35_CARLINK_DISPLAY
 if(saved&&(display_was_started||(display_capture_bytes&&!display_capture_failed))){
  WCHAR viewer_path[MAX_PATH];
  DWORD length=slen(external_path);
  if(length>=4&&length+6<MAX_PATH){
   cp(viewer_path,external_path);
   if(display_was_started){
    cp(viewer_path+length-4,L"-view.txt");
    CopyFileW(L"\\Storage Card\\CarlinkUSB\\CarlinkDisplay-view.txt",viewer_path,TRUE);
   }
   if(display_capture_bytes&&!display_capture_failed){
    cp(viewer_path+length-4,L".h264");
    CopyFileW(L"\\Storage Card\\CarlinkUSB\\CarlinkDisplay.h264",viewer_path,TRUE);
   }
  }
 }
#ifdef IX35_CARLINK_REFERENCE
 if(saved&&MessageBoxW(0,L"L'essai du flux direct est termine. Afficher l'extrait CarPlay converti sur PC pendant environ 24 secondes ?",trace_title,MB_YESNO)==IDYES){
  PROCESS_INFORMATION reference;
  if(CreateProcessW(L"\\Temp\\IX35CarlinkReference.exe",0,0,0,FALSE,0,0,0,0,&reference)){
   CloseHandle(reference.thread);
   if(WaitForSingleObject(reference.process,35000)==0){
    WCHAR reference_path[MAX_PATH];
    DWORD length=slen(external_path);
    if(length>=4&&length+16<MAX_PATH){
     cp(reference_path,external_path);
     cp(reference_path+length-4,L"-reference-view.txt");
     CopyFileW(L"\\Storage Card\\CarlinkUSB\\CarlinkReference-view.txt",reference_path,TRUE);
    }
   }
   CloseHandle(reference.process);
  }else MessageBoxW(0,L"Le clip converti n'a pas demarre.",trace_title,0);
 }
#endif
#endif
 MessageBoxW(0,saved?external_path:outpath,trace_title,0);
finish:
 if(activation_attempted){
  MessageBoxW(0,L"Retirez la cle et redemarrez le poste avant de reutiliser MAP.",trace_title,0);
  for(;;)Sleep(60000);
 }
 /* No registered driver exists on this path. */
 ExitProcess(0);
}
