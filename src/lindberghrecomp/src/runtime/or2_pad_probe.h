/* Opt-in integration probe. Only controls SDL virtual devices created
   by this process, never an attached physical pad. */
static int SDLCALL qaRumble(void *u,Uint16 l,Uint16 r){
 static int first;
 if(!first&&(l||r)){fprintf(stderr,"[qa-pad] rumble %u %u\n",l,r);first=1;}return 0;
}
static int SDLCALL qaTriggers(void *u,Uint16 l,Uint16 r){
 static int first;
 if(!first&&(l||r)){fprintf(stderr,"[qa-pad] triggers %u %u\n",l,r);first=1;}return 0;
}
static int testPad(int i){
 SDL_VirtualJoystickDesc d={0};d.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
 d.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;d.naxes=6;d.nbuttons=15;
 d.name=i?"Coast P2":"Coast P1";d.vendor_id=0x1209;d.product_id=0x9870+i;
 d.Rumble=qaRumble;d.RumbleTriggers=qaTriggers;
 return SDL_JoystickAttachVirtualEx(&d);
}
static void qaDevices(void){
 static int phase;static Uint32 start;
 if(!pair||!getenv("OR2_QA_CFG")||!getenv("OR2_PROBE")||!getenv("OR2_RESCUE_TEST")||!getenv("OR2_VIRTUAL"))return;
 int i=split_keyboard?0:1;
 Uint32 now=SDL_GetTicks();
 if(!phase&&serial>=2150){
  SDL_JoystickID id=SDL_JoystickInstanceID(virtual_pad[i]);
  for(int j=0;j<SDL_NumJoysticks();j++)
   if(SDL_JoystickIsVirtual(j)&&SDL_JoystickGetDeviceInstanceID(j)==id){
    SDL_JoystickDetachVirtual(j);SDL_JoystickClose(virtual_pad[i]);virtual_pad[i]=NULL;
    start=now;phase=1;fprintf(stderr,"[qa-pad] detached %d\n",i+1);break;
   }
 }else if(phase==1&&now-start>550){
  int ix=testPad(i);
  if(ix>=0){virtual_pad[i]=SDL_JoystickOpen(ix);phase=2;}
 }else if(phase==2&&now-start>1050){
  SDL_JoystickSetVirtualButton(virtual_pad[1-i],SDL_CONTROLLER_BUTTON_A,1);phase=3;
 }else if(phase==3&&now-start>1450){
  SDL_JoystickSetVirtualButton(virtual_pad[i],SDL_CONTROLLER_BUTTON_A,1);phase=4;
 }else if(phase==4&&now-start>1950){
  for(int j=0;j<2;j++)SDL_JoystickSetVirtualButton(virtual_pad[j],SDL_CONTROLLER_BUTTON_A,0);
  SDL_JoystickSetVirtualButton(virtual_pad[0],SDL_CONTROLLER_BUTTON_B,1);phase=5;
 }else if(phase==5&&serial>=2155){
  SDL_JoystickSetVirtualButton(virtual_pad[0],SDL_CONTROLLER_BUTTON_B,0);phase=6;
  or2_sink_poll(-1);
 }
}
