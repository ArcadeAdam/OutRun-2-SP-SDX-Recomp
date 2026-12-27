#include <stdlib.h>
#include <string.h>
#include "game_profile.h"
#include "lindbergh_rt.h"
extern int or2_w,or2_h;void or2_load(void);
static LgGameProfile profile={.title="OutRun 2 SP SDX",.width=3840,.height=2160,.sysdata_region=1,.pace_fps=60,.joystick=1};
int main(int argc,char **argv){
 if(argc<2)return 2;
 if(argc==3&&!strcmp(argv[2],"--graphics")){
   extern int or2_check_gpu(void);
   return or2_check_gpu();
 }
 guest_install_crash_handler();
 if(guest_load(argv[1],argc-1,argv+1))return 1;
 or2_load();
 if(argc==3&&!strcmp(argv[2],"--check-profile")){
   extern int portable_check_profile(void);
   return portable_check_profile();
 }
 if(argc==6&&!strcmp(argv[2],"--configure")){
   extern int portable_configure(int,int,int);
   return portable_configure(atoi(argv[3]),atoi(argv[4]),atoi(argv[5]));
 }
 profile.width=or2_w;profile.height=or2_h;
 game_profile_apply(&profile);
 hle_register_all();
 CPU cpu;
 guest_init_cpu(&cpu);
 dispatch(&cpu,guest_entry());
 return 1;
}
