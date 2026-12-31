namespace sense {
float smooth(float u){u=clamp(u,0.f,1.f);return u*u*u*(10+u*(-15+6*u));}
float sampleCurve(const float* v,float u){
 float f=clamp(u,0.f,1.f)*16;int i=min(15,int(f));
 return v[i]+(v[i+1]-v[i])*(f-i);
}
// The recorded trajectory supplies timing and curvature, not positions.
// Use a smooth rest-to-rest endpoint correction. The target is a wrist.
J gesture(const J& req){
 if(req.contains("revision")&&!req["revision"].is_null()&&req["revision"]!=revision)fail("Stale revision. Observe the current clip first.");
 if(!req.value("actor","").empty()&&req.at("actor")!=cast[who].name)fail("Selected character changed");
 string style=req.at("style"),hand=req.at("hand");
 int h=findBone(hand);if(!armEnd(h))fail("Choose hand_l or hand_r");
 const motiondata::Curve* curve=nullptr;
 if(style=="jab")curve=&motiondata::jab;
 else if(style=="strike")curve=&motiondata::strike;
 else if(style=="lift")curve=&motiondata::lift;
 else if(style!="reach")fail("Unknown gesture");
 const int a=req.at("start");validTime(a);update(a);
 auto [shoulder,mid,wrist]=chain(h);
 float arm=Vector3Distance(worldPos(shoulder),worldPos(mid))+Vector3Distance(worldPos(mid),worldPos(h));
 if(arm<.1f)fail("Invalid arm");
 V origin=worldPos(h),goal=readVec(req.at("target")),d=goal-origin;
 float distance=Vector3Length(d);
 int duration=curve?int(roundf(curve->frames)):int(roundf(8+12*distance/arm));
 duration=clamp(max(duration,int(ceilf(min(100.f,distance/arm)*(style=="jab"?5:10)))),5,50);
 bool returns=req.value("recover",true);
 const int hit=req.at("arrive").is_null()?a+duration:req.at("arrive").get<int>();
 validTime(hit);if(hit-a<3)fail("Allow at least three frames for the approach");
 const int b=req.at("end").is_null()?(returns?hit+max(8,int(roundf((hit-a)*1.2f))):hit):req.at("end").get<int>();
 validTime(b);if(b<hit||(returns&&b-hit<3))fail("Extend end for recovery or set recover=false");
 float tolerance=req.value("tolerance_cm",.5f);
 if(!isfinite(tolerance)||tolerance<0||tolerance>50)fail("Invalid tolerance");
 body::Request q{};q.start=a;q.end=b;q.organic=organicLevel(req.value("organic",.8f));
 q.limit=clamp(arm*.3f,4.f,30.f);q.targets[h]={goal,{}};
 q.gesture=style;q.gesture[0]=char(toupper(q.gesture[0]));
 V up=perpendicularTo({0,1,0},unit(d));
 if(Vector3Length(up)<.15f)up=perpendicularTo({0,0,-1},unit(d));
 up=unit(up);
 for(int t=a;t<=b;t++){
    update(t);
    float u=clamp(float(t-a)/(hit-a),0.f,1.f);
    float along=curve?clamp(sampleCurve(curve->along,u),0.f,1.f):smooth(u);
    float arc=curve?sampleCurve(curve->up,u):-.045f*sinf(PI*u)*sinf(PI*u);
    float release=returns&&t>hit?smooth(float(t-hit)/(b-hit)):0;
    V pos=origin+d*along+up*(arc*min(distance,arm)*q.organic);
    q.path.push_back(Vector3Lerp(pos,worldPos(h),release));
    q.effort.push_back(smooth(u*1.28f)*(1-release)*min(1.f,distance/arm));
 }
 J result=body::bakeMotion(q);
 // Blend the shoulders and wrist into the authored pose at the boundaries.
 // Leg pins and ankle targets must still be verified after this pass.
 auto layer=layers[active].name;
 int in=min(4,(hit-a)/2),out=returns?min(5,(b-hit)/2):0;
 for(auto& bone:bones)if(bone.over.count(layer))for(auto& [t,key]:bone.over.at(layer)){
    float w=smooth(float(t-a)/in)*(out?smooth(float(b-t)/out):1.f);
    if(w==1)continue;
    if(w==0){key=P{};continue;}
    for(int j=3;j<6;j++)key[j]*=w;
    auto shift=key;shift[0]=shift[1]=shift[2]=0;
    key=nearEuler(ufbx_quat_slerp({0,0,0,1},quatOf(key),w),shift);
 }
 float error=0,feet=0;int left=findBone("foot_l"),right=findBone("foot_r");
 for(int t=a;t<=b;t++){
    layers[active].on=false;update(t);V l=worldPos(left),r=worldPos(right);
    Q ql=bones[left].orientation,qr=bones[right].orientation;
    layers[active].on=true;update(t);
    if(t<a+in||t>b-out){
       if(!activePin(left,t))reach(left,t,l,bendOf(left),ql);
       if(!activePin(right,t))reach(right,t,r,bendOf(right),qr);
    }
    feet=max({feet,Vector3Distance(l,worldPos(left)),Vector3Distance(r,worldPos(right))});
    if(t==hit||(!returns&&t>hit))error=max(error,Vector3Distance(worldPos(h),goal));
 }
 if(!isfinite(error)||!isfinite(feet))fail("Non-finite gesture");
 frame=hit;update(frame);
 result["solver_error_cm"]=result["max_error_cm"];result.erase("max_error_cm");result.erase("errors_cm");
 result["source"]=curve?curve->trial:"minimum_jerk";result["start"]=a;result["arrive"]=hit;result["end"]=b;
 result["foot_error_cm"]=neat(feet);result["target_error_cm"]=neat(error);result["actual_cm"]=point(worldPos(h));
 result["satisfied"]=error<=tolerance&&feet<=.1f;
 result["motion"]=scan({{"start",a},{"end",b},{"focus",hand},{"target",xyz(goal)}});
 return result;
}
}
