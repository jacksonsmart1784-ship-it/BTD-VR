#include "renderer.h"
#include <android/log.h>
#include <cstring>
#include <string>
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
 XrGraphicsBindingOpenGLESAndroidKHR gb{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};gb.display=display_;gb.config=config_;gb.context=context_;XrSessionCreateInfo sc{XR_TYPE_SESSION_CREATE_INFO};sc.next=&gb;sc.systemId=systemId_;if(XR_FAILED(xrCreateSession(instance_,&sc,&session_))||!InitInput())return false;
 XrReferenceSpaceCreateInfo sp{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};sp.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;sp.poseInReferenceSpace=poseIdentity();if(XR_FAILED(xrCreateReferenceSpace(session_,&sp,&appSpace_)))return false;
 uint32_t n=0;if(XR_FAILED(xrEnumerateViewConfigurationViews(instance_,systemId_,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,0,&n,nullptr))||n!=2)return false;configViews_.resize(n);for(auto& v:configViews_)v={XR_TYPE_VIEW_CONFIGURATION_VIEW};if(XR_FAILED(xrEnumerateViewConfigurationViews(instance_,systemId_,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,n,&n,configViews_.data())))return false;views_.resize(n);for(auto& v:views_)v={XR_TYPE_VIEW};return true;
}

bool BtdVrRenderer::InitInput(){
 XrActionSetCreateInfo setInfo{XR_TYPE_ACTION_SET_CREATE_INFO};
 strncpy(setInfo.actionSetName,"gameplay",XR_MAX_ACTION_SET_NAME_SIZE-1);
 strncpy(setInfo.localizedActionSetName,"Gameplay",XR_MAX_LOCALIZED_ACTION_SET_NAME_SIZE-1);
 setInfo.priority=0;
 if(XR_FAILED(xrCreateActionSet(instance_,&setInfo,&actionSet_)))return false;
 if(XR_FAILED(xrStringToPath(instance_,"/user/hand/left",&handPaths_[0]))||
    XR_FAILED(xrStringToPath(instance_,"/user/hand/right",&handPaths_[1])))return false;
 XrActionCreateInfo poseInfo{XR_TYPE_ACTION_CREATE_INFO};
 strncpy(poseInfo.actionName,"aim_pose",XR_MAX_ACTION_NAME_SIZE-1);
 strncpy(poseInfo.localizedActionName,"Controller Aim",XR_MAX_LOCALIZED_ACTION_NAME_SIZE-1);
 poseInfo.actionType=XR_ACTION_TYPE_POSE_INPUT;poseInfo.countSubactionPaths=2;poseInfo.subactionPaths=handPaths_;
 if(XR_FAILED(xrCreateAction(actionSet_,&poseInfo,&aimPoseAction_)))return false;
 XrActionCreateInfo gripInfo{XR_TYPE_ACTION_CREATE_INFO};
 strncpy(gripInfo.actionName,"grip_pose",XR_MAX_ACTION_NAME_SIZE-1);
 strncpy(gripInfo.localizedActionName,"Hand Grip Pose",XR_MAX_LOCALIZED_ACTION_NAME_SIZE-1);
 gripInfo.actionType=XR_ACTION_TYPE_POSE_INPUT;gripInfo.countSubactionPaths=2;gripInfo.subactionPaths=handPaths_;
 if(XR_FAILED(xrCreateAction(actionSet_,&gripInfo,&gripPoseAction_)))return false;
 XrActionCreateInfo triggerInfo{XR_TYPE_ACTION_CREATE_INFO};
 strncpy(triggerInfo.actionName,"select",XR_MAX_ACTION_NAME_SIZE-1);
 strncpy(triggerInfo.localizedActionName,"Select",XR_MAX_LOCALIZED_ACTION_NAME_SIZE-1);
 triggerInfo.actionType=XR_ACTION_TYPE_FLOAT_INPUT;triggerInfo.countSubactionPaths=2;triggerInfo.subactionPaths=handPaths_;
 if(XR_FAILED(xrCreateAction(actionSet_,&triggerInfo,&triggerAction_)))return false;
 XrPath aimPaths[2]{},gripPaths[2]{},triggerPaths[2]{},profile{};
 if(XR_FAILED(xrStringToPath(instance_,"/user/hand/left/input/aim/pose",&aimPaths[0]))||
    XR_FAILED(xrStringToPath(instance_,"/user/hand/right/input/aim/pose",&aimPaths[1]))||
    XR_FAILED(xrStringToPath(instance_,"/user/hand/left/input/grip/pose",&gripPaths[0]))||
    XR_FAILED(xrStringToPath(instance_,"/user/hand/right/input/grip/pose",&gripPaths[1]))||
    XR_FAILED(xrStringToPath(instance_,"/user/hand/left/input/trigger/value",&triggerPaths[0]))||
    XR_FAILED(xrStringToPath(instance_,"/user/hand/right/input/trigger/value",&triggerPaths[1]))||
    XR_FAILED(xrStringToPath(instance_,"/interaction_profiles/oculus/touch_controller",&profile)))return false;
 XrActionSuggestedBinding bindings[]={{aimPoseAction_,aimPaths[0]},{aimPoseAction_,aimPaths[1]},
  {gripPoseAction_,gripPaths[0]},{gripPoseAction_,gripPaths[1]},
  {triggerAction_,triggerPaths[0]},{triggerAction_,triggerPaths[1]}};
 XrInteractionProfileSuggestedBinding suggested{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
 suggested.interactionProfile=profile;suggested.countSuggestedBindings=6;suggested.suggestedBindings=bindings;
 XrResult bindResult=xrSuggestInteractionProfileBindings(instance_,&suggested);
 if(XR_FAILED(bindResult))LOGE("Touch controller bindings unavailable: %d",bindResult);
 for(int i=0;i<2;i++){
  XrActionSpaceCreateInfo spaceInfo{XR_TYPE_ACTION_SPACE_CREATE_INFO};
  spaceInfo.action=aimPoseAction_;spaceInfo.subactionPath=handPaths_[i];spaceInfo.poseInActionSpace=poseIdentity();
  if(XR_FAILED(xrCreateActionSpace(session_,&spaceInfo,&handAimSpaces_[i])))return false;
  spaceInfo.action=gripPoseAction_;
  if(XR_FAILED(xrCreateActionSpace(session_,&spaceInfo,&handGripSpaces_[i])))return false;
 }
 XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
 attach.countActionSets=1;attach.actionSets=&actionSet_;
 if(XR_FAILED(xrAttachSessionActionSets(session_,&attach)))return false;
 return true;
}
static XrVector3f rotateByQuaternion(const XrQuaternionf& q,const XrVector3f& v){
 const float tx=2.0f*(q.y*v.z-q.z*v.y),ty=2.0f*(q.z*v.x-q.x*v.z),tz=2.0f*(q.x*v.y-q.y*v.x);
 return {v.x+q.w*tx+(q.y*tz-q.z*ty),v.y+q.w*ty+(q.z*tx-q.x*tz),v.z+q.w*tz+(q.x*ty-q.y*tx)};
}
int BtdVrRenderer::MenuButtonAt(const XrPosef& pose) const{
 XrVector3f forward=rotateByQuaternion(pose.orientation,{0,0,-1});
 if(forward.z>=-0.001f)return -1;
 const float t=(-2.255f-pose.position.z)/forward.z;
 if(t<=0.0f)return -1;
 const float x=pose.position.x+forward.x*t,y=pose.position.y+forward.y*t;
 if(x < -1.34f || x > 1.34f)return -1;
 if(menuPage_==MenuPage::Playing)return -1;
 const float rows[3]={.28f,-.12f,-.52f};
 for(int i=0;i<3;i++)if(fabsf(y-rows[i])<=.19f)return i;
 return -1;
}
int BtdVrRenderer::WristButtonAt(const XrPosef& aimPose) const{
 if(!handGripActive_[0])return -1;
 const XrPosef& wrist=handGripPoses_[0];
 XrQuaternionf inv{-wrist.orientation.x,-wrist.orientation.y,-wrist.orientation.z,wrist.orientation.w};
 XrVector3f delta{aimPose.position.x-wrist.position.x,aimPose.position.y-wrist.position.y,aimPose.position.z-wrist.position.z};
 XrVector3f origin=rotateByQuaternion(inv,delta);
 XrVector3f dir=rotateByQuaternion(inv,rotateByQuaternion(aimPose.orientation,{0,0,-1}));
 if(fabsf(dir.z)<.001f)return -1;
 const float t=(-.185f-origin.z)/dir.z;if(t<=0)return -1;
 const float x=origin.x+dir.x*t,y=origin.y+dir.y*t;
 if(x<-.06f||x>.30f)return -1;
 const float rows[3]={.17f,.03f,-.10f};
 for(int i=0;i<3;i++)if(fabsf(y-rows[i])<.055f)return i;
 return -1;
}
void BtdVrRenderer::ActivateMenuButton(int button){
 if(button<0)return;
 switch(menuPage_){
  case MenuPage::Main:
   if(button==0)StartGame();
   else if(button==1)menuPage_=MenuPage::MapSelect;
   else if(button==2)menuPage_=MenuPage::Settings;
   break;
  case MenuPage::MapSelect:
   if(button==0){selectedMap_=0;menuPage_=MenuPage::Main;}
   else if(button==1){selectedMap_=1;menuPage_=MenuPage::Main;}
   else if(button==2)menuPage_=MenuPage::Main;
   break;
  case MenuPage::Settings:
   if(button==0)balloonMotion_=!balloonMotion_;
   else if(button==1)balloonSlow_=!balloonSlow_;
   else if(button==2)menuPage_=MenuPage::Main;
   break;
  case MenuPage::Playing:
   if(button==0)placingMonkey_=true;
   else if(button==1)StartWave();
   else if(button==2)StartGame();
   break;
 }
 hoveredButton_=-1;
}
void BtdVrRenderer::UpdateInput(XrTime predictedTime){
 hoveredButton_=-1;hoveredWristButton_=-1;
 XrActiveActionSet active{actionSet_,XR_NULL_PATH};
 XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};sync.countActiveActionSets=1;sync.activeActionSets=&active;
 if(XR_FAILED(xrSyncActions(session_,&sync)))return;
 for(int i=0;i<2;i++){
  XrActionStatePose poseState{XR_TYPE_ACTION_STATE_POSE};
  XrActionStateGetInfo poseGet{XR_TYPE_ACTION_STATE_GET_INFO};poseGet.action=aimPoseAction_;poseGet.subactionPath=handPaths_[i];
  bool poseValid=XR_SUCCEEDED(xrGetActionStatePose(session_,&poseGet,&poseState))&&poseState.isActive;
  if(poseValid){
   XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
   if(XR_SUCCEEDED(xrLocateSpace(handAimSpaces_[i],appSpace_,predictedTime,&loc))&&
      (loc.locationFlags&XR_SPACE_LOCATION_POSITION_VALID_BIT)&&
      (loc.locationFlags&XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)){
    handAimPoses_[i]=loc.pose;handAimActive_[i]=true;
    int hit=MenuButtonAt(handAimPoses_[i]);if(hit>=0)hoveredButton_=hit;
    int wristHit=WristButtonAt(handAimPoses_[i]);if(wristHit>=0)hoveredWristButton_=wristHit;
   }else handAimActive_[i]=false;
  }else handAimActive_[i]=false;
  XrActionStateFloat trigger{XR_TYPE_ACTION_STATE_FLOAT};
  XrActionStateGetInfo triggerGet{XR_TYPE_ACTION_STATE_GET_INFO};triggerGet.action=triggerAction_;triggerGet.subactionPath=handPaths_[i];
  bool down=XR_SUCCEEDED(xrGetActionStateFloat(session_,&triggerGet,&trigger))&&trigger.isActive&&trigger.currentState>0.72f;
  if(down&&!triggerWasDown_[i]&&handAimActive_[i]){
   if(menuPage_==MenuPage::Playing){
    int wristHit=WristButtonAt(handAimPoses_[i]);
    if(wristHit>=0)ActivateMenuButton(wristHit);
    else if(placingMonkey_){
     XrVector3f dir=rotateByQuaternion(handAimPoses_[i].orientation,{0,0,-1});
     if(dir.y<-.10f){
      float t=(-1.40f-handAimPoses_[i].position.y)/dir.y;
      if(t>0.0f){
       float wx=handAimPoses_[i].position.x+dir.x*t;
       float wz=handAimPoses_[i].position.z+dir.z*t;
       float siteZ=-(wz+7.0f);PlaceMonkey(wx,siteZ);
      }
     }
    }
   }else{
    int hit=MenuButtonAt(handAimPoses_[i]);if(hit>=0)ActivateMenuButton(hit);
   }
  }
  triggerWasDown_[i]=down;
  XrActionStatePose gripState{XR_TYPE_ACTION_STATE_POSE};
  XrActionStateGetInfo gripGet{XR_TYPE_ACTION_STATE_GET_INFO};gripGet.action=gripPoseAction_;gripGet.subactionPath=handPaths_[i];
  bool gripValid=XR_SUCCEEDED(xrGetActionStatePose(session_,&gripGet,&gripState))&&gripState.isActive;
  if(gripValid){
   XrSpaceLocation gripLoc{XR_TYPE_SPACE_LOCATION};
   if(XR_SUCCEEDED(xrLocateSpace(handGripSpaces_[i],appSpace_,predictedTime,&gripLoc))&&
      (gripLoc.locationFlags&XR_SPACE_LOCATION_POSITION_VALID_BIT)&&
      (gripLoc.locationFlags&XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)){
    handGripPoses_[i]=gripLoc.pose;handGripActive_[i]=true;
   }else handGripActive_[i]=false;
  }else handGripActive_[i]=false;
 }
}

// Same winding path layout as the BTD-VR website.
static const float kRoute[13][2]={
 {-5.0f,-3.0f},{-2.0f,-3.0f},{-2.0f,-1.5f},{-2.0f,0.0f},
 {-.4f,0.0f},{1.2f,0.0f},{1.2f,1.5f},{1.2f,3.0f},
 {2.6f,3.0f},{4.0f,3.0f},{4.0f,1.5f},{4.0f,0.0f},{5.5f,0.0f}
};
static void routePosition(float progress,float& x,float& z){
 float q=fmaxf(0.0f,fminf(.9999f,progress))*12.0f;
 int seg=static_cast<int>(q);float t=q-float(seg),t2=t*t,t3=t2*t;
 int i0=seg>0?seg-1:seg,i1=seg,i2=seg+1,i3=seg+2<13?seg+2:seg+1;
 auto catmull=[&](int axis){
  float p0=kRoute[i0][axis],p1=kRoute[i1][axis],p2=kRoute[i2][axis],p3=kRoute[i3][axis];
  return .5f*((2*p1)+(-p0+p2)*t+(2*p0-5*p1+4*p2-p3)*t2+(-p0+3*p1-3*p2+p3)*t3);
 };
 x=catmull(0);z=catmull(1);
}
void BtdVrRenderer::StartGame(){
 menuPage_=MenuPage::Playing;gameOver_=false;wave_=0;lives_=20;cash_=650;
 waveSpawned_=0;waveTotal_=0;waveSpawnTimer_=0;betweenWavesTimer_=0;waveRunning_=false;
 placingMonkey_=false;hoveredWristButton_=-1;monkeys_.clear();bloons_.clear();darts_.clear();
}
void BtdVrRenderer::StartWave(){
 if(menuPage_!=MenuPage::Playing||gameOver_||waveRunning_)return;
 wave_++;waveTotal_=5+static_cast<int>(wave_)*2;waveSpawned_=0;
 waveSpawnTimer_=.2f;betweenWavesTimer_=0;waveRunning_=true;placingMonkey_=false;
}
void BtdVrRenderer::PlaceMonkey(float x,float z){
 if(cash_<150||fabsf(x)>7.2f||fabsf(z)>5.2f)return;
 for(const auto& m:monkeys_){float dx=x-m.x,dz=z-m.z;if(dx*dx+dz*dz<1.0f)return;}
 float nearest=1000.0f;
 for(int i=0;i<=120;i++){
  float px,pz;routePosition(float(i)/120.0f,px,pz);
  float dx=x-px,dz=z-pz;nearest=fminf(nearest,dx*dx+dz*dz);
 }
 if(nearest<.72f*.72f)return;
 monkeys_.push_back({x,z,0.0f});cash_-=150;placingMonkey_=false;
}
void BtdVrRenderer::UpdateGame(float dt){
 if(menuPage_!=MenuPage::Playing||gameOver_||!waveRunning_)return;
 dt=fmaxf(0.0f,fminf(dt,.05f));
 if(waveSpawned_<waveTotal_){
  waveSpawnTimer_-=dt;
  if(waveSpawnTimer_<=0.0f){
   Bloon b{};b.progress=0.0f;b.hp=1+static_cast<int>((wave_-1)/4);
   b.color=static_cast<int>((waveSpawned_+wave_)%4);
   b.speed=.12f+fminf(.05f,float(wave_-1)*.004f);
   bloons_.push_back(b);waveSpawned_++;waveSpawnTimer_=.65f;
  }
 }
 for(auto& b:bloons_)b.progress+=b.speed*dt;
 for(size_t i=0;i<bloons_.size();){
  if(bloons_[i].progress>=1.0f){lives_--;bloons_.erase(bloons_.begin()+static_cast<long>(i));}
  else ++i;
 }
 for(auto& m:monkeys_){
  m.cool-=dt;if(m.cool>0)continue;
  int target=-1;float best=4.5f;
  for(size_t i=0;i<bloons_.size();i++){
   float bx,bz;routePosition(bloons_[i].progress,bx,bz);
   float dx=bx-m.x,dz=bz-m.z,d=sqrtf(dx*dx+dz*dz);
   if(d<best){best=d;target=static_cast<int>(i);}
  }
  if(target>=0){
   float bx,bz;routePosition(bloons_[target].progress,bx,bz);
   darts_.push_back({m.x,.85f,m.z,bx,.55f,bz,.22f});
   bloons_[target].hp--;m.cool=.65f;
   if(bloons_[target].hp<=0){cash_+=10;bloons_.erase(bloons_.begin()+target);}
  }
 }
 for(size_t i=0;i<darts_.size();){
  darts_[i].remaining-=dt;
  if(darts_[i].remaining<=0)darts_.erase(darts_.begin()+static_cast<long>(i));
  else ++i;
 }
 if(lives_<=0){lives_=0;gameOver_=true;waveRunning_=false;return;}
 if(waveSpawned_>=waveTotal_&&bloons_.empty()){
  waveRunning_=false;cash_+=35;betweenWavesTimer_=0;
 }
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
static uint64_t glyphPattern(char c){
#define GLYPH(a,b,c1,d,e,f,g) ((uint64_t(a)<<30)|(uint64_t(b)<<25)|(uint64_t(c1)<<20)|(uint64_t(d)<<15)|(uint64_t(e)<<10)|(uint64_t(f)<<5)|uint64_t(g))
 switch(c){
 case 'A':return GLYPH(14,17,17,31,17,17,17);case 'B':return GLYPH(30,17,17,30,17,17,30);
 case 'C':return GLYPH(14,17,16,16,16,17,14);case 'D':return GLYPH(30,17,17,17,17,17,30);
 case 'E':return GLYPH(31,16,16,30,16,16,31);case 'F':return GLYPH(31,16,16,30,16,16,16);
 case 'G':return GLYPH(14,17,16,23,17,17,15);case 'H':return GLYPH(17,17,17,31,17,17,17);
 case 'I':return GLYPH(14,4,4,4,4,4,14);case 'J':return GLYPH(7,2,2,2,18,18,12);
 case 'K':return GLYPH(17,18,20,24,20,18,17);case 'L':return GLYPH(16,16,16,16,16,16,31);
 case 'M':return GLYPH(17,27,21,21,17,17,17);case 'N':return GLYPH(17,25,21,19,17,17,17);
 case 'O':return GLYPH(14,17,17,17,17,17,14);case 'P':return GLYPH(30,17,17,30,16,16,16);
 case 'Q':return GLYPH(14,17,17,17,21,18,13);case 'R':return GLYPH(30,17,17,30,20,18,17);
 case 'S':return GLYPH(15,16,16,14,1,1,30);case 'T':return GLYPH(31,4,4,4,4,4,4);
 case 'U':return GLYPH(17,17,17,17,17,17,14);case 'V':return GLYPH(17,17,17,17,17,10,4);
 case 'W':return GLYPH(17,17,17,21,21,21,10);case 'X':return GLYPH(17,17,10,4,10,17,17);
 case 'Y':return GLYPH(17,17,10,4,4,4,4);case 'Z':return GLYPH(31,1,2,4,8,16,31);
 case '-':return GLYPH(0,0,0,31,0,0,0);case '0':return GLYPH(14,17,19,21,25,17,14);
 case '1':return GLYPH(4,12,4,4,4,4,14);case '2':return GLYPH(14,17,1,2,4,8,31);
 case '3':return GLYPH(30,1,1,14,1,1,30);case '4':return GLYPH(2,6,10,18,31,2,2);
 case '5':return GLYPH(31,16,16,30,1,1,30);case '6':return GLYPH(14,16,16,30,17,17,14);
 case '7':return GLYPH(31,1,2,4,8,8,8);case '8':return GLYPH(14,17,17,14,17,17,14);
 case '9':return GLYPH(14,17,17,15,1,1,14);case ':':return GLYPH(0,4,4,0,4,4,0);
 case '/':return GLYPH(1,2,2,4,8,8,16);case '$':return GLYPH(4,15,20,14,5,30,4);
 default:return 0;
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
 glViewport(0,0,w,h);glClearColor(.608f,.843f,1.0f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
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
 // Full-size website-style BTD-VR playfield.
 const float mapScale=1.0f,mapCenterX=0.0f,mapCenterY=-1.40f,mapCenterZ=-7.0f;
 auto mapBox=[&](float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){
  box(mapCenterX+x*mapScale,mapCenterY+y*mapScale,mapCenterZ-z*mapScale,
      sx*mapScale,sy*mapScale,sz*mapScale,r,g,b);
 };
 auto mapBall=[&](float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){
  ball(mapCenterX+x*mapScale,mapCenterY+y*mapScale,mapCenterZ-z*mapScale,
       sx*mapScale,sy*mapScale,sz*mapScale,r,g,b);
 };
 auto mapTube=[&](float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){
  tube(mapCenterX+x*mapScale,mapCenterY+y*mapScale,mapCenterZ-z*mapScale,
       sx*mapScale,sy*mapScale,sz*mapScale,r,g,b);
 };
 const bool desert=selectedMap_==1;
 // Wide grass plane matching the website's 16 x 12 arena.
 mapBox(0,-.10f,0,8.0f,.10f,6.0f,desert?.62f:.41f,desert?.43f:.69f,desert?.20f:.36f);
 mapBox(0,-.22f,0,8.12f,.04f,6.12f,desert?.34f:.25f,desert?.23f:.45f,desert?.12f:.22f);
 // Curved tan route: densely sampled round sections form a smooth continuous path.
 for(int i=0;i<=120;i++){
  float x,z;routePosition(float(i)/120.0f,x,z);
  mapBall(x,.015f,z,.43f,.075f,.43f,desert?.81f:.78f,desert?.65f:.58f,desert?.38f:.36f);
 }
 // Small path edging stones and bright flowers.
 for(int i=0;i<60;i++){
  float x=-7.1f+float(i%12)*1.28f,z=-5.3f+float(i/12)*2.08f;
  mapBall(x,.015f,z,.055f,.045f,.06f,.40f,.43f,.34f);
  if(i%5==0){
   mapTube(x+.10f,.10f,z+.08f,.015f,.10f,.015f,.13f,.43f,.12f);
   mapBall(x+.10f,.22f,z+.08f,.07f,.055f,.07f,.98f,.78f,.20f);
  }
 }
 // Trees distributed around the outside of the playfield, leaving the track clear.
 const float trees[12][2]={
  {-7.0f,-4.5f},{-6.7f,-1.0f},{-6.8f,3.7f},{-4.8f,5.0f},
  {-1.5f,5.2f},{2.0f,5.0f},{5.8f,4.9f},{7.0f,2.8f},
  {7.0f,-1.0f},{6.8f,-4.7f},{3.6f,-5.1f},{-.8f,-5.2f}
 };
 for(int i=0;i<12;i++){
  float x=trees[i][0],z=trees[i][1],h=(i%3==0)?1.15f:.92f;
  mapTube(x,h*.5f,z,.15f,h,.15f,.35f,.20f,.09f);
  mapBall(x,h+.22f,z,.70f,.78f,.70f,.10f,.39f,.14f);
  mapBall(x-.28f,h-.02f,z+.10f,.43f,.48f,.43f,.13f,.47f,.16f);
  mapBall(x+.24f,h+.02f,z-.12f,.46f,.50f,.46f,.11f,.42f,.14f);
 }
 // Low rolling hills outside the grass edge make the scene feel like a place, not a box.
 const float hills[8][3]={
  {-11.0f,.0f,8.5f},{-8.2f,.0f,9.0f},{-5.0f,.0f,9.2f},{-1.5f,.0f,9.4f},
  {2.0f,.0f,9.4f},{5.8f,.0f,9.1f},{9.0f,.0f,8.6f},{12.0f,.0f,7.9f}
 };
 for(int i=0;i<8;i++)mapBall(hills[i][0],hills[i][1],hills[i][2],2.4f,1.2f,1.4f,
   desert?.50f:.20f,desert?.35f:.42f,desert?.22f:.18f);
 // Soft clouds overhead and a warm sun.
 mapBall(-5.0f,5.2f,7.0f,1.7f,.48f,.58f,.94f,.97f,1.0f);
 mapBall(-3.7f,5.35f,7.0f,1.45f,.42f,.52f,.94f,.97f,1.0f);
 mapBall(4.5f,5.5f,8.0f,1.8f,.46f,.60f,.95f,.98f,1.0f);
 mapBall(5.8f,5.55f,8.0f,1.4f,.42f,.50f,.95f,.98f,1.0f);
 mapBall(-9.0f,7.3f,9.0f,.85f,.85f,.2f,1.0f,.84f,.36f);
 // Player-built Dart Monkeys use the same low-poly model language as the website.
 for(const auto& m:monkeys_){
  mapTube(m.x,.13f,m.z,.36f,.13f,.36f,.61f,.32f,.13f);
  mapBall(m.x,.48f,m.z,.25f,.34f,.23f,.54f,.29f,.12f);
  mapBall(m.x,.78f,m.z,.23f,.23f,.22f,.68f,.39f,.18f);
  mapBall(m.x-.19f,.85f,m.z+.02f,.085f,.09f,.085f,.87f,.63f,.43f);
  mapBall(m.x+.19f,.85f,m.z+.02f,.085f,.09f,.085f,.87f,.63f,.43f);
  mapBall(m.x,.72f,m.z+.20f,.12f,.08f,.055f,.95f,.80f,.60f);
  mapBall(m.x-.045f,.82f,m.z+.245f,.025f,.032f,.020f,.035f,.035f,.04f);
  mapBall(m.x+.045f,.82f,m.z+.245f,.025f,.032f,.020f,.035f,.035f,.04f);
 }
 // Bloons float along the road at different points in a slow moving parade.
 const int routeCount=13;
 const float bloonColors[4][3]={{.92f,.12f,.16f},{.12f,.35f,.95f},{.96f,.78f,.10f},{.12f,.78f,.28f}};
 if(menuPage_!=MenuPage::Playing){
  for(int i=0;i<6;i++){
   float speed=balloonMotion_?(balloonSlow_?.025f:.055f):0.0f;
   float q=fmodf(visualTime_*speed+float(i)*.14f,1.0f)*float(routeCount-1);
   int seg=static_cast<int>(q);float blend=q-float(seg);
   float x=kRoute[seg][0]+(kRoute[seg+1][0]-kRoute[seg][0])*blend;
   float z=kRoute[seg][1]+(kRoute[seg+1][1]-kRoute[seg][1])*blend;
   const float* color=bloonColors[i%4];mapBall(x,.55f,z,.28f,.28f,.28f,color[0],color[1],color[2]);
   mapTube(x,.30f,z,.018f,.12f,.018f,.78f,.78f,.80f);
  }
 }else{
  for(const auto& b:bloons_){
   float x,z;routePosition(b.progress,x,z);const float* color=bloonColors[b.color%4];
   mapBall(x,-.54f,z,.16f,.20f,.16f,color[0],color[1],color[2]);
   mapTube(x,-.76f,z,.024f,.08f,.024f,.78f,.78f,.80f);
  }
  for(const auto& d:darts_){
   float t=1.0f-fmaxf(0.0f,d.remaining/.16f);
   float x=d.x+(d.tx-d.x)*t,y=d.y+(d.ty-d.y)*t,z=d.z+(d.tz-d.z)*t;
   mapBall(x,y,z,.035f,.035f,.075f,.94f,.86f,.30f);
  }
 }
 // Clean 5x7 text and responsive buttons.
 auto drawText=[&](const char* str,float cx,float cy,float z,float px,float r,float g,float b){
  std::vector<float> verts;size_t len=strlen(str);float total=(len?float(len*6-1):0)*px;float start=cx-total*.5f;
  for(size_t n=0;n<len;n++){
   char ch=str[n];if(ch>='a'&&ch<='z')ch=char(ch-'a'+'A');uint64_t pat=glyphPattern(ch);
   for(int row=0;row<7;row++)for(int col=0;col<5;col++){
    int shift=(6-row)*5+(4-col);if(((pat>>shift)&1ull)==0)continue;
    float x0=start+float(n*6+col)*px,y0=cy+(3-row)*px;
    float l=x0-px*.44f,rr=x0+px*.44f,bot=y0-px*.44f,top=y0+px*.44f;
    verts.insert(verts.end(),{l,bot,z,rr,bot,z,rr,top,z,l,bot,z,rr,top,z,l,top,z});
   }
  }
  if(verts.empty())return;glBindVertexArray(textVao_);glBindBuffer(GL_ARRAY_BUFFER,textVbo_);
  glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(float),verts.data(),GL_DYNAMIC_DRAW);
  glUniformMatrix4fv(mvpLocation_,1,GL_FALSE,vp);glUniform4f(colorLocation_,r,g,b,1);
  glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(verts.size()/3));
 };
 auto button=[&](int id,float y,const char* label,float px){
  bool hot=hoveredButton_==id;
  box(0,y,-2.35f,1.30f,.17f,.035f,hot?.96f:.12f,hot?.74f:.48f,hot?.19f:.84f);
  drawText(label,0,y,-2.255f,px,1,1,1);
 };
 if(menuPage_!=MenuPage::Playing||gameOver_){
  box(0,.30f,-2.45f,1.95f,1.05f,.07f,.035f,.065f,.15f);
  box(0,.98f,-2.36f,1.55f,.045f,.035f,.95f,.65f,.12f);
  if(menuPage_==MenuPage::Main){
   drawText("BTD-VR",0,.72f,-2.265f,.052f,1.0f,.83f,.24f);
   drawText(selectedMap_==0?"GREEN MAP":"DESERT MAP",0,.47f,-2.265f,.027f,.73f,.84f,.96f);
   button(0,.28f,"START GAME",.026f);button(1,-.12f,"MAP SELECT",.026f);button(2,-.52f,"SETTINGS",.026f);
   drawText("POINT AND PRESS TRIGGER",0,-.88f,-2.265f,.018f,.75f,.82f,.92f);
  }else if(menuPage_==MenuPage::MapSelect){
   drawText("MAP SELECT",0,.72f,-2.265f,.050f,1.0f,.83f,.24f);
   drawText("CHOOSE YOUR MAP",0,.47f,-2.265f,.027f,.73f,.84f,.96f);
   button(0,.28f,"GREEN MAP",.028f);button(1,-.12f,"DESERT MAP",.028f);button(2,-.52f,"BACK",.030f);
  }else if(menuPage_==MenuPage::Settings){
   drawText("SETTINGS",0,.72f,-2.265f,.052f,1.0f,.83f,.24f);
   drawText("GAME OPTIONS",0,.47f,-2.265f,.027f,.73f,.84f,.96f);
   button(0,.28f,balloonMotion_?"MOTION ON":"MOTION OFF",.025f);
   button(1,-.12f,balloonSlow_?"SPEED SLOW":"SPEED FAST",.025f);
   button(2,-.52f,"BACK",.030f);
  }else{
   drawText("GAME OVER",0,.72f,-2.265f,.050f,1,.35f,.28f);
   drawText("FINAL WAVE",0,.47f,-2.265f,.027f,.8f,.85f,.95f);
   button(0,-.52f,"MAIN MENU",.026f);
  }
 }else{
  button(0,.95f,"MAIN MENU",.022f);
  if(waveSpawned_>=waveTotal_&&bloons_.empty()&&!gameOver_)
   drawText("WAVE CLEARED",0,.68f,-2.265f,.026f,.5f,1,.5f);
 }
 // Website-style world status board, visible in the arena.
 if(menuPage_==MenuPage::Playing){
  box(0,.82f,-5.25f,1.65f,.36f,.035f,.045f,.11f,.19f);
  box(0,1.00f,-5.22f,1.48f,.018f,.018f,.20f,.72f,.91f);
  drawText("BTD VR",0,.97f,-5.205f,.023f,1.0f,.84f,.30f);
  drawText(("CASH "+std::to_string(cash_)+"  LIVES "+std::to_string(lives_)+"  WAVE "+std::to_string(wave_)).c_str(),
           0,.82f,-5.205f,.0082f,1,1,1);
  drawText(gameOver_?"GAME OVER - RESET":"AIM BUILD START WAVE",0,.68f,-5.205f,.0080f,
           gameOver_?1.0f:.62f,gameOver_?.35f:1.0f,gameOver_?.30f:.78f);
 }
 // Left-wrist menu: BUILD MONKEY, START WAVE, RESET GAME.
 // The panel follows the left grip pose; no hand meshes are drawn.
 if(menuPage_==MenuPage::Playing&&handGripActive_[0]){
  const XrPosef& wrist=handGripPoses_[0];
  auto wristPoint=[&](float x,float y,float z){
   XrVector3f v0=rotateByQuaternion(wrist.orientation,{x,y,z});
   return XrVector3f{wrist.position.x+v0.x,wrist.position.y+v0.y,wrist.position.z+v0.z};
  };
  XrVector3f panel=wristPoint(.12f,.07f,-.23f);
  box(panel.x,panel.y,panel.z,.40f,.48f,.03f,.075f,.13f,.21f);
  XrVector3f stat=wristPoint(.12f,.28f,-.175f);
  box(stat.x,stat.y,stat.z,.35f,.13f,.012f,.055f,.13f,.22f);
  XrVector3f cashText=wristPoint(.12f,.305f,-.165f);
  XrVector3f liveText=wristPoint(.12f,.255f,-.165f);
  drawText(("CASH $"+std::to_string(cash_)).c_str(),cashText.x,cashText.y,cashText.z,.0040f,.98f,.84f,.30f);
  drawText(("LIVES "+std::to_string(lives_)+" WAVE "+std::to_string(wave_)).c_str(),
           liveText.x,liveText.y,liveText.z,.0030f,.55f,1,.60f);
  const float rows[3]={.17f,.03f,-.10f};
  const char* labels[3]={placingMonkey_?"AIM AT GRASS":"BUILD MONKEY","START WAVE","RESET GAME"};
  const float colors[3][3]={{.16f,.40f,.78f},{.10f,.52f,.30f},{.70f,.25f,.23f}};
  for(int i=0;i<3;i++){
   XrVector3f pos=wristPoint(.12f,rows[i],-.185f);
   bool hot=hoveredWristButton_==i;
   box(pos.x,pos.y,pos.z,.34f,.09f,.024f,
       hot?.95f:(i==0?colors[0][0]:colors[i][0]),
       hot?.78f:(i==0?colors[0][1]:colors[i][1]),
       hot?.25f:(i==0?colors[0][2]:colors[i][2]));
   XrVector3f label=wristPoint(.12f,rows[i],-.168f);
   drawText(labels[i],label.x,label.y,label.z,.0040f,1,1,1);
  }
  if(placingMonkey_){
   XrVector3f note=wristPoint(.12f,-.17f,-.18f);
   drawText("POINT TO GROUND",note.x,note.y,note.z,.0035f,.65f,.90f,1);
  }
 }
 glBindFramebuffer(GL_FRAMEBUFFER,0);
 XrSwapchainImageReleaseInfo re{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};xrReleaseSwapchainImage(swapchains_[eye],&re);
}

void BtdVrRenderer::RenderFrame(){
 if(!sessionRunning_)return;XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};XrFrameState st{XR_TYPE_FRAME_STATE};if(XR_FAILED(xrWaitFrame(session_,&wi,&st)))return;visualTime_=float(st.predictedDisplayTime)*1.0e-9f;UpdateInput(st.predictedDisplayTime);float dt=lastFrameTime_?float(st.predictedDisplayTime-lastFrameTime_)*1.0e-9f:0.0f;lastFrameTime_=st.predictedDisplayTime;UpdateGame(dt);XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};xrBeginFrame(session_,&bi);
 XrViewState state{XR_TYPE_VIEW_STATE};XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};li.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;li.displayTime=st.predictedDisplayTime;li.space=appSpace_;uint32_t n=0;xrLocateViews(session_,&li,&state,(uint32_t)views_.size(),&n,views_.data());std::vector<XrCompositionLayerProjectionView> pv(n);for(auto& x:pv)x={XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW};
 if((state.viewStateFlags&XR_VIEW_STATE_POSITION_VALID_BIT)&&(state.viewStateFlags&XR_VIEW_STATE_ORIENTATION_VALID_BIT)){for(uint32_t i=0;i<n;i++){DrawEye(i,views_[i]);pv[i].pose=views_[i].pose;pv[i].fov=views_[i].fov;pv[i].subImage.swapchain=swapchains_[i];pv[i].subImage.imageRect={{0,0},{(int32_t)configViews_[i].recommendedImageRectWidth,(int32_t)configViews_[i].recommendedImageRectHeight}};}}
 XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};layer.space=appSpace_;layer.viewCount=n;layer.views=pv.data();const XrCompositionLayerBaseHeader* layers[]={(const XrCompositionLayerBaseHeader*)&layer};XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};ei.displayTime=st.predictedDisplayTime;ei.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;ei.layerCount=n?1:0;ei.layers=layers;xrEndFrame(session_,&ei);
}
void BtdVrRenderer::Shutdown(){if(sessionRunning_){xrEndSession(session_);sessionRunning_=false;}for(auto s:handAimSpaces_)if(s)xrDestroySpace(s);for(auto s:handGripSpaces_)if(s)xrDestroySpace(s);if(aimPoseAction_)xrDestroyAction(aimPoseAction_);if(gripPoseAction_)xrDestroyAction(gripPoseAction_);if(triggerAction_)xrDestroyAction(triggerAction_);if(actionSet_)xrDestroyActionSet(actionSet_);for(auto s:swapchains_)if(s)xrDestroySwapchain(s);if(appSpace_)xrDestroySpace(appSpace_);if(session_)xrDestroySession(session_);if(instance_)xrDestroyInstance(instance_);if(program_)glDeleteProgram(program_);if(framebuffer_)glDeleteFramebuffers(1,&framebuffer_);GLuint vaos[]={cubeVao_,sphereVao_,cylinderVao_,textVao_};glDeleteVertexArrays(4,vaos);GLuint bufs[]={cubeVbo_,cubeEbo_,sphereVbo_,sphereEbo_,cylinderVbo_,cylinderEbo_,textVbo_};glDeleteBuffers(7,bufs);if(display_!=EGL_NO_DISPLAY)eglTerminate(display_);}