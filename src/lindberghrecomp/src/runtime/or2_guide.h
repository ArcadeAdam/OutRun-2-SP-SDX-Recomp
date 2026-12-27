/* The guide is a separate GDI panel. The PNG encoder never sees it. */
static struct {Viewfinder view[2];int index,slot,status,hide;} finder;
enum { ZOOM6, EV6, FOCUS6, BLUR6, HUD6, RESET6, SAVE6, VIEW6 };
static Viewfinder standardView(void){return (Viewfinder){.zoom=1,.focus=7};}
static void studioGuide(HDC dc,HFONT item,HFONT hint){
 COLORREF navy=RGB(13,16,45),pink=RGB(253,56,112),ice=RGB(128,235,248),gold=RGB(255,209,71),white=RGB(252,251,255);
 Viewfinder *p=finder.view+finder.slot;
 const wchar_t *names[]={L"Zoom",L"Exposure",L"Focus distance",L"Depth of field",L"Game HUD",L"Reset camera",L"Save photo",L"Player view"};
 wchar_t s[80]={0};
 pause_fill(dc,0,0,PANEL_W,151,navy);
 pause_fill(dc,0,0,PANEL_W,3,ice);
 for(int j=0;j<3;j++){
   int x=17+j*11;POINT stripe[]={{x,8},{x+7,8},{x-5,39},{x-12,39}};
   polyInk(dc,stripe,4,j==0?pink:j==1?gold:ice);
 }
 pause_text(dc,item,55,7,L"Coast Studio",white);
 if(finder.status)wcscpy(s,finder.status>0?L"Saved to Photos":L"Photo unavailable");
 else swprintf(s,80,pair?L"PHOTO MODE    /    PLAYER %d":L"PHOTO MODE    /    SINGLE",finder.slot+1);
 pause_text(dc,hint,387,14,s,finder.status<0?pink:ice);
 POINT band[]={{27,45},{679,45},{659,82},{12,82}};polyInk(dc,band,4,gold);
 pause_text(dc,item,44,47,names[finder.index],navy);
 switch(finder.index){
 case ZOOM6:swprintf(s,80,L"<   %.2fx   >",p->zoom);break;
 case EV6:swprintf(s,80,L"<   %+.1f EV   >",p->ev);break;
 case FOCUS6:swprintf(s,80,L"<   %.1f m   >",p->focus);break;
 case BLUR6:swprintf(s,80,L"<   %.0f%%   >",p->blur*10);break;
 case HUD6:wcscpy(s,p->hud?L"<   On   >":L"<   Off   >");break;
 case VIEW6:swprintf(s,80,L"<   Player %d   >",finder.slot+1);break;
 default:wcscpy(s,L"Enter / A");
 }
 pause_text(dc,item,428,47,s,navy);
 pause_text(dc,hint,23,89,L"Sticks / WASD + drag    Move & look        LB RB / Q E    Height        X / F12    Save",white);
 pause_text(dc,hint,23,117,pair?L"Arrows    Settings       Tab    Switch view       Y / G    Hide guide       B / Esc    Back":L"Arrows    Settings          H    HUD          Y / G    Hide guide          B / Esc    Back",ice);
}
