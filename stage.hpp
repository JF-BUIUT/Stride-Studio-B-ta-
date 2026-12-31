#include <fcntl.h>
#include <io.h>
#include <cstdio>

// Optional fixed camera for repeatable front, profile and detail checks.
float reviewHeight=0,reviewYaw=0,reviewAim=0;
bool reviewFollow=false;
V reviewCenter{};
// Render the same sampled pose as the editor to a raw RGBA stream.
void stage(double seconds){
 constexpr int W=1280,H=720;
 float phase=float(seconds)*PI/4;
 float azimuth=.26f*sinf(phase)+.09f+(cast.size()>1?PI/2:0); // Facing characters read from the side.
 float lift=powf(max(0.f,cosf(phase-1.625f*PI)),6);
 V look=castCenter()+V{0,102+12*lift,0},eye=look+V{510*sinf(azimuth),67,510*cosf(azimuth)};
 Camera3D cam{eye,look,{0,1,0},258+16*lift,CAMERA_ORTHOGRAPHIC};
 if(reviewHeight>0){
 V target=(reviewFollow?reviewCenter:castCenter())+V{0,reviewAim,0};
 cam.target=target;cam.position=target+V{510*sinf(reviewYaw),25,510*cosf(reviewYaw)};
 cam.fovy=reviewHeight;
 }
 DrawRectangleGradientV(0,0,W,H,col(0x0b1020),col(0x35455e));
 DrawCircleGradient(640,316,570,col(0x47647a,215),col(0x354058,0));
 if(reviewHeight<=0)for(int i:{-1,1}){
 int x=640+i*400;
 for(int j=0;j<3;j++){
 Vector2 a{float(x+i*21*j),253},b{a.x-46*i,329},c{a.x,405};
 for(int width:{12,3}){
 Color q=col(i<0?0x58dfc4:0xf4af78,width>3?15:120);
 DrawLineEx(a,b,width,q);DrawLineEx(b,c,width,q);}
 }}
 BeginMode3D(cam);
 if(reviewFollow){
 // Fixed world markings make slip visible even with a tracking camera.
 float x=floorf(reviewCenter.x/50)*50,z=floorf(reviewCenter.z/50)*50;
 DrawPlane({x,-.1f,z},{1800,1800},col(0x1b2b41));
 for(int i=-18;i<=18;i++){
    Color ink=col(i%2?0x2a4158:0x38556c);
    DrawLine3D({x+50*i,0,z-900},{x+50*i,0,z+900},ink);
    DrawLine3D({x-900,0,z+50*i},{x+900,0,z+50*i},ink);
 }
 }else{
 DrawCylinder({0,-5,0},365,365,5,160,col(0x192333));
 DrawCylinder({0,-2,0},148,148,2.1,128,col(0x273546));
 for(float r:{104.f,105.f,139.f,140.f,145.f})DrawCircle3D({0,.15f,0},r,{1,0,0},90,col(r>130?0x508487:0x364e61));
 for(int i=0;i<64;i++){
 V v{sinf(2*PI*i/64),0,cosf(2*PI*i/64)};
 DrawLine3D(v*133+V{0,.17f,0},v*(i%4?136.f:138.f)+V{0,.17f,0},col(0x669792));}
 }
 drawEnvironment();
 rlDisableDepthMask();
 eachBody(seconds*30,[]{
 for(auto& b:bones)if(b.parent>0&&b.name.rfind("ik_",0)&&b.name.rfind("camera",0)&&b.name!="attach_fp"){ // Helpers cast none.
 V a=b.pos,p=bones[b.parent].pos;
 auto project=[](V v){return V{v.x+v.y*shade.x,.21f,v.z+v.y*shade.z};};
 for(int i=0;i<7;i++){
 V v=project(Vector3Lerp(p,a,i/6.f));
 DrawCylinder(v,9,9,.04,24,col(0x06121e,17));}
 }
 for(int id:{13,21}){
 if(source==playerProfile||scene){
 auto ids=boneIndex();auto it=ids.find(id==13?"foot_l":"foot_r");
 if(it==ids.end())continue;id=it->second;
 }
 V f=bones[id].pos;
 for(int j=0;j<10;j++)DrawCylinder({f.x,.24f,f.z+6},6+j,6+j,.01f,32,col(0x040a14,int(23*clamp((28-f.y)/20,0.f,1.f))));
 }
 });
 rlEnableDepthMask();
 rlDisableBackfaceCulling();
 clothTime=seconds*30;sight=unit(cam.position-cam.target);
 eachBody(seconds*30,studioRender?model:drawBody);
 rlDrawRenderBatchActive();rlEnableBackfaceCulling();
 EndMode3D();
}
int renderStream(string path,bool procedural=false){
 SetTraceLogLevel(LOG_NONE);
 _setmode(_fileno(stdout),_O_BINARY);
 try{
 loadFile(path);
 if(procedural&&scene)throw runtime_error("Studio render requires a Stride rig");
 studioRender=procedural;
 if(!scene)sel=-1;
 SetConfigFlags(FLAG_MSAA_4X_HINT|FLAG_WINDOW_HIDDEN);
 InitWindow(1280,720,"Stride render");
 if(!IsWindowReady())return 2;
 vector<V> path;
 if(reviewFollow){
    auto ids=boneIndex();if(!ids.count("pelvis"))ids=sourceMap();
    int hip=ids.at("pelvis");
    for(int t=0;t<last;t++){update(t);path.push_back(rag::flat(bones[hip].pos));}
 }
 for(int f=0;f<last;f++){
 if(reviewFollow){
    reviewCenter={};float total=0;
    for(int i=max(f-6,0);i<=min(f+6,last-1);i++){
       float w=7-abs(i-f);reviewCenter+=path[i]*w;total+=w;
    }
    reviewCenter=Vector3Scale(reviewCenter,1/total);
 }
 update(f);BeginDrawing();ClearBackground(BLACK);stage(f/30.);
 rlDrawRenderBatchActive();
 Image image=LoadImageFromScreen();
 ImageFormat(&image,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
 bool ok=image.width==1280&&image.height==720&&fwrite(image.data,4,1280*720,stdout)==1280*720;
 UnloadImage(image);EndDrawing();if(!ok)return 3;
 }
 CloseWindow();return 0;
 }catch(exception& e){fprintf(stderr,"%s\n",e.what());return 1;}
}
