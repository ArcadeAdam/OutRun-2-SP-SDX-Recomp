/* Local SDX 1.003 run store. Plain little-endian records, one atomic file per
   category. No executable, model, textures, game memory or inputs on disk. */
enum {TA_STAGES=15,TA_GATES=60,TA_ROWS=5,TA_LIMIT=360000,TA_VERSION=1};
typedef struct {
 unsigned char mode,version,difficulty;
 signed char bonus;
 unsigned char count,stages[TA_STAGES];
} TaRoute;
typedef struct {
 uint32_t tick;
 float pos[3];
 int16_t angle[3];
 uint8_t stage,branch;
} TaSample;
typedef struct {
 uint32_t ms,car,color;
 wchar_t name[13];
 uint16_t reserved;
 uint32_t gate[TA_GATES];
} TaTime;
typedef struct {
 uint32_t magic,version,bytes,hz;
 TaRoute route;
 uint32_t rows,frames;
 TaTime table[TA_ROWS];
 uint32_t dataCheck,headerCheck;
} TaFile;
typedef struct {TaFile info;TaSample *sample;} TaRun;
_Static_assert(sizeof(TaSample)==24,"Ghost format v1");
static const wchar_t *taCars[]={L"F50",L"Dino",L"288 GTO",L"F355",L"Daytona",L"Enzo",L"Testarossa",L"360 Spider",L"F40",L"Car 10"};
static const wchar_t *taLevels[]={L"Very easy",L"Easy",L"Normal",L"Hard",L"Very hard"};
static wchar_t taFolder[MAX_PATH];
static TaFile *taIndex;
static int taCount,taPick,taStage,taError,taDelete,taSelected;
static TaRoute taPreferred;
static TaRun taBest,taLive;
static unsigned taSize;
static int taActive,taInvalid,taApart,taHasTarget;
static uint32_t taCheck(const void *src,size_t bytes){
 const unsigned char *p=src;uint32_t h=2166136261u;
 while(bytes--)h=(h^*p++)*16777619u;
 return h;
}
static int taLen(const TaRoute *k){return k->version>=3?15:5;}
/* Displayed SDX times use 60.2, including sub-frame corrections. */
static unsigned taMs(unsigned ticks){return (ticks*5000u+150u)/301u;}
static const TaSample *taAt(const TaRun *r,unsigned tick){
 return tick&&tick<=r->info.frames&&r->sample?r->sample+tick-1:NULL;
}
static int taSameClass(const TaRoute *a,const TaRoute *b){
 return a->version==b->version&&a->mode==b->mode&&a->difficulty==b->difficulty&&a->bonus==b->bonus;
}
static int taMatches(const TaRoute *route,const TaRoute *prefix){
 return prefix->count<=route->count&&taSameClass(route,prefix)&&
   !memcmp(route->stages,prefix->stages,prefix->count);
}
static int taSame(const TaRoute *a,const TaRoute *b){
 return a->count==b->count&&taMatches(a,b);
}
static int taPath(wchar_t *out,const TaRoute *k){
 if(!taFolder[0]){
   wchar_t dir[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,dir,MAX_PATH);
   if(!n||n>MAX_PATH-105)return 0;
   *wcsrchr(dir,L'\\')=0;*wcsrchr(dir,L'\\')=0;
   swprintf(taFolder,MAX_PATH,L"%ls\\%lsTime Attack",dir,getenv("OR2_PROBE")&&getenv("OR2_QA_CFG")?L"qaMenu\\":L"");
 }
 if(!k){swprintf(out,MAX_PATH,L"%ls\\*.ort",taFolder);return 1;}
 wchar_t id[16]={0};
 for(int i=0;i<k->count;i++)id[i]=L'A'+k->stages[i];
 return swprintf(out,MAX_PATH,L"%ls\\V%u-M%u-D%u-T%+d-%ls.ort",taFolder,k->version,k->mode,k->difficulty,(int)k->bonus,id)>0;
}
static void taBlank(TaFile *f){
 memset(f,0,sizeof *f);
 f->magic=0x3754524f;f->version=TA_VERSION;f->bytes=sizeof *f;f->hz=60;
}
static int taValid(const TaFile *f){
 const TaRoute *k=&f->route;
 if(f->magic!=0x3754524f||f->version!=TA_VERSION||f->bytes!=sizeof *f||f->hz!=60||
    !f->rows||f->rows>TA_ROWS||f->frames>TA_LIMIT||k->version>4||k->mode>5||
    k->difficulty>4||k->bonus< -15||k->bonus>30||k->count!=taLen(k)||
    taCheck(f,offsetof(TaFile,headerCheck))!=f->headerCheck)return 0;
 for(unsigned i=0;i<k->count;i++){
   if(k->stages[i]>=15)return 0;
   if(k->count==5){
     int branch=i?k->stages[i]-k->stages[i-1]-(int)i:k->stages[0];
     if(branch<0||branch>(i?1:0))return 0;
   }
 }
 for(unsigned i=0;i<f->rows;i++){
   const TaTime *t=f->table+i;
   if(!t->ms||t->ms>6000000||t->car>=10||t->name[12]||(i&&t->ms<f->table[i-1].ms))return 0;
   uint32_t prev=0;
   for(int j=0;j<k->count*4;j++)if(t->gate[j]){
     if(t->gate[j]<prev||t->gate[j]>t->ms)return 0;
     prev=t->gate[j];
   }
   if(prev!=t->ms||t->gate[4*k->count-2]!=t->ms)return 0;
 }
 return !f->frames||abs((int)f->frames-(int)((f->table[0].ms*301u+2500)/5000))<=5;
}
static int taRead(const wchar_t *path,TaFile *f,TaSample **body){
 FILE *fp=_wfopen(path,L"rb");if(!fp)return 0;
 int ok=fread(f,sizeof *f,1,fp)==1&&taValid(f);
 if(ok){
   long end=sizeof *f+f->frames*sizeof(TaSample);
   ok=!fseek(fp,0,SEEK_END)&&ftell(fp)==end&&!fseek(fp,sizeof *f,SEEK_SET);
 }
 if(ok&&body&&f->frames){
   size_t n=f->frames*sizeof(TaSample);
   TaSample *p=malloc(n);
   ok=p&&fread(p,n,1,fp)==1&&taCheck(p,n)==f->dataCheck;
   int leg=0;
   for(unsigned i=0;ok&&i<f->frames;i++){
     if(p[i].stage!=f->route.stages[leg]&&leg+1<f->route.count)leg++;
     ok=p[i].tick==i+1&&p[i].stage==f->route.stages[leg];
     if(f->route.count==5&&leg<4&&p[i].branch<2)
       ok=ok&&f->route.stages[leg+1]-p[i].stage-leg-1==p[i].branch;
     for(int j=0;j<3;j++)if(!(fabsf(p[i].pos[j])<1e7f))ok=0;
   }
   if(leg+1!=f->route.count)ok=0;
   if(ok)*body=p;else free(p);
 }
 fclose(fp);return ok;
}
static int taWrite(TaFile *f,const TaSample *src){
 wchar_t path[MAX_PATH],tmp[MAX_PATH];
 if(f->frames>TA_LIMIT||(f->frames&&!src)||f->route.count>TA_STAGES||!taPath(path,&f->route))return 0;
 if(!CreateDirectoryW(taFolder,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS)return 0;
 swprintf(tmp,MAX_PATH,L"%ls.%lu.tmp",path,GetCurrentProcessId());
 f->dataCheck=taCheck(src,f->frames*sizeof *src);
 f->headerCheck=taCheck(f,offsetof(TaFile,headerCheck));
 if(!taValid(f))return 0;
 FILE *fp=_wfopen(tmp,L"wb");if(!fp)return 0;
 int ok=fwrite(f,sizeof *f,1,fp)==1&&(!f->frames||fwrite(src,sizeof *src,f->frames,fp)==f->frames);
 if(fclose(fp))ok=0;
 if(ok&&MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return 1;
 DeleteFileW(tmp);return 0;
}
static int taSort(const void *a,const void *b){
 const TaFile *u=a,*v=b;
 return memcmp(&u->route,&v->route,sizeof(TaRoute));
}
static void taScan(void){
 taCount=0;taError=0;
 wchar_t path[MAX_PATH],expected[MAX_PATH];
 if(!taPath(path,NULL)){taError=1;return;}
 WIN32_FIND_DATAW data;HANDLE find=FindFirstFileW(path,&data);
 if(find!=INVALID_HANDLE_VALUE){
   do{
     if(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))continue;
     if(wcslen(taFolder)+wcslen(data.cFileName)+2>=MAX_PATH)continue;
     swprintf(path,MAX_PATH,L"%ls\\%ls",taFolder,data.cFileName);
     TaFile f;
     if(!taRead(path,&f,NULL)||!taPath(expected,&f.route)||_wcsicmp(expected,path)){taError=2;continue;}
     if(taCount%16==0){
       TaFile *list=realloc(taIndex,(taCount+16)*sizeof f);if(!list){taError=1;break;}
       taIndex=list;
     }
     taIndex[taCount++]=f;
   }while(FindNextFileW(find,&data));
   FindClose(find);
 }
 if(taCount>1)qsort(taIndex,taCount,sizeof(TaFile),taSort);
 if(taPick>=taCount)taPick=0;
}
static void taRelease(TaRun *run){
 free(run->sample);run->sample=NULL;taBlank(&run->info);
}
static int taLoad(TaRun *to,const TaRoute *k){
 wchar_t path[MAX_PATH];taRelease(to);
 if(!taPath(path,k))return 0;
 if(!taRead(path,&to->info,&to->sample)||!taSame(k,&to->info.route)){
   taRelease(to);return 0;
 }
 return 1;
}
static int taInsert(TaFile *f,const TaTime *t){
 unsigned i=0;while(i<f->rows&&f->table[i].ms<=t->ms)i++;
 if(i==TA_ROWS)return -1;
 if(f->rows<TA_ROWS)f->rows++;
 memmove(f->table+i+1,f->table+i,(f->rows-i-1)*sizeof *t);
 f->table[i]=*t;return (int)i;
}
/* Checkpoints are cumulative milliseconds from CheckSectorTime. Run time
   indexes samples directly. Never step a ghost from presentation callbacks. */
static unsigned taTick,taStamp,taNotice,taMsNow,taFramesDrawn;
static int taDifference,taComparable,taGate,taFinishPlace,taRecord,taTrace;
static float taView[16],taProjection[16];
static void taCancel(void){
 taActive=taHasTarget=taInvalid=taApart=0;taTick=taNotice=taSize=taFramesDrawn=0;
 taRelease(&taLive);taRelease(&taBest);
}
static void taTarget(void){
 const TaRoute *k=&taLive.info.route;int best=-1;
 taRelease(&taBest);taHasTarget=taApart=0;
 for(int i=0;i<taCount;i++){
   TaFile *f=&taIndex[i];
   if(!taSameClass(k,&f->route))continue;
   if(taSelected&&taSame(&taPreferred,&f->route)){best=i;break;}
   if(best<0||f->table[0].ms<taIndex[best].table[0].ms)best=i;
 }
 if(best<0)return;
 if(!taLoad(&taBest,&taIndex[best].route)){taError=2;return;}
 taHasTarget=1;taPick=best;
 taApart=!taMatches(&taBest.info.route,k);
}
static void taBegin(void){
 taCancel();taScan();taActive=1;taTrace=getenv("OR2_PROBE")!=NULL;
 TaRoute *k=&taLive.info.route;
 k->mode=rd32(GVA(0x8303d00));k->version=rd32(GVA(0x8303d04));
 k->difficulty=arcade_level;k->bonus=current.bonus;
 TaTime *t=taLive.info.table;t->car=rd32(GVA(0x8304048));t->color=rd8(GVA(0x830404c));
 if(raceSheet&&raceSheet->names[0][0])wcsncpy(t->name,raceSheet->names[0],12);
 else wcscpy(t->name,L"Player 1");
 taRecord=current.chrono[0];taTarget();
 if(taTrace)fprintf(stderr,"[attack] start mode%u ver%u level%u bonus%d model%u target%d frames%u opacity%d hz%d\n",k->mode,k->version,k->difficulty,k->bonus,t->car,taHasTarget,taBest.info.frames,current.chrono[1],current.refresh?120:60);
}
static void taShow(int gate,unsigned ms,int finish){
 taGate=gate;taMsNow=ms;taFinishPlace=finish;
 unsigned prior=taBest.info.table[0].gate[gate];
 taComparable=taHasTarget&&!taApart&&prior>0;
 taDifference=taComparable?(int)ms-(int)prior:0;
 taNotice=g_frame+ (finish?300:195);taStamp++;
 if(taTrace)fprintf(stderr,"[attack] gate%d tick%u ms%u prior%u compare%d delta%d stage%u rendered%u\n",gate,taTick,ms,prior,taComparable,taDifference,taLive.info.route.count,taFramesDrawn);
}
static void taCollect(void){
 if(pair||photoPass)return;
 unsigned tick=rd32(GVA(0x830b74c)),car=GVA(0x8279da0);
 if(!taActive)taBegin();
 if(taInvalid)return;
 if(!tick)return;
 if(tick==taTick)return;
 if(tick!=taTick+1||tick>=TA_LIMIT){taInvalid=1;return;}
 taTick=tick;
 unsigned stage=rd32(car+0x70);
 TaRoute *k=&taLive.info.route;
 if(stage>=15){taInvalid=1;return;}
 int index=rd32(GVA((k->version>=3?0x81d7320:0x81d72e0)+stage*4));
 if(index<0||index>=taLen(k)||index>k->count){taInvalid=1;return;}
 if(index==k->count)k->stages[k->count++]=(unsigned char)stage;
 if(k->stages[index]!=stage)taInvalid=1;
 if(taHasTarget&&!taMatches(&taBest.info.route,k))taApart=1;
 unsigned branch=index<14?rd32(GVA(0x830b800+4*index)):2;
 if(index+1<taLen(k)&&branch<2&&taHasTarget&&k->version<3){
    int other=taBest.info.route.stages[index+1]-stage-index-1;
    if(other!=(int)branch)taApart=1;
 }
 if(taRecord&&!taInvalid){
   if(tick>taSize){
     unsigned cap=taSize?taSize*2:8192;if(cap>TA_LIMIT)cap=TA_LIMIT;
     TaSample *next=realloc(taLive.sample,cap*sizeof *next);
     if(!next){taRecord=0;taError=1;}
     else{taLive.sample=next;taSize=cap;}
   }
   if(taRecord){
     TaSample *p=taLive.sample+tick-1;
     p->tick=tick;p->stage=stage;p->branch=branch;
     for(int i=0;i<3;i++){p->pos[i]=rdss(car+24+4*i);p->angle[i]=(int16_t)rd16(car+48+2*i);
       if(!(fabsf(p->pos[i])<1e7f))taInvalid=1;}
     taLive.info.frames=tick;
   }
 }
 if(rd32(GVA(0x830b7a0))){
   unsigned n=rd32(GVA(0x830baf0))*4+rd32(GVA(0x830baf4));
   if(n<4u*taLen(k)-2){
     unsigned ms=rd32(GVA(0x830b900)+4*n);
     if(ms&&ms<=6000000&&!taLive.info.table[0].gate[n]){
       taLive.info.table[0].gate[n]=ms;
       taShow(n,ms,0);
     }
   }
 }
}
static int taCommit(void){
 TaRun prior={0};TaRoute *k=&taLive.info.route;
 wchar_t path[MAX_PATH];
 if(!taPath(path,k))return -2;
 if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES){
   if(!taLoad(&prior,k))return -2;
 }else{taBlank(&prior.info);prior.info.route=*k;}
 int rank=taInsert(&prior.info,taLive.info.table);
 if(rank>=0){
   if(rank==0)prior.info.frames=taRecord?taLive.info.frames:0;
   if(!taWrite(&prior.info,rank==0?taLive.sample:prior.sample))rank=-2;
 }
 taRelease(&prior);
 return rank;
}
static void taEnd(unsigned mode){
 if(!taActive||mode==15)return;
 taActive=0;
 TaRoute *k=&taLive.info.route;TaTime *t=taLive.info.table;
 int last=4*taLen(k)-2; /* SDX GetGoalTime, the last stage ends at sector 3 */
 unsigned ms=rd32(GVA(0x830b900+last*4));
 int goal=mode==17&&!taInvalid&&k->count==taLen(k)&&taTick&&ms>0&&ms<=6000000&&
          abs((int)taMs(taTick)-(int)ms)<=85;
 if(taTrace)fprintf(stderr,"[attack] end mode%u tick%u goal=%d stage%u invalid%d time%u\n",mode,taTick,goal,k->count,taInvalid,ms);
 if(!goal){taCancel();return;}
 t->ms=ms;
 for(int i=0;i<=last;i++){
   unsigned stamp=rd32(GVA(0x830b900)+4*i);
   if(stamp>0&&stamp<=ms)t->gate[i]=stamp;
 }
 int rank=taCommit();
 if(rank==-2)taError=1;
 taShow(last,ms,rank==-2?-2:rank<0?-1:rank+1);
 if(taTrace)fprintf(stderr,"[attack] finish rank%d frames%u\n",rank,taLive.info.frames);
 taRelease(&taLive);taRelease(&taBest);taSize=taHasTarget=0;
}
