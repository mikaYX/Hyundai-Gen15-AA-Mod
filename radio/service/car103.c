/* USB103 stage 2 ("car" on the command line): Android Auto as a background service for the MAP-button launcher.
 * Included into HyundaiDiag103.c after round103.c. Differences from the test program: no message boxes, waits for
 * the phone by itself, reconnects (same cable: new HLNK session; replugged: CAP_ROUND), the picture (player
 * process) exists only while the launcher wants it - the phone is told with VIDEO_FOCUS, the session stays up -
 * and the reports go to the phone when the user ends the session from the menu. The driver stays loaded until the
 * radio restarts, so this process never exits after activation. */
#ifndef IX35_BRIDGE
static NAVCTL car_dummy;static DWORD car_start_seen,car_pl,car_pl_t,car_pl_fail,car_user;
static BYTE car_cfg[1024];static DWORD car_cfg_len;static BOOL car_step_tried;

static void car_state(DWORD s,DWORD d){ctl->detail=d;ctl->state=s;ctl->beat=GetTickCount();}
static void car_open(void){
 HANDLE h=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,sizeof(NAVCTL),NAVCTL_NAME);
 NAVCTL*c=h?(NAVCTL*)MapViewOfFile(h,FILE_MAP_WRITE,0,0,0):NULL;
 ctl=c?c:&car_dummy;
 if(ctl->magic!=NAVCTL_MAGIC){ctl->want_visible=1;ctl->magic=NAVCTL_MAGIC;}      /* started without the launcher */
 car_end_seen=ctl->cmd_end;car_start_seen=ctl->cmd_start;
}
/* One report per session; the previous one is kept next to it. */
static void car_log_new(void){
 WCHAR prev[MAX_PATH];DWORD n;static const WCHAR bom=0xfeff;
 if(logh!=INVALID_HANDLE_VALUE){checkpoint();CloseHandle(logh);logh=INVALID_HANDLE_VALUE;}
 sibling(outpath,L"HyundaiAA-report.txt");sibling(prev,L"HyundaiAA-report-prev.txt");
 DeleteFileW(prev);MoveFileW(outpath,prev);
 logh=CreateFileW(outpath,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
 logok=logh!=INVALID_HANDLE_VALUE&&WriteFile(logh,&bom,2,&n,NULL);
 add(L"HyundaiAA car mode, folder " HY_FOLDER L"\r\n");checkpoint();
}
static BOOL car_fetch(DWORD code){DWORD q=quiet;BOOL r;quiet=1;r=fetch(code,L"CAR",TRUE);quiet=q;ctl->beat=GetTickCount();return r;}
/* Between sessions: TRUE when the cable is gone. A BYE from the phone only ends a session. */
static BOOL car_gone(void){
 DWORD r;
 hl_detached=0;hl_hello_wait=0;r=hl_pump();ctl->beat=GetTickCount();
 return hl_usb_gone||r==168||r==161||r==0xffffffffUL;
}

/* ---- picture (player process) on demand; called from every session loop ---- */
static void car_player_start(void){
 live_idr_seen=live_need_idr=0;tl_down=tl_moved=0;
 if(car_cfg_len){mcopy(live_cfg,car_cfg,car_cfg_len);live_cfg_len=car_cfg_len;}   /* codec config of this session */
 if(live_start()){car_pl=1;car_pl_t=GetTickCount();video_focus_send(1,1);}
 else{if(live){UnmapViewOfFile(live);live=NULL;}if(live_map){CloseHandle(live_map);live_map=NULL;}live_started=0;car_pl_fail++;car_pl_t=GetTickCount();}
}
static void car_focus_setup(void){if(ctl->want_visible)car_player_start();else video_focus_send(2,0);}
/* The phone asks: 2 = leave Android Auto (its exit icon) -> radio menu; otherwise as the radio screen is now. */
static void car_focus_request(DWORD mode){
 if(mode==2){ctl->menu_service++;video_focus_send(2,0);}
 else video_focus_send(ctl->want_visible&&car_pl==1?1:2,0);
}
static void car_player_release(void){
 if(!GetExitCodeProcess(live_pi.hProcess,&live_play_exit))live_play_exit=0xffffffffUL;
 hf(L"Player exit code: ",live_play_exit);field(L" ran ms: ",GetTickCount()-car_pl_t);field(L" access units fed: ",live->au_fed);
 field(L" dropped: ",live->au_dropped);field(L" longest feed gap ms: ",live->feed_gap_max);
 add(L" closed by (2 session over, 3 session silent, 4 feed failure, 5 corner held, 6 hidden): ");dec(live->closed_by);field(L", ms after our last sign: ",live->closed_ms);checkpoint();
 live_fed+=live->au_fed;
 CloseHandle(live_pi.hThread);CloseHandle(live_pi.hProcess);UnmapViewOfFile(live);CloseHandle(live_map);
 live=NULL;live_map=NULL;live_started=0;car_pl=0;car_pl_t=GetTickCount();
}
/* The player hides itself within one timer tick when want_visible drops; here the phone is told and cleanup follows. */
static void car_player_stop(void){
 if(tl_down){live_send_touch(1,tl_dx,tl_dy,GetTickCount());tl_down=0;}          /* no finger left down on the phone */
 live->diag_state=2;video_focus_send(2,1);car_pl=2;car_pl_t=GetTickCount();
}
/* v26: receiving goes before drawing, or a full screen change delays the music behind it. If pictures pile up for the
 * player, it gets the same share as we until it has caught up. Back to normal at the end of the session. */
static void car_prio(void){
 static DWORD low;DWORD wait=live_waiting(),high;
 if(wait>40000)low=1;else if(wait<10000)low=0;
 high=!low;
 if(high!=prio_high){SetThreadPriority(GetCurrentThread(),high?THREAD_PRIORITY_HIGHEST:THREAD_PRIORITY_NORMAL);prio_high=high;prio_changes++;}
}
static void car_tick(void){
 DWORD now=GetTickCount(),want=ctl->want_visible;
 ctl->beat=now;ctl->player=car_pl;au_tick();
 if(ctl->cmd_end!=car_end_seen){car_end_seen=ctl->cmd_end;car_ending=1;aa_stop_reason=15;return;}
 if((ctl->video_30!=0)!=(sd_30!=0)&&sd_resp){aa_stop_reason=16;return;}        /* 60 / 30 pictures: announced at the start of a session */
 car_prio();
 if((ctl->clock_mode!=0)!=hl_clock_seen)hl_clock();             /* option changed in the menu during the session */
 if(!want)car_pl_fail=car_user=0;
 if(car_user&&!car_pl&&(DWORD)(now-car_pl_t)>3000)car_user=0;
 if(car_pl==1){
  if(live_player_gone()){
   DWORD by_user=live->play_state==2;
   add(L"Player ended by itself\r\n");car_player_release();car_user=by_user;     /* corner held: the launcher shows its menu */
   if(tl_down){live_send_touch(1,tl_dx,tl_dy,GetTickCount());tl_down=0;}
   if(!by_user&&want){car_pl_fail++;if(car_pl_fail>=3)ctl->menu_service++;}
   video_focus_send(2,1);
  }else if(!want)car_player_stop();
  else if(!live_idr_seen&&(DWORD)(now-car_pl_t)>4000){                      /* no key frame: ask for the stream again */
   add(L"No key frame for 4 s - video focus again\r\n");video_focus_send(2,1);video_focus_send(1,1);car_pl_t=now;}
 }else if(car_pl==2){
  if(live_player_gone())car_player_release();
  else if((DWORD)(now-car_pl_t)>5000){add(L"Player did not end in 5 s\r\n");TerminateProcess(live_pi.hProcess,22);WaitForSingleObject(live_pi.hProcess,1000);car_player_release();}
 }else if(want&&!car_user&&(setup_mask&8)&&car_pl_fail<3&&(!car_pl_fail||(DWORD)(now-car_pl_t)>1000))car_player_start();
}
static void car_session_begin(void){haa_full=1;car_pl=car_pl_fail=car_cfg_len=car_user=0;car_pl_t=GetTickCount();ctl->sessions++;au_begin();car_state(CAR_LIVE,0);}
static void car_session_end(void){
 if(prio_high){SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_NORMAL);prio_high=0;}
 au_end();                                           /* sound off first: nothing left looping or requested */
 if(car_pl){
  live->diag_state=2;
  if(WaitForSingleObject(live_pi.hProcess,5000)!=WAIT_OBJECT_0){TerminateProcess(live_pi.hProcess,22);WaitForSingleObject(live_pi.hProcess,1000);}
  car_player_release();
 }
 ctl->player=0;live_touch_report();checkpoint();
}
static void car_config(const BYTE*p,DWORD n){if(n<=sizeof(car_cfg)){mcopy(car_cfg,p,n);car_cfg_len=n;}}

/* v23: why a plugged-in device is not taken (report): N55 reason, P77 preflight; one line per change. */
static void car_usb_note(void){
 static DWORD v,p,r,f,k;const N55_DIAG*d=&packet.last_probe;DWORD pf=packet.control_busy==2?packet.preflight_status:0;
 if(k>=40||(d->vid==v&&d->pid==p&&d->reason==r&&pf==f))return;
 v=d->vid;p=d->pid;r=d->reason;f=pf;k++;
 hf(L"USB device vendor: ",v);hf(L" product: ",p);field(L" interface: ",d->ifnum);field(L" reason (14 = phone taken, 12 = no file transfer interface): ",r);
 field(L" preflight (1 = ready, 0 = not bound): ",f);checkpoint();
}
#endif
/* ---- one plugged-in phone: handshake to accessory mode ---- */
static BOOL car_handshake(void){
 DWORD i,k;
 for(i=0;i<3;i++){
  if(i)Sleep(1000);
  if(!fetch(CAP_INFO,L"BOUND SAMPLE",FALSE)||!bound_sample(reg,pin)||packet.preflight_status!=1)return FALSE;
  if(!i)node=packet.bound_node;if(node!=packet.bound_node)return FALSE;
 }
 stable=TRUE;
 for(i=0;i<S98_STEPS;i++){
  step_input=i;car_step_tried=TRUE;
  if(!fetch(CAP_STEP,L"AOA STEP REQUEST",FALSE)||packet.aoa.request_status!=140)return FALSE;
  steps_sent=i+1;
  for(k=0;k<40;k++){
   Sleep(k?200:300);
   if(!car_fetch(CAP_INFO))return FALSE;
   if(!step_busy(i)||(i==S98_STEPS-1&&k>=5))break;
  }
  if(i==S98_STEPS-1)break;
  if(!step_ok(i)){fetch(CAP_INFO,L"AOA STEP FAILED",FALSE);return FALSE;}
  steps_ok=i+1;
  if(!i){aoa_version=packet.aoa.step[0].reply[0]|((DWORD)packet.aoa.step[0].reply[1]<<8);if(aoa_version!=1&&aoa_version!=2)return FALSE;}
 }
 for(i=0;i<40;i++){Sleep(400);if(!car_fetch(CAP_INFO))return FALSE;if(packet.acc.state==ACC_BOUND)break;}
 accessory=packet.aoa.other_vid==0x18d1;acc_bound=packet.acc.state==ACC_BOUND;
 if(!acc_bound)return FALSE;
 acc_sent=fetch(CAP_ACC,L"RELAY PIPES OPEN",FALSE)&&packet.acc.request_status==140;
 return acc_sent;
}
#ifndef IX35_BRIDGE
/* Sessions on this cable until it is unplugged. */
static void car_sessions(void){
 DWORD k,fails=0,auth;
 for(;;){
  car_state(CAR_CONNECTING,fails);
  quiet=fails>3;                                    /* phone's head unit server off: do not fill the flash */
  aa_reply=hl_open_version(&aa_major,&aa_minor,&aa_status);
  if(aa_reply&&aa_status!=0xffff)tls_stage();else{hl_report();hl_close();}
  auth=tls_auth_sent;attempt_summary();quiet=0;
  if(hl_usb_gone||!car_fetch(CAP_INFO)||packet.acc.state!=ACC_BOUND)return;
  if(car_ending){
   car_ending=0;fails=0;car_start_seen=ctl->cmd_start;car_state(CAR_ENDED,hl_rep_result);
   while(ctl->cmd_start==car_start_seen){if(car_gone())return;Sleep(100);}
  }else{
   fails=auth?1:fails+1;car_state(CAR_RETRY,aa_stop_reason);
   for(k=0;k<(fails<3?30UL:100UL);k++){if(car_gone())return;if(ctl->cmd_end!=car_end_seen)car_end_seen=ctl->cmd_end;Sleep(100);}
  }
  car_start_seen=ctl->cmd_start;
  if(auth)car_log_new();
  session_reset();aa_reply=FALSE;aa_major=aa_minor=aa_status=0;
 }
}
static void car_dead(DWORD why){
 field(L"CAR ERROR: ",why);checkpoint();car_state(CAR_ERROR,why);
 if(!activation_attempted){Sleep(500);ExitProcess(why);return;}
 for(;;){Sleep(1000);car_state(CAR_ERROR,why);}      /* never exit after activation */
}
static void car_main(void){
 DWORD i;
 car_open();car_state(CAR_LOADING,0);car_log_new();hl_mode=1;
 if(!load_unit(&capture)){car_dead(prefix_busy?1:2);return;}
 if(!fetch(CAP_INFO,L"PRE ARM ABI",FALSE)||packet.registration||packet.pinned||packet.retained||packet.armed||packet.stopped){car_dead(3);return;}
 attempted=TRUE;
 /* v27: 105 = the radio's USB stack still has a device nobody has taken (phone plugged in before the start, engine start):
  * nothing was registered, so try again; after two seconds ask for the cable. Before, only a radio restart helped. */
 for(i=0;;i++){
  DWORD q=quiet;BOOL got;quiet=i>0;got=fetch(CAP_ARM,L"ARM",FALSE);quiet=q;
  if(!got||packet.status!=105||packet.registration||packet.pinned||packet.retained)break;
  if(i==4)car_state(CAR_REPLUG,0);
  Sleep(500);
 }
 if(i)field(L"USB stack busy at the start, tries: ",i+1);
 if(packet.status!=10||packet.signature_count!=11||packet.armed!=1||packet.retained!=1||packet.halted||packet.stopped||!packet.registration||!packet.pinned){car_dead(4);return;}
 reg=packet.registration;pin=packet.pinned;gen0=packet.generation;
 for(round_no=1;;round_no++){
  car_step_tried=FALSE;
  if(round_no>1){
   for(i=0;;i++){
    if(car_fetch(CAP_ROUND)&&packet.status==10&&packet.attaches==packet.detaches)break;
    if(i==6)car_state(CAR_REPLUG,0);                 /* still plugged after a failed handshake */
    Sleep(500);
   }
   gen0=packet.generation;car_log_new();session_reset();
   stable=accessory=acc_bound=acc_sent=aa_reply=FALSE;node=aoa_version=steps_sent=steps_ok=aa_major=aa_minor=aa_status=0;
  }
  add(L"\r\n######## PHONE ");dec(round_no);add(L" ########\r\n");checkpoint();
  cache_query(0x15);car_state(CAR_WAIT_PHONE,0);
  for(;;){
   car_fetch(CAP_INFO);car_usb_note();
   /* v23: nothing was sent to a phone in this round yet, so plugging in and out (or the phone changing its USB mode
    * by itself) only moves the starting point; CAP_ROUND is for rounds with requests. */
   gen0=packet.attaches==packet.detaches?packet.generation:packet.generation-1;
   if(!bound_sample(reg,pin)||packet.preflight_status!=1){if(ctl->state!=CAR_WAIT_PHONE)car_state(CAR_WAIT_PHONE,0);Sleep(500);continue;}
   car_state(CAR_PREPARE,0);
   if(car_handshake()){car_sessions();break;}
   quiet=0;
   if(car_step_tried){attempt_summary();break;}
   Sleep(500);
  }
  quiet=0;
 }
}
#endif
