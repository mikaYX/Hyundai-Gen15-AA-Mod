/* Local decoder probes only. One fresh process per graph, reports next to the executable. */
#define IX35_VIDEO_DIAG
#define DiagEntry RegularPlayerEntry
#include "HyundaiPlayLive.c"
#undef DiagEntry

#ifdef IX35_SECOND_SERIES
#ifdef IX35_CARPLAY_CLIP
static const WCHAR *labels[]={L"Prototype CarPlay - clip video"};
#elif defined(IX35_TWELFTH_SERIES)
static const WCHAR *labels[]={L"1/2 CAVLC - sans 8x8",L"2/2 CAVLC - avec 8x8"};
#elif defined(IX35_TENTH_SERIES)
static const WCHAR *labels[]={
 L"1/7 Main - reference animee",L"2/7 CABAC - 4 tranches, sans 8x8",
 L"3/7 CABAC - 4 tranches, avec 8x8",L"4/7 CAVLC - 4 tranches, sans 8x8",
 L"5/7 CAVLC - 4 tranches, avec 8x8",L"6/7 CAVLC - 1 tranche, sans 8x8",
 L"7/7 CAVLC - 1 tranche, avec 8x8"
};
#elif defined(IX35_NINTH_SERIES)
static const WCHAR *labels[]={
 L"1/7 Main - reference animee",L"2/7 Bande haute - 1 tranche, sans 8x8",
 L"3/7 Bande haute - 1 tranche, avec 8x8",L"4/7 Bande basse - 1 tranche, sans 8x8",
 L"5/7 Bande basse - 1 tranche, avec 8x8",L"6/7 Bande basse - 4 tranches, sans 8x8",
 L"7/7 Bande basse - 4 tranches, avec 8x8"
};
#elif defined(IX35_EIGHTH_SERIES)
static const WCHAR *labels[]={
 L"1/7 Main - reference",L"2/7 High - 1 tranche, sans 8x8",
 L"3/7 High - 1 tranche, avec 8x8",L"4/7 High - 2 tranches, sans 8x8",
 L"5/7 High - 2 tranches, avec 8x8",L"6/7 High - 4 tranches, sans 8x8",
 L"7/7 High - 4 tranches, avec 8x8"
};
#elif defined(IX35_SEVENTH_SERIES)
static const WCHAR *labels[]={
 L"1/7 Main - reference",L"2/7 High GOP 30 - sans 8x8",
 L"3/7 High GOP 30 - serie 8x8",L"4/7 High - P 11 de la serie 8x8",
 L"5/7 High - P 11 a 16 de la serie 8x8",
 L"6/7 High - IDR 1 de la serie 8x8",L"7/7 Main - reprise"
};
#elif defined(IX35_SIXTH_SERIES)
static const WCHAR *labels[]={
 L"1/7 Main - reference",L"2/7 High I16 - 8x8 inutilise",
 L"3/7 High - serie 8x8",L"4/7 High - image 31 issue de la serie 8x8",
 L"5/7 High - serie 8x8 aux images 31 a 60",
 L"6/7 High - serie 8x8 aux images 1 a 30",L"7/7 Main - reprise"
};
#elif defined(IX35_FIFTH_SERIES)
static const WCHAR *labels[]={
 L"1/7 Main - reference",L"2/7 High I16 - 8x8 autorise mais inutilise",
 L"3/7 High intra - sans 8x8",L"4/7 High intra - avec 8x8",
 L"5/7 High GOP 30 - sans 8x8",L"6/7 High GOP 30 - avec 8x8",L"7/7 Main - reprise"
};
#elif defined(IX35_FOURTH_SERIES)
static const WCHAR *labels[]={
 L"1/7 Main - reference",L"2/7 High I16 - PPS court",
 L"3/7 High I16 - option 8x8 desactivee",L"4/7 High I16 - option 8x8 activee, sans utilisation",
 L"5/7 High intra - 8x8 utilise",L"6/7 High - flux V3 avec 8x8",L"7/7 Main - reprise"
};
#else
static const WCHAR *labels[]={
 L"1/7 Main - reference",L"2/7 Main - details",
 L"3/7 High - Main avec SPS High",L"4/7 High - sans CABAC, sans 8x8",
 L"5/7 High - sans CABAC, avec 8x8",L"6/7 High - CABAC et 8x8",
 L"7/7 Main - retour a la reference"
};
#endif
#ifdef IX35_CARPLAY_CLIP
static const WCHAR *files[]={L"carplay.haa"};
#elif defined(IX35_TWELFTH_SERIES)
static const WCHAR *files[]={L"test1.haa",L"test2.haa"};
#else
static const WCHAR *files[]={L"test1.haa",L"test2.haa",L"test3.haa",L"test4.haa",L"test5.haa",L"test6.haa",L"test7.haa"};
#endif
#ifdef IX35_CARPLAY_CLIP
static const WCHAR title[]=L"IX35 - Prototype CarPlay video";
#define REPORT_NAME L"CarPV-00-0.txt"
#define TEST_HEADER L"IX35 CarPlay prototype / offline clip / Main 3.0\r\n"
#elif defined(IX35_THIRTEENTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V13";
#define REPORT_NAME L"Vid13-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 13 / corrected MEM1 address order / V12 clips\r\n"
#elif defined(IX35_TWELFTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V12";
#define REPORT_NAME L"Vid12-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 12 / MAE virtual windows / V11 clips 6 and 7\r\n"
#elif defined(IX35_ELEVENTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V11";
#define REPORT_NAME L"Vid11-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 11 / BSA mapped input windows / V10 clips\r\n"
#elif defined(IX35_TENTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V10";
#define REPORT_NAME L"Vid10-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 10 / CABAC vs CAVLC / fixed multi-slice IDR\r\n"
#elif defined(IX35_NINTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V9";
#define REPORT_NAME L"VidV9-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 9 / fixed images with measured 8x8 positions\r\n"
#elif defined(IX35_EIGHTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V8";
#define REPORT_NAME L"VidV8-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 8 / 1, 2 or 4 slices per IDR / 800x480 15 fps L3.0\r\n"
#elif defined(IX35_SEVENTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V7";
#define REPORT_NAME L"VidV7-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 7 / GOP 30, no B / 800x480 15 fps L3.0\r\n"
#elif defined(IX35_SIXTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V6";
#define REPORT_NAME L"VidV6-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 6 / same High headers / 800x480 15 fps L3.0\r\n"
#elif defined(IX35_FIFTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V5";
#define REPORT_NAME L"VidV5-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 5 / V3 private filter / 800x480 15 fps L3.0\r\n"
#elif defined(IX35_FOURTH_SERIES)
static const WCHAR title[]=L"IX35 - Video V4";
#define REPORT_NAME L"VidV4-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 4 / V3 private filter / 800x480 15 fps L3.0\r\n"
#elif defined(IX35_THIRD_SERIES)
static const WCHAR title[]=L"IX35 - Video V3";
#define REPORT_NAME L"VidV3-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 3 / private filter / 800x480 15 fps L3.0\r\n"
#else
static const WCHAR title[]=L"IX35 - Video V2";
#define REPORT_NAME L"VidV2-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 2 / 800x480 15 fps L3.0\r\n"
#endif
#ifdef IX35_CARPLAY_CLIP
#define INTRO L"Lecture d'un clip de 8 secondes depuis la cle."
#elif defined(IX35_TWELFTH_SERIES)
#define INTRO L"Deux mires fixes. La seconde peut etre noire."
#elif defined(IX35_NINTH_SERIES)
#define INTRO L"Test 1 anime. Les tests 2 a 7 sont fixes ou noirs."
#elif defined(IX35_EIGHTH_SERIES)
#define INTRO L"7 tests sans son. Ecran noir possible aux tests 2 a 7."
#elif defined(IX35_FOURTH_SERIES)
#define INTRO L"7 tests sans son. Ecran noir possible aux tests 2 a 6."
#else
#define INTRO L"7 tests sans son. Ecran noir possible aux tests 3 a 6."
#endif
#define STOP_ON_VISUAL_FAILURE(i) ((i)==0)
#else
static const WCHAR *labels[]={L"1/4  Baseline",L"2/4  Main",L"3/4  High",L"4/4  High - details"};
static const WCHAR *files[]={L"test1.haa",L"test2.haa",L"test3.haa",L"test4.haa"};
static const WCHAR title[]=L"IX35 - Diagnostic H.264";
#define REPORT_NAME L"Video-00-0.txt"
#define TEST_HEADER L"IX35 VIDEO 1 / 800x480 15 fps L3.0\r\n"
#define INTRO L"4 tests sans son."
#define STOP_ON_VISUAL_FAILURE(i) 1
#endif
static BOOL video_log(DWORD id,DWORD test){
 static const WCHAR bom=0xfeff;
 WCHAR name[]=REPORT_NAME;DWORD n;
 name[6]+=id/10;name[7]+=id%10;name[9]+=test;
 cp(reportpath,base);cp(reportpath+len(base),name);
 logh=CreateFileW(reportpath,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
 if(logh==INVALID_HANDLE_VALUE)return FALSE;
 if(!WriteFile(logh,&bom,2,&n,0)||n!=2){CloseHandle(logh);return FALSE;}
 add(TEST_HEADER);field(L"Run ",id);field(L"Test ",test);
 return flush();
}
#if defined(IX35_NINTH_SERIES) || defined(IX35_CARPLAY_CLIP)
#define VIDEO_PROMPT L"\r\nLancer ?"
#else
#define VIDEO_PROMPT L" Observer le disque orange et le compteur de 001 a 120.\r\nLancer ?"
#endif

static void video_child(DWORD id,DWORD index){
 if(!video_log(id,index+1)){ExitProcess(2);return;}
 clips[10]=files[index];case_names[10]=labels[index];
 add(labels[index]);add(L"\r\n");flush();
 media_main(10);
 field(L"Sent ",raw_sent);field(L"Failed ",raw_failed);
 add(L"END\r\n");flush();CloseHandle(logh);
 ExitProcess(!logok?2:raw_sent==120&&!raw_failed?0:3);
}
void WINAPI DiagEntry(void){
 WCHAR own[MAX_PATH],p[MAX_PATH],cmd[]=L"/ixv001";
 DWORD i,n,k,id,rc,code,answer,good=0;
 const WCHAR *args=GetCommandLineW();
 PROCESS_INFORMATION pi;
 n=GetModuleFileNameW(0,own,MAX_PATH);
 if(!n||n>=MAX_PATH-30){ExitProcess(1);return;}
 k=n;while(k&&own[k-1]!=L'\\')k--;
 if(!k){ExitProcess(1);return;}
 for(i=0;i<k;i++)base[i]=own[i];base[k]=0;
 n=args?len(args):0;
 if(n>=7){
  const WCHAR *q=args+n-7;
  if(q[0]=='/'&&q[1]=='i'&&q[2]=='x'&&q[3]=='v'&&q[4]>='0'&&q[4]<='9'&&q[5]>='0'&&q[5]<='9'&&q[6]>='1'&&q[6]<'1'+COUNT(files)){
   video_child((q[4]-'0')*10+q[5]-'0',q[6]-'1');return;
  }
 }
 if(MessageBoxW(0,L"Vehicule a l'arret, sans MAP ni marche arriere.\r\n" INTRO VIDEO_PROMPT,title,MB_YESNO)!=IDYES){ExitProcess(0);return;}
 for(i=0;i<2+COUNT(files);i++){
  if(i<2)fullpath(p,i);else{cp(p,base);cp(p+k,files[i-2]);}
  if(GetFileAttributesW(p)==0xffffffffU){MessageBoxW(0,p,L"Fichier absent",MB_OK);ExitProcess(1);return;}
 }
 for(id=1;id<=99;id++){
  if(video_log(id,0))break;
  rc=GetLastError();if(rc!=ERROR_FILE_EXISTS&&rc!=ERROR_ALREADY_EXISTS)break;
 }
 if(id>99||logh==INVALID_HANDLE_VALUE||!logok){MessageBoxW(0,L"Ecriture impossible sur la cle.",title,MB_OK);ExitProcess(2);return;}
 cmd[4]+=id/10;cmd[5]+=id%10;
 for(i=0;i<COUNT(files);i++){
  if(i&&MessageBoxW(0,L"Lancer le test suivant ?",labels[i],MB_YESNO)!=IDYES)break;
  cmd[6]='1'+i;zero(&pi,sizeof(pi));add(labels[i]);add(L"\r\n");if(!flush())break;
  if(!CreateProcessW(own,cmd,0,0,FALSE,0,0,0,0,&pi)){field(L"Create error ",GetLastError());break;}
  CloseHandle(pi.thread);rc=WaitForSingleObject(pi.process,25000);
  field(L"Wait ",rc);
  if(rc){add(L"TIMEOUT or wait error. Stop.\r\n");flush();
   if(rc==258)field(L"Stop child ",TerminateProcess(pi.process,22));
   CloseHandle(pi.process);break;}
  code=99;GetExitCodeProcess(pi.process,&code);CloseHandle(pi.process);
  field(L"Exit ",code);flush();
  if(code!=0&&code!=3)break;
#ifdef IX35_NINTH_SERIES
#ifdef IX35_TWELFTH_SERIES
  {
#else
  if(i){
#endif
   answer=MessageBoxW(0,L"Avez-vous vu la mire fixe en entier ?",labels[i],MB_YESNO);
   field(L"Full still picture (6 yes, 7 no) ",answer);
   if(answer==IDYES&&!code)good++;
   if(answer!=IDYES){
    answer=MessageBoxW(0,L"Avez-vous vu une partie de la mire ?",labels[i],MB_YESNO);
    field(L"Partial still picture (6 yes, 7 no) ",answer);
   }
   if(!flush()||code||(!i&&!good))break;
   continue;
  }
#endif
#ifdef IX35_CARPLAY_CLIP
  answer=MessageBoxW(0,L"Le clip a-t-il ete visible en entier et fluide ?",labels[i],MB_YESNO);
#else
  answer=MessageBoxW(0,L"Disque orange fluide et compteur jusqu'a 120, sans defaut ?\r\nLa pause finale est normale.",labels[i],MB_YESNO);
#endif
  field(L"Clean playback (6 yes, 7 no) ",answer);
  if(answer!=IDYES){
   answer=MessageBoxW(0,L"Avez-vous vu au moins une image de la mire ?",labels[i],MB_YESNO);
   field(L"Visible (6 yes, 7 no) ",answer);
   if(answer==IDYES)field(L"Moving (6 yes, 7 no) ",MessageBoxW(0,L"Le disque a-t-il bouge ?",labels[i],MB_YESNO));
  }else if(!code)good++;
  if(!flush()||code||(STOP_ON_VISUAL_FAILURE(i)&&good!=i+1))break;
 }
 field(L"Reached end ",i==COUNT(files));field(L"Clean tests ",good);add(L"END\r\n");flush();CloseHandle(logh);
 MessageBoxW(0,!logok?L"Erreur d'ecriture. Verifier la cle.":i==COUNT(files)?L"Serie terminee. Rapports sur la cle.":L"Serie interrompue. Rapports sur la cle. Ne pas relancer.",title,MB_OK);
 ExitProcess(0);
}
