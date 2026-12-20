/* Local H.264 access units -> IMemInputPin. No USB/AA session is simulated.
 * DirectShow source approach informed by TheSecondPath/aaview-ce (GPL-3.0),
 * commit 982d336bdc6e72c2d58f7e3ec66de9a5de74e8f2. Independently written C adapter.
 * Static filter/pin survive through graph Release; dynamic enums use COM memory.
 */
LONG InterlockedDecrement(volatile LONG*);
typedef struct {void**v;volatile LONG refs;DWORD pos,kind;} RAW_ENUM;
typedef struct {void**v;volatile LONG refs;} RAW_OBJECT;
static const GUID raw_iunknown={0,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static const GUID raw_ipersist={0x10c,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static const GUID raw_imedia={0x56a86899,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID raw_ipin={0x56a86891,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID raw_ienumpins={0x56a86892,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID raw_ienumtypes={0x89c31040,0x846b,0x11ce,{0x97,0xd3,0,0xaa,0,0x55,0x59,0x5a}};
static const GUID raw_imemin={0x56a8689d,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static RAW_OBJECT raw_filter,raw_pin;static COM*raw_graph,*raw_peer,*raw_mem,*raw_alloc;
static LONG raw_state;static MEDIA_TYPE raw_type;static BYTE raw_vih[88] __attribute__((aligned(4)));
static BYTE raw_file[3*1024*1024] __attribute__((aligned(4)));static DWORD raw_bytes,raw_offset,raw_frames,raw_fps,raw_sent,raw_failed,raw_next,raw_index,raw_pause_until;static BOOL raw_active,raw_paused,raw_pause_done;
static void*(*raw_malloc)(DWORD);static void(*raw_free)(void*);
static void raw_copy(void*d,const void*s,DWORD n){BYTE*a=d;const BYTE*b=s;while(n--)*a++=*b++;}
static BOOL raw_guid(const GUID*a,const GUID*b){DWORD i;for(i=0;i<16;i++)if(((const BYTE*)a)[i]!=((const BYTE*)b)[i])return FALSE;return TRUE;}
static DWORD raw_add(COM*p){return (DWORD)InterlockedIncrement(&((RAW_OBJECT*)p)->refs);}
static DWORD raw_rel(COM*p){return (DWORD)InterlockedDecrement(&((RAW_OBJECT*)p)->refs);}
static LONG raw_no(COM*p){(void)p;return (LONG)0x80004001;}
static LONG raw_ok(COM*p){(void)p;return 0;}
static LONG raw_clone_type(MEDIA_TYPE*d){*d=raw_type;d->formatdata=raw_malloc(88);if(!d->formatdata){d->formatbytes=0;return (LONG)0x8007000e;}raw_copy(d->formatdata,raw_vih,88);return 0;}
static LONG raw_enum_qi(COM*p,const GUID*g,COM**out){RAW_ENUM*e=(RAW_ENUM*)p;*out=0;if(raw_guid(g,&raw_iunknown)||raw_guid(g,e->kind==1?&raw_ienumpins:&raw_ienumtypes)){*out=p;raw_add(p);return 0;}return (LONG)0x80004002;}
static DWORD raw_enum_rel(COM*p){LONG n=InterlockedDecrement(&((RAW_ENUM*)p)->refs);if(!n)raw_free(p);return (DWORD)n;}
static LONG raw_enum_next(COM*p,DWORD n,void**out,DWORD*got){RAW_ENUM*e=(RAW_ENUM*)p;DWORD k=0;MEDIA_TYPE*t;LONG hr;if(got)*got=0;if(!out||(!got&&n!=1))return (LONG)0x80004003;if(n&&!e->pos){if(e->kind==1){*out=&raw_pin;raw_add((COM*)&raw_pin);}else{t=raw_malloc(sizeof(*t));if(!t)return (LONG)0x8007000e;hr=raw_clone_type(t);if(hr<0){raw_free(t);return hr;}*out=t;}e->pos=1;k=1;}if(got)*got=k;return k==n?0:1;}
static LONG raw_enum_skip(COM*p,DWORD n){RAW_ENUM*e=(RAW_ENUM*)p;DWORD have=e->pos?0:1;if(n)e->pos=1;return n<=have?0:1;}
static LONG raw_enum_reset(COM*p){((RAW_ENUM*)p)->pos=0;return 0;}
static LONG raw_enum_new(DWORD kind,DWORD pos,COM**out);
static LONG raw_enum_clone(COM*p,COM**out){RAW_ENUM*e=(RAW_ENUM*)p;return raw_enum_new(e->kind,e->pos,out);}
static void*raw_enum_v[]={raw_enum_qi,raw_add,raw_enum_rel,raw_enum_next,raw_enum_skip,raw_enum_reset,raw_enum_clone};
static LONG raw_enum_new(DWORD kind,DWORD pos,COM**out){RAW_ENUM*e=raw_malloc(sizeof(*e));*out=0;if(!e)return (LONG)0x8007000e;e->v=raw_enum_v;e->refs=1;e->kind=kind;e->pos=pos;*out=(COM*)e;return 0;}
static LONG raw_filter_qi(COM*p,const GUID*g,COM**out){*out=0;if(raw_guid(g,&raw_iunknown)||raw_guid(g,&raw_ipersist)||raw_guid(g,&raw_imedia)||raw_guid(g,&iid_basefilter)){*out=p;raw_add(p);return 0;}return (LONG)0x80004002;}
static LONG raw_class(COM*p,GUID*g){(void)p;zero(g,sizeof(*g));return 0;}
static LONG raw_stop(COM*p){LONG hr=0;(void)p;raw_state=0;if(raw_alloc)hr=((LONG(*)(COM*))raw_alloc->v[6])(raw_alloc);return hr;}
static LONG raw_pause(COM*p){LONG hr=0;(void)p;if(!raw_state&&raw_alloc)hr=((LONG(*)(COM*))raw_alloc->v[5])(raw_alloc);if(hr>=0)raw_state=1;return hr;}
static LONG raw_run(COM*p,long long tick){LONG hr;(void)tick;hr=raw_pause(p);if(hr>=0)raw_state=2;return hr;}
static LONG raw_getstate(COM*p,DWORD ms,LONG*out){(void)p;(void)ms;*out=raw_state;return 0;}
static LONG raw_setclock(COM*p,COM*c){(void)p;(void)c;return 0;}
static LONG raw_getclock(COM*p,COM**c){(void)p;*c=0;return 0;}
static LONG raw_enumpins(COM*p,COM**e){(void)p;return raw_enum_new(1,0,e);}
static LONG raw_findpin(COM*p,const WCHAR*id,COM**out){(void)p;(void)id;*out=(COM*)&raw_pin;raw_add(*out);return 0;}
typedef struct {WCHAR name[128];COM*owner;} RAW_FILTER_INFO;
static LONG raw_filter_info(COM*p,RAW_FILTER_INFO*out){(void)p;cp(out->name,L"Diag27 AA H264 source (local)");out->owner=raw_graph;if(raw_graph)((DWORD(*)(COM*))raw_graph->v[1])(raw_graph);return 0;}
static LONG raw_join(COM*p,COM*g,const WCHAR*name){(void)p;(void)name;raw_graph=g;return 0;}
static LONG raw_vendor(COM*p,WCHAR**out){(void)p;*out=0;return (LONG)0x80004001;}
static void*raw_filter_v[]={raw_filter_qi,raw_add,raw_rel,raw_class,raw_stop,raw_pause,raw_run,raw_getstate,raw_setclock,raw_getclock,raw_enumpins,raw_findpin,raw_filter_info,raw_join,raw_vendor};
static LONG raw_pin_qi(COM*p,const GUID*g,COM**out){*out=0;if(raw_guid(g,&raw_iunknown)||raw_guid(g,&raw_ipin)){*out=p;raw_add(p);return 0;}return (LONG)0x80004002;}
static LONG raw_disconnect(COM*p){(void)p;rel(raw_alloc);rel(raw_mem);rel(raw_peer);raw_alloc=raw_mem=raw_peer=0;return 0;}
typedef struct {LONG count,bytes,align,prefix;} RAW_PROPERTIES;
static LONG raw_connect(COM*p,COM*rx,const MEDIA_TYPE*mt){LONG hr;RAW_PROPERTIES need,req,act;(void)p;if(raw_peer)return (LONG)0x80040204;if(!rx)return (LONG)0x80004003;if(!mt)mt=&raw_type;
 hr=((LONG(*)(COM*,COM*,const MEDIA_TYPE*))rx->v[4])(rx,(COM*)&raw_pin,mt);hexfield(L"Raw decoder ReceiveConnection: ",(DWORD)hr);flush();if(hr<0)return hr;
 raw_peer=rx;((DWORD(*)(COM*))rx->v[1])(rx);hr=qi(rx,&raw_imemin,&raw_mem);if(hr<0||!raw_mem)goto fail;
 zero(&need,sizeof(need));hr=((LONG(*)(COM*,RAW_PROPERTIES*))raw_mem->v[5])(raw_mem,&need);if(hr<0)zero(&need,sizeof(need));
 if(need.count<0||need.count>64||need.bytes<0||need.bytes>524288||need.align<0||need.align>4096||need.prefix<0||need.prefix>4096){hr=(LONG)0x80070057;goto fail;}
 hr=((LONG(*)(COM*,COM**))raw_mem->v[3])(raw_mem,&raw_alloc);if(hr<0||!raw_alloc)goto fail;
 req.count=need.count>8?need.count:8;req.bytes=need.bytes>262144?need.bytes:262144;req.align=need.align>1?need.align:1;req.prefix=need.prefix;zero(&act,sizeof(act));
 hr=((LONG(*)(COM*,RAW_PROPERTIES*,RAW_PROPERTIES*))raw_alloc->v[3])(raw_alloc,&req,&act);hexfield(L"Raw allocator SetProperties: ",(DWORD)hr);field(L"Raw allocator buffers: ",(DWORD)act.count);field(L"Raw allocator bytes: ",(DWORD)act.bytes);flush();if(hr<0)goto fail;
 if(act.count<req.count||act.bytes<req.bytes||act.align<req.align||act.prefix<req.prefix){hr=(LONG)0x8004020d;goto fail;}
 hr=((LONG(*)(COM*,COM*,BOOL))raw_mem->v[4])(raw_mem,raw_alloc,FALSE);if(hr<0)goto fail;return 0;
 fail:raw_disconnect((COM*)&raw_pin);return hr<0?hr:(LONG)0x80004005;
}
static LONG raw_connected(COM*p,COM**out){(void)p;*out=raw_peer;if(!raw_peer)return (LONG)0x80040209;((DWORD(*)(COM*))raw_peer->v[1])(raw_peer);return 0;}
static LONG raw_connectiontype(COM*p,MEDIA_TYPE*out){(void)p;if(!raw_peer)return (LONG)0x80040209;return raw_clone_type(out);}
typedef struct{COM*filter;LONG direction;WCHAR name[128];}RAW_PIN_INFO;
static LONG raw_pin_info(COM*p,RAW_PIN_INFO*out){(void)p;out->filter=(COM*)&raw_filter;raw_add(out->filter);out->direction=1;cp(out->name,L"Out");return 0;}
static LONG raw_direction(COM*p,LONG*out){(void)p;*out=1;return 0;}
static LONG raw_id(COM*p,WCHAR**out){(void)p;*out=raw_malloc(8);if(!*out)return (LONG)0x8007000e;cp(*out,L"Out");return 0;}
static LONG raw_accept(COM*p,const MEDIA_TYPE*mt){(void)p;return mt&&raw_guid(&mt->major,&raw_type.major)&&raw_guid(&mt->subtype,&raw_type.subtype)?0:1;}
static LONG raw_enumtypes(COM*p,COM**out){(void)p;return raw_enum_new(2,0,out);}
static void*raw_pin_v[]={raw_pin_qi,raw_add,raw_rel,raw_connect,raw_no,raw_disconnect,raw_connected,raw_connectiontype,raw_pin_info,raw_direction,raw_id,raw_accept,raw_enumtypes,raw_no,raw_no,raw_no,raw_no,raw_ok};
static __attribute__((noinline)) BOOL raw_load(const WCHAR*file){HANDLE h;DWORD n,i,p,count,bytes,flags;h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return FALSE;n=0;if(!ReadFile(h,raw_file,sizeof(raw_file),&n,0)||n<20){CloseHandle(h);return FALSE;}CloseHandle(h);
 if(*(DWORD*)raw_file!=0x31414148||*(DWORD*)(raw_file+4)!=800||*(DWORD*)(raw_file+8)!=480)return FALSE;raw_fps=*(DWORD*)(raw_file+12);count=*(DWORD*)(raw_file+16);if((raw_fps!=15&&raw_fps!=30)||!count||count>360)return FALSE;p=20;
 for(i=0;i<count;i++){if(p>n||n-p<8)return FALSE;/* file records are not necessarily word aligned */bytes=(DWORD)raw_file[p]|((DWORD)raw_file[p+1]<<8)|((DWORD)raw_file[p+2]<<16)|((DWORD)raw_file[p+3]<<24);flags=(DWORD)raw_file[p+4]|((DWORD)raw_file[p+5]<<8)|((DWORD)raw_file[p+6]<<16)|((DWORD)raw_file[p+7]<<24);p+=8;if(!bytes||bytes>262144||bytes>n-p||flags>1)return FALSE;p+=bytes;}
 if(p!=n)return FALSE;raw_bytes=n;raw_offset=20;raw_frames=count;field(L"Raw access units validated: ",count);field(L"Raw source fps: ",raw_fps);flush();return TRUE;
}
/* ---- USB103 v7: access units from the AA session (live103.h) ---- */
static HANDLE live_map;static DWORD live_skipped,live_fail_hr,live_touches,live_moves,live_last_move,live_closed_by;
static BOOL live_down,live_bar;
/* v17: window geometry and raw touch coordinates in the report (touch offset check) */
BOOL GetWindowRect(HWND,RECT*);BOOL ClientToScreen(HWND,POINT*);HWND FindWindowW(const WCHAR*,const WCHAR*);
/* v19: in WinCE mode (explorer running) the CE taskbar "HHTaskBar" stayed over the bottom of the full-screen
 * picture (car test 2026-12-11). Full screen: the live window goes topmost and the taskbar is hidden for the
 * session, shown again when the player ends. */
static HWND live_taskbar;static DWORD live_taskbar_hidden;
static DWORD live_press_n,live_press_ymin=0xffffffffUL,live_press_ymax,live_bar_taps;
/* v18 emergency exit without anything on screen: a finger held still (within 15 px) for 5 s on the top-left
 * corner (x, y < 80: the Android Auto clock area) closes the live view. The touches still go to the phone. */
#define LIVE_HOLD_PX 80
#define LIVE_HOLD_MS 5000UL
static DWORD live_hold_on,live_hold_t,live_hold_x,live_hold_y,live_hold_exit;
static void live_geometry(HWND w){
 RECT r;POINT p;p.x=p.y=0;
 if(GetWindowRect(w,&r)){field(L"Window left: ",(DWORD)r.left);field(L"Window top: ",(DWORD)r.top);field(L"Window right: ",(DWORD)r.right);field(L"Window bottom: ",(DWORD)r.bottom);}
 if(GetClientRect(w,&r)){field(L"Client width: ",(DWORD)r.right);field(L"Client height: ",(DWORD)r.bottom);}
 if(ClientToScreen(w,&p)){field(L"Client origin on screen x: ",(DWORD)p.x);field(L"Client origin on screen y: ",(DWORD)p.y);}
 if(live_geom==1){
  live_taskbar=FindWindowW(L"HHTaskBar",0);field(L"CE taskbar found: ",live_taskbar!=0);
  if(live_taskbar){ShowWindow(live_taskbar,0);live_taskbar_hidden=1;}
  field(L"Window topmost: ",SetWindowPos(w,(HWND)-1,0,0,0,0,3));
 }
 flush();
}
static void live_taskbar_restore(void){if(live_taskbar_hidden&&live_taskbar){ShowWindow(live_taskbar,5);live_taskbar_hidden=0;field(L"CE taskbar shown again: ",1);}}
static BOOL live_open(void){
 DWORD e;
 live_map=CreateFileMappingW(INVALID_HANDLE_VALUE,0,LIVE_PAGE_READWRITE,0,sizeof(LIVE),LIVE_MAP_NAME);e=GetLastError();
 field(L"Live mapping: ",live_map!=0);field(L"Live mapping last error (183 = opened the session's): ",e);flush();
 if(!live_map)return FALSE;
 live=(LIVE*)MapViewOfFile(live_map,LIVE_FILE_MAP_WRITE,0,0,0);field(L"Live view mapped: ",live!=0);flush();
 if(!live||live->magic!=LIVE_MAGIC||live->version!=LIVE_VERSION||live->size!=sizeof(LIVE)){add(L"Live ring header mismatch\r\n");flush();live=0;return FALSE;}
 if(live_car){HANDLE h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,LIVE_PAGE_READWRITE,0,sizeof(NAVCTL),NAVCTL_NAME);if(h)ctl=(NAVCTL*)MapViewOfFile(h,LIVE_FILE_MAP_WRITE,0,0,0);if(ctl&&ctl->magic!=NAVCTL_MAGIC)ctl=0;}
 raw_fps=30;raw_frames=0x7fffffff;live->play_state=1;live->play_beat=GetTickCount();return TRUE;
}
/* Up to 4 access units per 10 ms timer tick, as soon as they are in the ring. */
static __attribute__((noinline)) void live_tick(void){
 const BYTE*src;DWORD n,flags,k,now=GetTickCount();COM*sample=0;BYTE*dst=0;LONG hr=0,cap;
 if(!live)return;
 live->play_beat=now;
 if(!raw_active||raw_failed)return;
 for(k=0;k<4;k++){
  n=live_peek(live,&src,&flags);if(!n)return;
  if(!raw_sent&&!flags){live_next(live,n);live_skipped++;continue;}
  hr=((LONG(*)(COM*,COM**,void*,void*,DWORD))raw_alloc->v[7])(raw_alloc,&sample,0,0,0);if(hr<0||!sample)goto fail;
  hr=((LONG(*)(COM*,BYTE**))sample->v[3])(sample,&dst);cap=((LONG(*)(COM*))sample->v[4])(sample);if(hr<0||!dst||cap<0||n>(DWORD)cap){hr=(LONG)0x8004020d;goto fail;}
  raw_copy(dst,src,n);live_next(live,n);
  hr=((LONG(*)(COM*,LONG))sample->v[12])(sample,(LONG)n);if(hr<0)goto fail;hr=((LONG(*)(COM*,void*,void*))sample->v[6])(sample,0,0);if(hr<0)goto fail;
  hr=((LONG(*)(COM*,BOOL))sample->v[8])(sample,flags!=0);if(hr<0)goto fail;hr=((LONG(*)(COM*,BOOL))sample->v[16])(sample,raw_sent==0);if(hr<0)goto fail;
  hr=((LONG(*)(COM*,COM*))raw_mem->v[6])(raw_mem,sample);rel(sample);sample=0;if(hr<0)goto fail;
  if(live->last_feed_tick&&now-live->last_feed_tick>live->feed_gap_max&&raw_sent>1)live->feed_gap_max=now-live->last_feed_tick;
  if(!live->first_feed_tick)live->first_feed_tick=now;live->last_feed_tick=now;
  raw_sent++;live->au_fed++;
 }
 return;
 fail:rel(sample);raw_failed++;live->au_fail++;live_fail_hr=(DWORD)hr;live->play_state=3;hexfield(L"Live feed failure HRESULT: ",(DWORD)hr);field(L"Live failed access unit: ",raw_sent);flush();
}
/* Close when the session is over, its loop stopped (15 s), or feeding failed. */
static BOOL live_should_close(void){
 DWORD now=GetTickCount();
 if(!live){live_closed_by=1;return TRUE;}
 if(ctl&&!ctl->want_visible){live_closed_by=6;return TRUE;}           /* stage 2: other radio screen, camera, call */
 if(live->diag_state==2){live_closed_by=2;return TRUE;}
 if(live_silent(now,live->diag_beat,15000)){live_closed_by=3;return TRUE;}
 if(raw_failed){live_closed_by=4;return TRUE;}
 if(live_hold_on&&now-live_hold_t>=(live_car?2000UL:LIVE_HOLD_MS)){live_hold_on=0;live_hold_exit=1;if(ctl)ctl->menu_player++;live_closed_by=5;live->play_state=2;return TRUE;}
 return FALSE;
}
/* Window touch -> AA touch (800x480). Geometry 0: the bar (y < 48) closes,
 * the video area 800x432 is scaled to 480 lines. TRUE = close requested. */
static BOOL live_touch_msg(DWORD msg,LONG x,LONG y){
 DWORD action=msg==0x201?0:msg==0x202?1:2,ax,ay,now=GetTickCount();
 if(!live)return FALSE;
 if(msg==0x201){live_hold_on=x>=0&&y>=0&&x<LIVE_HOLD_PX&&y<LIVE_HOLD_PX;live_hold_t=now;live_hold_x=(DWORD)x;live_hold_y=(DWORD)y;}
 else if(msg==0x202)live_hold_on=0;
 else if(live_hold_on&&((DWORD)(x-(LONG)live_hold_x+15)>30||(DWORD)(y-(LONG)live_hold_y+15)>30))live_hold_on=0;
 if(msg==0x201){live_press_n++;if((DWORD)y<live_press_ymin)live_press_ymin=(DWORD)y;if(y>0&&(DWORD)y>live_press_ymax)live_press_ymax=(DWORD)y;}
 if(live_geom!=1){
  if(msg==0x201&&y<48){live_bar=TRUE;live_bar_taps++;return FALSE;}
  if(live_bar){if(msg==0x202){live_bar=FALSE;return TRUE;}return FALSE;}
  if(y<48)y=48;
  ay=(DWORD)(y-48)*480/432;
 }else ay=y<0?0:(DWORD)y;
 ax=x<0?0:(DWORD)x;if(ax>799)ax=799;if(ay>479)ay=479;
 if(msg==0x201)live_down=TRUE;else if(!live_down)return FALSE;
 if(msg==0x202)live_down=FALSE;
 if(msg==0x200){if(now-live_last_move<30)return FALSE;live_last_move=now;live_moves++;}
 live_touch_put(live,action,ax,ay,now);live_touches++;return FALSE;
}
static void live_report(void){
 if(raw_index!=11)return;
 if(live){live->closed_ms=GetTickCount()-live->diag_beat;live->closed_by=live_closed_by;}
 live_taskbar_restore();
 field(L"Live access units fed: ",raw_sent);field(L"Live skipped before IDR: ",live_skipped);field(L"Live feed failures: ",raw_failed);hexfield(L"Live last failure HRESULT: ",live_fail_hr);
 field(L"Live touches written: ",live_touches);field(L"Live drag events: ",live_moves);
 field(L"Presses (window y): ",live_press_n);field(L" lowest y: ",live_press_ymin);field(L" highest y: ",live_press_ymax);field(L" on the close bar: ",live_bar_taps);field(L"Live closed by (1 no ring,2 session over,3 session silent,4 feed failure,5 corner held,6 hidden by the launcher): ",live_closed_by);
 if(live){field(L"Ring access units written by session: ",live->au_written);field(L"Ring dropped: ",live->au_dropped);field(L"Longest feed gap (ms): ",live->feed_gap_max);}
 flush();
}
static BOOL raw_build(const WCHAR*file){COM*input=0;LONG hr;COM*mf=0;
 if(raw_index==11){if(!live_open())return FALSE;}else if(!raw_load(file))return FALSE;raw_malloc=(void*(*)(DWORD))GetProcAddressW(media_ole,L"CoTaskMemAlloc");raw_free=(void(*)(void*))GetProcAddressW(media_ole,L"CoTaskMemFree");if(!raw_malloc||!raw_free)return FALSE;
 raw_filter.v=raw_filter_v;raw_filter.refs=1;raw_pin.v=raw_pin_v;raw_pin.refs=1;zero(&raw_type,sizeof(raw_type));zero(raw_vih,sizeof(raw_vih));
 raw_type.major=(GUID){0x73646976,0,0x10,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}};raw_type.subtype=(GUID){0x34363248,0,0x10,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}};raw_type.format=(GUID){0x05589f80,0xc356,0x11ce,{0xbf,1,0,0xaa,0,0x55,0x59,0x5a}};raw_type.temporal=TRUE;raw_type.formatbytes=88;raw_type.formatdata=raw_vih;
 *(DWORD*)(raw_vih+8)=*(DWORD*)(raw_vih+24)=800;*(DWORD*)(raw_vih+12)=*(DWORD*)(raw_vih+28)=480;*(DWORD*)(raw_vih+32)=600000;*(DWORD*)(raw_vih+40)=10000000/raw_fps;*(DWORD*)(raw_vih+48)=40;*(DWORD*)(raw_vih+52)=800;*(DWORD*)(raw_vih+56)=480;*(WORD*)(raw_vih+60)=1;*(WORD*)(raw_vih+62)=24;*(DWORD*)(raw_vih+64)=0x34363248;
 source_filter=(COM*)&raw_filter;if(!add_filter(source_filter,L"Diag27 local AA H264 source")||!add_filter(decoder,L"Diag27 candidate decoder")||!add_filter(renderer,L"Diag27 candidate renderer"))return FALSE;
 input=free_pin(decoder,0);if(!input)return FALSE;hr=((LONG(*)(COM*,COM*,COM*,const MEDIA_TYPE*))graph->v[7])(graph,(COM*)&raw_pin,input,&raw_type);rel(input);hexfield(L"Raw source -> decoder ConnectDirect: ",(DWORD)hr);flush();if(hr<0)return FALSE;
 if(!connect_pair(decoder,renderer,L"raw decoder -> renderer"))return FALSE;
 hr=qi(graph,&raw_imedia,&mf);if(hr>=0&&mf){hr=((LONG(*)(COM*,COM*))mf->v[8])(mf,0);rel(mf);}hexfield(L"Raw graph SetSyncSource(NULL): ",(DWORD)hr);flush();if(hr<0)return FALSE;
 raw_active=TRUE;raw_next=0;return TRUE;
}
static __attribute__((noinline)) void raw_tick(void){DWORD now=GetTickCount(),n,flags,p;COM*sample=0;BYTE*dst=0;LONG hr,cap;if(raw_index==11){live_tick();return;}if(!raw_active||raw_sent>=raw_frames||raw_failed)return;
 if(raw_index==9&&!raw_pause_done&&raw_sent>=raw_frames/2){hr=((LONG(*)(COM*))control->v[8])(control);hexfield(L"Raw pause HRESULT: ",(DWORD)hr);flush();raw_pause_done=TRUE;if(hr<0){raw_failed++;return;}raw_paused=TRUE;raw_pause_until=now+400;return;}
 if(raw_paused){if((LONG)(now-raw_pause_until)<0)return;hr=((LONG(*)(COM*))control->v[7])(control);hexfield(L"Raw resume HRESULT: ",(DWORD)hr);flush();raw_paused=FALSE;if(hr<0){raw_failed++;return;}raw_next=now;}
 if(raw_next&&(LONG)(now-raw_next)<0)return;raw_next=now+1000/raw_fps;p=raw_offset;n=(DWORD)raw_file[p]|((DWORD)raw_file[p+1]<<8)|((DWORD)raw_file[p+2]<<16)|((DWORD)raw_file[p+3]<<24);flags=raw_file[p+4];
 hr=((LONG(*)(COM*,COM**,void*,void*,DWORD))raw_alloc->v[7])(raw_alloc,&sample,0,0,0);if(hr<0||!sample)goto fail;
 hr=((LONG(*)(COM*,BYTE**))sample->v[3])(sample,&dst);cap=((LONG(*)(COM*))sample->v[4])(sample);if(hr<0||!dst||cap<0||n>(DWORD)cap){hr=(LONG)0x8004020d;goto fail;}
 raw_copy(dst,raw_file+p+8,n);hr=((LONG(*)(COM*,LONG))sample->v[12])(sample,(LONG)n);if(hr<0)goto fail;hr=((LONG(*)(COM*,void*,void*))sample->v[6])(sample,0,0);if(hr<0)goto fail;
 hr=((LONG(*)(COM*,BOOL))sample->v[8])(sample,flags!=0);if(hr<0)goto fail;hr=((LONG(*)(COM*,BOOL))sample->v[16])(sample,raw_sent==0);if(hr<0)goto fail;
#ifdef IX35_SIXTH_SERIES
 video_source_au=raw_sent+1;
#endif
 hr=((LONG(*)(COM*,COM*))raw_mem->v[6])(raw_mem,sample);rel(sample);sample=0;if(hr<0)goto fail;raw_sent++;raw_offset=p+8+n;return;
 fail:rel(sample);raw_failed++;hexfield(L"Raw feed failure HRESULT: ",(DWORD)hr);field(L"Raw failed access unit: ",raw_sent);flush();
}
static void raw_report(void){live_report();if(!raw_active)return;field(L"Raw access units sent: ",raw_sent);field(L"Raw access units expected: ",raw_frames);field(L"Raw feed failures: ",raw_failed);field(L"Raw pause/resume exercised: ",raw_pause_done&&!raw_paused);flush();}
