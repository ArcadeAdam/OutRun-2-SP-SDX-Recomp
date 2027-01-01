/* Drive-board serial capture and DirectInput wheel effects.
 *
 * OutRun 2 SP SDX talks to the cabinet motor board on the Lindbergh serial
 * port. Standard cabinets use 4-byte packets; SDX/Deluxe uses 7-byte packets
 * so each steering handle can be addressed. Command meanings used here are
 * the public Sega drive-board set (motor toggle, constant force, rumble,
 * damper) plus the centering/spring command seen in cabinet captures.
 * Boomslangnz FFBArcadePlugin (GPL) was read only to confirm which OutRun
 * events those commands represent. No plugin source is included.
 */
#define DIRECTINPUT_VERSION 0x0800
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dinput.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "or2_ffb.h"

#define DRIVE_FD 0x7D10
#define WHEEL_MAX 8

WheelConfig currentWheel,draftWheel;

static IDirectInput8A *g_di;
static IDirectInputDevice8A *g_dev;
static IDirectInputEffect *g_constant,*g_spring,*g_damper,*g_rumble;
static GUID g_guid[WHEEL_MAX];
static char g_name[WHEEL_MAX][96];
static int g_wheels;
static int g_open,g_motor=1;
static int g_force,g_dir,g_spring_n,g_damper_n,g_rumble_n,g_period;
static unsigned char g_rx[16];
static unsigned g_rx_n;
static unsigned char g_reply[8];
static unsigned g_reply_n,g_reply_i;
static FILE *g_log;
static int g_logged_idle;
static DWORD g_last_cmd;

void wheel_defaults(WheelConfig *w){
 memset(w,0,sizeof *w);
 w->enable=1;w->strength=70;w->constant=100;w->spring=55;w->damper=40;w->rumble=50;
 w->minforce=0;w->log=1;
}

static int clampi(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}

void wheel_load(const char *path,WheelConfig *w){
 wheel_defaults(w);
 FILE *f=fopen(path,"r");if(!f)return;
 char line[160];int in=0;
 while(fgets(line,sizeof line,f)){
  if(line[0]=='['){in=!strncmp(line,"[Wheel]",7);continue;}
  if(!in)continue;
  int n;char name[96];
  if(sscanf(line,"enable=%d",&n)==1)w->enable=n!=0;
  else if(sscanf(line,"strength=%d",&n)==1)w->strength=clampi(n,0,100);
  else if(sscanf(line,"constant=%d",&n)==1)w->constant=clampi(n,0,100);
  else if(sscanf(line,"spring=%d",&n)==1)w->spring=clampi(n,0,100);
  else if(sscanf(line,"damper=%d",&n)==1)w->damper=clampi(n,0,100);
  else if(sscanf(line,"rumble=%d",&n)==1)w->rumble=clampi(n,0,100);
  else if(sscanf(line,"invert=%d",&n)==1)w->invert=n!=0;
  else if(sscanf(line,"minforce=%d",&n)==1)w->minforce=clampi(n,0,20);
  else if(sscanf(line,"log=%d",&n)==1)w->log=n!=0;
  else if(sscanf(line,"device=%95[^\r\n]",name)==1)snprintf(w->device,sizeof w->device,"%s",name);
 }
 fclose(f);
}

void wheel_save(const char *path,const WheelConfig *w){
 FILE *in=fopen(path,"r");
 char temp[MAX_PATH+24];snprintf(temp,sizeof temp,"%s.wheel.tmp",path);
 FILE *out=fopen(temp,"w");if(!out){if(in)fclose(in);return;}
 int skipping=0;
 if(in){
  char line[256];
  while(fgets(line,sizeof line,in)){
   if(line[0]=='[')skipping=!strncmp(line,"[Wheel]",7);
   if(!skipping)fputs(line,out);
  }
  fclose(in);
 }
 fprintf(out,"\n[Wheel]\nenable=%d\ndevice=%s\nstrength=%d\nconstant=%d\nspring=%d\ndamper=%d\nrumble=%d\ninvert=%d\nminforce=%d\nlog=%d\n",
  w->enable,w->device,w->strength,w->constant,w->spring,w->damper,w->rumble,w->invert,w->minforce,w->log);
 fclose(out);
 MoveFileExA(temp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}

static void log_line(const char *fmt,...){
 if(!currentWheel.log)return;
 if(!g_log){
  char exe[MAX_PATH],path[MAX_PATH];
  GetModuleFileNameA(NULL,exe,MAX_PATH);
  char *slash=strrchr(exe,'\\');if(slash)*slash=0;
  snprintf(path,sizeof path,"%s\\..\\ffb.log",exe);
  g_log=fopen(path,"a");
  if(g_log)fprintf(g_log,"--- wheel ffb ---\n");
 }
 if(!g_log)return;
 va_list ap;va_start(ap,fmt);vfprintf(g_log,fmt,ap);va_end(ap);
 fflush(g_log);
}

static BOOL CALLBACK enum_wheel(const DIDEVICEINSTANCEA *inst,void *ctx){
 (void)ctx;
 if(g_wheels>=WHEEL_MAX)return DIENUM_STOP;
 if(!(inst->dwDevType&DIDEVTYPE_HID) && GET_DIDEVICE_TYPE(inst->dwDevType)!=DI8DEVTYPE_DRIVING){
  /* Keep force-feedback devices even when Windows reports them as joysticks. */
 }
 g_guid[g_wheels]=inst->guidInstance;
 snprintf(g_name[g_wheels],sizeof g_name[g_wheels],"%s",inst->tszProductName);
 g_wheels++;
 return DIENUM_CONTINUE;
}

int wheel_device_count(void){return g_wheels;}
const char *wheel_device_name(int i){return i>=0&&i<g_wheels?g_name[i]:"";}
int wheel_device_index(const char *name){
 if(!name||!*name)return g_wheels?0:-1;
 for(int i=0;i<g_wheels;i++)if(!strcmp(g_name[i],name))return i;
 return g_wheels?0:-1;
}

static void release_effects(void){
 IDirectInputEffect **fx[]={&g_constant,&g_spring,&g_damper,&g_rumble};
 for(int i=0;i<4;i++)if(*fx[i]){IDirectInputEffect_Stop(*fx[i]);IDirectInputEffect_Release(*fx[i]);*fx[i]=NULL;}
}

void wheel_ffb_stop(void){
 g_force=g_spring_n=g_damper_n=g_rumble_n=0;
 release_effects();
 if(g_dev){IDirectInputDevice8_Unacquire(g_dev);IDirectInputDevice8_Release(g_dev);g_dev=NULL;}
}

static int make_effect(IDirectInputEffect **out,const GUID *guid,DWORD typeFlag,void *params,DWORD paramSize,DWORD axes){
 DIEFFECT eff;memset(&eff,0,sizeof eff);
 DWORD axis=DIJOFS_X;LONG dir=0;
 eff.dwSize=sizeof eff;
 eff.dwFlags=DIEFF_CARTESIAN|DIEFF_OBJECTOFFSETS;
 eff.dwDuration=INFINITE;
 eff.dwGain=DI_FFNOMINALMAX;
 eff.dwTriggerButton=DIEB_NOTRIGGER;
 eff.cAxes=1;eff.rgdwAxes=&axis;eff.rglDirection=&dir;
 eff.cbTypeSpecificParams=paramSize;eff.lpvTypeSpecificParams=params;
 eff.dwStartDelay=0;
 (void)typeFlag;
 return SUCCEEDED(IDirectInputDevice8_CreateEffect(g_dev,guid,&eff,out,NULL));
}

static int open_device(HWND hwnd){
 if(!g_di){
  if(FAILED(DirectInput8Create(GetModuleHandleA(NULL),DIRECTINPUT_VERSION,&IID_IDirectInput8A,(void**)&g_di,NULL)))return 0;
  g_wheels=0;
  IDirectInput8_EnumDevices(g_di,DI8DEVCLASS_GAMECTRL,enum_wheel,NULL,DIEDFL_FORCEFEEDBACK|DIEDFL_ATTACHEDONLY);
  log_line("devices %d\n",g_wheels);
  for(int i=0;i<g_wheels;i++)log_line("  %d %s\n",i,g_name[i]);
 }
 int index=wheel_device_index(currentWheel.device);
 extern int split_id;
 if(split_id==2&&g_wheels>1&&(!currentWheel.device[0]||index==0))index=1;
 if(index<0)return 0;
 if(g_dev)return 1;
 if(FAILED(IDirectInput8_CreateDevice(g_di,&g_guid[index],&g_dev,NULL))){g_dev=NULL;return 0;}
 if(FAILED(IDirectInputDevice8_SetDataFormat(g_dev,&c_dfDIJoystick2))||
    FAILED(IDirectInputDevice8_SetCooperativeLevel(g_dev,hwnd,DISCL_EXCLUSIVE|DISCL_BACKGROUND))||
    FAILED(IDirectInputDevice8_Acquire(g_dev))){
  IDirectInputDevice8_Release(g_dev);g_dev=NULL;return 0;
 }
 DICONSTANTFORCE cf={0};
 DICONDITION spring={0},damper={0};
 DIPERIODIC rumble={0};
 rumble.dwMagnitude=0;rumble.dwPeriod=20000;
 make_effect(&g_constant,&GUID_ConstantForce,0,&cf,sizeof cf,1);
 make_effect(&g_spring,&GUID_Spring,0,&spring,sizeof spring,1);
 make_effect(&g_damper,&GUID_Damper,0,&damper,sizeof damper,1);
 make_effect(&g_rumble,&GUID_Sine,0,&rumble,sizeof rumble,1);
 log_line("opened %s\n",g_name[index]);
 return 1;
}

void wheel_ffb_start(void){
 HWND hwnd=GetForegroundWindow();
 if(!hwnd)hwnd=GetDesktopWindow();
 open_device(hwnd);
 atexit(wheel_ffb_stop);
}

static int scaled(int raw,int effect){
 int mag=raw*currentWheel.strength*effect/10000;
 if(mag>0&&mag<currentWheel.minforce)mag=currentWheel.minforce;
 return clampi(mag,0,100);
}

static void apply_effects(void){
 if(!currentWheel.enable||!g_dev){return;}
 int force=g_motor?scaled(g_force,currentWheel.constant):0;
 if(currentWheel.invert)g_dir^=0; /* direction applied below */
 LONG mag=(LONG)force*100;
 if(g_dir)mag=-mag;
 if(currentWheel.invert)mag=-mag;
 DICONSTANTFORCE cf={mag};
 DIEFFECT upd;memset(&upd,0,sizeof upd);
 upd.dwSize=sizeof upd;upd.dwFlags=DIEFF_CARTESIAN|DIEFF_OBJECTOFFSETS;
 upd.cbTypeSpecificParams=sizeof cf;upd.lpvTypeSpecificParams=&cf;
 if(g_constant){
  IDirectInputEffect_SetParameters(g_constant,&upd,DIEP_TYPESPECIFICPARAMS|DIEP_START);
 }
 DICONDITION cond;memset(&cond,0,sizeof cond);
 int spring=scaled(g_spring_n,currentWheel.spring);
 cond.lPositiveCoefficient=cond.lNegativeCoefficient=spring*100;
 cond.dwPositiveSaturation=cond.dwNegativeSaturation=spring*100;
 upd.cbTypeSpecificParams=sizeof cond;upd.lpvTypeSpecificParams=&cond;
 if(g_spring)IDirectInputEffect_SetParameters(g_spring,&upd,DIEP_TYPESPECIFICPARAMS|(spring?DIEP_START:0));
 if(g_spring&&!spring)IDirectInputEffect_Stop(g_spring);
 int damper=scaled(g_damper_n,currentWheel.damper);
 cond.lPositiveCoefficient=cond.lNegativeCoefficient=damper*100;
 cond.dwPositiveSaturation=cond.dwNegativeSaturation=damper*100;
 if(g_damper)IDirectInputEffect_SetParameters(g_damper,&upd,DIEP_TYPESPECIFICPARAMS|(damper?DIEP_START:0));
 if(g_damper&&!damper)IDirectInputEffect_Stop(g_damper);
 DIPERIODIC per;memset(&per,0,sizeof per);
 int rumble=scaled(g_rumble_n,currentWheel.rumble);
 per.dwMagnitude=(DWORD)rumble*100;
 per.dwPeriod=(DWORD)(g_period?g_period:20)*1000;
 upd.cbTypeSpecificParams=sizeof per;upd.lpvTypeSpecificParams=&per;
 if(g_rumble)IDirectInputEffect_SetParameters(g_rumble,&upd,DIEP_TYPESPECIFICPARAMS|(rumble?DIEP_START:0));
 if(g_rumble&&!rumble)IDirectInputEffect_Stop(g_rumble);
 log_line("fx force=%d dir=%d spring=%d damper=%d rumble=%d motor=%d\n",force,g_dir,spring,damper,rumble,g_motor);
}

void wheel_ffb_tick(void){
 if(!currentWheel.enable){if(g_dev)wheel_ffb_stop();return;}
 HWND hwnd=GetForegroundWindow();
 if(!g_dev)open_device(hwnd?hwnd:GetDesktopWindow());
 if(g_dev&&FAILED(IDirectInputDevice8_Acquire(g_dev))){wheel_ffb_stop();return;}
 if(g_last_cmd&&GetTickCount()-g_last_cmd>250){
  g_force=g_rumble_n=0;
 }
 apply_effects();
}

int wheel_ffb_test(void){
 if(!currentWheel.enable)return 0;
 wheel_ffb_start();
 if(!g_dev)return 0;
 g_motor=1;g_dir=0;g_force=40;g_last_cmd=GetTickCount();
 apply_effects();
 Sleep(180);
 g_dir=1;apply_effects();
 Sleep(180);
 g_force=0;apply_effects();
 log_line("test pulse\n");
 return 1;
}

static void queue_reply(void){
 /* Lindbergh drive boards answer a poll; a short ready byte keeps the
  * game from treating the port as silent. */
 g_reply[0]=0x01;g_reply_n=1;g_reply_i=0;
}

static unsigned char sum_bytes(const unsigned char *p,unsigned n){
 unsigned s=0;for(unsigned i=1;i<n;i++)s+=p[i];
 return (unsigned char)s;
}

static void handle_packet(const unsigned char *p,unsigned n){
 unsigned char cmd=p[0],a=p[1],b=p[2];
 extern int split_id;
 if(n==7&&split_id==2){a=p[4];b=p[5];}
 log_line("cmd");
 for(unsigned i=0;i<n;i++)log_line(" %02X",p[i]);
 log_line(" sum4=%02X sum7=%02X\n",n>=4?sum_bytes(p,3):0,n==7?sum_bytes(p,6):0);
 g_last_cmd=GetTickCount();
 switch(cmd){
 case 0xFF: /* reset */
  g_force=g_rumble_n=g_spring_n=0;g_motor=0;break;
 case 0x80: /* motor toggle: second data byte 1 = on */
  g_motor=b==1||a==1;if(!g_motor)g_force=0;break;
 case 0x83: /* centering / spring, strength in the data bytes */
  g_spring_n=b?b:a;if(g_spring_n>100)g_spring_n=g_spring_n*100/127;break;
 case 0x84: /* constant force: a = direction (0 right, 1 left), b = strength 0-127 */
  g_dir=a!=0;g_force=b>127?127:b;g_force=g_force*100/127;break;
 case 0x85: /* rumble: a = strength, b = period */
  g_rumble_n=a>127?100:a*100/127;g_period=b?b:20;break;
 case 0x86: /* damper, strength commonly capped near 40 */
  g_damper_n=b?b:a;if(g_damper_n>40)g_damper_n=40;g_damper_n=g_damper_n*100/40;break;
 case 0xFD: /* poll */
  break;
 default:
  break;
 }
 queue_reply();
 apply_effects();
}

static int packet_len(void){
 if(g_rx_n<4)return 0;
 if(g_rx_n>=7)return 7;
 /* A 4-byte packet is complete when the next byte is not yet here and the
  * write that delivered it was short. Callers that write 4 or 7 bytes are
  * handled directly; streamed bytes wait for 7 only when byte 3 looks like
  * the SDX separator 0x7D. */
 if(g_rx[3]==0x7D)return g_rx_n>=7?7:0;
 return 4;
}

int driveboard_open(const char *path){
 if(!path)return -1;
 if(strcmp(path,"/dev/ttyS0")&&strcmp(path,"/dev/ttyS1")&&strcmp(path,"/dev/tts/0")&&strcmp(path,"/dev/tts/1"))return -1;
 g_open=1;g_rx_n=0;g_reply_n=g_reply_i=0;
 fprintf(stderr,"[ffb] drive board on %s\n",path);
 log_line("open %s\n",path);
 return DRIVE_FD;
}
int driveboard_is(int fd){return g_open&&fd==DRIVE_FD;}
int driveboard_write(const unsigned char *p,unsigned n){
 if(n==4||n==7){handle_packet(p,n);return (int)n;}
 for(unsigned i=0;i<n;i++){
  if(g_rx_n==0&&p[i]<0x80)continue;
  if(g_rx_n<sizeof g_rx)g_rx[g_rx_n++]=p[i];
  int len=packet_len();
  if(len){handle_packet(g_rx,(unsigned)len);g_rx_n=0;}
 }
 return (int)n;
}
int driveboard_read(unsigned char *p,unsigned n){
 unsigned got=0;
 while(got<n&&g_reply_i<g_reply_n)p[got++]=g_reply[g_reply_i++];
 return (int)got;
}
void driveboard_close(void){g_open=0;wheel_ffb_stop();}

void wheel_note_idle(void){
 if(!g_logged_idle&&currentWheel.log){g_logged_idle=1;log_line("no drive-board packet yet\n");}
}
