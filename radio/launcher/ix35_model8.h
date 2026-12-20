/* Only emit predefined markers and strictly formatted ix35 model/part tokens.
 * No raw OEM text, registry contents, surrounding strings or serial numbers. */
static char models[16][12];
static DWORD model_count;
static BYTE first_terms[256],next_term[COUNT(terms)];
static BOOL indexed;
static BOOL digit8(char c){return c>='0'&&c<='9';}
static void remember8(char *word,DWORD n){
 if(model_count>=COUNT(models))return;
 for(DWORD j=0;j<model_count;j++){
  DWORD k=0;
  while(k<n&&models[j][k]==word[k])k++;
  if(k==n&&!models[j][k])return;
 }
 for(DWORD j=0;j<n;j++)models[model_count][j]=word[j];
 models[model_count++][n]=0;
}
static void scan8_token(const BYTE *data,DWORD len,DWORD step){
 char word[18];DWORD n=0;
 for(DWORD j=0;j<len&&j<24*step&&n<17;j+=step){
  if(step==2&&(j+1>=len||data[j+1]))break;
  BYTE c=lower(data[j]);
  if(c==' '||c=='-'||c=='_')continue;
  if(!digit8(c)&&(c<'a'||c>'z')&&c!='.')break;
  word[n++]=c;
 }
 word[n]=0;
 for(DWORD t=first_terms[(BYTE)word[0]];t;t=next_term[t-1]){
  const char *p=terms[t-1];DWORD j=0;
  while(j<n&&p[j]&&p[j]==word[j])j++;
  if(!p[j])hits[t-1]++;
 }
 if(n>=11&&word[0]=='l'&&word[1]=='a'&&word[2]=='n'&&digit8(word[3])&&
    digit8(word[4])&&digit8(word[5])&&digit8(word[6])&&word[7]=='e'&&
    word[8]=='h'&&word[9]=='l'&&word[10]=='m')remember8(word,11);
 if(n>=10&&word[0]=='9'&&word[1]=='6'&&(word[2]=='5'||word[2]=='1')&&
    word[3]=='6'&&word[4]=='0'&&word[5]=='2'&&(word[6]=='y'||word[6]=='s')&&
    digit8(word[7])&&digit8(word[8])&&digit8(word[9])&&!digit8(word[10]))remember8(word,10);
}
static void scan(const BYTE *data,DWORD len){
 if(!indexed){
  for(DWORD i=0;i<COUNT(terms);i++){
   BYTE c=terms[i][0];next_term[i]=first_terms[c];first_terms[c]=(BYTE)(i+1);
  }
  indexed=TRUE;
 }
 for(DWORD i=0;i<len;i++){
  BYTE c=lower(data[i]);
  if(!first_terms[c])continue;
  DWORD step=i+1<len&&!data[i+1]?2:1;
  if(i>=step){
   BYTE prev=lower(data[i-step]);
   if((step==1||!data[i-1])&&(digit8(prev)||(prev>='a'&&prev<='z')))continue;
  }
  scan8_token(data+i,len-i,step);
 }
}
static void finish_scan(BOOL ok){
 put(ok?" scan-ok":" incomplete");
 for(DWORD j=0;j<model_count;j++){put(" candidate=");put(models[j]);}
 model_count=0;
 for(DWORD i=0;i<COUNT(terms);i++){
  if(hits[i]){put(" ");put(terms[i]);put("=");num(hits[i]);}
  hits[i]=0;
 }
 put("\r\n");
}
