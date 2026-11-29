#include "renderer.h"
#include <android/log.h>
#include <cstring>
#include <cmath>
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"BTD-VR",__VA_ARGS__)
static const char* VS="#version 300 es\nlayout(location=0) in vec3 p; uniform mat4 m; void main(){gl_Position=m*vec4(p,1.0);}";
static const char* FS="#version 300 es\nprecision mediump float; uniform vec4 c; out vec4 o; void main(){o=c;}";
static GLuint shader(GLenum t,const char* src){GLuint s=glCreateShader(t);glShaderSource(s,1,&src,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char b[1024];glGetShaderInfoLog(s,sizeof(b),nullptr,b);LOGE("shader compile: %s",b);glDeleteShader(s);return 0;}return s;}
static XrPosef poseIdentity(){XrPosef p{};p.orientation.w=1;return p;}
static void mul(const float a[16],const float b[16],float o[16]){for(int c=0;c<4;c++)for(int r=0;r<4;r++){o[c*4+r]=0;for(int k=0;k<4;k++)o[c*4+r]+=a[k*4+r]*b[c*4+k];}}
static void proj(const XrFovf& f,float n,float z,float m[16]){float l=tanf(f.angleLeft),r=tanf(f.angleRight),d=tanf(f.angleDown),u=tanf(f.angleUp);memset(m,0,64);m[0]=2/(r-l);m[5]=2/(u-d);m[8]=(r+l)/(r-l);m[9]=(u+d)/(u-d);m[10]=-(z+n)/(z-n);m[11]=-1;m[14]=-2*z*n/(z-n);}
static void view(const XrPosef& p,float m[16]){float x=-p.orientation.x,y=-p.orientation.y,z=-p.orientation.z,w=p.orientation.w;float rot[16]={1-2*(y*y+z*z),2*(x*y+w*z),2*(x*z-w*y),0,2*(x*y-w*z),1-2*(x*x+z*z),2*(y*z+w*x),0,2*(x*z+w*y),2*(y*z-w*x),1-2*(x*x+y*y),0,0,0,0,1};float t[16]={1,0,0,0,0,1,0,0,0,0,1,0,-p.position.x,-p.position.y,-p.position.z,1};mul(rot,t,m);}
BtdVrRenderer::BtdVrRenderer(android_app* a):app_(a){}
BtdVrRenderer::~BtdVrRenderer(){Shutdown();}
bool BtdVrRenderer::InitEgl(){
 display_=eglGetDisplay(EGL_DEFAULT_DISPLAY);if(display_==EGL_NO_DISPLAY||!eglInitialize(display_,nullptr,nullptr))return false;
 const EGLint ca[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};EGLint n=0;if(!eglChooseConfig(display_,ca,&config_,1,&n)||!n)return false;
 const EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};context_=eglCreateContext(display_,config_,EGL_NO_CONTEXT,ctx);const EGLint pa[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};EGLSurface s=eglCreatePbufferSurface(display_,config_,pa);return context_!=EGL_NO_CONTEXT&&s!=EGL_NO_SURFACE&&eglMakeCurrent(display_,s,s,context_);
}
bool BtdVrRenderer::Initialize(){
 if(!InitEgl()||!InitOpenXr())return false;GLuint a=shader(GL_VERTEX_SHADER,VS),b=shader(GL_FRAGMENT_SHADER,FS);if(!a||!b)return false;program_=glCreateProgram();glAttachShader(program_,a);glAttachShader(program_,b);glLinkProgram(program_);glDeleteShader(a);glDeleteShader(b);GLint ok=0;glGetProgramiv(program_,GL_LINK_STATUS,&ok);if(!ok)return false;mvpLocation_=glGetUniformLocation(program_,"m");colorLocation_=glGetUniformLocation(program_,"c");glGenFramebuffers(1,&framebuffer_);glEnable(GL_DEPTH_TEST);if(!CreateGeometry())return false;return CreateSwapchains();
}
bool BtdVrRenderer::InitOpenXr(){
 PFN_xrInitializeLoaderKHR init=nullptr;xrGetInstanceProcAddr(XR_NULL_HANDLE,"xrInitializeLoaderKHR",(PFN_xrVoidFunction*)&init);if(init){XrLoaderInitInfoAndroidKHR li{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};li.applicationVM=app_->activity->vm;li.applicationContext=app_->activity->clazz;if(XR_FAILED(init((XrLoaderInitInfoBaseHeaderKHR*)&li)))return false;}
 XrInstanceCreateInfoAndroidKHR ai{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};ai.applicationVM=app_->activity->vm;ai.applicationActivity=app_->activity->clazz;const char* ex[]={XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME};
 XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};ci.next=&ai;strncpy(ci.applicationInfo.applicationName,"BTD-VR",XR_MAX_APPLICATION_NAME_SIZE-1);ci.applicationInfo.applicationVersion=3;strncpy(ci.applicationInfo.engineName,"BTD-VR Native",XR_MAX_ENGINE_NAME_SIZE-1);ci.applicationInfo.engineVersion=1;ci.applicationInfo.apiVersion=XR_CURRENT_API_VERSION;ci.enabledExtensionCount=2;ci.enabledExtensionNames=ex;if(XR_FAILED(xrCreateInstance(&ci,&instance_)))return false;
 XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};si.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;if(XR_FAILED(xrGetSystem(instance_,&si,&systemId_)))return false;
 XrGraphicsRequirementsOpenGLESKHR gr{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};PFN_xrGetOpenGLESGraphicsRequirementsKHR getGraphicsRequirements=nullptr;if(XR_FAILED(xrGetInstanceProcAddr(instance_,"xrGetOpenGLESGraphicsRequirementsKHR",reinterpret_cast<PFN_xrVoidFunction*>(&getGraphicsRequirements)))||!getGraphicsRequirements||XR_FAILED(getGraphicsRequirements(instance_,systemId_,&gr)))return false;
 XrGraphicsBindingOpenGLESAndroidKHR gb{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};gb.display=display_;gb.config=config_;gb.context=context_;XrSessionCreateInfo sc{XR_TYPE_SESSION_CREATE_INFO};sc.next=&gb;sc.systemId=systemId_;if(XR_FAILED(xrCreateSession(instance_,&sc,&session_)))return false;
 XrReferenceSpaceCreateInfo sp{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};sp.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;sp.poseInReferenceSpace=poseIdentity();if(XR_FAILED(xrCreateReferenceSpace(session_,&sp,&appSpace_)))return false;
 uint32_t n=0;if(XR_FAILED(xrEnumerateViewConfigurationViews(instance_,systemId_,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,0,&n,nullptr))||n!=2)return false;configViews_.resize(n);for(auto& v:configViews_)v={XR_TYPE_VIEW_CONFIGURATION_VIEW};if(XR_FAILED(xrEnumerateViewConfigurationViews(instance_,systemId_,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,n,&n,configViews_.data())))return false;views_.resize(n);for(auto& v:views_)v={XR_TYPE_VIEW};return true;
}
bool BtdVrRenderer::CreateSwapchains(){
 uint32_t n=0;if(XR_FAILED(xrEnumerateSwapchainFormats(session_,0,&n,nullptr)))return false;std::vector<int64_t> fs(n);xrEnumerateSwapchainFormats(session_,n,&n,fs.data());int64_t fmt=0;for(auto f:fs)if(f==GL_RGBA8){fmt=f;break;}if(!fmt)return false;
 for(const auto& v:configViews_){XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};ci.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;ci.format=fmt;ci.sampleCount=v.recommendedSwapchainSampleCount;ci.width=v.recommendedImageRectWidth;ci.height=v.recommendedImageRectHeight;ci.faceCount=1;ci.arraySize=1;ci.mipCount=1;XrSwapchain s=XR_NULL_HANDLE;if(XR_FAILED(xrCreateSwapchain(session_,&ci,&s)))return false;swapchains_.push_back(s);uint32_t c=0;xrEnumerateSwapchainImages(s,0,&c,nullptr);swapchainImages_.emplace_back(c);for(auto& im:swapchainImages_.back())im={XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR};if(XR_FAILED(xrEnumerateSwapchainImages(s,c,&c,(XrSwapchainImageBaseHeader*)swapchainImages_.back().data())))return false;}return true;
}
void BtdVrRenderer::PollEvents(bool* quit){XrEventDataBuffer e{XR_TYPE_EVENT_DATA_BUFFER};while(xrPollEvent(instance_,&e)==XR_SUCCESS){if(e.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){auto* s=(XrEventDataSessionStateChanged*)&e;if(s->session!=session_)continue;if(s->state==XR_SESSION_STATE_READY&&!sessionRunning_){XrSessionBeginInfo b{XR_TYPE_SESSION_BEGIN_INFO};b.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;if(XR_SUCCEEDED(xrBeginSession(session_,&b)))sessionRunning_=true;}else if(s->state==XR_SESSION_STATE_STOPPING&&sessionRunning_){xrEndSession(session_);sessionRunning_=false;}else if(s->state==XR_SESSION_STATE_EXITING||s->state==XR_SESSION_STATE_LOSS_PENDING)*quit=true;}e={XR_TYPE_EVENT_DATA_BUFFER};}}

bool BtdVrRenderer::CreateGeometry(){
 const float cubeVerts[]={-1,-1,-1,1,-1,-1,1,1,-1,-1,1,-1,-1,-1,1,1,-1,1,1,1,1,-1,1,1};
 const uint16_t cubeIds[]={0,1,2,0,2,3,4,6,5,4,7,6,0,4,5,0,5,1,3,2,6,3,6,7,1,5,6,1,6,2,0,3,7,0,7,4};
 auto upload=[&](GLuint& vao,GLuint& vbo,GLuint& ebo,const std::vector<float>& verts,const std::vector<uint16_t>& ids){
  glGenVertexArrays(1,&vao);glGenBuffers(1,&vbo);glGenBuffers(1,&ebo);
  glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
  glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(float),verts.data(),GL_STATIC_DRAW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER,ids.size()*sizeof(uint16_t),ids.data(),GL_STATIC_DRAW);
  glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),nullptr);
 };
 std::vector<float> cv(cubeVerts,cubeVerts+24);std::vector<uint16_t> ci(cubeIds,cubeIds+36);
 upload(cubeVao_,cubeVbo_,cubeEbo_,cv,ci);
 std::vector<float> sv;std::vector<uint16_t> si;
 const int rings=10,sectors=16;
 for(int y=0;y<=rings;y++){
  float phi=3.14159265f*float(y)/float(rings), sy=cosf(phi), rr=sinf(phi);
  for(int x=0;x<=sectors;x++){
   float theta=6.2831853f*float(x)/float(sectors);
   sv.push_back(rr*cosf(theta));sv.push_back(sy);sv.push_back(rr*sinf(theta));
  }
 }
 for(int y=0;y<rings;y++)for(int x=0;x<sectors;x++){
  uint16_t a0=uint16_t(y*(sectors+1)+x),b0=uint16_t(a0+sectors+1);
  si.insert(si.end(),{a0,b0,uint16_t(a0+1),uint16_t(a0+1),b0,uint16_t(b0+1)});
 }
 sphereIndexCount_=static_cast<GLsizei>(si.size());upload(sphereVao_,sphereVbo_,sphereEbo_,sv,si);
 std::vector<float> cyl;std::vector<uint16_t> cidx;const int sides=16;
 for(int i=0;i<=sides;i++){
  float a=6.2831853f*float(i)/float(sides),x=cosf(a),z=sinf(a);
  cyl.insert(cyl.end(),{x,-1,z,x,1,z});
 }
 for(int i=0;i<sides;i++){
  uint16_t b=uint16_t(i*2),t=uint16_t(b+1),bn=uint16_t(b+2),tn=uint16_t(b+3);
  cidx.insert(cidx.end(),{b,t,bn,bn,t,tn});
 }
 uint16_t bottom=static_cast<uint16_t>(cyl.size()/3);cyl.insert(cyl.end(),{0,-1,0});
 uint16_t top=static_cast<uint16_t>(cyl.size()/3);cyl.insert(cyl.end(),{0,1,0});
 for(int i=0;i<sides;i++){
  uint16_t b=uint16_t(i*2),t=uint16_t(b+1),bn=uint16_t(b+2),tn=uint16_t(b+3);
  cidx.insert(cidx.end(),{bottom,bn,b,top,t,tn});
 }
 cylinderIndexCount_=static_cast<GLsizei>(cidx.size());upload(cylinderVao_,cylinderVbo_,cylinderEbo_,cyl,cidx);
 glGenVertexArrays(1,&textVao_);glGenBuffers(1,&textVbo_);
 glBindVertexArray(textVao_);glBindBuffer(GL_ARRAY_BUFFER,textVbo_);
 glBufferData(GL_ARRAY_BUFFER,0,nullptr,GL_DYNAMIC_DRAW);
 glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),nullptr);
 glBindVertexArray(0);return glGetError()==GL_NO_ERROR;
}
static uint16_t glyphPattern(char c){
#define GLYPH(a,b,c1,d,e) uint16_t(((a)<<12)|((b)<<9)|((c1)<<6)|((d)<<3)|(e))
 switch(c){
 case 'A':return GLYPH(2,5,7,5,5);case 'B':return GLYPH(6,5,6,5,6);
 case 'C':return GLYPH(3,4,4,4,3);case 'D':return GLYPH(6,5,5,5,6);
 case 'E':return GLYPH(7,4,6,4,7);case 'F':return GLYPH(7,4,6,4,4);
 case 'G':return GLYPH(3,4,5,5,3);case 'H':return GLYPH(5,5,7,5,5);
 case 'I':return GLYPH(7,2,2,2,7);case 'J':return GLYPH(1,1,1,5,2);
 case 'K':return GLYPH(5,5,6,5,5);case 'L':return GLYPH(4,4,4,4,7);
 case 'M':return GLYPH(5,7,7,5,5);case 'N':return GLYPH(5,7,7,7,5);
 case 'O':return GLYPH(2,5,5,5,2);case 'P':return GLYPH(6,5,6,4,4);
 case 'Q':return GLYPH(2,5,5,7,3);case 'R':return GLYPH(6,5,6,5,5);
 case 'S':return GLYPH(3,4,2,1,6);case 'T':return GLYPH(7,2,2,2,2);
 case 'U':return GLYPH(5,5,5,5,7);case 'V':return GLYPH(5,5,5,5,2);
 case 'W':return GLYPH(5,5,7,7,5);case 'X':return GLYPH(5,5,2,5,5);
 case 'Y':return GLYPH(5,5,2,2,2);case 'Z':return GLYPH(7,1,2,4,7);
 case '-':return GLYPH(0,0,7,0,0);case '0':return GLYPH(7,5,5,5,7);
 case '1':return GLYPH(2,6,2,2,7);case '2':return GLYPH(6,1,2,4,7);
 case '3':return GLYPH(6,1,2,1,6);case '4':return GLYPH(5,5,7,1,1);
 case '5':return GLYPH(7,4,6,1,6);case '6':return GLYPH(3,4,6,5,2);
 case '7':return GLYPH(7,1,2,2,2);case '8':return GLYPH(2,5,2,5,2);
 case '9':return GLYPH(2,5,3,1,6);default:return 0;
 }
#undef GLYPH
}

void BtdVrRenderer::DrawEye(uint32_t eye,const XrView& v){
 uint32_t ix=0;XrSwapchainImageAcquireInfo ac{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
 if(XR_FAILED(xrAcquireSwapchainImage(swapchains_[eye],&ac,&ix)))return;
 XrSwapchainImageWaitInfo wa{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wa.timeout=XR_INFINITE_DURATION;
 if(XR_FAILED(xrWaitSwapchainImage(swapchains_[eye],&wa)))return;
 glBindFramebuffer(GL_FRAMEBUFFER,framebuffer_);
 glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,swapchainImages_[eye][ix].image,0);
 int w=configViews_[eye].recommendedImageRectWidth,h=configViews_[eye].recommendedImageRectHeight;
 glViewport(0,0,w,h);glClearColor(.025f,.045f,.10f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 float p[16],vm[16],vp[16];proj(v.fov,.05f,100,p);view(v.pose,vm);mul(p,vm,vp);
 glUseProgram(program_);
 auto mesh=[&](GLuint vao,GLsizei count,GLenum type,float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){
  float m[16]={sx,0,0,0,0,sy,0,0,0,0,sz,0,x,y,z,1},mv[16];mul(vp,m,mv);
  glUniformMatrix4fv(mvpLocation_,1,GL_FALSE,mv);glUniform4f(colorLocation_,r,g,b,1);
  glBindVertexArray(vao);glDrawElements(type,count,GL_UNSIGNED_SHORT,nullptr);
 };
 auto box=[&](float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){mesh(cubeVao_,36,GL_TRIANGLES,x,y,z,sx,sy,sz,r,g,b);};
 auto ball=[&](float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){mesh(sphereVao_,sphereIndexCount_,GL_TRIANGLES,x,y,z,sx,sy,sz,r,g,b);};
 auto tube=[&](float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){mesh(cylinderVao_,cylinderIndexCount_,GL_TRIANGLES,x,y,z,sx,sy,sz,r,g,b);};
 // A raised grassy tabletop with a winding sandy route.
 box(0,-1.13f,-5.1f,5.0f,.16f,4.9f,.12f,.34f,.14f);
 box(0,-1.30f,-5.1f,5.2f,.10f,5.1f,.28f,.16f,.08f);
 const float road[11][5]={
  {-2.9f,-.91f,-5.7f,1.25f,.32f},{-1.35f,-.91f,-4.55f,.32f,.9f},
  {-.15f,-.91f,-3.55f,.95f,.32f},{.95f,-.91f,-4.55f,.32f,.9f},
  {-.05f,-.91f,-5.55f,.95f,.32f},{-1.15f,-.91f,-6.55f,.32f,.9f},
  {-2.25f,-.91f,-7.55f,.95f,.32f},{-3.25f,-.91f,-6.55f,.32f,.9f},
  {-2.25f,-.91f,-5.55f,.65f,.28f},{1.95f,-.91f,-3.55f,.65f,.32f},
  {2.65f,-.91f,-4.55f,.32f,.95f}
 };
 for(const auto& s:road)box(s[0],s[1],s[2],s[3],.045f,s[4],.64f,.43f,.22f);
 // Decorative stones line the track.
 for(int i=0;i<18;i++){
  float x=-3.8f+float(i%6)*1.35f,z=-7.8f+float(i/6)*1.7f;
  ball(x,-.88f,z,.10f,.07f,.10f,.38f,.40f,.34f);
 }
 // Low-poly trees: tapered trunks and layered round canopies.
 const float trees[6][2]={{-4.0f,-3.2f},{-2.8f,-8.7f},{-.2f,-8.9f},{2.9f,-7.6f},{4.0f,-5.4f},{3.7f,-2.8f}};
 for(const auto& t:trees){
  tube(t[0],-.50f,t[1],.13f,.43f,.13f,.34f,.19f,.08f);
  ball(t[0],.12f,t[1],.48f,.52f,.48f,.10f,.39f,.14f);
  ball(t[0]-.18f,-.02f,t[1]+.08f,.30f,.34f,.30f,.13f,.48f,.17f);
 }
 // Monkey-style towers with round bodies, ears, faces and dark eyes.
 const float towers[3][2]={{-2.3f,-4.35f},{.35f,-6.9f},{2.55f,-6.45f}};
 for(int i=0;i<3;i++){
  float x=towers[i][0],z=towers[i][1];
  tube(x,-.78f,z,.32f,.16f,.32f,.35f,.20f,.09f);
  ball(x,-.43f,z,.25f,.34f,.23f,.66f,.35f,.14f);
  ball(x,-.12f,z,.28f,.28f,.25f,.76f,.48f,.23f);
  ball(x-.22f,-.08f,z,.12f,.13f,.12f,.61f,.30f,.14f);
  ball(x+.22f,-.08f,z,.12f,.13f,.12f,.61f,.30f,.14f);
  ball(x,-.21f,z+.22f,.15f,.10f,.08f,.91f,.72f,.48f);
  ball(x-.09f,-.09f,z+.225f,.035f,.045f,.025f,.04f,.04f,.05f);
  ball(x+.09f,-.09f,z+.225f,.035f,.045f,.025f,.04f,.04f,.05f);
 }
 // Bloons float along the road at different points in a slow moving parade.
 const float route[][2]={{-4.0f,-5.7f},{-1.8f,-5.7f},{-1.35f,-4.55f},{-.15f,-3.55f},{.95f,-4.55f},{-.05f,-5.55f},{-1.15f,-6.55f},{-2.25f,-7.55f},{-3.25f,-6.55f}};
 const int routeCount=9;
 for(int i=0;i<6;i++){
  float q=fmodf(visualTime_*.055f+float(i)*.14f,1.0f)*(routeCount-1);
  int seg=static_cast<int>(q);float blend=q-float(seg);
  float x=route[seg][0]+(route[seg+1][0]-route[seg][0])*blend;
  float z=route[seg][1]+(route[seg+1][1]-route[seg][1])*blend;
  const float colors[4][3]={{.92f,.12f,.16f},{.12f,.35f,.95f},{.96f,.78f,.10f},{.12f,.78f,.28f}};
  const float* c=colors[i%4];ball(x,-.55f,z,.16f,.20f,.16f,c[0],c[1],c[2]);
  tube(x,-.78f,z,.025f,.08f,.025f,.78f,.78f,.80f);
 }
 // Foreground menu panel with large readable pixel lettering.
 box(0,.30f,-2.45f,1.95f,1.05f,.07f,.035f,.065f,.15f);
 box(0,.98f,-2.36f,1.55f,.045f,.035f,.95f,.65f,.12f);
 box(0,.28f,-2.35f,1.30f,.18f,.035f,.12f,.48f,.84f);
 box(0,-.12f,-2.35f,1.30f,.18f,.035f,.13f,.62f,.31f);
 box(0,-.52f,-2.35f,1.30f,.18f,.035f,.72f,.31f,.18f);
 auto drawText=[&](const char* str,float cx,float cy,float z,float px,float r,float g,float b){
  std::vector<float> verts;size_t len=strlen(str);float total=(len?float(len*4-1):0)*px;float start=cx-total*.5f;
  for(size_t n=0;n<len;n++){
   char ch=str[n];if(ch>='a'&&ch<='z')ch=char(ch-'a'+'A');uint16_t pat=glyphPattern(ch);
   for(int row=0;row<5;row++)for(int col=0;col<3;col++){
    int shift=(4-row)*3+(2-col);if(((pat>>shift)&1u)==0)continue;
    float x0=start+float(n*4+col)*px,y0=cy+(2-row)*px;
    float l=x0-px*.42f,rr=x0+px*.42f,bot=y0-px*.42f,top=y0+px*.42f;
    verts.insert(verts.end(),{l,bot,z,rr,bot,z,rr,top,z,l,bot,z,rr,top,z,l,top,z});
   }
  }
  if(verts.empty())return;glBindVertexArray(textVao_);glBindBuffer(GL_ARRAY_BUFFER,textVbo_);
  glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(float),verts.data(),GL_DYNAMIC_DRAW);
  glUniformMatrix4fv(mvpLocation_,1,GL_FALSE,vp);glUniform4f(colorLocation_,r,g,b,1);
  glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(verts.size()/3));
 };
 drawText("BTD-VR",0,.72f,-2.265f,.060f,1.0f,.83f,.24f);
 drawText("TOWER DEFENSE",0,.47f,-2.265f,.026f,.73f,.84f,.96f);
 drawText("START GAME",0,.27f,-2.255f,.030f,1,1,1);
 drawText("MAP SELECT",0,-.13f,-2.255f,.030f,1,1,1);
 drawText("SETTINGS",0,-.53f,-2.255f,.030f,1,1,1);
 drawText("LOOK AROUND TO EXPLORE",0,-.88f,-2.265f,.020f,.75f,.82f,.92f);
 glBindFramebuffer(GL_FRAMEBUFFER,0);
 XrSwapchainImageReleaseInfo re{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};xrReleaseSwapchainImage(swapchains_[eye],&re);
}

void BtdVrRenderer::RenderFrame(){
 if(!sessionRunning_)return;XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};XrFrameState st{XR_TYPE_FRAME_STATE};if(XR_FAILED(xrWaitFrame(session_,&wi,&st)))return;visualTime_=float(st.predictedDisplayTime)*1.0e-9f;XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};xrBeginFrame(session_,&bi);
 XrViewState state{XR_TYPE_VIEW_STATE};XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};li.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;li.displayTime=st.predictedDisplayTime;li.space=appSpace_;uint32_t n=0;xrLocateViews(session_,&li,&state,(uint32_t)views_.size(),&n,views_.data());std::vector<XrCompositionLayerProjectionView> pv(n);for(auto& x:pv)x={XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW};
 if((state.viewStateFlags&XR_VIEW_STATE_POSITION_VALID_BIT)&&(state.viewStateFlags&XR_VIEW_STATE_ORIENTATION_VALID_BIT)){for(uint32_t i=0;i<n;i++){DrawEye(i,views_[i]);pv[i].pose=views_[i].pose;pv[i].fov=views_[i].fov;pv[i].subImage.swapchain=swapchains_[i];pv[i].subImage.imageRect={{0,0},{(int32_t)configViews_[i].recommendedImageRectWidth,(int32_t)configViews_[i].recommendedImageRectHeight}};}}
 XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};layer.space=appSpace_;layer.viewCount=n;layer.views=pv.data();const XrCompositionLayerBaseHeader* layers[]={(const XrCompositionLayerBaseHeader*)&layer};XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};ei.displayTime=st.predictedDisplayTime;ei.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;ei.layerCount=n?1:0;ei.layers=layers;xrEndFrame(session_,&ei);
}
void BtdVrRenderer::Shutdown(){if(sessionRunning_){xrEndSession(session_);sessionRunning_=false;}for(auto s:swapchains_)if(s)xrDestroySwapchain(s);if(appSpace_)xrDestroySpace(appSpace_);if(session_)xrDestroySession(session_);if(instance_)xrDestroyInstance(instance_);if(program_)glDeleteProgram(program_);if(framebuffer_)glDeleteFramebuffers(1,&framebuffer_);GLuint vaos[]={cubeVao_,sphereVao_,cylinderVao_,textVao_};glDeleteVertexArrays(4,vaos);GLuint bufs[]={cubeVbo_,cubeEbo_,sphereVbo_,sphereEbo_,cylinderVbo_,cylinderEbo_,textVbo_};glDeleteBuffers(7,bufs);if(display_!=EGL_NO_DISPLAY)eglTerminate(display_);}