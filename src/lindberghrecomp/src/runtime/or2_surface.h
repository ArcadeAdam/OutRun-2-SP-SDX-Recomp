/* Seamless two-kilopixel surface layers in material UV space. 
   R: graded aggregate, G: plaster/stone, B: worn patches, A: grit. */
static unsigned surfaceHash(unsigned x,unsigned y){
 unsigned a=x*0x9e3779b9u+y*0x85ebca77u;
 a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;return a^(a>>16);
}
static float surfaceNoise(int x,int y,int k){
 int n=1<<k,mask=(2048>>k)-1,a=x>>k,b=y>>k;
 float u=(x&(n-1))/(float)n,v=(y&(n-1))/(float)n;
 u=u*u*(3-2*u);v=v*v*(3-2*v);
 float t=(surfaceHash(a,b)&65535)*(1-u)+(surfaceHash((a+1)&mask,b)&65535)*u;
 float s=(surfaceHash(a,(b+1)&mask)&65535)*(1-u)+(surfaceHash((a+1)&mask,(b+1)&mask)&65535)*u;
 return (t+(s-t)*v)/32768.f-1;
}
static unsigned char surfaceByte(float f){return (unsigned char)(f<0?0:f>255?255:f);}
static float coveragePhase(void){
 static const float phase[4]={-.125f,.375f,-.375f,.125f};
 return inRace()&&current.advanced[2]?phase[g_frame&3]*current.detail[3]*.28f:0;
}
static void coastSurface(void){
 static GLuint grain;static int attempted;
 if(!current.fx[9])return;
 GLint unit;glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);glActiveTexture(GL_TEXTURE7);
 if(!attempted){
  attempted=1;
  unsigned char *map=malloc(2048*2048*4);
  if(map){
   for(int y=0;y<2048;y++)for(int x=0;x<2048;x++){
    unsigned char *d=map+4*(2048*y+x);
    float h=(surfaceHash(x,y)&255)/127.5f-1,chip=surfaceNoise(x,y,1);
    float stone=surfaceNoise(x,y,3),grainy=surfaceNoise(x,y,5),wear=surfaceNoise(x,y,8);
    float coarse=surfaceNoise(x,y,6);
    float pit=chip<-.68f?-48.f:chip>.73f?36.f:0;
    d[0]=surfaceByte(127+49*h+57*chip+23*stone+14*grainy+12*coarse+pit);
    d[1]=surfaceByte(127+38*h+27*chip+27*stone+14*grainy+9*wear);
    d[2]=surfaceByte(127+53*wear+37*coarse+28*grainy+14*stone);
    d[3]=surfaceByte(127+99*h);
   }
   glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
   glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
   glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
   glGenTextures(1,&grain);glBindTexture(GL_TEXTURE_2D,grain);
   glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,2048,2048,0,GL_RGBA,GL_UNSIGNED_BYTE,map);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
   glGenerateMipmap(GL_TEXTURE_2D);glPopClientAttrib();free(map);
   fprintf(stderr,"[surface] 2048x2048 mip chain %u\n",grain);
  }
 }
 if(grain){
  glBindTexture(GL_TEXTURE_2D,grain);
  if(GLEW_EXT_texture_filter_anisotropic)glTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_MAX_ANISOTROPY_EXT,or2_af);
 }
 glActiveTexture(unit);
 glProgramEnvParameter4fARB(GL_FRAGMENT_PROGRAM_ARB,29,grain?current.fx[9]*.5f:0,0,0,coveragePhase());
}
