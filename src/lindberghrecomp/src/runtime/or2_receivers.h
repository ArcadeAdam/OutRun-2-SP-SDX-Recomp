/* Mark potential receivers from the same D24 plane and projection as
   visibility(). Expand by three tiles during early draws (depth still changing),
   one for reference checks after all draws, including PCF and rounding. Each retained pixel uses the
   original full-rate alpha-tested shadow shader, including AF. */
static GLuint receiverProgram;
static int receiverInit(void){
 if(!SPLIT_LOCAL||!current.refresh||!initSoftTiles())return 0;
 if(!receiverProgram)receiverProgram=tileShader(
 "#version 450\nlayout(local_size_x=16,local_size_y=16) in;"
 "layout(binding=0) uniform sampler2D depthTex;"
 "layout(r8ui,binding=1) writeonly uniform uimage2D occupied;"
 "layout(location=0) uniform float scale;layout(location=1) uniform float nearZ;"
 "void main(){ivec2 i=ivec2(gl_GlobalInvocationID.xy),size=textureSize(depthTex,0);"
 "if(any(greaterThanEqual(i,size)))return;"
 "float z=nearZ/(1.+.00012*nearZ-texelFetch(depthTex,i,0).r);if(z>80.1)return;"
 "vec2 xy=(vec2(i)+.5-.5*size)*1.03/size.y*z;"
 "vec2 p=vec2(.5+(xy.x-.52*xy.y)/72.,(z-.38*xy.y)/80.);"
 "if(any(lessThan(p,vec2(0)))||any(greaterThanEqual(p,vec2(1))))return;"
 "imageStore(occupied,ivec2(p*scale),uvec4(1));}");
 return !!receiverProgram;
}
static int receiversStart(GLuint depth){
 if(!depth||!receiverInit()||sunMap.size>4096||!sunMap.ready||casters.frame!=g_frame||(!casters.n&&!getenv("OR2_VALIDATE_MAP")))return 0;
 GLint rate,b0,b1,sampler,tex;
 glGetIntegeri_v(GL_IMAGE_BINDING_NAME,0,&b0);glGetIntegeri_v(GL_IMAGE_BINDING_NAME,1,&b1);
 glGetIntegerv(GL_SHADING_RATE_IMAGE_BINDING_NV,&rate);
 if(rate||b0||b1||glIsEnabled(GL_SHADING_RATE_IMAGE_NV))return 0;
 glGetIntegeri_v(GL_SAMPLER_BINDING,0,&sampler);
 glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex);
 unsigned zero=0;int tiles=sunMap.size/16;
 glMemoryBarrier(GL_TEXTURE_UPDATE_BARRIER_BIT);
 glClearTexImage(softTiles.grid,0,GL_RED_INTEGER,GL_UNSIGNED_BYTE,&zero);
 glBindTexture(GL_TEXTURE_2D,depth);glBindSampler(0,coastNearest);
 glBindImageTexture(1,softTiles.grid,0,GL_FALSE,0,GL_WRITE_ONLY,GL_R8UI);
 glUseProgram(receiverProgram);glUniform1f(0,(float)tiles);glUniform1f(1,sceneNear());
 glDispatchCompute((or2_w+15)/16,(or2_h+15)/16,1);
 glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
 glBindTexture(GL_TEXTURE_2D,tex);glBindSampler(0,sampler);
 glBindImageTexture(0,softTiles.mask,0,GL_FALSE,0,GL_WRITE_ONLY,GL_R8UI);
 glBindImageTexture(1,softTiles.grid,0,GL_FALSE,0,GL_READ_ONLY,GL_R8UI);
 glUseProgram(softTiles.dilate);glUniform2i(0,tiles-1,tiles-1);glUniform1i(1,casters.n?3:1);
 glDispatchCompute(tiles/16,tiles/16,1);
 glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT);
 glShadingRateImageBarrierNV(GL_TRUE);
 glBindImageTexture(0,0,0,GL_FALSE,0,GL_READ_ONLY,GL_R8UI);
 glBindImageTexture(1,0,0,GL_FALSE,0,GL_READ_ONLY,GL_R8UI);
 glUseProgram(0);
 const GLenum pal[]={GL_SHADING_RATE_NO_INVOCATIONS_NV,GL_SHADING_RATE_1_INVOCATION_PER_PIXEL_NV};
 for(int i=0;i<2;i++)glGetShadingRateImagePaletteNV(0,i,&softTiles.oldRate[i]);
 glShadingRateImagePaletteNV(0,0,2,pal);
 glBindShadingRateImageNV(softTiles.mask);glEnable(GL_SHADING_RATE_IMAGE_NV);
 return 1;
}
static void receiversEnd(void){
 glDisable(GL_SHADING_RATE_IMAGE_NV);glBindShadingRateImageNV(0);
 glShadingRateImagePaletteNV(0,0,2,softTiles.oldRate);
}
static void queryReceiverMask(unsigned char *dst){glGetTextureImage(softTiles.mask,0,GL_RED_INTEGER,GL_UNSIGNED_BYTE,65536,dst);}
