typedef struct COM COM;struct COM{void**v;};
typedef LONG(*QUERY)(COM*,const GUID*,COM**);typedef DWORD(*RELEASE)(COM*);
static const GUID cls_graph={0xe436ebb3,0x524f,0x11ce,{0x9f,0x53,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID iid_graph={0x56a868a9,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID iid_basefilter={0x56a86895,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID iid_control={0x56a868b1,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID iid_video={0x56a868b4,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID iid_basic={0x56a868b5,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID iid_quality={0x1bd0ecb0,0xf8e2,0x11ce,{0xaa,0xc6,0,0x20,0xaf,0x0b,0x99,0xa3}};
static const WCHAR*clips[]={L"d27-A.mp4",L"d27-B.mp4",L"d27-C.mp4",L"d27-D.mp4",L"d27-E.mp4",L"d27-F.mp4",L"d27-A.mp4",L"d27-raw15.haa",L"d27-raw30.haa",L"d27-raw30.haa",L"phone_video.haa",L"live"};
static const WCHAR*case_names[]={L"27A L3.0 15fps kontrola",L"27B te same klatki: L3.0 -> 3.1",L"27C oryginal L3.1 15fps",L"27D te same klatki: L3.1 -> 3.0",L"27E oryginal L3.1 30fps",L"27F te same klatki 30fps: L3.1 -> 3.0",L"27A ponownie - kontrola",L"AA VIDEO lokalny H264 15fps",L"AA VIDEO lokalny H264 30fps",L"AA VIDEO H264 30fps pauza/wznowienie",L"ANDROID AUTO - obraz z telefonu",L"ANDROID AUTO - na zywo"};
static HMODULE media_ole,media_dlls[3];static COM*graph,*control,*video,*decoder,*renderer,*quality,*source_filter,*demux;static BOOL media_init;static void(*media_uninit)(void);static HWND media_window;static DWORD media_start;static BOOL media_started,media_cleaned,media_video_connected;
static void rel(COM*p){if(p)((RELEASE)p->v[2])(p);}
static LONG qi(COM*p,const GUID*g,COM**out){return ((QUERY)p->v[0])(p,g,out);}
static LONG put(COM*p,DWORD slot,LONG value){return ((LONG(*)(COM*,LONG))p->v[slot])(p,value);}
#include "filter_inventory.c"
#include "display_trace.c"
#include "decoder_trace.c"
static BOOL candidate_filter(DWORD index,HMODULE*h,COM**f){WCHAR p[MAX_PATH];COM*factory=0;LONG hr;typedef LONG(*GC)(const GUID*,const GUID*,COM**);GC gc;
 fullpath(p,index);add(L"Load candidate filter: ");add(p);add(L"\r\n");flush();*h=LoadLibraryW(p);field(L"Candidate load succeeded: ",*h!=0);field(L"Candidate load error: ",*h?0:GetLastError());flush();if(!*h)return FALSE;if(index==0){field(L"Private decoder trace installed: ",install_decoder_trace(*h));flush();}if(index==1){BOOL hooked=install_trace(*h);field(L"Private renderer trace installed: ",hooked);flush();if(!hooked&&display_mode!=0)return FALSE;}gc=(GC)GetProcAddressW(*h,L"DllGetClassObject");if(!gc)return FALSE;
#ifdef IX35_THIRD_SERIES
 if(index==0){
  WCHAR actual[MAX_PATH];
  DWORD n=GetModuleFileNameW(*h,actual,MAX_PATH);
  BOOL local=n&&n<MAX_PATH&&same(actual,p);
  field(L"V3 private path confirmed: ",local);flush();
  if(!local||!decoder_iat)return FALSE;
  DWORD check=*(volatile DWORD*)((BYTE*)gc-0x99ec8+0x7e190);
  hexfield(L"V3 profile instruction: ",check);flush();
  if(check!=0x240b0064)return FALSE;
 }
#endif
 hr=gc(&classes[index].id,&iid_factory,&factory);hexfield(L"Candidate factory HRESULT: ",(DWORD)hr);flush();if(hr<0||!factory)return FALSE;
 add(L"Before candidate CreateInstance / IBaseFilter\r\n");flush();hr=((LONG(*)(COM*,COM*,const GUID*,COM**))factory->v[3])(factory,0,&iid_basefilter,f);hexfield(L"Candidate CreateInstance HRESULT: ",(DWORD)hr);rel(factory);flush();return hr>=0&&*f;
}
typedef struct{GUID major,subtype;BOOL fixed,temporal;DWORD samplesize;GUID format;COM*unknown;DWORD formatbytes;BYTE*formatdata;} MEDIA_TYPE;
_Static_assert(sizeof(MEDIA_TYPE)==72,"CE AM_MEDIA_TYPE ABI");
static void pin_inventory(COM*f){COM*en=0,*pin=0,*peer=0;DWORD i,got;LONG hr,dir;MEDIA_TYPE mt;void(*free_mem)(void*)=(void(*)(void*))GetProcAddressW(media_ole,L"CoTaskMemFree");
 if(!free_mem)return;hr=((LONG(*)(COM*,COM**))f->v[10])(f,&en);hexfield(L"EnumPins: ",(DWORD)hr);flush();if(hr<0||!en)return;
 for(i=0;i<16;i++){got=0;pin=0;hr=((LONG(*)(COM*,DWORD,COM**,DWORD*))en->v[3])(en,1,&pin,&got);if(hr!=0||got!=1||!pin)break;dir=-1;hr=((LONG(*)(COM*,LONG*))pin->v[9])(pin,&dir);field(L"Pin index: ",i);hexfield(L"Pin direction HRESULT: ",(DWORD)hr);field(L"Direction (0=input,1=output): ",(DWORD)dir);peer=0;hr=((LONG(*)(COM*,COM**))pin->v[6])(pin,&peer);hexfield(L"ConnectedTo: ",(DWORD)hr);rel(peer);
 zero(&mt,sizeof(mt));hr=((LONG(*)(COM*,MEDIA_TYPE*))pin->v[7])(pin,&mt);hexfield(L"ConnectionMediaType: ",(DWORD)hr);if(hr>=0){hexfield(L"Media major GUID Data1: ",mt.major.a);hexfield(L"Media subtype GUID Data1: ",mt.subtype.a);hexfield(L"Media format GUID Data1: ",mt.format.a);field(L"Media sample size: ",mt.samplesize);if(mt.format.a==0x05589f80&&mt.formatdata&&mt.formatbytes>=88){field(L"Connected width: ",*(DWORD*)(mt.formatdata+52));field(L"Connected height: ",*(DWORD*)(mt.formatdata+56));hexfield(L"Connected compression: ",*(DWORD*)(mt.formatdata+64));}if(mt.formatdata)free_mem(mt.formatdata);rel(mt.unknown);}rel(pin);flush();
 }rel(en);
}
#include "manual_graph.c"
#include "raw_live.c"
static __attribute__((noinline)) BOOL media_probe(DWORD index){WCHAR p[MAX_PATH];LONG hr,w=0,h=0;COM*basic=0;typedef LONG(*INIT)(void*,DWORD);typedef LONG(*CREATE)(const GUID*,COM*,DWORD,const GUID*,COM**);INIT init;CREATE create;
 cp(p,base);cp(p+len(p),clips[index]);add(L"[MEDIA PROBE]\r\nSample: ");add(p);add(L"\r\n");flush();if(index!=11&&GetFileAttributesW(p)==0xffffffffU)return FALSE;
 media_ole=LoadLibraryW(L"ole32.dll");if(!media_ole)return FALSE;init=(INIT)GetProcAddressW(media_ole,L"CoInitializeEx");create=(CREATE)GetProcAddressW(media_ole,L"CoCreateInstance");media_uninit=(void(*)(void))GetProcAddressW(media_ole,L"CoUninitialize");if(!init||!create||!media_uninit)return FALSE;
 hr=init(0,0);hexfield(L"CoInitializeEx HRESULT: ",(DWORD)hr);flush();if(hr<0)return FALSE;media_init=TRUE;
 hr=create(&cls_graph,0,1,&iid_graph,&graph);hexfield(L"Create graph HRESULT: ",(DWORD)hr);flush();if(hr<0||!graph)return FALSE;
 if(!candidate_filter(0,&media_dlls[0],&decoder)||!candidate_filter(1,&media_dlls[1],&renderer))return FALSE;
 hr=qi(renderer,&iid_video,&video);hexfield(L"Renderer QI IVideoWindow: ",(DWORD)hr);flush();if(hr<0||!video)return FALSE;
 {BOOL built=index>=7?raw_build(p):manual_graph(create,p,2);filter_inventory();
 if(source_filter){add(L"[SOURCE PINS]\r\n");pin_inventory(source_filter);}if(demux){add(L"[PARSER PINS]\r\n");pin_inventory(demux);}add(L"[DECODER PINS]\r\n");pin_inventory(decoder);add(L"[RENDERER PINS]\r\n");pin_inventory(renderer);if(!built)return FALSE;}
 media_video_connected=TRUE;
 hr=put(video,13,0);hexfield(L"Disable renderer AutoShow: ",(DWORD)hr);flush();if(hr<0)return FALSE;
 hr=put(video,29,(LONG)media_window);hexfield(L"Video owner: ",(DWORD)hr);flush();if(hr<0)return FALSE;
 hr=put(video,9,0x50000000);hexfield(L"Video child style: ",(DWORD)hr);flush();if(hr<0)return FALSE;
 hr=put(video,31,(LONG)media_window);hexfield(L"Video message drain: ",(DWORD)hr);flush();
 hr=qi(graph,&iid_control,&control);hexfield(L"QI IMediaControl: ",(DWORD)hr);flush();if(hr<0||!control)return FALSE;
 hr=((LONG(*)(COM*,LONG,LONG,LONG,LONG))video->v[39])(video,0,(index==11&&live_geom==1)?0:48,800,(index==11&&live_geom==1)?480:432);hexfield(L"Set video position: ",(DWORD)hr);flush();if(hr<0)return FALSE;
 hr=put(video,19,-1);hexfield(L"Show video: ",(DWORD)hr);flush();if(hr<0)return FALSE;
 hr=qi(graph,&iid_basic,&basic);hexfield(L"QI IBasicVideo: ",(DWORD)hr);if(hr>=0&&basic){hr=((LONG(*)(COM*,LONG*,LONG*))basic->v[34])(basic,&w,&h);hexfield(L"GetVideoSize: ",(DWORD)hr);field(L"Video width: ",(DWORD)w);field(L"Video height: ",(DWORD)h);rel(basic);}flush();
 hr=qi(renderer,&iid_quality,&quality);hexfield(L"QI IQualProp (optional): ",(DWORD)hr);flush();
 add(L"Before Run\r\n");flush();hr=((LONG(*)(COM*))control->v[7])(control);hexfield(L"Run HRESULT: ",(DWORD)hr);flush();return hr>=0;
}
static __attribute__((noinline)) void media_cleanup(void){DWORD i;LONG hr,v=0;if(media_cleaned)return;media_cleaned=TRUE;raw_active=FALSE;hide_owned_overlay();
 if(quality){for(i=3;i<=8;i++){v=0;hr=((LONG(*)(COM*,LONG*))quality->v[i])(quality,&v);field(L"IQualProp raw vtable slot: ",i);hexfield(L"Metric HRESULT: ",(DWORD)hr);field(L"Metric value: ",(DWORD)v);}flush();}
 if(control){LONG state=0;LONG sh=((LONG(*)(COM*,LONG,LONG*))control->v[10])(control,0,&state);hexfield(L"Final GetState HRESULT: ",(DWORD)sh);field(L"Final graph state (2=running): ",(DWORD)state);hexfield(L"Stop HRESULT: ",(DWORD)((LONG(*)(COM*))control->v[9])(control));flush();}
 if(video&&media_video_connected){hexfield(L"Hide video: ",(DWORD)put(video,19,0));hexfield(L"Detach owner: ",(DWORD)put(video,29,0));flush();}
 raw_active=raw_index>=7;raw_report();raw_active=FALSE;
 rel(quality);rel(video);rel(control);rel(graph);raw_disconnect((COM*)&raw_pin);raw_graph=0;rel(renderer);rel(decoder);rel(demux);rel(source_filter);quality=video=control=graph=renderer=decoder=demux=source_filter=0;
 if(!live_car){report_trace();report_decoder_trace();}remove_trace();remove_decoder_trace();
 if(media_init&&media_uninit)media_uninit();media_init=FALSE;
 for(i=0;i<3;i++)if(media_dlls[i]){LONG(*can)(void)=(LONG(*)(void))GetProcAddressW(media_dlls[i],L"DllCanUnloadNow");hr=can?can():1;field(L"Candidate DLL index: ",i);hexfield(L"Candidate can unload: ",(DWORD)hr);if(!hr)field(L"Candidate unload result: ",FreeLibrary(media_dlls[i]));else add(L"Retained until child exit\r\n");media_dlls[i]=0;flush();}
 if(media_ole){field(L"OLE unload: ",FreeLibrary(media_ole));media_ole=0;}add(L"[MEDIA CLEANUP END]\r\n");flush();
}
static LRESULT movie_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_TIMER&&media_started){if(raw_active)raw_tick();if(GetTickCount()-media_start>=500)try_enable_overlay();if(!live_car)report_progress();}
 if(msg==WM_TIMER&&(raw_index==11?live_should_close():GetTickCount()-media_start>=(raw_index==10?(raw_frames*1000/(raw_fps?raw_fps:30)+3000):raw_index>=7?9500:7000))){if(live_car){hide_owned_overlay();ShowWindow(w,0);}field(L"Automatic close after interval: ",1);flush();DestroyWindow(w);return 0;}
 if(raw_index==11&&(msg==0x201||msg==0x202||(msg==0x200&&(wp&1)))){
  if(live_touch_msg(msg,(short)(DWORD)lp,(short)((DWORD)lp>>16))){field(L"User closed live view: ",1);flush();if(live)live->play_state=2;DestroyWindow(w);}
  return 0;}
 if(msg==WM_LBUTTONUP&&(short)((DWORD)lp>>16)<48){field(L"User closed movie: ",1);flush();DestroyWindow(w);return 0;}
 if(msg==WM_CLOSE){DestroyWindow(w);return 0;}
 if(msg==WM_DESTROY){KillTimer(w,1);media_cleanup();PostQuitMessage(0);return 0;}
 if(msg==WM_PAINT){PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT body={0,0,800,480};RECT r={0,0,800,48};HBRUSH back=CreateSolidBrush(0);if(back){FillRect(dc,&body,back);DeleteObject(back);}if(!(raw_index==11&&live_geom==1)){HBRUSH brush=CreateSolidBrush(0x00402010);if(brush){FillRect(dc,&r,brush);DeleteObject(brush);}SetTextColor(dc,0x00ffffff);SetBkMode(dc,1);DrawTextW(dc,
#ifdef IX35_VIDEO_DIAG
 case_names[10],
#else
 raw_index==11?L"ANDROID AUTO na zywo - dotknij ten pasek, aby zakonczyc":L"ANDROID AUTO (nagranie z telefonu) - dotknij tutaj, aby zamknac",
#endif
 -1,&r,0);}EndPaint(w,&ps);return 0;}
 return DefWindowProcW(w,msg,wp,lp);
}
static void media_main(DWORD index){WNDCLASS wc;MSG msg;LONG gm;raw_index=index;display_mode=index+1;zero(&wc,sizeof(wc));wc.proc=movie_proc;wc.instance=GetModuleHandleW(0);wc.name=L"HyundaiDiag27Movie";if(!RegisterClassW(&wc)){field(L"RegisterClass error: ",GetLastError());flush();return;}
 media_window=CreateWindowExW(0,wc.name,case_names[index],index==11?(WS_POPUP|WS_VISIBLE|0x02000000UL):(WS_VISIBLE|0x02c80000),0,0,800,480,0,0,wc.instance,0);field(L"Movie window created: ",media_window!=0);if(media_window&&index==11)live_geometry(media_window);flush();if(!media_window)return;
 ShowWindow(media_window,5);UpdateWindow(media_window);media_start=GetTickCount();if(!SetTimer(media_window,1,index>=7?10:100,0)){field(L"Timer failed: ",GetLastError());flush();DestroyWindow(media_window);return;}
 media_started=media_probe(index);field(L"Playback started (not decoded-frame proof): ",media_started);flush();if(!media_started){DestroyWindow(media_window);return;}media_start=GetTickCount();
 while((gm=GetMessageW(&msg,0,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}if(gm<0){add(L"Message loop error\r\n");flush();DestroyWindow(media_window);}media_cleanup();
}
