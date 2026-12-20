/* HyundaiNav - stage 2 NAV/MAP-button launcher for the Hyundai i40 GEN15 radio (fw 8.2.6).
 *
 * Built three times from this file (build.ps1): NAV_MODE 1 = launcher (installed as
 * \Storage Card\LGENavi\eXpedi_CE.exe), 2 = NavInstall.exe, 3 = NavRestore.exe.
 *
 * Lisa.exe (radio main program) starts the navigation at boot and talks to it (from Lisa.exe GEN15):
 *  - finds it with FindWindowW(L"LGENavi") (process table at 0x755a4, entry 0x14);
 *  - Lisa -> nav: message 0x806C, wParam = command, lParam = argument; posted, except 0x0E (ignition off)
 *    which is sent; commands seen in the code: 1 NAV key, 2 other key, 0x48 show the navigation screen
 *    (ChangetoNavScreen waits up to 3 s for "screen changed"), many others (logged here);
 *  - nav -> Lisa: PostMessage(FindWindowW(L"LISA"), 0x8321, command, lParam); 0x1F EXEC_SUCCESS (stops
 *    Lisa's 30 s "navigation failed" timer), 0x24 READY_TO_DIE, 0x27 SCREEN_CHANGED (lParam = screen id,
 *    not 310/358; sets Lisa's event, Lisa hides its own screens).
 *  - "Go Out" (Snowball.exe service menu): start \Windows\explorer.exe and post LISA 0x8064 with
 *    wParam = (7 << 16) | 0x700A (CmnMsg format: sender SNOWBALL, IDM_SNOWBALL_LISA_CLOSE_ALL_APPLICATIONS).
 *  - 0x35 (1/0) rear view camera on/off, 0x30 (1/0) phone call on/off, 0x29 display off, 0x2B sleep.
 * Stage 2: the MAP key shows Android Auto at once. The service (HyundaiDiag103.exe "car", newest \Storage Card\
 * Hyundai1xx with CAR.txt) is started by the first MAP press - never at boot, so a fault in it cannot stop the radio
 * from starting - and keeps running in the background; other keys, the camera and calls only take the picture away.
 * Shared state: src/navctl.h. Log: \Storage Card\HyundaiNav\nav_log.txt (sent to the phone with the reports). */
#include "windows.h"
#include "ui.h"
#include "navctl.h"
#ifndef NAV_MODE
#define NAV_MODE 1
#endif
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
BOOL PostMessageW(HWND,UINT,WPARAM,LPARAM);HWND FindWindowW(const WCHAR*,const WCHAR*);BOOL SetForegroundWindow(HWND);
BOOL MoveFileW(const WCHAR*,const WCHAR*);BOOL CopyFileW(const WCHAR*,const WCHAR*,BOOL);BOOL DeleteFileW(const WCHAR*);
BOOL CreateDirectoryW(const WCHAR*,void*);DWORD SetFilePointer(HANDLE,LONG,LONG*,DWORD);DWORD GetFileSize(HANDLE,DWORD*);
void*memset(void*,int,size_t);
typedef struct {WORD wYear,wMonth,wDayOfWeek,wDay,wHour,wMinute,wSecond,wMilliseconds;} SYSTEMTIME;
void GetLocalTime(SYSTEMTIME*);
typedef struct {DWORD dwData,cbData;const BYTE*lpData;} COPYDATASTRUCT;
#define OPEN_ALWAYS 4
#define CREATE_ALWAYS 2

/* Marker the installer and the restore program look for (only our own file is ever replaced/removed). */
static const WCHAR nav_marker[]=L"HYUNDAI-NAV-LAUNCHER-4";
static const WCHAR NAV_DIR[]=L"\\Storage Card\\LGENavi";
static const WCHAR NAV_EXE[]=L"\\Storage Card\\LGENavi\\eXpedi_CE.exe";
static const WCHAR NAV_ORIG[]=L"\\Storage Card\\LGENavi\\eXpedi_CE.orig.exe";
static const WCHAR OWN_DIR[]=L"\\Storage Card\\HyundaiNav";
/* Launcher: English -> French -> Polish. Keep the existing English flag for older releases. */
static const WCHAR EN_FILE[]=L"\\Storage Card\\HyundaiNav\\english.txt";static BOOL en;
#define TR(p,e) (en?(e):(p))
static void set_english(BOOL on){
 HANDLE h;en=on;
 if(on){h=CreateFileW(EN_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}else DeleteFileW(EN_FILE);
}
#if NAV_MODE==1
static const WCHAR FR_FILE[]=L"\\Storage Card\\HyundaiNav\\francais.txt";
static BOOL fr;
#define TR3(p,e,f) (fr?(f):TR(p,e))
static void next_language(void){
 if(fr){
  if(!DeleteFileW(FR_FILE))return;
  fr=FALSE;
  set_english(FALSE);
 }else if(en){
  HANDLE h=CreateFileW(FR_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(h==INVALID_HANDLE_VALUE)return;
  CloseHandle(h);
  fr=TRUE;
 }else set_english(TRUE);
}
#endif
/* ---- text helpers (no CRT) ---- */
static DWORD wlen(const WCHAR*s){DWORD n=0;while(s[n])n++;return n;}
static void wcpy(WCHAR*d,const WCHAR*s){while((*d++=*s++)!=0);}
static void wcat(WCHAR*d,const WCHAR*s){wcpy(d+wlen(d),s);}
static BOOL weq(const WCHAR*a,const WCHAR*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static void wdec(WCHAR*d,DWORD n){WCHAR r[12];DWORD i=0;do{r[i++]=(WCHAR)(L'0'+n%10);n/=10;}while(n);d+=wlen(d);while(i)*d++=r[--i];*d=0;}
static void whex(WCHAR*d,DWORD n){static const WCHAR x[]=L"0123456789ABCDEF";int i;d+=wlen(d);*d++=L'0';*d++=L'x';for(i=28;i>=0;i-=4)*d++=x[(n>>i)&15];*d=0;}
static void wdec2(WCHAR*d,DWORD n){if(n<10)wcat(d,L"0");wdec(d,n);}

/* ---- log / report file (UTF-16 with BOM), append ---- */
static HANDLE logh=INVALID_HANDLE_VALUE;
static void log_open(const WCHAR*p,BOOL append){
 DWORD w;static const WCHAR bom=0xfeff;
 logh=CreateFileW(p,GENERIC_WRITE,FILE_SHARE_READ,0,append?OPEN_ALWAYS:CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 if(logh==INVALID_HANDLE_VALUE)return;
 if(append&&GetFileSize(logh,0)>1000000){CloseHandle(logh);logh=CreateFileW(p,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(logh==INVALID_HANDLE_VALUE)return;}
 if(SetFilePointer(logh,0,0,2)==0)WriteFile(logh,&bom,2,&w,0);
}
static void log_line(const WCHAR*s){
 WCHAR t[48];DWORD w;SYSTEMTIME st;
 if(logh==INVALID_HANDLE_VALUE)return;
 GetLocalTime(&st);t[0]=0;wdec2(t,st.wHour);wcat(t,L":");wdec2(t,st.wMinute);wcat(t,L":");wdec2(t,st.wSecond);
 wcat(t,L" [");wdec(t,GetTickCount());wcat(t,L"] ");
 WriteFile(logh,t,wlen(t)*2,&w,0);WriteFile(logh,s,wlen(s)*2,&w,0);WriteFile(logh,L"\r\n",4,&w,0);FlushFileBuffers(logh);
}

#if NAV_MODE==1
/* ================================ launcher ================================ */
#define LISA_MSG 0x8321
#define NAV_MSG 0x806C
#define CMD_EXEC_SUCCESS 0x1F
#define CMD_READY_TO_DIE 0x24
#define CMD_SCREEN_CHANGED 0x27
#define SCREEN_ID 1
static HWND navw;static BOOL nav_on,camera,call,exec_sent,win_shown,menu;static DWORD start_tick;
static DWORD seen_hint,hint_on,hint_t;static NAVCTL*ctl;static NAVCTL ctl_dummy;static HANDLE service;static DWORD seen_player,seen_service,last_state=99,last_detail,last_player;
HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD,const WCHAR*);void*MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,DWORD);
static void note(const WCHAR*s){log_line(s);}
static void note_msg(const WCHAR*what,DWORD msg,DWORD wp,DWORD lp){
 WCHAR s[128];s[0]=0;wcat(s,what);wcat(s,L" msg=");whex(s,msg);wcat(s,L" wParam=");whex(s,wp);wcat(s,L" lParam=");whex(s,lp);note(s);
}
static HWND lisa(void){return FindWindowW(L"LISA",0);}
static BOOL to_lisa(DWORD cmd,DWORD lp){
 HWND l=lisa();BOOL ok=l?PostMessageW(l,LISA_MSG,cmd,lp):FALSE;
 WCHAR s[96];s[0]=0;wcat(s,L"-> LISA 0x8321 cmd=");whex(s,cmd);wcat(s,L" lParam=");whex(s,lp);wcat(s,ok?L" ok":L" FAILED (no LISA window)");note(s);
 return ok;
}
/* The one place that decides what is on the screen. The picture first when it has to go (the player hides itself
 * within 10 ms), our window underneath carries the menu / status text. */
static void apply(void){
 BOOL win=nav_on&&!camera&&!call,pic=win&&!menu&&!hint_on;
 if(!pic)ctl->want_visible=0;
 if(win!=win_shown){win_shown=win;ShowWindow(navw,win?5:0);if(win)SetForegroundWindow(navw);}
 if(win)InvalidateRect(navw,0,TRUE);
 if(pic)ctl->want_visible=1;
}
static BOOL service_alive(void){return service&&WaitForSingleObject(service,0)!=0;}
/* Newest \Storage Card\Hyundai1xx folder with the car-mode service (CAR.txt next to HyundaiDiag103.exe). */
static BOOL find_aa(WCHAR*out){
 WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW(L"\\Storage Card\\Hyundai1*",&f);WCHAR best[MAX_PATH],p[MAX_PATH];BOOL any=FALSE;
 if(h==INVALID_HANDLE_VALUE)return FALSE;
 do{if(!(f.dwFileAttributes&0x10)||wlen(f.cFileName)!=10)continue;
  p[0]=0;wcat(p,L"\\Storage Card\\");wcat(p,f.cFileName);wcat(p,L"\\CAR.txt");
  if(GetFileAttributesW(p)==0xffffffffUL)continue;
  if(!any||f.cFileName[7]>best[7]||(f.cFileName[7]==best[7]&&(f.cFileName[8]>best[8]||(f.cFileName[8]==best[8]&&f.cFileName[9]>best[9])))){wcpy(best,f.cFileName);any=TRUE;}
 }while(FindNextFileW(h,&f));
 FindClose(h);
 if(any){out[0]=0;wcat(out,L"\\Storage Card\\");wcat(out,best);wcat(out,L"\\HyundaiDiag103.exe");}
 return any;
}
static void start_service(void){
 WCHAR p[MAX_PATH],s[MAX_PATH+40],cl[8];PROCESS_INFORMATION pi;BOOL ok;
 if(service)return;                                  /* once per radio start: its driver stays loaded */
 if(!find_aa(p)){note(L"Android Auto: no \\Storage Card\\Hyundai1xx with CAR.txt");ctl->state=CAR_ERROR;ctl->detail=90;return;}
 ctl->state=CAR_LOADING;ctl->detail=0;wcpy(cl,L"car");
 ok=CreateProcessW(p,cl,0,0,FALSE,0,0,0,0,&pi);
 s[0]=0;wcat(s,L"Android Auto service: ");wcat(s,p);wcat(s,ok?L" ok":L" FAILED");note(s);
 if(ok){CloseHandle(pi.thread);service=pi.process;}else{ctl->state=CAR_ERROR;ctl->detail=91;}
}
#ifdef NAV_TLO
static BOOL tlo_menu;
#define TLO_OFF tlo_menu=FALSE;
#else
#define TLO_OFF
#endif
static void nav_show(void){
 TLO_OFF nav_on=TRUE;menu=FALSE;hint_on=0;start_service();
 if(ctl->state==CAR_ENDED)ctl->cmd_start++;          /* ended from the menu earlier: connect again */
 apply();to_lisa(CMD_SCREEN_CHANGED,SCREEN_ID);
}
static void go_out(void){
 PROCESS_INFORMATION pi;BOOL ok;HWND l;
 if(MessageBoxW(navw,TR3(L"Przejsc do Windows CE?\r\nRadio (Lisa) zostanie zamkniete do restartu radia.",L"Go to Windows CE?\r\nThe radio program will be closed until the radio is restarted.",L"Ouvrir Windows CE ?\r\nLa radio sera fermée jusqu'au redémarrage du poste."),L"HyundaiNav",MB_YESNO)!=IDYES){note(L"Go out: cancelled");return;}
 ctl->cmd_end++;
 ok=CreateProcessW(L"\\Windows\\explorer.exe",0,0,0,FALSE,0,0,0,0,&pi);if(ok){CloseHandle(pi.thread);CloseHandle(pi.process);}
 note(ok?L"Go out: explorer started":L"Go out: explorer FAILED");
 l=lisa();
 note(l&&PostMessageW(l,0x8064,(7UL<<16)|0x700AUL,0)?L"Go out: LISA close-all posted (as Snowball)":L"Go out: LISA close-all FAILED");
 nav_on=FALSE;apply();
}
/* Buttons (800x480). Menu: four; status screen (no picture yet): one, "Menu". */
static const RECT b_aa={30,60,390,165},b_ce={410,60,770,165},b_hide={30,180,390,285},b_end={410,180,770,285},b_snd={30,300,390,380},b_clk={410,300,770,380},b_menu={300,390,500,460},b_jas={160,8,305,50},b_fps={315,8,460,50},b_lang={470,8,615,50};
/* Screen brightness for all screens (radio, Android Auto, camera): the same message the radio's settings program (Marge)
 * sends to LISA, word 0x1153 (analysis\JASNOSC.md): bits 0-6 = brightness in %, Lisa passes it to the MICOM as the
 * backlight. The three stored levels get the same value, so the radio keeps it; mode bits 0 = day. Not remembered:
 * after a restart (or a change in Settings - Display) the radio's own value is back. 15 % is the lowest level the
 * factory software itself uses. */
static const unsigned char JAS[]={70,50,30,15,100};static int jas=-1;                    /* -1 = not changed by us */
static void jas_switch(void){
 HWND l=lisa();DWORD v,w;BOOL ok;WCHAR s[96];
 jas=(jas+1)%(int)(sizeof JAS);v=JAS[jas];w=v|(v<<10)|(v<<17)|(v<<24);
 ok=l&&PostMessageW(l,0x8064,(4UL<<16)|0x1153UL,(LPARAM)w);
 s[0]=0;wcat(s,L"Brightness ");wdec(s,v);wcat(s,ok?L" % posted to LISA (as Marge)":L" % FAILED (no LISA window)");note(s);InvalidateRect(navw,0,TRUE);
}
/* Sound mode, kept in a small file: the file exists = B. */
static const WCHAR SND_FILE[]=L"\\Storage Card\\HyundaiNav\\dzwiek_B.txt";
static void sound_switch(void){
 HANDLE h;ctl->audio_mode=!ctl->audio_mode;
 if(ctl->audio_mode){h=CreateFileW(SND_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}else DeleteFileW(SND_FILE);
 note(ctl->audio_mode?L"Sound mode B":L"Sound mode A");InvalidateRect(navw,0,TRUE);
}
/* "Time from the phone": off unless turned on here, the file exists = on. */
static const WCHAR CLK_FILE[]=L"\\Storage Card\\HyundaiNav\\zegar_z_telefonu.txt";
static void clock_switch(void){
 HANDLE h;ctl->clock_mode=!ctl->clock_mode;
 if(ctl->clock_mode){h=CreateFileW(CLK_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}else DeleteFileW(CLK_FILE);
 note(ctl->clock_mode?L"Clock from the phone: on":L"Clock from the phone: off");InvalidateRect(navw,0,TRUE);
}
/* 30 pictures a second are smoother on this radio (test 2026-12-14); the file exists = 60. The running session is started
 * anew by the service. */
static const WCHAR FPS_FILE[]=L"\\Storage Card\\HyundaiNav\\obraz_60.txt";
static void fps_switch(void){
 HANDLE h;ctl->video_30=!ctl->video_30;
 if(!ctl->video_30){h=CreateFileW(FPS_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}else DeleteFileW(FPS_FILE);
 note(ctl->video_30?L"Picture: 30 a second":L"Picture: 60 a second");InvalidateRect(navw,0,TRUE);
}
static BOOL inr(const RECT*r,LONG x,LONG y){return x>=r->left&&x<r->right&&y>=r->top&&y<r->bottom;}
static const WCHAR*status_text(void){
 if(hint_on)return TR3(L"Radio gra teraz z innego zrodla.\r\nAby sluchac muzyki z Android Auto, wybierz MEDIA - muzyka Bluetooth,\r\na potem wroc przyciskiem MAP.",L"The radio is playing another source.\r\nTo hear music from Android Auto choose MEDIA - Bluetooth audio,\r\nthen come back with the MAP button.",L"Une autre source audio est active.\r\nPour la musique, sélectionnez MEDIA puis Audio Bluetooth.\r\nRevenez avec le bouton MAP.");
 if(service&&!service_alive())return TR3(L"Program Android Auto zakonczyl sie. Zrestartuj radio.",L"The Android Auto program has ended. Restart the radio.",L"Android Auto s'est arrêté. Redémarrez le poste.");
 switch(ctl->state){
  case CAR_LOADING:return TR3(L"Uruchamiam Android Auto...",L"Starting Android Auto...",L"Démarrage d'Android Auto...");
  case CAR_WAIT_PHONE:return TR3(L"Podlacz telefon kablem USB.\r\nJesli jest juz podlaczony: odlacz i podlacz ponownie.",L"Connect the phone with a USB cable.\r\nIf it is connected already: unplug it and plug it in again.",L"Branchez le téléphone en USB.\r\nS'il est déjà branché, débranchez-le puis rebranchez-le.");
  case CAR_PREPARE:return TR3(L"Telefon wykryty, przygotowuje polaczenie...",L"Phone found, preparing the connection...",L"Téléphone détecté. Préparation de la connexion...");
  case CAR_CONNECTING:return ctl->detail>1?TR3(L"Lacze... Jesli to trwa: w telefonie otworz Android Auto,\r\nmenu: Wlacz serwer radioodtwarzacza.",L"Connecting... If this takes long: on the phone open Android Auto,\r\nmenu: Start head unit server.",L"Connexion... Si l'attente se prolonge, ouvrez Android Auto\r\nsur le téléphone et démarrez le serveur de l'unité principale."):TR3(L"Lacze z telefonem...",L"Connecting to the phone...",L"Connexion au téléphone...");
  case CAR_LIVE:return TR3(L"Android Auto polaczone, wlaczam obraz...",L"Android Auto connected, starting the picture...",L"Android Auto connecté. Affichage en cours...");
  case CAR_ENDED:return ctl->detail==0?TR3(L"Zakonczono. Raporty sa w telefonie (Pobrane/HyundaiRaporty).",L"Ended. The reports are on the phone (Download/HyundaiRaporty).",L"Session terminée. Rapports dans Download/HyundaiRaporty."):TR3(L"Zakonczono. Raporty NIE doszly do telefonu.",L"Ended. The reports did NOT reach the phone.",L"Session terminée. Échec de l'envoi des rapports.");
  case CAR_RETRY:return TR3(L"Polaczenie przerwane, lacze ponownie...",L"Connection lost, connecting again...",L"Connexion perdue. Nouvelle tentative...");
  case CAR_REPLUG:return TR3(L"Nie udalo sie polaczyc.\r\nOdlacz telefon i podlacz ponownie.",L"Could not connect.\r\nUnplug the phone and plug it in again.",L"Échec de la connexion.\r\nDébranchez puis rebranchez le téléphone.");
  case CAR_ERROR:return ctl->detail==1?TR3(L"Inny program Android Auto jest juz zaladowany. Zrestartuj radio.",L"Another Android Auto program is already loaded. Restart the radio.",L"Android Auto est déjà lancé. Redémarrez le poste."):ctl->detail==90?TR3(L"Brak programu Android Auto na karcie radia.\r\nUruchom NavInstall.exe.",L"Android Auto is not on the radio.\r\nRun NavInstall.exe.",L"Android Auto est absent du poste.\r\nLancez NavInstall.exe."):TR3(L"Blad Android Auto. Zrestartuj radio.",L"Android Auto error. Restart the radio.",L"Erreur Android Auto. Redémarrez le poste.");
 }
 return L"";
}
#include "nav_ui.h"
#ifdef NAV_TLO
static BOOL tlo_menu;static const RECT b_tlo;static void tlo_paint(HDC);static void tlo_tick(void);
#endif
static LONG lines(const WCHAR*s){LONG n=1;for(;*s;s++)if(*s==L'\n')n++;return n;}
/* Status text on a panel, its lines in the middle. */
static void status_at(HDC dc,const RECT*r,int size){
 const WCHAR*s=status_text();LONG h=lines(s)*(size==1?28:24),t=(r->top+r->bottom-h)/2;ui_text(dc,r->left+10,t,r->right-10,r->bottom,s,size,FALSE,0x11);
}
static const RECT p_status={30,150,770,330},p_info={30,393,770,467};
static void paint(HWND w){
 PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);DWORD me;
 SetBkMode(dc,1);ui_begin();me=ui_slot(ui_look);
#ifdef NAV_TLO
 if(menu&&tlo_menu){tlo_paint(dc);EndPaint(w,&ps);return;}
 if(menu)ui_tile(&b_tlo,me,0,2);
#endif
 if(menu){
  ui_tile(&b_jas,me,0,2);ui_tile(&b_lang,me,0,2);ui_tile(&b_fps,me,0,2);ui_tile(&b_aa,me,1,2);ui_tile(&b_ce,me,0,2);ui_tile(&b_hide,me,0,2);ui_tile(&b_end,me,0,2);ui_tile(&b_snd,me,0,2);ui_tile(&b_clk,me,ctl->clock_mode?1:0,2);ui_show(dc);
  ui_text(dc,34,6,150,54,L"Menu",0,FALSE,0x24);
  ui_label(dc,&b_aa,L"Android Auto",TR3(L"pokaz obraz z telefonu",L"show the phone picture",L"Afficher l'écran du téléphone"),TRUE);ui_label(dc,&b_ce,(fr?L"Windows CE":L"Windows CE (go out)"),TR3(L"zamyka radio do restartu",L"closes the radio until restart",L"Fermer la radio jusqu'au redémarrage"),FALSE);
  ui_label(dc,&b_hide,TR3(L"Ukryj",L"Hide",L"Masquer"),TR3(L"wroc do radia",L"back to the radio",L"Revenir à la radio"),FALSE);ui_label(dc,&b_end,TR3(L"Zakoncz AA",L"End AA",L"Arrêter Android Auto"),TR3(L"i wyslij raporty do telefonu",L"and send reports to the phone",L"Envoyer les rapports au téléphone"),FALSE);
  ui_label(dc,&b_snd,ctl->audio_mode?TR3(L"Dzwiek: B",L"Sound: B",L"Son B"):TR3(L"Dzwiek: A",L"Sound: A",L"Son A"),ctl->audio_mode?TR3(L"wszystko kanalem nawigacji",L"all on the navigation channel",L"Tout sur le canal du GPS"):TR3(L"muzyka na zrodle Bluetooth",L"music on the Bluetooth source",L"Musique sur la source Bluetooth"),FALSE);
  ui_label(dc,&b_clk,ctl->clock_mode?TR3(L"Czas z telefonu: wl.",L"Phone time: on",L"Heure du tél."):TR3(L"Czas z telefonu: wyl.",L"Phone time: off",L"Heure locale"),ctl->clock_mode?TR3(L"ustawia zegar radia",L"sets the radio clock",L"Synchroniser l'heure du poste"):TR3(L"zegar radia bez zmian",L"radio clock is left alone",L"Conserver l'heure du poste"),ctl->clock_mode!=0);
#ifdef NAV_TLO
  ui_label(dc,&b_tlo,TR3(L"Tlo",L"Look",L"Thème"),0,FALSE);
#endif
  ui_label(dc,&b_fps,ctl->video_30?TR3(L"Kl/s: 30",L"FPS: 30",L"30 i/s"):TR3(L"Kl/s: 60",L"FPS: 60",L"60 i/s"),0,FALSE);ui_label(dc,&b_lang,TR3(L"English",L"Français",L"Polski"),0,FALSE);
  {WCHAR j[24];j[0]=0;wcat(j,TR3(L"Jasnosc: ",L"Backlight: ",L"Lum. "));if(jas<0)wcat(j,TR3(L"fabr.",L"std",L"auto"));else if(JAS[jas]>=100)wcat(j,L"max");else{wdec(j,JAS[jas]);wcat(j,L"%");}ui_label(dc,&b_jas,j,0,FALSE);}
  status_at(dc,&p_info,2);
 }else{
  ui_tile(&p_status,me,0,2);ui_tile(&b_menu,me,0,2);ui_show(dc);
  ui_text(dc,0,70,800,120,L"Android Auto",0,FALSE,0x25);status_at(dc,&p_status,1);ui_label(dc,&b_menu,L"Menu",0,FALSE);
 }
 EndPaint(w,&ps);
}
static void tick(void){
 if(!exec_sent&&GetTickCount()-start_tick<60000&&lisa())exec_sent=to_lisa(CMD_EXEC_SUCCESS,0);
 if(ctl->menu_player!=seen_player||ctl->menu_service!=seen_service){
  seen_player=ctl->menu_player;seen_service=ctl->menu_service;note(L"Menu requested from the picture / phone");menu=TRUE;apply();}
 if(ctl->hint!=seen_hint){seen_hint=ctl->hint;note(L"Hint: other audio source");if(nav_on&&!menu){hint_on=1;hint_t=GetTickCount();apply();}}
#ifdef NAV_TLO
 tlo_tick();
#endif
 if(hint_on&&GetTickCount()-hint_t>5000){hint_on=0;apply();}
 if(ctl->state!=last_state||ctl->detail!=last_detail||ctl->player!=last_player){
  WCHAR s[96];last_state=ctl->state;last_detail=ctl->detail;last_player=ctl->player;
  s[0]=0;wcat(s,L"Service state ");wdec(s,last_state);wcat(s,L" detail ");wdec(s,last_detail);wcat(s,L" player ");wdec(s,last_player);note(s);
  if(win_shown)InvalidateRect(navw,0,TRUE);}
}
#ifdef NAV_TLO
/* ---- look of the radio's own screens: HyundaiTlo.exe writes the graphics files, seen after a restart ---- */
#include "tloctl.h"
static const WCHAR TLO_EXE[]=L"\\Storage Card\\HyundaiNav\\Tlo\\HyundaiTlo.exe";
static const WCHAR TLO_SEL[]=L"\\Storage Card\\HyundaiNav\\Tlo\\wybor.txt";      /* look in the files, one byte; none = factory */
static const WCHAR TLO_BAD[]=L"\\Storage Card\\HyundaiNav\\Tlo\\zapis.txt";      /* exists while (or after) a write was not finished */
static const RECT b_tlo={625,8,770,50},b_t[6]={{30,65,270,175},{280,65,520,175},{530,65,770,175},{30,185,270,295},{280,185,520,295},{530,185,770,295}},b_back={300,390,500,460};
static const WCHAR t_id[]=L"ABCDE0";static const WCHAR*const t_name[3][6]={{L"Zachod slonca",L"Zorza",L"Grafit",L"Swieta",L"Terminal",L"Fabryczny"},{L"Sunset",L"Aurora",L"Graphite",L"Christmas",L"Terminal",L"Factory"},{L"Crépuscule",L"Aurore",L"Graphite",L"Noël",L"Terminal",L"Origine"}};
static BOOL tlo_menu;static TLOCTL*tc;static DWORD tlo_seq;static char tlo_sel='0';
static char get_byte(const WCHAR*p){char c=0;DWORD n=0;HANDLE h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return 0;if(!ReadFile(h,&c,1,&n,0)||n!=1)c=0;CloseHandle(h);return c;}
static void tlo_open(void){tlo_sel=get_byte(TLO_SEL);if(tlo_sel<'A'||tlo_sel>'E')tlo_sel='0';tlo_menu=TRUE;InvalidateRect(navw,0,TRUE);}
static void tlo_choose(DWORD i){
 WCHAR c[2],s[400];PROCESS_INFORMATION pi;BOOL ok;
 s[0]=0;wcat(s,TR3(L"Zapisac wyglad: ",L"Write this look: ",L"Appliquer le thème "));wcat(s,t_name[fr?2:en][i]);
 wcat(s,TR3(L"?\r\n\r\nEkrany radia zostana zamkniete, zapis potrwa do minuty.\r\nNIE WYLACZAJ ZAPLONU, az zobaczysz \"Gotowe\".\r\nPotem zrestartuj radio.",L"?\r\n\r\nThe radio screens will close, writing takes up to a minute.\r\nDO NOT SWITCH OFF THE IGNITION until you see \"Done\".\r\nThen restart the radio.",L" ?\r\n\r\nLa radio se fermera pendant une minute au maximum.\r\nNe coupez pas le contact avant le message de fin.\r\nRedémarrez ensuite le poste."));
 if(MessageBoxW(navw,s,TR3(L"Wyglad radia",L"Look of the radio",L"Thème du poste"),MB_YESNO)!=IDYES){note(L"Look: cancelled");return;}
 ctl->cmd_end++;                                                   /* as Go Out: the Android Auto session ends */
 c[0]=t_id[i];c[1]=0;ok=CreateProcessW(TLO_EXE,c,0,0,FALSE,0,0,0,0,&pi);if(ok){CloseHandle(pi.thread);CloseHandle(pi.process);}
 note(ok?L"Look: program started":L"Look: program FAILED to start");
 if(!ok)MessageBoxW(navw,TR3(L"Brak programu na karcie radia. Uruchom TloInstall.exe.",L"The program is not on the radio. Run TloInstall.exe.",L"Programme absent du poste. Lancez TloInstall.exe."),TR3(L"Wyglad radia",L"Look of the radio",L"Thème du poste"),0);
}
/* Every button in the colours of its look: body, edge and the bar with the highlight colour. */
static void tlo_paint(HDC dc){
 static const WCHAR*const big[3][6]={{L"Zachod slonca",L"Zorza",L"Grafit",L"Swieta",L"Terminal",L"Fabryczny"},{L"Sunset",L"Aurora",L"Graphite",L"Christmas",L"Terminal",L"Factory"},{L"Crépuscule",L"Aurore",L"Graphite",L"Noël",L"Terminal",L"Origine"}};
 static const WCHAR*const sub[3][6]={{L"fiolet i pomarancz",L"turkusowe przyciski",L"pomaranczowy akcent",L"czerwien i zloto",L"zielony ekran",L"oryginalne grafiki"},{L"purple and orange",L"turquoise buttons",L"orange accent",L"red and gold",L"green screen",L"original graphics"},{L"violet et orange",L"boutons turquoise",L"touches orange",L"rouge et or",L"écran vert",L"graphismes d’origine"}};
 DWORD i;RECT r;BOOL bad=GetFileAttributesW(TLO_BAD)!=0xffffffffUL;
 for(i=0;i<6;i++){BOOL now=(char)t_id[i]==tlo_sel;ui_tile(&b_t[i],i,now,now?5:2);
  if(now){r=b_t[i];r.left+=5;r.right-=5;r.top+=5;r.bottom-=5;ui_tile(&r,i,0,0);}
  r=b_t[i];r.left+=20;r.right-=20;r.top+=76;r.bottom-=12;ui_tile(&r,i,1,0);}
 ui_tile(&b_back,ui_slot(ui_look),0,2);ui_show(dc);
 ui_text(dc,34,6,600,54,TR3(L"Wyglad ekranow radia",L"Look of the radio screens",L"Thèmes du poste"),0,FALSE,0x24);
 for(i=0;i<6;i++){r=b_t[i];ui_text(dc,r.left,r.top+8,r.right,r.top+42,big[fr?2:en][i],0,FALSE,0x25);ui_text(dc,r.left,r.top+45,r.right,r.top+69,sub[fr?2:en][i],2,FALSE,0x25);
  if((char)t_id[i]==tlo_sel)ui_text(dc,r.left,r.top+76,r.right,r.bottom-12,TR3(L"wybrany",L"chosen",L"Actif"),2,TRUE,0x25);}
 ui_text(dc,20,320,780,385,bad?TR3(L"UWAGA: ostatni zapis zostal przerwany.\r\nWybierz wyglad jeszcze raz albo Fabryczny.",L"WARNING: the last write was interrupted.\r\nChoose a look again, or Factory.",L"Écriture interrompue.\r\nChoisissez à nouveau un thème ou le réglage d'origine."):TR3(L"Zmiana wymaga restartu radia.\r\nOryginalne grafiki zostaja w kopii: Fabryczny przywraca je w calosci.",L"A change needs a restart of the radio.\r\nThe original graphics are kept in a copy: Factory restores all of them.",L"Redémarrez le poste après modification.\r\nLe thème d'origine restaure les graphismes sauvegardés."),2,FALSE,0x11);
 ui_label(dc,&b_back,TR3(L"Wroc",L"Back",L"Retour"),0,FALSE);
}
static BOOL tlo_click(LONG x,LONG y){                  /* TRUE = handled */
 DWORD i;
 if(!tlo_menu){if(!inr(&b_tlo,x,y))return FALSE;tlo_open();return TRUE;}
 if(inr(&b_back,x,y)){tlo_menu=FALSE;InvalidateRect(navw,0,TRUE);return TRUE;}
 for(i=0;i<6;i++)if(inr(&b_t[i],x,y)){tlo_choose(i);break;}
 return TRUE;
}
static void tlo_tick(void){
 WCHAR s[140];DWORD i;
 if(!tc||tc->seq==tlo_seq)return;
 tlo_seq=tc->seq;s[0]=0;wcat(s,L"Tlo ");for(i=0;i<111&&tc->msg[i];i++)s[4+i]=tc->msg[i];
 s[4+i]=0;note(s);
}
#endif
static LRESULT nav_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==NAV_MSG){
  switch(wp){                                      /* the screen first, the log (flash) after */
   case 0x48:case 1:call=FALSE;if(!nav_on||menu)nav_show();else{apply();if(wp==0x48)to_lisa(CMD_SCREEN_CHANGED,SCREEN_ID);}break;
   case 2:nav_on=FALSE;apply();break;
   case 0x35:camera=lp!=0;apply();break;
   case 0x30:call=lp!=0;apply();break;
   case 0x29:nav_on=FALSE;apply();break;
   case 0x2B:nav_on=FALSE;apply();break;
   case 0x0E:nav_on=FALSE;apply();note_msg(L"<- LISA",msg,wp,(DWORD)lp);to_lisa(CMD_READY_TO_DIE,0);return 1;
  }
  note_msg(L"<- LISA",msg,wp,(DWORD)lp);return 0;
 }
 if(msg==0x4a){                                   /* WM_COPYDATA */
  const COPYDATASTRUCT*c=(const COPYDATASTRUCT*)lp;WCHAR s[160];DWORD i;
  s[0]=0;wcat(s,L"<- WM_COPYDATA from=");whex(s,wp);
  if(c){wcat(s,L" dwData=");whex(s,c->dwData);wcat(s,L" bytes=");wdec(s,c->cbData);wcat(s,L" :");
   for(i=0;c->lpData&&i<c->cbData&&i<16;i++){WCHAR h[4];static const WCHAR x[]=L"0123456789ABCDEF";h[0]=L' ';h[1]=x[c->lpData[i]>>4];h[2]=x[c->lpData[i]&15];h[3]=0;wcat(s,h);}}
  note(s);return 1;
 }
 if(msg==WM_TIMER){tick();return 0;}
 if(msg==WM_PAINT){paint(w);return 0;}
 if(msg==WM_LBUTTONUP&&win_shown){
  LONG x=(short)(lp&0xffff),y=(short)((DWORD)lp>>16);
  if(!menu){if(inr(&b_menu,x,y)){menu=TRUE;apply();}return 0;}
#ifdef NAV_TLO
  if(tlo_click(x,y))return 0;
#endif
  if(inr(&b_aa,x,y))nav_show();
  else if(inr(&b_lang,x,y)){next_language();note(fr?L"Texts: French":en?L"Texts: English":L"Texts: Polish");InvalidateRect(navw,0,TRUE);}
  else if(inr(&b_ce,x,y))go_out();
  else if(inr(&b_hide,x,y)){note(L"Hide (menu)");nav_on=FALSE;apply();}
  else if(inr(&b_end,x,y)){note(L"End AA (menu)");ctl->cmd_end++;}
  else if(inr(&b_snd,x,y))sound_switch();
  else if(inr(&b_clk,x,y))clock_switch();
  else if(inr(&b_fps,x,y))fps_switch();
  else if(inr(&b_jas,x,y))jas_switch();
  return 0;
 }
 if(msg==WM_DESTROY){nav_on=FALSE;apply();PostQuitMessage(0);return 0;}
 if(msg>=0x400&&msg!=NAV_MSG)note_msg(L"<- other",msg,wp,(DWORD)lp);
 return DefWindowProcW(w,msg,wp,lp);
}
void WINAPI DiagEntry(void){
 WNDCLASS wc;MSG m;const WCHAR*cl=GetCommandLineW();WCHAR s[300];HANDLE h;
 if(FindWindowW(L"LGENavi",0)){ExitProcess(0);return;}
 CreateDirectoryW(OWN_DIR,0);
 {WCHAR p[MAX_PATH];p[0]=0;wcat(p,OWN_DIR);wcat(p,L"\\nav_log.txt");log_open(p,TRUE);}
 s[0]=0;wcat(s,L"=== HyundaiNav stage 4 start (");wcat(s,nav_marker);wcat(s,L"), command line: ");if(cl&&wlen(cl)<200)wcat(s,cl);log_line(s);
 h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,sizeof(NAVCTL),NAVCTL_NAME);ctl=h?(NAVCTL*)MapViewOfFile(h,2,0,0,0):0;
 if(!ctl){ctl=&ctl_dummy;log_line(L"Shared memory failed");}
 if(ctl->magic!=NAVCTL_MAGIC)ctl->magic=NAVCTL_MAGIC;
 ctl->audio_mode=GetFileAttributesW(SND_FILE)!=0xffffffffUL;ctl->clock_mode=GetFileAttributesW(CLK_FILE)!=0xffffffffUL;ctl->video_30=GetFileAttributesW(FPS_FILE)==0xffffffffUL;en=GetFileAttributesW(EN_FILE)!=0xffffffffUL;
 fr=GetFileAttributesW(FR_FILE)!=0xffffffffUL;
 ctl->want_visible=0;seen_player=ctl->menu_player;seen_service=ctl->menu_service;seen_hint=ctl->hint;
#ifdef NAV_TLO
 {HANDLE t=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,sizeof(TLOCTL),TLOCTL_NAME);tc=t?(TLOCTL*)MapViewOfFile(t,2,0,0,0):0;if(tc)tlo_seq=tc->seq;}
#endif
 start_tick=GetTickCount();
 memset(&wc,0,sizeof(wc));wc.proc=nav_proc;wc.instance=GetModuleHandleW(0);wc.name=L"LGENavi";
 if(!RegisterClassW(&wc)){log_line(L"RegisterClass failed");ExitProcess(1);return;}
 navw=CreateWindowExW(0,L"LGENavi",L"LGENavi",WS_POPUP,0,0,800,480,0,0,wc.instance,0);
 if(!navw){log_line(L"CreateWindow failed");ExitProcess(1);return;}
 exec_sent=to_lisa(CMD_EXEC_SUCCESS,0);
 SetTimer(navw,1,100,0);
 while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 log_line(L"=== HyundaiNav end");
 ExitProcess(0);
}

#else
/* ========================= installer / restore ========================= */
static WCHAR rep[8192];
static void radd(const WCHAR*s){if(wlen(rep)+wlen(s)<COUNT(rep)-2)wcat(rep,s);}
static void rline(const WCHAR*s){radd(s);radd(L"\r\n");log_line(s);}
static void sibling(WCHAR*out,const WCHAR*name){DWORD i,k=0;GetModuleFileNameW(0,out,MAX_PATH);for(i=0;out[i];i++)if(out[i]==L'\\')k=i+1;out[k]=0;wcat(out,name);}
static BOOL exists(const WCHAR*p){return GetFileAttributesW(p)!=0xffffffffUL;}
/* TRUE when the file contains our marker (UTF-16) - i.e. it is the launcher, never the original. */
static BOOL is_ours(const WCHAR*p){
 static BYTE buf[65536];HANDLE h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);DWORD n=0,i,k,ml=(wlen(nav_marker)-1)*2;   /* any stage */BOOL hit=FALSE;
 if(h==INVALID_HANDLE_VALUE)return FALSE;
 if(GetFileSize(h,0)<=sizeof(buf)&&ReadFile(h,buf,sizeof(buf),&n,0))
  for(i=0;i+ml<=n&&!hit;i++){for(k=0;k<ml&&buf[i+k]==((const BYTE*)nav_marker)[k];k++);if(k==ml)hit=TRUE;}
 CloseHandle(h);return hit;
}
static BOOL same_file(const WCHAR*a,const WCHAR*b){
 static BYTE x[32768],y[32768];HANDLE ha=CreateFileW(a,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0),hb;DWORD na,nb,i;BOOL ok=FALSE;
 if(ha==INVALID_HANDLE_VALUE)return FALSE;
 hb=CreateFileW(b,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 if(hb!=INVALID_HANDLE_VALUE){
  if(GetFileSize(ha,0)==GetFileSize(hb,0))for(;;){
   na=nb=0;if(!ReadFile(ha,x,sizeof(x),&na,0)||!ReadFile(hb,y,sizeof(y),&nb,0)||na!=nb)break;
   if(!na){ok=TRUE;break;}
   for(i=0;i<na&&x[i]==y[i];i++);
   if(i<na)break;
  }
  CloseHandle(hb);
 }
 CloseHandle(ha);return ok;
}
DWORD GetWindowThreadProcessId(HWND,DWORD*);HANDLE OpenProcess(DWORD,BOOL,DWORD);void Sleep(DWORD);
/* The navigation (original or launcher) may still run after Go Out: on a yes, WM_CLOSE, wait up to 5 s,
 * then end the process. TRUE = no navigation window any more. */
static BOOL close_nav(const WCHAR*title){
 HWND n=FindWindowW(L"LGENavi",0);DWORD i,pid=0;HANDLE h;
 if(!n)return TRUE;
 if(MessageBoxW(0,TR(L"Nawigacja (LGENavi) jeszcze dziala.\r\nZamknac ja teraz? (wroci po restarcie radia)",L"The navigation (LGENavi) is still running.\r\nClose it now? (it comes back after a restart)"),title,MB_YESNO)!=IDYES){rline(L"Navigation running, user chose not to close it");return FALSE;}
 PostMessageW(n,0x10,0,0);
 for(i=0;i<50&&FindWindowW(L"LGENavi",0);i++)Sleep(100);
 if(!FindWindowW(L"LGENavi",0)){rline(L"Navigation closed (WM_CLOSE)");return TRUE;}
 GetWindowThreadProcessId(n,&pid);h=pid?OpenProcess(0,FALSE,pid):0;
 if(h){TerminateProcess(h,0);CloseHandle(h);}
 for(i=0;i<30&&FindWindowW(L"LGENavi",0);i++)Sleep(100);
 rline(FindWindowW(L"LGENavi",0)?L"Navigation could NOT be closed":L"Navigation process ended");
 return !FindWindowW(L"LGENavi",0);
}
#if NAV_MODE==4
/* Trial backgrounds: files to \Storage Card\HyundaiNav\Tlo and the launcher with the "Tlo" button over ours. */
static BOOL tlo_install(void){
 static const WCHAR*const need[]={L"A_98.bmp",L"A_62.bmp",L"A_b13.bmp",L"B_98.bmp",L"B_62.bmp",L"B_b13.bmp",L"C_98.bmp",L"C_62.bmp",L"C_b13.bmp",L"D_98.bmp",L"D_62.bmp",L"D_b13.bmp",L"E_98.bmp",L"E_62.bmp",L"E_b13.bmp",L"A.lut",L"B.lut",L"C.lut",L"D.lut",L"E.lut",L"HyundaiTlo.exe"};
 static const WCHAR*const old[]={L"A_256.bmp",L"A_b256.bmp",L"B_256.bmp",L"B_b256.bmp",L"C_256.bmp",L"C_b256.bmp",L"D_256.bmp",L"D_b256.bmp",L"start.txt"};
 WCHAR a[MAX_PATH],b[MAX_PATH],keep[MAX_PATH],s[MAX_PATH+60];DWORD n;
 sibling(a,L"HyundaiNav.exe");if(!is_ours(a)){rline(L"HyundaiNav.exe next to this program is missing or not the launcher");return FALSE;}
 if(!exists(NAV_ORIG)||!is_ours(NAV_EXE)){rline(L"Run AndroidAuto\\NavInstall.exe first (the launcher is not installed)");rline(L"Najpierw uruchom AndroidAuto\\NavInstall.exe.");return FALSE;}
 {HWND w=FindWindowW(L"HyundaiTlo",0);DWORD pid=0;HANDLE h;                /* the resident program of an earlier version */
  if(w){GetWindowThreadProcessId(w,&pid);PostMessageW(w,0x10,0,0);for(n=0;n<30&&FindWindowW(L"HyundaiTlo",0);n++)Sleep(100);
   if(FindWindowW(L"HyundaiTlo",0)&&pid&&(h=OpenProcess(0,FALSE,pid))!=0){TerminateProcess(h,0);CloseHandle(h);}
   Sleep(300);rline(L"Running background program closed");}}
 CreateDirectoryW(OWN_DIR,0);b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo");CreateDirectoryW(b,0);
 for(n=0;n<COUNT(need);n++){
  sibling(a,L"Tlo\\");wcat(a,need[n]);b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo\\");wcat(b,need[n]);
  if(same_file(a,b))continue;
  if(!CopyFileW(a,b,FALSE)||!same_file(a,b)){s[0]=0;wcat(s,L"Copy FAILED: ");wcat(s,b);rline(s);return FALSE;}
 }
 keep[0]=0;wcat(keep,OWN_DIR);wcat(keep,L"\\launcher_bez_tla.exe");sibling(a,L"HyundaiNav.exe");
 if(!same_file(a,NAV_EXE)&&(!CopyFileW(NAV_EXE,keep,FALSE)||!same_file(NAV_EXE,keep))){rline(L"Could not keep a copy of the launcher - nothing changed");return FALSE;}
 if(!same_file(a,NAV_EXE)&&(!CopyFileW(a,NAV_EXE,FALSE)||!same_file(a,NAV_EXE))){
  rline(L"Copy of the launcher FAILED");rline(CopyFileW(keep,NAV_EXE,FALSE)&&same_file(keep,NAV_EXE)?L"Previous launcher put back":L"Run AndroidAuto\\NavInstall.exe again");return FALSE;}
 for(n=0;n<COUNT(old);n++){b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo\\");wcat(b,old[n]);DeleteFileW(b);}
 /* a remembered choice of version 2 (in memory only) is not a look in the files */
 b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo\\org.bin");if(!exists(b)){b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo\\wybor.txt");DeleteFileW(b);}
 rline(L"Looks copied, launcher with the Tlo button installed and verified.");
 rline(L"The look itself is chosen on the radio: MAP, Menu, Tlo (Fabryczny = the original graphics).");return TRUE;
}
#endif
#if NAV_MODE==2
/* The radio program of firmware 8.2.6, GEN15 (tested in a car; byte-identical in 8.2.5 and 8.2.7, also in the Kia updates): size and a checksum
 * over its 32-bit words. Another file = another radio or version: nothing is installed. */
#define LISA_SIZE 723456UL
#define LISA_HASH 0x915d6db1UL
static BOOL right_radio(void){
 static DWORD buf[8192];static const WCHAR p[]=L"\\Storage Card\\System\\Lisa.exe";HANDLE f=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);DWORD n,i,size,x=0;WCHAR s[200];
 if(f==INVALID_HANDLE_VALUE){rline(L"\\Storage Card\\System\\Lisa.exe not found");return FALSE;}
 size=GetFileSize(f,0);
 for(;;){n=0;if(!ReadFile(f,buf,sizeof(buf),&n,0)||!n)break;for(i=0;i<n/4;i++)x=((x<<5)|(x>>27))^buf[i];}
 CloseHandle(f);s[0]=0;wcat(s,L"Radio program Lisa.exe: size ");wdec(s,size);wcat(s,L", checksum ");whex(s,x);rline(s);
 return size==LISA_SIZE&&x==LISA_HASH;
}
/* Tested decoder files: size, CRC-32, FNV-1a. */
#define DECODER_0 1074176UL,0x4c5f1a88UL,0xe164ae60UL
#define DECODER_1 132096UL,0xd6857f82UL,0x896f08a7UL
#include "cerom.h"
/* Copies the Android Auto folder next to this program (Hyundai1xx with CAR.txt) to \Storage Card and checks it. */
static BOOL copy_aa(void){
 WIN32_FIND_DATAW f;HANDLE h;WCHAR pat[MAX_PATH],name[MAX_PATH],a[MAX_PATH],b[MAX_PATH],dst[MAX_PATH],s[MAX_PATH+60];DWORD n=0;BOOL ok=TRUE,from_radio=FALSE;
 static const WCHAR*const need[]={L"CAR.txt",L"PRZEKAZNIK.txt",L"HyundaiDiag103.exe",L"HyundaiCapture103.dll",L"HyundaiTLS15.dll",L"HyundaiPlay103.exe",L"DecodeFilter.dll",L"VideoRenderer.dll",L"hu_cert.der",L"hu_key.der"};
 sibling(pat,L"Hyundai1*");h=FindFirstFileW(pat,&f);name[0]=0;
 if(h!=INVALID_HANDLE_VALUE){do{if((f.dwFileAttributes&0x10)&&wlen(f.cFileName)==10)wcpy(name,f.cFileName);}while(FindNextFileW(h,&f));FindClose(h);}
 if(!name[0]){rline(L"Android Auto folder Hyundai1xx not found next to this program");return FALSE;}
 dst[0]=0;wcat(dst,L"\\Storage Card\\");wcat(dst,name);
 for(n=0;n<COUNT(need);n++){sibling(a,name);wcat(a,L"\\");wcat(a,need[n]);if(!exists(a)&&(n==6||n==7)){from_radio=TRUE;continue;}if(!exists(a)){s[0]=0;wcat(s,L"Missing on the stick: ");wcat(s,a);rline(s);ok=FALSE;}}
 if(!ok)return FALSE;
 CreateDirectoryW(dst,0);
 if(from_radio&&!decoder_from_radio(dst)){rline(L"The picture decoder was not found on the radio: put NK.bin (see the manual) next to NavInstall.exe");rline(L"Nie znaleziono dekodera obrazu w radiu: skopiuj NK.bin obok NavInstall.exe (opis w instrukcji).");return FALSE;}
 /* CAR.txt last: the launcher uses the folder only when everything else is there */
 for(n=COUNT(need);n-->0;){
  sibling(a,name);wcat(a,L"\\");wcat(a,need[n]);b[0]=0;wcat(b,dst);wcat(b,L"\\");wcat(b,need[n]);
  if(from_radio&&(n==6||n==7))continue;
  if(same_file(a,b))continue;
  if(!CopyFileW(a,b,FALSE)||!same_file(a,b)){s[0]=0;wcat(s,L"Copy FAILED (card full or file in use?): ");wcat(s,b);rline(s);return FALSE;}
 }
 s[0]=0;wcat(s,L"Android Auto copied and verified: ");wcat(s,dst);rline(s);return TRUE;
}
#endif
static void finish(const WCHAR*title,BOOL ok){
 rline(ok?L"RESULT: OK":L"RESULT: NOT DONE (nothing broken - see the lines above)");
 MessageBoxW(0,rep,title,0);
 if(logh!=INVALID_HANDLE_VALUE)CloseHandle(logh);
 ExitProcess(ok?0:1);
}
void WINAPI DiagEntry(void){
 WCHAR p[MAX_PATH],src[MAX_PATH],s[300];BOOL ok=FALSE;
 sibling(p,L"ENGLISH.txt");en=exists(p)||exists(EN_FILE);
#if NAV_MODE==2
 const WCHAR*title=TR(L"HyundaiNav - instalacja",L"HyundaiNav - installation");
 sibling(p,L"NavInstall-report.txt");log_open(p,FALSE);
 rline(L"HyundaiNav stage 4 - install (MAP/NAV button launcher and Android Auto)");
 sibling(src,L"HyundaiNav.exe");
 if(!is_ours(src)){rline(L"HyundaiNav.exe next to this program is missing or not the launcher");finish(title,FALSE);return;}
 if(FindWindowW(L"LISA",0)){rline(L"Lisa (radio program) is running: run this in Windows CE mode (Go Out)");finish(title,FALSE);return;}
 if(!right_radio()){rline(L"The radio program Lisa.exe is not the one this was tested with (GEN15, firmware 8.2.6; 8.2.5 and 8.2.7 have the same file) - not compatible, nothing changed.");rline(L"Program radia Lisa.exe jest inny niz w sprawdzonej wersji (GEN15, 8.2.6; w 8.2.5 i 8.2.7 jest taki sam) - niezgodne, niczego nie zmieniono.");finish(title,FALSE);return;}
 if(!exists(NAV_EXE)&&!exists(NAV_ORIG)){rline(L"\\Storage Card\\LGENavi\\eXpedi_CE.exe not found - wrong radio? nothing changed");finish(title,FALSE);return;}
 if(!close_nav(title)){rline(L"The navigation is still running - nothing changed");finish(title,FALSE);return;}
 if(!exists(NAV_EXE)&&!exists(NAV_ORIG)){rline(L"\\Storage Card\\LGENavi\\eXpedi_CE.exe not found - wrong radio? nothing changed");finish(title,FALSE);return;}
 if(MessageBoxW(0,TR(L"EKSPERYMENT - instalujesz na wlasna odpowiedzialnosc.\r\n(EXPERIMENTAL - install at your own risk.)\r\n\r\nZainstalowac Android Auto pod przyciskiem MAP?\r\nOryginalna nawigacja zostanie zachowana jako eXpedi_CE.orig.exe\r\n(przywrocenie: NavRestore.exe).",L"EXPERIMENTAL - install at your own risk.\r\n\r\nInstall Android Auto under the MAP button?\r\nThe original navigation is kept as eXpedi_CE.orig.exe\r\n(to restore it: NavRestore.exe)."),title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user");finish(title,FALSE);return;}
 if(exists(NAV_ORIG)&&exists(NAV_EXE)&&!is_ours(NAV_EXE)){rline(L"eXpedi_CE.exe is NOT the launcher and an .orig exists too - stop, nothing changed");finish(title,FALSE);return;}
 CreateDirectoryW(OWN_DIR,0);if(en)set_english(TRUE);
 if(!copy_aa()){rline(L"Launcher not changed");finish(title,FALSE);return;}
 if(exists(NAV_ORIG)){
  rline(L"eXpedi_CE.orig.exe already there (reinstall)");
  if(exists(NAV_EXE)&&!is_ours(NAV_EXE)){rline(L"eXpedi_CE.exe is NOT the launcher and an .orig exists too - stop, nothing changed");finish(title,FALSE);return;}
 }else{
  if(is_ours(NAV_EXE)){rline(L"eXpedi_CE.exe is the launcher but the .orig is missing - stop");finish(title,FALSE);return;}
  if(!MoveFileW(NAV_EXE,NAV_ORIG)){s[0]=0;wcat(s,L"Rename eXpedi_CE.exe -> eXpedi_CE.orig.exe FAILED, error ");wdec(s,GetLastError());rline(s);finish(title,FALSE);return;}
  rline(L"Original kept: eXpedi_CE.exe -> eXpedi_CE.orig.exe");
 }
 if(!CopyFileW(src,NAV_EXE,FALSE)||!same_file(src,NAV_EXE)){
  s[0]=0;wcat(s,L"Copy of the launcher FAILED, error ");wdec(s,GetLastError());rline(s);
  if(!exists(NAV_EXE)||!is_ours(NAV_EXE)){DeleteFileW(NAV_EXE);rline(MoveFileW(NAV_ORIG,NAV_EXE)?L"Original put back":L"Could NOT put the original back - run NavRestore.exe");}
  finish(title,FALSE);return;
 }
 rline(L"Launcher installed: \\Storage Card\\LGENavi\\eXpedi_CE.exe (verified byte by byte)");
 sibling(src,L"NavRestore.exe");p[0]=0;wcat(p,OWN_DIR);wcat(p,L"\\NavRestore.exe");
 rline(CopyFileW(src,p,FALSE)?L"Restore program copied to \\Storage Card\\HyundaiNav\\NavRestore.exe":L"(restore program not copied - keep it on the stick)");
 rline(L"Restart the radio; the MAP button then opens Android Auto. Log: \\Storage Card\\HyundaiNav\\nav_log.txt");
 ok=TRUE;finish(title,ok);
#elif NAV_MODE==4
 const WCHAR*title=TR(L"Wyglad radia",L"Look of the radio");
 (void)src;(void)s;
 sibling(p,L"TloInstall-report.txt");log_open(p,FALSE);rline(L"HyundaiNav - look of the radio screens, version 3");
 if(FindWindowW(L"LISA",0)){rline(L"Lisa (radio program) is running: run this in Windows CE mode (Go Out)");finish(title,FALSE);return;}
 if(!close_nav(title)){rline(L"The navigation is still running - nothing changed");finish(title,FALSE);return;}
 if(MessageBoxW(0,TR(L"Wybor wygladu ekranow radia (menu pod przyciskiem MAP).\r\nWybrany wyglad zmieni pliki grafik radia, oryginaly zostana w kopii.\r\nZainstalowac?",L"Looks for the radio screens (menu under the MAP button).\r\nA chosen look changes the graphics files of the radio, the originals are kept in a copy.\r\nInstall?"),title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user");finish(title,FALSE);return;}
 ok=tlo_install();if(ok)rline(L"Restart the radio, then: MAP, Menu, Tlo.");
 finish(title,ok);
#else
 const WCHAR*title=TR(L"HyundaiNav - przywracanie",L"HyundaiNav - restore");
 sibling(p,L"NavRestore-report.txt");log_open(p,FALSE);
 rline(L"HyundaiNav - restore the original navigation (eXpedi_CE.orig.exe -> eXpedi_CE.exe)");
 if(!exists(NAV_ORIG)){rline(exists(NAV_EXE)&&!is_ours(NAV_EXE)?L"Nothing to do: the original eXpedi_CE.exe is in place":L"eXpedi_CE.orig.exe not found - nothing changed");finish(title,!is_ours(NAV_EXE)&&exists(NAV_EXE));return;}
 if(!close_nav(title)){rline(L"The launcher/navigation is still running - nothing changed");finish(title,FALSE);return;}
 if(exists(NAV_EXE)&&!is_ours(NAV_EXE)){rline(L"eXpedi_CE.exe is not the launcher - not touching it");finish(title,FALSE);return;}
 if(MessageBoxW(0,TR(L"Przywrocic oryginalna nawigacje (eXpedi_CE.exe)?",L"Restore the original navigation (eXpedi_CE.exe)?"),title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user");finish(title,FALSE);return;}
 if(exists(NAV_EXE)&&!DeleteFileW(NAV_EXE)){s[0]=0;wcat(s,L"Removing the launcher FAILED, error ");wdec(s,GetLastError());rline(s);finish(title,FALSE);return;}
 if(!MoveFileW(NAV_ORIG,NAV_EXE)){s[0]=0;wcat(s,L"Rename .orig -> eXpedi_CE.exe FAILED, error ");wdec(s,GetLastError());rline(s);finish(title,FALSE);return;}
 rline(L"Original navigation restored. Restart the radio.");
 ok=TRUE;finish(title,ok);
#endif
}
#endif
