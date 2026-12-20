/* Workshop-only endpoint. Cold boot, run from \Temp before MAP.
 * Reuse the stock mod's guarded activation, AOA handshake and HLNK transport.
 * No incoming paths, executables, registry writes or arbitrary IOCTLs. */
#define IX35_BRIDGE
#include "ui.h"
#define IDNO 7
#define IDOK 1
#define CREATE_ALWAYS 2
typedef struct {DWORD LowPart,HighPart;} LARGE_INTEGER;
BOOL QueryPerformanceCounter(LARGE_INTEGER*);
BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
BOOL DeviceIoControl(HANDLE,DWORD,void*,DWORD,void*,DWORD,DWORD*,void*);
HANDLE ActivateDeviceEx(const WCHAR*,void*,DWORD,void*);
LONG RegCreateKeyExW(HKEY,const WCHAR*,DWORD,WCHAR*,DWORD,DWORD,void*,HKEY*,DWORD*);
LONG RegSetValueExW(HKEY,const WCHAR*,DWORD,DWORD,const BYTE*,DWORD);
void Sleep(DWORD);
DWORD GetFileSize(HANDLE,DWORD*);
void *memcpy(void*,const void*,size_t);
void *memmove(void*,const void*,size_t);
#include "HyundaiDiag103.c"
#undef MessageBoxW
typedef struct {DWORD magic,result,state,status,actual,seq;} IO_HEAD;
static BYTE rxbuf[sizeof(IO_HEAD)+16384];
#ifdef IX35_CARPLAY_LIVE
static BYTE stream[262144+16384];
#else
static BYTE stream[256];
#endif
static DWORD stream_len,reg,pin,node,steps_sent,steps_ok,aoa_version;
static BOOL stable,car_step_tried,accessory,acc_bound,acc_sent;
static BOOL car_fetch(DWORD code){return fetch(code,L"BRIDGE",TRUE);}
#include "car103.c"
#include "hlnk103.c"

#ifdef IX35_CARPLAY_LIVE
static const WCHAR title[]=L"ix35 - Prototype CarPlay direct";
#include "ix35_carplay_stream.h"
#elif defined(IX35_V4)
static const WCHAR title[]=L"ix35 - Diagnostic V4";
#elif defined(IX35_V3)
static const WCHAR title[]=L"ix35 - Diagnostic V3";
#else
static const WCHAR title[]=L"ix35 - Diagnostic V2.1";
#endif
static BOOL installed_driver(void){
 static BYTE data[67072];
 DWORD got=0;
 HANDLE f=CreateFileW(capture_path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 if(f==INVALID_HANDLE_VALUE)return FALSE;
 BOOL ok=GetFileSize(f,0)==sizeof(data)&&ReadFile(f,data,sizeof(data),&got,0)&&got==sizeof(data);
 CloseHandle(f);
 return ok&&hl_crc(data,got)==0x512d26fdUL;
}

/* Numeric little-endian records only. One request at a time, no commands
 * changing the head unit. Responses echo the request followed by four u32. */
static __attribute__((noinline)) BOOL answer(const BYTE *req,BYTE *reply){
 if(hl_g32(req)!=0x35335849UL)return FALSE;
 DWORD a=0,b=0,c=0,d=0;
 switch(hl_g32(req+8)){
 case 1: a=2;b=GetTickCount();c=hl_peer_ver;d=packet.version;break;
 case 2:{
  MEMORYSTATUS m;
  m.dwLength=sizeof(m);GlobalMemoryStatus(&m);
  a=m.dwTotalPhys;b=m.dwAvailPhys;c=GetSystemMetrics(0);d=GetSystemMetrics(1);
  break;
 }
 case 3:
  if(!car_fetch(CAP_INFO)||packet.acc.state!=ACC_BOUND)return FALSE;
  a=packet.acc.mps_in;b=packet.acc.mps_out;c=packet.attaches;d=packet.detaches;break;
 case 4:a=hl_tx_frames;b=hl_rx_frames;c=hl_crc_err;d=hl_retx;break;
 default:return FALSE;
 }
 memcpy(reply,req,12);
 hl_p32(reply+12,a);hl_p32(reply+16,b);hl_p32(reply+20,c);hl_p32(reply+24,d);
 return TRUE;
}

#ifdef IX35_V3
#include "ix35_program.h"
#endif
static const WCHAR *run_bridge(void){
 DWORD mode=0x15,info[16],got=0;
 cp(capture_path,L"\\Storage Card\\Hyundai147\\HyundaiCapture103.dll");
 car_mode=quiet=1;logok=FALSE;hl_reset();
 if(!installed_driver())return L"Pilote 0.7.1 absent ou different.";
 if(!load_unit(&capture))return prefix_busy?L"USB occupe. Redemarrer sans toucher MAP.":L"Activation impossible.";
 if(!car_fetch(CAP_INFO)||packet.registration||packet.pinned||packet.retained||packet.armed||packet.stopped)
  return L"Etat initial du pilote incompatible.";
 if(!fetch(CAP_ARM,L"ARM",FALSE)||packet.status!=10||packet.signature_count!=11||
    packet.armed!=1||packet.retained!=1||packet.halted||packet.stopped||
    !packet.registration||!packet.pinned)return L"Controle du pilote refuse.";
 reg=packet.registration;pin=packet.pinned;
 if(!DeviceIoControl(capture.dev,CAP_CACHE,&mode,4,info,sizeof(info),&got,0)
    ||got!=sizeof(info)||info[1]!=mode)return L"Mode relais indisponible.";
 MessageBoxW(0,L"Branchez le Samsung, puis appuyez sur OK pour activer le mode accessoire USB.",title,0);
 DWORD start=GetTickCount();
 for(;;){
  if(!car_fetch(CAP_INFO))return L"Lecture du pilote impossible.";
  gen0=packet.attaches==packet.detaches?packet.generation:packet.generation-1;
  if(bound_sample(reg,pin)&&packet.preflight_status==1)break;
  if(GetTickCount()-start>60000)return L"Samsung non detecte.";
  Sleep(250);
 }
 if(!car_handshake())return L"Connexion USB impossible.";
#ifdef IX35_CARPLAY_LIVE
 return run_carplay_video();
#else
 for(;;){
 if(MessageBoxW(0,L"USB pret. Verifiez le debogage Wi-Fi. Attendez le signal du PC puis appuyez sur Oui. Non pour terminer.",title,MB_YESNO)!=IDYES)return L"Test annule.";
 if(!car_fetch(CAP_INFO)||packet.acc.state!=ACC_BOUND)return L"Samsung debranche.";
 stream_len=0;
 if(!hl_hello(0,30000))return L"AA Relay ne repond pas.";
#ifdef IX35_V3
#ifdef IX35_V4
 if(!hl_tx((const BYTE*)"IX35-V4\n",8))return L"Echec de transmission.";
#else
 if(!hl_tx((const BYTE*)"IX35-V3\n",8))return L"Echec de transmission.";
#endif
 DWORD done=0;
 start=GetTickCount();
 DWORD last=start;
 while(GetTickCount()-start<180000&&GetTickCount()-last<30000){
  if(hl_pump()==0xffffffffUL||hl_detached||!hl_up)break;
  if(done==16){
   if(!hl_count)break;
   Sleep(5);continue;
  }
  if(stream_len>=48){
   if(!run_program(stream))return L"Programme refuse ou liaison interrompue.";
   stream_len-=48;memmove(stream,stream+48,stream_len);
   done++;last=GetTickCount();
  }
  Sleep(5);
 }
 if(hl_up&&!hl_detached)hl_close();
 if(hl_usb_gone)return L"Liaison USB perdue.";
 if(done&&MessageBoxW(0,L"Verifiez le rapport PC. Refaire une session sans debrancher le Samsung ?",title,MB_YESNO)!=IDYES)
  return L"Fin du diagnostic.";
 if(!done)MessageBoxW(0,L"Aucun programme recu. Verifiez la liaison PC.",title,0);
#else
 if(!hl_tx((const BYTE*)"IX35-V2\n",8))return L"Echec de transmission.";
 start=GetTickCount();
 DWORD last=start,requests=0;
 while(GetTickCount()-start<300000&&GetTickCount()-last<30000){
  if(hl_pump()==0xffffffffUL||hl_detached||!hl_up)break;
  if(stream_len>=12){
   BYTE reply[28];
   if(!answer(stream,reply))return L"Protocole inattendu. Verifiez le serveur Android Auto.";
   stream_len-=12;memmove(stream,stream+12,stream_len);
   if(!hl_tx(reply,sizeof(reply)))return L"Echec de transmission.";
   requests++;last=GetTickCount();
  }
  Sleep(5);
 }
 if(requests)return L"Fin de session. Verifiez les resultats sur le PC.";
 if(hl_up&&!hl_detached)hl_close();
 if(hl_usb_gone)return L"Liaison USB perdue.";
 MessageBoxW(0,L"Aucune commande recue. Gardez le cable branche pour reessayer.",title,0);
#endif
 }
#endif
}
void WINAPI DiagEntry(void){
 static WCHAR exe[MAX_PATH];
 DWORD len=GetModuleFileNameW(0,exe,MAX_PATH);
#ifdef IX35_CARPLAY_LIVE
 if(!len||len>=MAX_PATH||!path_eq(exe,L"\\Temp\\IX35CarPlayLive.exe")||
    GetFileAttributesW(L"\\Temp\\IX35CarPlayView.exe")==0xffffffffU){
  MessageBoxW(0,L"Copiez les deux programmes dans My Device > Temp.",title,0);
#elif defined(IX35_V4)
 if(!len||len>=MAX_PATH||!path_eq(exe,L"\\Temp\\IX35Bridge4.exe")){
  MessageBoxW(0,L"Copiez IX35Bridge4.exe dans My Device > Temp et lancez la copie.",title,0);
#elif defined(IX35_V3)
 if(!len||len>=MAX_PATH||!path_eq(exe,L"\\Temp\\IX35Bridge3.exe")){
  MessageBoxW(0,L"Copiez IX35Bridge3.exe dans My Device > Temp et lancez la copie.",title,0);
#else
 if(!len||len>=MAX_PATH||!path_eq(exe,L"\\Temp\\IX35Bridge21.exe")){
  MessageBoxW(0,L"Copiez IX35Bridge21.exe dans My Device > Temp et lancez la copie.",title,0);
#endif
  ExitProcess(1);return;
 }
 if(MessageBoxW(0,L"Vehicule a l'arret, sans MAP. Retirez la cle et debranchez le telephone. Redemarrage obligatoire apres le test. Continuer ?",title,MB_YESNO)!=IDYES){
  ExitProcess(0);return;
 }
 const WCHAR *result=run_bridge();
 if(hl_up&&!hl_detached)hl_close();
 MessageBoxW(0,result,title,0);
 if(!activation_attempted){ExitProcess(1);return;}
 /* CAP_Close stops the resident driver. Match the mod's reset-only lifecycle. */
 MessageBoxW(0,L"Debranchez le Samsung et redemarrez le poste avant de reutiliser MAP.",title,0);
 for(;;)Sleep(60000);
}
