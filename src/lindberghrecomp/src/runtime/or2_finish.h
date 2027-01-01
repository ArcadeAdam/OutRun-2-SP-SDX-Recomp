/* One launcher-owned mapping per launch. Each cabinet writes only its
   own lane. Publish last, after all telemetry, with a full memory barrier. */
typedef struct {
 LONG ready;
 unsigned car,peak,goal,rank,decided,slot,linked;
 double km;
} RaceLane;
typedef struct { RaceLane lane[2]; int target,score[2],again; wchar_t names[2][13]; } RaceSheet;
#ifdef OR2_RACE_CLIENT
static RaceSheet *raceSheet;
static RaceLane stint;
static int tracking,finishAge;
static void discard_stint(void){
 tracking=finishAge=0;stint=(RaceLane){0};
}
static void driver_tick(void){
 static int opened;
 if(!opened){
   opened=1;
   const char *name=getenv("OR2_SHEET");
   if(name&&!strncmp(name,"Local\\OR2Finish_",16)){
     HANDLE handle=OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name);
     if(handle){
       raceSheet=MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof *raceSheet);
       CloseHandle(handle);
     }
   }
 }
 if(!raceSheet)return;
 int index=SPLIT_LOCAL&&split_id==2;
 RaceLane *out=&raceSheet->lane[index];
 unsigned mode=rd32(GVA(0x8303cf4));
 if(mode==15){
   if(!tracking){
     discard_stint();tracking=1;
     stint.car=rd32(GVA(0x8304048));
     stint.linked=pair&&rd8(GVA(0x870b507))==2;
     stint.slot=rd8(GVA(0x870cf90));
   }
   float speed=rdss(GVA(0x827a150));
   if(speed>0&&speed<600){
     if(speed>stint.peak)stint.peak=(unsigned)(speed+.5f);
     stint.km+=speed/216000.0;
   }
   return;
 }
 if(!tracking)return;
 /* Jennifer_VGA MainMode: 17 Goal, 18 TimeUp, 19 LinkTimeUp, 20 Result.
    13/14 are loading or retry. A menu exit has no finishing transition. */
 if(!finishAge){
   if(mode<17||mode>20){discard_stint();return;}
   stint.goal=(mode==17)||(rd8(GVA(0x830b740))&4)!=0;
 }
 finishAge++;
 if(pair&&stint.linked&&stint.slot<2){
   /* CommRace_GetPlayerRank / CheckRankDecided. Slot order can differ
      from physical seat order. Never use a live race position. */
   if(rd32(GVA(0x870b518+4*stint.slot))){
     stint.rank=rd8(GVA(0x870b512+stint.slot));stint.decided=1;
   }
 }
 if(pair&&finishAge<100)return;
 if(!InterlockedCompareExchange(&out->ready,0,0)){
   *out=stint;
   if(getenv("OR2_PROBE"))fprintf(stderr,"[finish] seat=%d mode=%u slot=%u linked=%u car=%u goal=%u decided=%u pos=%u km=%.3f peak=%u\n",split_id,mode,stint.slot,stint.linked,stint.car,stint.goal,stint.decided,stint.rank,stint.km,stint.peak);
   InterlockedExchange(&out->ready,1);
 }
 discard_stint();
}
static void finish_pair(void){
 if(pair&&!lan_link&&raceSheet&&split_id==1&&InterlockedCompareExchange(&raceSheet->lane[0].ready,0,0)
    &&InterlockedCompareExchange(&raceSheet->lane[1].ready,0,0))exit(77);
}
#endif
