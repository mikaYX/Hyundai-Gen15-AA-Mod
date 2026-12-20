/* USB103 v12: HLNK host end (radio) - relay mode with the phone app "Przekaznik AA".
 * Included into tls103.c after the stream helpers. Reference: tools/hlnk.py (same wire format,
 * tested against the Java relay). The Android Auto byte stream (frames + TLS records) is carried unchanged;
 * HLNK adds framing, CRC32 and go-back-N retransmission below TLS.
 * Frame (LE): u16 magic 'HL', u8 type, u8 flags, u32 seq, u32 ack, u16 len, u16 session, payload, zero pad,
 * u32 CRC32; total = 16+len+pad+4 with pad = -len mod 4, +4 if total is a multiple of 512. So every USB transfer
 * is a multiple of 4 bytes (radio fault: a partial last word may lose/repeat a byte) and ends in a short packet;
 * rarer whole-word faults are caught by the CRC and repaired by retransmission.
 * Single-threaded and non-blocking: CAP_SEND takes one OUT transfer at a time (166 = previous still in flight),
 * hl_pump() reads one IN transfer, runs the timers and starts at most one OUT. Never wait for an OUT without
 * reading IN (both ends blocking in a write was the deadlock seen with the PC test host). */
#define HL_MAGIC 0x4C48UL
#define HL_DATA 1
#define HL_ACK 2
#define HL_HELLO 3
#define HL_BYE 5
#define HL_MAXP 4000UL
#define HL_WIN 16
#define HL_RTO 300UL   /* was 150: under load the phone answers later than that -> ~2100 useless repeats (car 2026-12-12) */
#define HL_FMAX 4032UL
static DWORD hl_up,hl_nonce,hl_session,hl_txseq,hl_rxnext,hl_lastack,hl_dupacks,hl_detached,hl_byes;
static BYTE hl_win[HL_WIN][HL_FMAX];static DWORD hl_winlen[HL_WIN],hl_winseq[HL_WIN],hl_base,hl_count,hl_sent,hl_sent_at;
static BYTE hl_ctl[64];static DWORD hl_ack_pending,hl_hello_at,hl_hello_wait;
static BYTE hl_rx[2*HL_FMAX+16384];static DWORD hl_rxlen;
static DWORD hl_crc_tab[4][256];
static DWORD hl_ack_n,hl_ack_t;                    /* v26: data frames since the last acknowledgement, tick of the first */
static DWORD hl_tx_frames,hl_rx_frames,hl_retx,hl_fast,hl_crc_err,hl_resync,hl_ooo,hl_full,hl_busy,hl_delivered,hl_acks_sent,hl_send_err;
static char hl_bye_reason[204];
/* v14: HELLO mode word (1 = files: the relay app saves the DATA stream in Download/HyundaiRaporty), relay version
 * from its HELLO answer (files only to version >= 2), USB really gone (CAP_RECV 168; a BYE only ends the session) */
static DWORD hl_hmode,hl_peer_ver,hl_usb_gone;
/* v15: relay version 3 puts the phone clock into its HELLO answer (u32 unix seconds UTC, u32 ms) */
static DWORD hl_ptime_ok,hl_ptime_sec,hl_ptime_ms,hl_ptime_tick;
/* v17: the link stopped in both directions ~70 s into both car sessions (2026-12-11) while the driver kept
 * answering; what it answered was not recorded. Result codes of failed CAP_SEND / unusual CAP_RECV, their
 * state/status, and when (ms since HELLO) the first one and the last received frame happened. */
static DWORD hl_t0,hl_se_first_ms,hl_se_last_res,hl_se_last_state,hl_se_last_status,hl_se_ioctl;
static DWORD hl_rv_odd,hl_rv_first_ms,hl_rv_last_res,hl_rv_last_state,hl_rv_last_status,hl_rx_last_ms,hl_rv_ioctl;
static void hl_usb_report(void);
static void mcopy_hl(BYTE*d,const BYTE*s,DWORD n){memcpy(d,s,n);}
/* v26: where the session loop spends its time (report). Low part of the performance counter, sums in ms. */
enum {TM_RECV,TM_SEND,TM_TLS,TM_SOUND,TM_VIDEO,TM_SLEEP,TM_N};
static DWORD tm_unit=1,tm_start[TM_N],tm_rem[TM_N],tm_ms[TM_N],tm_calls[TM_N],tm_max[TM_N];
static DWORD tm_now(void){LARGE_INTEGER t;t.LowPart=0;QueryPerformanceCounter(&t);return t.LowPart;}
static void tm_reset(void){LARGE_INTEGER f;DWORD i;f.LowPart=0;QueryPerformanceFrequency(&f);tm_unit=f.LowPart/1000;if(!tm_unit)tm_unit=1;for(i=0;i<TM_N;i++)tm_rem[i]=tm_ms[i]=tm_calls[i]=tm_max[i]=0;}
static void tm_in(DWORD k){tm_start[k]=tm_now();}
static void tm_out(DWORD k){DWORD d=tm_now()-tm_start[k];tm_calls[k]++;if(d>0x7fffffffUL)return;if(d>tm_max[k])tm_max[k]=d;tm_rem[k]+=d;if(tm_rem[k]>=tm_unit){tm_ms[k]+=tm_rem[k]/tm_unit;tm_rem[k]%=tm_unit;}}
static void tm_report(void){
 static const WCHAR*const name[TM_N]={L"receive call",L"send call",L"decrypt",L"sound",L"picture",L"sleep"};DWORD i;
 add(L"=== TIME (what: calls, ms together, longest in ms) ===\r\n");
 for(i=0;i<TM_N;i++){add(L" ");add(name[i]);add(L": ");dec(tm_calls[i]);add(L" ");dec(tm_ms[i]);add(L" ");dec(tm_max[i]/tm_unit);nl();}
}
static void astr_hl(const char*s){WCHAR c[2];c[1]=0;while(*s){c[0]=(WCHAR)(BYTE)*s++;add(c);}}
static void hl_reset(void){
 DWORD i;hl_up=hl_txseq=hl_rxnext=hl_lastack=hl_dupacks=hl_base=hl_count=hl_sent=hl_ack_pending=hl_rxlen=hl_detached=0;
 hl_tx_frames=hl_rx_frames=hl_retx=hl_fast=hl_crc_err=hl_resync=hl_ooo=hl_full=hl_busy=hl_delivered=hl_acks_sent=hl_send_err=hl_byes=0;
 hl_bye_reason[0]=0;
 hl_t0=GetTickCount();hl_se_first_ms=hl_se_last_res=hl_se_last_state=hl_se_last_status=hl_se_ioctl=0;
 hl_rv_odd=hl_rv_first_ms=hl_rv_last_res=hl_rv_last_state=hl_rv_last_status=hl_rx_last_ms=hl_rv_ioctl=0;
 hl_ack_n=0;
 if(!hl_crc_tab[0][1]){for(i=0;i<256;i++){DWORD c=i,k;for(k=0;k<8;k++)c=(c&1)?0xEDB88320UL^(c>>1):c>>1;hl_crc_tab[0][i]=c;}
  for(i=0;i<256;i++){DWORD k;for(k=1;k<4;k++)hl_crc_tab[k][i]=(hl_crc_tab[k-1][i]>>8)^hl_crc_tab[0][hl_crc_tab[k-1][i]&255];}}
}
/* v26: four bytes a step (little endian) */
static DWORD hl_crc(const BYTE*p,DWORD n){
 DWORD c=0xffffffffUL;
 while(n&&((DWORD)p&3)){c=hl_crc_tab[0][(c^*p++)&255]^(c>>8);n--;}
 for(;n>=4;n-=4,p+=4){c^=*(const DWORD*)p;c=hl_crc_tab[3][c&255]^hl_crc_tab[2][(c>>8)&255]^hl_crc_tab[1][(c>>16)&255]^hl_crc_tab[0][c>>24];}
 while(n--)c=hl_crc_tab[0][(c^*p++)&255]^(c>>8);
 return c^0xffffffffUL;
}
static void hl_p16(BYTE*b,DWORD v){b[0]=(BYTE)v;b[1]=(BYTE)(v>>8);}
static void hl_p32(BYTE*b,DWORD v){b[0]=(BYTE)v;b[1]=(BYTE)(v>>8);b[2]=(BYTE)(v>>16);b[3]=(BYTE)(v>>24);}
static DWORD hl_g16(const BYTE*b){return b[0]|((DWORD)b[1]<<8);}
static DWORD hl_g32(const BYTE*b){return b[0]|((DWORD)b[1]<<8)|((DWORD)b[2]<<16)|((DWORD)b[3]<<24);}
static DWORD hl_total(DWORD n){DWORD t=16+n+((4-(n&3))&3)+4;return (t%512)?t:t+4;}
static DWORD hl_build(BYTE*f,DWORD type,DWORD seq,DWORD ack,const BYTE*p,DWORD n){
 DWORD t=hl_total(n),i;
 hl_p16(f,HL_MAGIC);f[2]=(BYTE)type;f[3]=0;hl_p32(f+4,seq);hl_p32(f+8,ack);hl_p16(f+12,n);hl_p16(f+14,hl_session);
 if(n)memcpy(f+16,p,n);
 for(i=16+n;i<t-4;i++)f[i]=0;
 hl_p32(f+t-4,hl_crc(f,t-4));return t;
}
/* 1 = taken by the driver, 0 = OUT still busy (try later), -1 = error / not bound */
static int hl_cap_send(const BYTE*f,DWORD n){
 IO_HEAD h;DWORD r=0;BOOL io;
 tm_in(TM_SEND);io=DeviceIoControl(capture.dev,CAP_SEND,(void*)f,n,&h,sizeof(h),&r,NULL);tm_out(TM_SEND);
 if(!io||r<sizeof(h)){
  if(!hl_send_err)hl_se_first_ms=GetTickCount()-hl_t0;hl_send_err++;hl_se_ioctl++;return -1;}
 if(h.result==140){hl_tx_frames++;return 1;}
 if(h.result==166||h.result==161){hl_busy++;return 0;}       /* 161: pipes not open yet (task still running) */
 if(!hl_send_err)hl_se_first_ms=GetTickCount()-hl_t0;
 hl_send_err++;hl_se_last_res=h.result;hl_se_last_state=h.state;hl_se_last_status=h.status;return -1;
}
static void hl_acked(DWORD ack,BOOL pure){
 DWORD popped=0;
 while(hl_count&&(long)(hl_winseq[hl_base]-ack)<0){hl_base=(hl_base+1)%HL_WIN;hl_count--;if(hl_sent)hl_sent--;popped++;}
 if(popped){hl_sent_at=GetTickCount();hl_dupacks=0;}
 else if(pure&&hl_count&&ack==hl_lastack&&++hl_dupacks==3){hl_fast++;hl_retx+=hl_sent;hl_sent=0;}
 hl_lastack=ack;
}
static void hl_frame(DWORD type,DWORD seq,DWORD ack,DWORD sess,const BYTE*p,DWORD n){
 hl_rx_frames++;
 if(type==HL_HELLO){if(n>=8&&hl_g32(p)==hl_nonce&&!hl_up){hl_up=1;hl_hello_wait=0;hl_peer_ver=hl_g32(p+4);
   if(n>=16&&hl_peer_ver>=3){hl_ptime_ok=1;hl_ptime_sec=hl_g32(p+8);hl_ptime_ms=hl_g32(p+12);hl_ptime_tick=GetTickCount();}}return;}
 if(!hl_up||sess!=hl_session)return;
 if(type==HL_BYE){DWORD i;for(i=0;i<n&&i<200;i++)hl_bye_reason[i]=(char)(p[i]>=32&&p[i]<127?p[i]:'?');hl_bye_reason[i]=0;
  hl_up=0;hl_byes++;hl_detached=1;return;}
 hl_acked(ack,type==HL_ACK);
 if(type==HL_DATA){
  if(seq==hl_rxnext){
   if(stream_len+n>sizeof(stream)){hl_full++;hl_ack_n=99;}      /* no room: not acknowledged, the relay sends it again */
   else{mcopy_hl(stream+stream_len,p,n);stream_len+=n;hl_rxnext++;hl_delivered+=n;}
  }else{hl_ooo++;hl_ack_n=99;}                      /* repeated acknowledgements at once: they ask for the missing frame */
  if(!hl_ack_pending)hl_ack_t=GetTickCount();
  hl_ack_pending=1;hl_ack_n++;
 }
}
static void hl_feed(const BYTE*d,DWORD n){
 DWORD p=0,t,len,type;
 if(hl_rxlen+n>sizeof(hl_rx)){hl_resync+=hl_rxlen;hl_rxlen=0;}
 mcopy_hl(hl_rx+hl_rxlen,d,n);hl_rxlen+=n;
 while(hl_rxlen-p>=16){
  type=hl_rx[p+2];len=hl_g16(hl_rx+p+12);
  if(hl_g16(hl_rx+p)!=HL_MAGIC||len>HL_MAXP||(type!=HL_DATA&&type!=HL_ACK&&type!=HL_HELLO&&type!=HL_BYE)){p+=4;hl_resync+=4;continue;}
  t=hl_total(len);
  if(hl_rxlen-p<t)break;
  if(hl_crc(hl_rx+p,t-4)!=hl_g32(hl_rx+p+t-4)){hl_crc_err++;p+=4;hl_resync+=4;continue;}
  hl_frame(type,hl_g32(hl_rx+p+4),hl_g32(hl_rx+p+8),hl_g16(hl_rx+p+14),hl_rx+p+16,len);
  p+=t;
 }
 if(p){if(p<hl_rxlen)memmove(hl_rx,hl_rx+p,hl_rxlen-p);hl_rxlen-=p;}
}
/* One step: read one IN transfer, timers, start at most one OUT. Returns the CAP_RECV result (140 data,
 * 167 nothing, 168 detached, 0xffffffff error); a BYE from the relay is reported as 168. */
static DWORD hl_pump(void){
 IO_HEAD*h=(IO_HEAD*)rxbuf;DWORD r=0,res,now,k;int s;BYTE*f;BOOL io;
 tm_in(TM_RECV);io=DeviceIoControl(capture.dev,CAP_RECV,NULL,0,rxbuf,sizeof(rxbuf),&r,NULL);tm_out(TM_RECV);
 if(!io||r<sizeof(IO_HEAD)||h->magic!=0x41434331UL){hl_rv_ioctl++;return 0xffffffffUL;}
 res=h->result;
 if(res==140&&h->actual)hl_rx_last_ms=GetTickCount()-hl_t0;
 else if(res!=140&&res!=167){if(!hl_rv_odd)hl_rv_first_ms=GetTickCount()-hl_t0;hl_rv_odd++;hl_rv_last_res=res;hl_rv_last_state=h->state;hl_rv_last_status=h->status;}
 if((res==140||res==168)&&!h->status&&h->actual&&r==sizeof(IO_HEAD)+h->actual)hl_feed(rxbuf+sizeof(IO_HEAD),h->actual);
 if(res==168){hl_detached=1;hl_usb_gone=1;}
 now=GetTickCount();
 if(hl_count&&hl_sent&&(DWORD)(now-hl_sent_at)>HL_RTO){hl_retx+=hl_sent;hl_sent=0;hl_sent_at=now;}
 if(!hl_up&&hl_hello_wait&&(DWORD)(now-hl_hello_at)>=500){
  BYTE p[12];hl_p32(p,hl_nonce);hl_p32(p+4,2);hl_p32(p+8,hl_hmode);k=hl_build(hl_ctl,HL_HELLO,0,0,p,hl_hmode?12:8);
  if(hl_cap_send(hl_ctl,k)>0)hl_hello_at=now;
 }else if(hl_up&&hl_sent<hl_count){                         /* next DATA frame, ack refreshed */
  k=(hl_base+hl_sent)%HL_WIN;f=hl_win[k];
  hl_p32(f+8,hl_rxnext);hl_p32(f+hl_winlen[k]-4,hl_crc(f,hl_winlen[k]-4));
  s=hl_cap_send(f,hl_winlen[k]);
  if(s>0){if(!hl_sent)hl_sent_at=now;hl_sent++;hl_ack_pending=hl_ack_n=0;}
 /* v26: one acknowledgement for up to four frames (the relay may have 16 open), at the latest after 8 ms or when idle */
 }else if(hl_up&&hl_ack_pending&&(hl_ack_n>=4||res!=140||(DWORD)(now-hl_ack_t)>=8)){
  k=hl_build(hl_ctl,HL_ACK,0,hl_rxnext,NULL,0);
  if(hl_cap_send(hl_ctl,k)>0){hl_ack_pending=hl_ack_n=0;hl_acks_sent++;}
 }
 if(hl_detached)return 168;
 return res;
}
/* Queue application bytes (whole AA frames or batches). Waits only while the window is full, reading meanwhile. */
static BOOL hl_tx(const BYTE*p,DWORD n){
 DWORD t0=GetTickCount(),c,k;
 while(n){
  while(hl_count>=HL_WIN){
   if(!hl_up||hl_detached||hl_pump()==0xffffffffUL)return FALSE;
   if((DWORD)(GetTickCount()-t0)>3000)return FALSE;
   Sleep(1);
  }
  if(!hl_up)return FALSE;
  c=n>HL_MAXP?HL_MAXP:n;k=(hl_base+hl_count)%HL_WIN;
  hl_winseq[k]=hl_txseq;hl_winlen[k]=hl_build(hl_win[k],HL_DATA,hl_txseq,hl_rxnext,p,c);
  if(!hl_count)hl_sent_at=GetTickCount();
  hl_txseq++;hl_count++;p+=c;n-=c;
 }
 hl_pump();                                          /* start sending right away */
 return TRUE;
}
/* New HLNK session (fresh nonce, counters reset): HELLO until the relay answers. mode 0 = Android Auto, 1 = files. */
static BOOL hl_hello(DWORD mode,DWORD wait_ms){
 DWORD t0;
 hl_reset();hl_hmode=mode;hl_peer_ver=0;hl_nonce=GetTickCount()^0x48590000UL^(mode<<12);hl_session=hl_nonce&0xffff;
 hl_hello_wait=1;hl_hello_at=GetTickCount()-1000;
 t0=GetTickCount();
 while(!hl_up){
  if(hl_pump()==0xffffffffUL||hl_detached)return FALSE;
  if((DWORD)(GetTickCount()-t0)>wait_ms)return FALSE;
  Sleep(5);
 }
 return TRUE;
}
#ifndef IX35_BRIDGE
/* Radio clock from the phone, only when the user turned it on in the launcher's menu (NAVCTL.clock_mode; meant for
 * radios whose GPS does not work any more and never sets the clock). SetSystemTime with the phone's UTC time, the
 * radio's own time zone applies on top; Lisa stores the system time in the MICOM when the ignition goes off. */
static DWORD hl_clock_seen;
static void hl_systime(SYSTEMTIME*t,DWORD sec,DWORD ms){
 DWORD days=sec/86400,rem=sec%86400,z,era,doe,yoe,doy,mp,y,m,d;
 z=days+719468;era=z/146097;doe=z-era*146097;yoe=(doe-doe/1460+doe/36524-doe/146096)/365;
 y=yoe+era*400;doy=doe-(365*yoe+yoe/4-yoe/100);mp=(5*doy+2)/153;d=doy-(153*mp+2)/5+1;m=mp<10?mp+3:mp-9;if(m<=2)y++;
 t->wYear=(WORD)y;t->wMonth=(WORD)m;t->wDay=(WORD)d;t->wDayOfWeek=(WORD)((days+4)%7);
 t->wHour=(WORD)(rem/3600);t->wMinute=(WORD)(rem/60%60);t->wSecond=(WORD)(rem%60);t->wMilliseconds=(WORD)ms;
}
static void hl_tfield(const WCHAR*label,const SYSTEMTIME*t){
 add(label);dec(t->wYear);add(L"-");dec(t->wMonth);add(L"-");dec(t->wDay);add(L" ");dec(t->wHour);add(L":");dec(t->wMinute);add(L":");dec(t->wSecond);add(L" UTC\r\n");
}
static void hl_clock(void){
 SYSTEMTIME before,phone,after;DWORD sec,ms,el,ok=0;
 hl_clock_seen=ctl&&ctl->clock_mode;
 if(!hl_clock_seen){add(L"\r\nClock: option off, left as it is\r\n");return;}
 add(L"\r\n=== CLOCK FROM PHONE ===\r\n");
 GetSystemTime(&before);hl_tfield(L"Radio clock before: ",&before);
 field(L"Phone time received (relay app 0.3+): ",hl_ptime_ok);
 if(hl_ptime_ok){
  el=GetTickCount()-hl_ptime_tick;ms=hl_ptime_ms+el;sec=hl_ptime_sec+ms/1000;ms%=1000;
  hl_systime(&phone,sec,ms);hl_tfield(L"Phone time (UTC): ",&phone);
  if(phone.wYear>=2024&&phone.wYear<2100){ok=SetSystemTime(&phone);field(L"SetSystemTime: ",ok);if(!ok)field(L" error: ",GetLastError());}
  else add(L"Phone year out of range - clock not set\r\n");
  GetSystemTime(&after);hl_tfield(L"Radio clock after: ",&after);
 }
 checkpoint();
}
/* Session + VERSION exchange through the relay. Fills major/minor/status like the driver's direct path. */
static BOOL hl_open_version(DWORD*major,DWORD*minor,DWORD*status){
 static const BYTE vreq[10]={0x00,0x03,0x00,0x06,0x00,0x01,0x00,0x01,0x00,0x01};
 DWORD t0;
 hl_usb_gone=0;hl_ptime_ok=0;
 if(!hl_hello(0,30000))return FALSE;                  /* no answer: app not running / no accessory permission */
 hl_clock();
 stream_len=0;
 if(!hl_tx(vreq,sizeof(vreq)))return FALSE;
 t0=GetTickCount();
 while(stream_len<12){
  if(hl_pump()==0xffffffffUL||hl_detached)return FALSE;
  if((DWORD)(GetTickCount()-t0)>10000)return FALSE;
  Sleep(2);
 }
 if(stream[0]||stream[4]||stream[5]!=2)return FALSE;
 *major=((DWORD)stream[6]<<8)|stream[7];*minor=((DWORD)stream[8]<<8)|stream[9];*status=stream[10]|((DWORD)stream[11]<<8);
 consume(12);
 return TRUE;
}
#endif
/* End of the attempt: BYE so the relay closes its TCP connection (Android Auto ends the projection). */
static void hl_close(void){
 DWORD i,k;
 if(!hl_up)return;
 k=hl_build(hl_ctl,HL_BYE,0,hl_rxnext,(const BYTE*)"radio: koniec proby",19);
 for(i=0;i<50;i++){if(hl_cap_send(hl_ctl,k)!=0)break;hl_pump();Sleep(10);}
 hl_up=0;
}
#ifndef IX35_BRIDGE
/* v14: after the attempt, while the phone is still attached, the report so far goes to the relay app (files mode):
 * it lands in the phone's Download/HyundaiRaporty/<date_time>/ - no stick needed (the stick copy stays as a fallback).
 * Record: "HLF1", u16 name length, name, u32 size, data; "HLFE" ends. The report file is closed while it is read
 * (it is opened without sharing) and reopened for appending afterwards. */
static DWORD hl_rep_result,hl_rep_bytes,hl_rep_ms;
static BYTE hl_rep_buf[HL_MAXP];
static BOOL hl_tx_all(const BYTE*p,DWORD n){while(n){DWORD c=n>HL_MAXP?HL_MAXP:n;if(!hl_tx(p,c))return FALSE;p+=c;n-=c;}return TRUE;}
/* Stage 2: further files in the same batch (previous report, launcher log). Missing files are skipped. */
static void hl_send_extra(const WCHAR*path,const char*name){
 HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 DWORD size,i,k,r,n=0;BYTE h[80];
 if(f==INVALID_HANDLE_VALUE)return;
 size=GetFileSize(f,NULL);if(size==0xffffffffUL||!size){CloseHandle(f);return;}
 h[0]='H';h[1]='L';h[2]='F';h[3]='1';while(name[n]&&n<60){h[6+n]=(BYTE)name[n];n++;}h[4]=(BYTE)n;h[5]=0;hl_p32(h+6+n,size);
 if(hl_tx_all(h,10+n))for(i=0;i<size;i+=r){
  k=size-i>HL_MAXP?HL_MAXP:size-i;r=0;
  if(!ReadFile(f,hl_rep_buf,k,&r,NULL)||!r){DWORD z;for(z=0;z<k;z++)hl_rep_buf[z]=0;r=k;}   /* keep the announced length */
  if(!hl_tx(hl_rep_buf,r))break;
 }
 CloseHandle(f);
}
static void hl_send_report(void){
 HANDLE f;DWORD size=0,r,i,k,t0=GetTickCount(),nl=0;BYTE h[160];const WCHAR*b=outpath;const WCHAR*s;
 hl_rep_result=1;hl_rep_bytes=0;
 if(hl_usb_gone)goto out;                                          /* 1: phone already unplugged */
 hl_rep_result=2;if(!hl_hello(1,5000))goto out;                    /* 2: no answer */
 hl_rep_result=3;if(hl_peer_ver<2){hl_close();goto out;}           /* 3: old app (no files mode) */
 for(s=outpath;*s;s++)if(*s==L'\\')b=s+1;
 h[0]='H';h[1]='L';h[2]='F';h[3]='1';
 for(s=HY_FOLDER;*s&&nl<60;s++)h[6+nl++]=(BYTE)*s;h[6+nl++]='_';
 for(s=b;*s&&nl<140;s++)h[6+nl++]=(BYTE)(*s<128?*s:'_');
 h[4]=(BYTE)nl;h[5]=0;
 checkpoint();if(logh!=INVALID_HANDLE_VALUE){CloseHandle(logh);logh=INVALID_HANDLE_VALUE;}
 hl_rep_result=4;
 f=CreateFileW(outpath,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f!=INVALID_HANDLE_VALUE){
  size=GetFileSize(f,NULL);
  hl_p32(h+6+nl,size);
  if(size!=0xffffffffUL&&hl_tx_all(h,10+nl)){
   for(i=0;i<size;i+=r){
    k=size-i>HL_MAXP?HL_MAXP:size-i;r=0;
    if(!ReadFile(f,hl_rep_buf,k,&r,NULL)||r!=k||!hl_tx(hl_rep_buf,r))break;
    hl_rep_bytes+=r;
    if((DWORD)(GetTickCount()-t0)>120000)break;
   }
   if(i>=size&&car_mode){WCHAR x[MAX_PATH];sibling(x,L"HyundaiAA-report-prev.txt");hl_send_extra(x,"HyundaiAA-report-prev.txt");
    sibling(x,L"HyundaiPlay103-report.txt");hl_send_extra(x,"HyundaiPlay103-report.txt");
    hl_send_extra(L"\\Storage Card\\HyundaiNav\\nav_log.txt","nav_log.txt");}
   if(i>=size&&hl_tx((const BYTE*)"HLFE",4)){
    while(hl_count&&hl_up&&!hl_detached&&(DWORD)(GetTickCount()-t0)<150000){if(hl_pump()==0xffffffffUL)break;Sleep(1);}
    if(!hl_count)hl_rep_result=0;                                 /* 0: everything acknowledged by the app */
   }
  }
  CloseHandle(f);
 }
 if(hl_up&&!hl_detached){BYTE bye[]="radio: raport wyslany";k=hl_build(hl_ctl,HL_BYE,0,hl_rxnext,bye,21);
  for(i=0;i<50;i++){if(hl_cap_send(hl_ctl,k)!=0)break;hl_pump();Sleep(10);}hl_up=0;}
 logh=CreateFileW(outpath,GENERIC_WRITE,0,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(logh!=INVALID_HANDLE_VALUE){SetFilePointer(logh,0,NULL,FILE_END);logok=TRUE;}
 out:
 hl_rep_ms=GetTickCount()-t0;
 add(L"\r\n=== REPORT TO PHONE (Przekaznik AA -> Pobrane/HyundaiRaporty) ===\r\n");
 field(L"Result (0 sent and confirmed, 1 phone unplugged, 2 no answer, 3 app too old, 4 read/send failed): ",hl_rep_result);
 field(L"Report bytes sent: ",hl_rep_bytes);field(L"Send ms: ",hl_rep_ms);field(L"Relay app version: ",hl_peer_ver);
 field(L"Retransmitted frames: ",hl_retx);field(L"CRC errors: ",hl_crc_err);field(L"Send errors: ",hl_send_err);hl_usb_report();checkpoint();
}
static void hl_usb_report(void){
 field(L"USB: last frame received at ms (since HELLO): ",hl_rx_last_ms);
 field(L"USB: first send error at ms: ",hl_se_first_ms);field(L"USB: send IOCTL failures: ",hl_se_ioctl);
 field(L"USB: last send error result (150 driver/stack not ready, 164 task queue full): ",hl_se_last_res);
 field(L" transfer state: ",hl_se_last_state);hf(L" USB status: ",hl_se_last_status);
 field(L"USB: unusual receive results: ",hl_rv_odd);field(L" first at ms: ",hl_rv_first_ms);field(L" last result (168 detached): ",hl_rv_last_res);
 field(L" transfer state: ",hl_rv_last_state);hf(L" USB status: ",hl_rv_last_status);field(L"USB: receive IOCTL failures: ",hl_rv_ioctl);
}
static void hl_report(void){
 add(L"\r\n=== RELAY (HLNK) ===\r\n");
 field(L"Relay session up: ",hl_up);hf(L"Session nonce: ",hl_nonce);field(L"Frames sent: ",hl_tx_frames);field(L"Frames received: ",hl_rx_frames);
 field(L"Retransmitted frames: ",hl_retx);field(L"Fast retransmits: ",hl_fast);field(L"CRC errors (corrupted frames caught): ",hl_crc_err);
 field(L"Resync bytes: ",hl_resync);field(L"Out of order frames: ",hl_ooo);field(L"Stream full (not acknowledged): ",hl_full);
 field(L"Bytes delivered to AA: ",hl_delivered);field(L"Next TX seq: ",hl_txseq);field(L"Next RX seq: ",hl_rxnext);field(L"ACK frames sent: ",hl_acks_sent);
 field(L"OUT busy retries: ",hl_busy);field(L"Send errors: ",hl_send_err);field(L"BYE from phone: ",hl_byes);
 if(hl_bye_reason[0]){add(L"BYE reason: ");astr_hl(hl_bye_reason);add(L"\r\n");}
 hl_usb_report();
}
#endif
