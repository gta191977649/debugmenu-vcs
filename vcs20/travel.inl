struct View {
    Vec pos{};
    float yaw=0,pitch=0,fov=70;
    Vec front()const{return {-sinf(yaw)*cosf(pitch),cosf(yaw)*cosf(pitch),sinf(pitch)};}
    bool valid()const{
        return pos.valid() && std::isfinite(yaw) && fabsf(pitch)<=1.56f && fov>=20 && fov<=120;
    }
};
View currentView(Actor a){
    Vec f=a.forward();
    return {a.position(),atan2f(-f.x,f.y),0,70};
}
struct Mark {
    View view{};
    bool stored=false;
};
struct Book {
    Mark entries[16];
    int32 slot=1;
    const char* prefix;
    Mark& selected(){return entries[slot-1];}
    bool write(const View* v){
        char key[32],line[192];
        snprintf(key,sizeof key,"%s%d",prefix,slot);
        if(v){
            if(!v->valid())return false;
            snprintf(line,sizeof line,"%.9g %.9g %.9g %.9g %.9g %.9g",v->pos.x,v->pos.y,v->pos.z,v->yaw,v->pitch,v->fov);
        }
        if(!WritePrivateProfileStringA("Bookmarks",key,v?line:nullptr,configPath())){
            notify("Cannot write bookmark file");return false;
        }
        selected()=v?Mark{*v,true}:Mark{};
        notify("%s %d %s",prefix,slot,v?"saved":"deleted");
        return true;
    }
    void load(){
        for(int i=0;i<16;i++){
            char key[32],line[192];View v;
            snprintf(key,sizeof key,"%s%d",prefix,i+1);
            GetPrivateProfileStringA("Bookmarks",key,"",line,sizeof line,configPath());
            if(sscanf(line,"%f %f %f %f %f %f",&v.pos.x,&v.pos.y,&v.pos.z,&v.yaw,&v.pitch,&v.fov)==6 && v.valid())
                entries[i]={v,true};
        }
    }
} places{{},1,"Location"},views{{},1,"Camera"};
using RayFn=uint8(*)(const Vec*,const Vec*,void*,uintptr_t*,int,int,int,int,int,int,int,int);
// The line-of-sight query used by 0202 writes a collision point and entity.
bool trace(Vec from,Vec to,Vec& hit,bool objects=true){
    alignas(16) unsigned char point[128]{};
    uintptr_t entity=0;
    auto query=RayFn(imageBase+0x68c1b0);
    bool ok=query(&from,&to,point,&entity,1,0,0,objects,0,0,0,0)!=0;
    if(ok)memcpy(&hit,point,sizeof hit);
    return ok;
}
bool ground(Vec v,float& z){
    uint8 found=0;
    z=groundQuery(v.x,v.y,v.z,&found);
    return found && std::isfinite(z);
}
bool waypoint(Vec& v){
    auto id=readAt<Ref>(imageBase+0xcacb30,absent);
    auto i=id&65535;
    if(id==absent || i>=75)return false;
    auto entry=imageBase+0x19b95f0+i*0x38;
    if(!readAt<uint8>(entry+0x27) || readAt<uint16>(entry+0x24)!=(id>>16) ||
       readAt<uint16>(entry+0x34)!=0x37)return false;
    v=readAt<Vec>(entry+12);v.z=450;
    return v.valid();
}
struct Travel {
    Actor owner,subject;
    View before,dest;
    Mark back;
    Tick started=0;
    Ref operand=0,heading=0;
    bool safe=false,detach=false,turn=false,alignAfterExit=false;
    enum Phase{Idle,Loading,Moving,Rollback} phase=Idle;
    void start(View target,bool findSurface,bool rotate){
        if(phase!=Idle || job.control){notify("Finish the current action first");return;}
        if(!ready() || !target.valid()){notify("Invalid destination");return;}
        owner=player();subject=owner;
        auto car=vehicle(owner,false);
        if(readAt<uint8>(owner.ptr+0x4e0) && (!car.ptr || !(vehicle(owner)==car))){
            notify("Driver required");return;
        }
        detach=car.ptr && !opt.withVehicle;
        alignAfterExit=detach && !findSurface;
        if(car.ptr && !detach)subject=car;
        before=currentView(car.ptr?car:owner);
        dest=target;turn=rotate;safe=findSurface;started=now;
        auto p=dest.pos;
        if(!issue(scm_request_collision,p.x,p.y))return;
        if((before.pos-p).len()>150 && !issue(scm_load_scene,p.x,p.y,std::min(p.z,50.f)))return;
        phase=Loading;
    }
    bool land(Vec& v){
        bool boat=subject.car && waterModel(subject.model());
        bool plane=subject.car && aircraft(subject.model());
        float z=0;
        bool hit=ground(v,z);
        // fast_fix2 water.dat contains a single sea plane at 6.0.
        if(boat){
            if(v.z<6 || (hit && z>5.5f))return false;
            z=6;
        }else if(!hit || z<6 || z>v.z+0.05f)return false;
        float r=plane?5.f:subject.car?1.4f:0.32f;
        float height=plane?5.f:subject.car?2.6f:2.f;
        for(Vec delta:{Vec{r,0,0},Vec{-r,0,0},Vec{0,r,0},Vec{0,-r,0}}){
            Vec sample=v+delta;
            float other;
            bool found=ground(sample,other);
            if(boat?(found && other>5.5f):(!found || fabsf(z-other)>0.65f))return false;
            sample.z=z+0.4f;
            Vec top=sample+Vec{0,0,height},contact{};
            if(trace(sample,top,contact) || trace({v.x,v.y,z+0.9f},sample,contact))return false;
        }
        v.z=z+(boat?0.55f:plane?2.2f:subject.car?1.25f:1.1f);
        return true;
    }
    bool submit(View v){
        operand=heading=subject.ref;
        auto a=v.pos;
        bool exiting=detach && vehicle(owner,false).ptr;
        // 0216 adds the ped model's base offset even for an exact target.
        if(exiting)a.z-=reinterpret_cast<float(*)(uintptr_t)>(imageBase+0x6a1050)(owner.ptr);
        auto& op=subject.car?scm_set_car_coordinates_no_offset:
            exiting?scm_warp_char_from_car_to_coord:scm_set_char_coordinates_no_offset;
        if(!issue(op,&operand,a.x,a.y,a.z))return false;
        if(turn)issue(subject.car?scm_set_car_heading:scm_set_char_heading,&heading,v.yaw/rad);
        started=now;return true;
    }
    void tick(Actor p){
        if(phase==Idle)return;
        if(!(p==owner) || !subject.live() || (subject.car && !(vehicle(p)==subject))){
            phase=Idle;notify("Travel cancelled: player or vehicle changed");return;
        }
        Tick age=now-started;
        if(phase==Loading){
            if(age<180)return;
            if(safe && !land(dest.pos)){
                if(age<1700)return;
                phase=Idle;notify("No safe landing - position unchanged");return;
            }
            phase=submit(dest)?Moving:Idle;
            return;
        }
        // Driver exit can introduce one physics step before the player
        // lock takes over. Reapply exact coordinates once, now on foot.
        if(phase==Moving && alignAfterExit && !vehicle(owner,false).ptr){
            alignAfterExit=false;
            if(!submit(dest))phase=Idle;
            return;
        }
        Vec at=subject.position();
        View target=phase==Moving?dest:before;
        float tolerance=phase==Moving && !safe && cameraInput()?0.05f:2.5f;
        if((at-target.pos).len()<tolerance && (!detach || !vehicle(p,false).ptr)){
            if(phase==Moving){
                back={before,true};
                notify("Arrived: %.1f %.1f %.1f",at.x,at.y,at.z);
            }else notify("Returned to previous position");
            phase=Idle;return;
        }
        if(age>2200){
            if(phase==Moving && submit(before))phase=Rollback;
            else {phase=Idle;notify("Travel could not be verified");}
        }
    }
} travel;
View custom;
float stepSize=1;
MenuEntry_Float32* axes[3];
void travelXYZ(float x,float y){
    travel.start({{x,y,450}},true,false);
}
void registerTravel(){
    places.load();views.load();
    const char* path="Teleport";
    toggleEntry(path,"Teleport With Vehicle",opt.withVehicle);
    cmd(path,"Teleport to Waypoint",[]{
        Vec v{};
        if(waypoint(v))travelXYZ(v.x,v.y);else notify("Set a waypoint on the map first");
    });
    cmd(path,"Teleport Back",[]{
        if(travel.back.stored)travel.start(travel.back.view,false,true);else notify("No return point");
    });
    const char* xyz="Teleport|Coordinates";
    cmd(xyz,"Copy Current Position",[]{
        Pose p;if(ready() && pose(p))custom.pos={p.x,p.y,p.z};
    });
    decimal(xyz,"Step",stepSize,0.5f,0.5f,100,[]{for(auto a:axes)a->step=stepSize;});
    float* values[]={&custom.pos.x,&custom.pos.y,&custom.pos.z};
    const char* names[]={"X","Y","Z"};
    for(int i=0;i<3;i++)axes[i]=static_cast<MenuEntry_Float32*>(
        DebugMenuAddFloat32(xyz,names[i],values[i],nullptr,1,i==2?-89:-2999,i==2?1499:2999));
    cmd(xyz,"Go to XYZ",[]{travel.start(custom,false,false);});
    cmd(xyz,"Find Ground",[]{travelXYZ(custom.pos.x,custom.pos.y);});
    const char* saved="Teleport|Saved Locations";
    integer(saved,"Slot",places.slot,1,16);
    cmd(saved,"Save Position",[]{
        if(!ready())return;
        Actor p=player(),c=vehicle(p,false);
        auto v=currentView(c.ptr?c:p);places.write(&v);
    });
    cmd(saved,"Go to Location",[]{
        auto m=places.selected();
        if(m.stored)travel.start(m.view,false,true);else notify("Empty slot");
    });
    cmd(saved,"Delete Location",[]{places.write(nullptr);});
    const char* list="Teleport|Landmarks";
    cmd(list,"Fort Baxter",[]{travelXYZ(-1660,-220);});
    cmd(list,"Airport",[]{travelXYZ(-1497,-519);});
    cmd(list,"Ocean Beach",[]{travelXYZ(506,-1200);});
    cmd(list,"Viceport",[]{travelXYZ(-870,-1460);});
    cmd(list,"Leaf Links",[]{travelXYZ(30,170);});
    cmd(list,"Downtown",[]{travelXYZ(-965,1140);});
}
