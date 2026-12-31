#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mujoco/mujoco.h>
#include <filesystem>
#include <stdexcept>
#include <memory>
#include <algorithm>
#include "dynamics.h"
namespace dynamics {
using namespace std;
struct API {
 HMODULE lib;
 template<class T> T get(const char* name){
    auto f=GetProcAddress(lib,name);
    if(!f)throw runtime_error("MuJoCo runtime mismatch");
    return reinterpret_cast<T>(f);
 }
 static HMODULE open(){
    wchar_t file[32768]{};
    GetModuleFileNameW(nullptr,file,32768);
    auto path=filesystem::path(file).parent_path()/"deps/physics/mujoco/mujoco.dll";
    auto handle=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!handle)throw runtime_error("Missing deps/physics/mujoco/mujoco.dll");
    return handle;
 }
 #define FN(f) decltype(&mj_##f) f=get<decltype(&mj_##f)>("mj_" #f)
 FN(version);FN(defaultVFS);FN(addBufferVFS);FN(deleteVFS);FN(loadXML);
 FN(makeData);FN(deleteData);FN(deleteModel);FN(step);FN(forward);FN(step1);FN(step2);FN(subtreeVel);FN(contactForce);
 #undef FN
 API():lib(open()){if(version()!=mjVERSION_HEADER)throw runtime_error("Expected MuJoCo 3.3.7");}
};
// Rotation vector of a to b, in the axes of a.
Three turnTo(const Four& a,const Four& b){
 Four q={a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3],a[0]*b[1]-a[1]*b[0]-a[2]*b[3]+a[3]*b[2],
         a[0]*b[2]+a[1]*b[3]-a[2]*b[0]-a[3]*b[1],a[0]*b[3]-a[1]*b[2]+a[2]*b[1]-a[3]*b[0]};
 double s=sqrt(q[1]*q[1]+q[2]*q[2]+q[3]*q[3]),k=s<1e-9?2:2*atan2(s,abs(q[0]))/s;
 if(q[0]<0)k=-k;
 return {q[1]*k,q[2]*k,q[3]*k};
}
Three rotate(const Four& q,const Three& v){
 Three u={q[1],q[2],q[3]},c={u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};
 for(int k=0;k<3;k++)c[k]=2*c[k];
 return {v[0]+q[0]*c[0]+u[1]*c[2]-u[2]*c[1],v[1]+q[0]*c[1]+u[2]*c[0]-u[0]*c[2],v[2]+q[0]*c[2]+u[0]*c[1]-u[1]*c[0]};
}
// Muscles act on the joints. Damping goes to the implicit integrator, so stiff muscles stay stable.
void drive(mjModel* m,mjData* d,const Step& s,const vector<double>& passive){
 for(int i=2;i<=int(s.motors.size());i++){
    auto& w=s.motors[i-1];const int j=m->body_jntadr[i],dof=m->jnt_dofadr[j];
    const double* now=d->qpos+m->jnt_qposadr[j];
    Three pull{};int size=3;
    if(m->jnt_type[j]==mjJNT_HINGE){
       const double* axis=m->jnt_axis+3*j;size=1;
       Three e=turnTo({1,0,0,0},w.target);double angle=0,speed=0;
       for(int k=0;k<3;k++){angle+=e[k]*axis[k];speed+=w.velocity[k]*axis[k];}
       pull[0]=w.stiffness*(angle-now[0])+w.damping*speed;
    }else{
       Three e=turnTo({now[0],now[1],now[2],now[3]},w.target);
       for(int k=0;k<3;k++)pull[k]=w.stiffness*e[k]+w.damping*w.velocity[k];
    }
    double size2=0;for(double v:pull)size2+=v*v;
    const double cut=size2>w.limit*w.limit?w.limit/sqrt(size2):1;
    for(int k=0;k<size;k++){d->qfrc_applied[dof+k]=pull[k]*cut;m->dof_damping[dof+k]=passive[dof+k]+w.damping;}
 }
 // The pelvis has no parent to push against: this is the balance help, reported to the user.
 const double* q=d->xquat+4;Four now={q[0],q[1],q[2],q[3]};
 Three e=rotate(now,turnTo(now,s.upright)),w=rotate(now,{d->qvel[3],d->qvel[4],d->qvel[5]});
 double size=0;for(int k=0;k<3;k++){e[k]=s.tilt*e[k]-s.tiltDamping*w[k];size+=e[k]*e[k];}
 const double cut=size>s.tiltLimit*s.tiltLimit?s.tiltLimit/sqrt(size):1;
 for(int k=0;k<3;k++){d->xfrc_applied[6+k]+=s.push[k];d->xfrc_applied[9+k]+=e[k]*cut;}
}
Result simulate(const string& xml,int frames,int count,int hit,array<float,3> speed,array<float,3> impulse,const vector<array<float,3>>& spin,int head,const Controller& control,const vector<Mover>& movers,bool muscles){
 static API api;
 mjVFS vfs{};api.defaultVFS(&vfs);
 char error[1024]={};
 int status=api.addBufferVFS(&vfs,"stride.xml",xml.data(),(int)xml.size());
 unique_ptr<mjModel,decltype(api.deleteModel)> m(status?nullptr:api.loadXML("stride.xml",&vfs,error,sizeof error),api.deleteModel);
 api.deleteVFS(&vfs);
 if(!m||m->nbody!=count+1+int(movers.size())||hit<1||hit>count)throw runtime_error(string("Ragdoll model: ")+error);
 unique_ptr<mjData,decltype(api.deleteData)> d(api.makeData(m.get()),api.deleteData);
 if(!d)throw runtime_error("MuJoCo allocation");
 for(int k=0;k<3;k++)d->qvel[k]=speed[k]*.01;
 // Match the angular velocity at release in the initial body frames.
 for(int i=1;i<=count;i++){
    int j=m->body_jntadr[i],parent=m->body_parentid[i],dof=m->jnt_dofadr[j];
    double omega[3];
    for(int k=0;k<3;k++)omega[k]=spin[i-1][k]-(parent?spin[parent-1][k]:0.);
    if(m->jnt_type[j]==mjJNT_HINGE){
       for(int k=0;k<3;k++)d->qvel[dof]+=omega[k]*m->jnt_axis[3*j+k];
    }else{
       if(m->jnt_type[j]==mjJNT_FREE)dof+=3;
       copy_n(omega,3,d->qvel+dof);
    }
 }
 Result out;Step state{};state.motors.resize(count);state.bodies.resize(count);state.solid.assign(movers.size(),1);
 const vector<double> passive(m->dof_damping,m->dof_damping+m->nv);
 const vector<double> margins(m->geom_margin,m->geom_margin+m->ngeom);
 vector<double> height(m->ngeom,0.);
 // Estimate travel of the lowest point, including angular motion of a
 // capsule. Advance contact on fast descents alone, never a planted foot.
 // Without fitted pads the active controller's kneeling and toe contacts
 // are calibrated to the bare skeleton. Keep those supports at fixed depth.
 const bool adaptive=!control||!muscles||find(m->geom_contype,m->geom_contype+m->ngeom,2)!=m->geom_contype+m->ngeom;
 auto anticipate=[&](){
    if(!adaptive)return;
    for(int i=1;i<m->ngeom;i++){
       if(!m->geom_bodyid[i]||m->geom_bodyid[i]>count)continue;
       double y=d->geom_xpos[3*i+1]-m->geom_size[3*i];
       if(m->geom_type[i]==mjGEOM_CAPSULE)y-=abs(d->geom_xmat[9*i+5])*m->geom_size[3*i+1];
       const double travel=max(0.,height[i]-y);
       height[i]=y;
       m->geom_margin[i]=margins[i]+(y<.036?min(.006,1.35*max(0.,travel-.00065)):0.);
    }
 };
 auto carry=[&](double t){ // The others keep to their animation, whatever touches them.
    for(int i=0;i<int(movers.size());i++){
       auto& path=movers[i].path;const int f=min(int(t+1e-9),int(path.size())-1);
       auto &a=path[f],&b=path[min(f+1,int(path.size())-1)];const double u=min(1.,t-f);
       double dot=0,size=0;Four q;for(int k=0;k<4;k++)dot+=a.q[k]*b.q[k];
       for(int k=0;k<4;k++){q[k]=a.q[k]+u*((dot<0?-b.q[k]:b.q[k])-a.q[k]);size+=q[k]*q[k];}
       for(int k=0;k<3;k++)d->mocap_pos[3*i+k]=a.p[k]+u*(b.p[k]-a.p[k]);
       for(int k=0;k<4;k++)d->mocap_quat[4*i+k]=q[k]/sqrt(size);
       m->geom_conaffinity[m->body_geomadr[count+1+i]]=state.solid[i]?4:0;
    }
 };
 for(int f=0;f<frames;f++){
    carry(f);api.forward(m.get(),d.get());
    auto& pose=out.poses.emplace_back(count);
    for(int i=1;i<=count;i++){
       copy_n(d->xpos+3*i,3,pose[i-1].p.data());
       copy_n(d->xquat+4*i,4,pose[i-1].q.data());
       for(double v:pose[i-1].p)if(!isfinite(v)||abs(v)>1000)throw runtime_error("Unstable ragdoll");
    }
    if(f==frames-1||state.done)break;
    for(int sub=0;sub<ticks;sub++){
       // Distribute the requested N.s across the first 25 milliseconds.
       fill_n(d->xfrc_applied,6*m->nbody,0.);
       for(int k=0;k<3;k++)d->xfrc_applied[6*hit+k]=f==0&&sub<9?impulse[k]*40.:0.;
       if(!f&&!sub)anticipate();
       if(control){
          carry(f+sub/double(ticks));state.blows.assign(count,{});
          api.step1(m.get(),d.get());api.subtreeVel(m.get(),d.get());
          state.time=d->time;state.touching.assign(count,0);state.mass=m->body_subtreemass[1];
          for(int i=1;i<=count;i++){copy_n(d->xpos+3*i,3,state.bodies[i-1].p.data());copy_n(d->xquat+4*i,4,state.bodies[i-1].q.data());}
          copy_n(d->subtree_com+3,3,state.com.data());copy_n(d->subtree_linvel+3,3,state.velocity.data());
          for(int j=0;j<d->ncon;j++){int a=m->geom_bodyid[d->contact[j].geom[0]],b=m->geom_bodyid[d->contact[j].geom[1]];if(!a!=!b)state.touching[max(a,b)-1]=1;}
          control(state);drive(m.get(),d.get(),state,passive);
          for(int i=0;i<count;i++)for(int k=0;k<3;k++)d->xfrc_applied[6*(i+1)+k]+=state.blows[i][k];
       }
       for(int slice=0;slice<slices;slice++){
       if(slice)carry(f+(sub+slice/double(slices))/ticks);
       if(control&&slice==0)api.step2(m.get(),d.get());
       else api.step(m.get(),d.get());
       anticipate();
       for(int j=0;j<d->ncon;j++){
          auto& c=d->contact[j];int a=c.geom[0],b=c.geom[1];
          if(a<0||b<0)continue;
          if(m->geom_bodyid[a]&&m->geom_bodyid[b])continue;
          if(m->geom_bodyid[a]+m->geom_bodyid[b]==head){mjtNum force[6];api.contactForce(m.get(),d.get(),j,force);out.headHit=max(out.headHit,double(force[0]));}
          int& when=(a==0||b==0)?out.ground:out.obstacle;
          if(when<0)when=f+1;
          out.worst=max(out.worst,-100*c.dist);
       }
       if(d->time+1e-6<((f*ticks+sub)*slices+slice+1)/double(hz))throw runtime_error("Ragdoll integration reset");
       }
    }
 }
 return out;
}
}
