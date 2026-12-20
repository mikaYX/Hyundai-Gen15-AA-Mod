#include "ui.h"
#define IX35_ROM_READ_ONLY
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 1
#define OPEN_EXISTING 3
DWORD SetFilePointer(HANDLE,LONG,LONG*,DWORD);
DWORD GetFileSize(HANDLE,DWORD*);
#include "cerom.h"

#ifdef IX35_V6
#define EXTRA_TERMS "au1300","au1380","au13","alchemy","usb host","host mode","device mode","dual role","dualrole","otgphy","vbus","id pin","usbotg","usbfndrv","ufn","usb function","usbd","usb device","peripheral","gadget","dwc","xhci","jungo","jhost","jdevice","jotg","jnet","usbnet","ethernet","cdc_ncm","cdc-ncm","ecm","iapv2","iap 2","apple","accessory","ipod.dll","roleswitch","role swap","switchrole","getiftable","getifentry",
#elif defined(IX35_V4)
#define EXTRA_TERMS "h264","h.264","avc1","baseline","main profile","high profile","cabac","iapv2","iap 2","apple","dwc","xhci","otgphy","dual role","usbd","ethernet","cdc_ncm",
#else
#define EXTRA_TERMS
#endif
static const char *const terms[]={
#ifdef IX35_V9
 "idm_snowball_lisa_set_usbmode","idm_snowball_lisa_set_ipodmode",
 "idm_snowball_lisa_init_usbselector","change usb_selector to initial condition",
 "set_usbmode","set_ipodmode","init_usbselector","usb_selector","usbselector",
 "set otg to msc","detected: activesync","removed: activesync","devicearrival",
 "deviceremovecompleted","usbmode","ipodmode","usb_role","roleswitch","role switch",
 "role swap","usb host mode","usb device mode","otg","vbus","usb mux","usb_mux",
 "rootport","root port","hubport","usbport","port 2","ehci","ohci","udc","jungo",
 "iap2","cdc_ncm","carplay","lan3100","lan3104","lan8940","ehlm"};
#elif defined(IX35_V8)
 "lan3100ehlm","lan8940ehlm","lan8900ehlm","lan2100ehlm","lan3110ehlm",
 "lan3100","lan8940","lan8900","lan2100","lan3110","lan20","lan21","lan31","lan89",
 "965602y600tjn","965602y600tjp","965602y600","965602y","965602s","961602y",
 "ehlm","ix35","tucson","lmfl","au1350","au1300","au1380","alchemy","lge","hyundai",
 "gen1.5","gen15","elfl","usbselector","otg","activesync",
 "modelname","modelnumber","partnumber","boardname","hwversion","hardwareversion"};
#else
#ifdef IX35_V7
 "usb_selector","usbselector","init_usbselector","usb switch","usb_switch","usbswitch","usb mux",
 "usb_mux","usb port","usbport","port 2","otg_cap","otg_mux","dwc_ctrl4","usb_otg",
 "otg mode","set otg","to msc","usb device mode","usb host mode","usb hub","ehcc",
 "lan8940","lan8900","ehlm","au1300","au1350","au1380","iap2","usb role",
 "defaultclientdriver","mass_storage_class","serial_class","usbser_class","ufnchangecurrentclient",
 "ufngetcurrentclient","ipod_tx","ipod_rx","usbware","ehci","ohci","jungo","ncm","carplay",
#else
 EXTRA_TERMS
#endif
 "otg","set otg to msc","activesync",
#ifndef IX35_V7
 "au1350","usbfn",
 "role switch","roleswap","ncm","cdc","rndis","iap2","iap1","carplay","ipod","ehci","ohci","udc","usbware"};
#else
 "usbfn","role switch","roleswap","rndis","ipod","udc"};
#endif
#endif
static DWORD hits[COUNT(terms)];
static char report[32768];
static DWORD pos;
static void put(const char *s){while(*s&&pos<sizeof(report))report[pos++]=*s++;}
static void num(DWORD n){
 if(n>=10)num(n/10);
 char digit[2]={(char)('0'+n%10),0};put(digit);
}
static BYTE lower(BYTE c){return c>='A'&&c<='Z'?c+32:c;}
#ifdef IX35_V8
#include "ix35_model8.h"
#else
static void scan(const BYTE *data,DWORD len){
 for(DWORD i=0;i<len;i++){
  BYTE c=lower(data[i]);
  if(c<'a'||c>'z')continue;
  for(DWORD t=0;t<COUNT(terms);t++){
   const char *p=terms[t];
   if(c!=p[0])continue;
   DWORD step=i+1<len&&data[i+1]==0?2:1,k=0;
   while(p[k]&&i+step*k<len&&lower(data[i+step*k])==p[k]&&
         (step==1||(i+step*k+1<len&&!data[i+step*k+1])))k++;
   if(!p[k])hits[t]++;
  }
 }
}
static void finish_scan(BOOL ok){
 put(ok?" scan-ok":" incomplete");
 for(DWORD t=0;t<COUNT(terms);t++){
  if(hits[t]){put(" | ");put(terms[t]);put("=");num(hits[t]);}
  hits[t]=0;
 }
 put("\r\n");
}
#endif
static BOOL same_name(DWORD addr,const char *name){
 BYTE c=0;
 do{
  rom_rd(addr++,&c,1);
  if(rom_bad||lower(c)!=*name++)return FALSE;
 }while(c);
 return TRUE;
}
static void module(DWORD entry){
 DWORD e=rom_u32(entry+20),o=rom_u32(entry+24),count=rom_u32(e)&65535;
 if(!count||count>16){finish_scan(FALSE);return;}
 for(DWORD i=0;i<count&&!rom_bad;i++,o+=24){
  DWORD size=rom_u32(o),stored=rom_u32(o+8),ptr=rom_u32(o+12),flags=rom_u32(o+20);
  if(!stored||!size)continue;
  if(size>0x200000||stored>0x210000){rom_bad=TRUE;break;}
  BYTE *buf=LocalAlloc(0x40,size);
  if(!buf){rom_bad=TRUE;break;}
  if(flags&0x2000)rom_unpack(ptr,stored,buf,size);
  else rom_rd(ptr,buf,stored<size?stored:size);
  if(!rom_bad)scan(buf,size);
  LocalFree(buf);
 }
 finish_scan(!rom_bad);
}
