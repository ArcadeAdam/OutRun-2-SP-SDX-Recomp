/* Local records track the native score at DispScore, before numeric formatting.
   Rebuild the table from the previous runs on each snapshot to avoid duplicates. */
typedef struct {unsigned best[3],runs,peak;double km;} RoadBook;
static RoadBook book,priorBook;
static unsigned scorePeak;
static int recordDirty,recordError,recordActive;
static char bookFile[sizeof cfg+24];
static void save_book(void);
static void load_book(void){
 if(*bookFile)return;
 atexit(save_book);
 snprintf(bookFile,sizeof bookFile,"%s%s",cfg,getenv("OR2_PROBE")?".qa.records":".records");
 FILE *f=fopen(bookFile,"r");if(!f)return;
 RoadBook b={0};
 if(fscanf(f,"OR2-1 %u %u %u %u %u %lf",&b.best[0],&b.best[1],&b.best[2],&b.runs,&b.peak,&b.km)==6&&
    b.best[0]<=9999999&&b.best[0]>=b.best[1]&&b.best[1]>=b.best[2]&&b.peak<=600&&b.km>=0&&b.km<1e10)book=b;
 else recordError=2;
 fclose(f);
}
/* One immutable checkpoint at a time. Only the game thread updates the
   live book. Join before a final save so older data can never win. */
typedef struct {char path[sizeof bookFile+32],data[192];DWORD bytes;} BookSnapshot;
static BookSnapshot checkpoint;
static HANDLE bookWriter;
static DWORD WINAPI write_book(void *arg){
 const BookSnapshot *s=arg;
 HANDLE f=CreateFileA(s->path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f==INVALID_HANDLE_VALUE)return 1;
 DWORD bytes=0;
 int ok=WriteFile(f,s->data,s->bytes,&bytes,NULL)&&bytes==s->bytes;
 if(!CloseHandle(f)||!ok||!MoveFileExA(s->path,bookFile,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
  DeleteFileA(s->path);return 1;
 }
 return 0;
}
static void save_snapshot(int async){
 if(bookWriter){
  if(WaitForSingleObject(bookWriter,async?0:INFINITE)!=WAIT_OBJECT_0)return;
  DWORD result=1;GetExitCodeThread(bookWriter,&result);CloseHandle(bookWriter);bookWriter=NULL;
  recordError=(int)result;if(result)recordDirty=1;
 }
 if(!recordDirty||recordError==2)return;
 snprintf(checkpoint.path,sizeof checkpoint.path,"%s.%lu.tmp",bookFile,GetCurrentProcessId());
 int bytes=snprintf(checkpoint.data,sizeof checkpoint.data,"OR2-1 %u %u %u %u %u %.9f\r\n",
    book.best[0],book.best[1],book.best[2],book.runs,book.peak,book.km);
 if(bytes<1||bytes>=sizeof checkpoint.data){recordError=1;return;}
 checkpoint.bytes=bytes;
 if(async)bookWriter=CreateThread(NULL,0,write_book,&checkpoint,0,NULL);
 if(!bookWriter)recordError=write_book(&checkpoint);
 recordDirty=!bookWriter&&recordError;
}
static void save_book(void){save_snapshot(0);}
void arcade_score(unsigned s){
 if(inRace()&&s<=9999999&&s>scorePeak)scorePeak=s;
}
static void record_frame(void){
 load_book();
 if(!inRace()){
   if(recordActive)save_book();
   recordActive=0;scorePeak=0;arcade_level=current.level;return;
 }
 float speed=rdss(GVA(0x0827a150));
 if(!(speed>=0&&speed<600))speed=0;
 if(!recordActive){
   if(speed<1)return;
   priorBook=book;recordActive=1;book.runs++;
 }
 if(speed>book.peak)book.peak=(unsigned)(speed+.5f);
 book.km+=speed/216000.0;
 unsigned entry=scorePeak;
 for(int i=0;i<3;i++){unsigned old=priorBook.best[i];book.best[i]=entry>old?entry:old;if(entry>old)entry=old;}
 recordDirty=1;if(g_frame%600==0)save_snapshot(current.refresh);
}
