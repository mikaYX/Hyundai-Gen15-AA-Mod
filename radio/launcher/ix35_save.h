/* Requires logbuf, used and path. Marker and report names <= 32 characters, suffix -00.txt. */
static BOOL save_usb_report(const WCHAR *marker,const WCHAR *filename){
 WIN32_FIND_DATAW f;
 HANDLE h=FindFirstFileW(L"\\*",&f);
 if(h==INVALID_HANDLE_VALUE)return FALSE;
 BOOL saved=FALSE;
 do{
  if(!(f.dwFileAttributes&16)||f.cFileName[0]==L'.')continue;
  DWORD n=0;
  path[n++]=L'\\';
  while(f.cFileName[n-1]&&n<210){path[n]=f.cFileName[n-1];n++;}
  if(n==210)continue;
  const WCHAR *part=L"\\IX35Diag\\";
  while(*part)path[n++]=*part++;
  part=marker;
  DWORD p=n;
  while(*part)path[p++]=*part++;
  path[p]=0;
  if(GetFileAttributesW(path)==0xffffffffUL)continue;
  part=filename;
  while(*part)path[n++]=*part++;
  path[n]=0;
  for(int j=0;j<100;j++){
   path[n-6]=L'0'+j/10;path[n-5]=L'0'+j%10;
   HANDLE out=CreateFileW(path,GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
   if(out==INVALID_HANDLE_VALUE){
    DWORD err=GetLastError();
    if(err==80||err==183)continue;
    break;
   }
   DWORD bytes=0;
   saved=WriteFile(out,logbuf,used*2,&bytes,0)&&bytes==used*2&&FlushFileBuffers(out);
   CloseHandle(out);
   break;
  }
 }while(!saved&&FindNextFileW(h,&f));
 FindClose(h);
 return saved;
}
