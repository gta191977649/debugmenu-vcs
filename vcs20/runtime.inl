// fast_fix2 only. Init validates the API, executable fingerprint and image size.
// All dynamic objects are revalidated against their pool and generation.
uintptr_t imageBase;
template<class T> T readAt(uintptr_t address,T fallback={}){
    T v{};
    return address && vcs_read_bytes(address,&v,sizeof v) ? v : fallback;
}
template<class T> bool writeAt(uintptr_t address,T v){
    return address && vcs_write_bytes(address,&v,sizeof v);
}
struct Vec {
    float x,y,z;
    Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    Vec operator*(float v)const{return {x*v,y*v,z*v};}
    float len()const{return sqrtf(x*x+y*y+z*z);}
    bool valid()const{return fabsf(x)<3000 && fabsf(y)<3000 && z>-90 && z<1500;}
};
constexpr float rad=0.01745329252f;
using Ref=uint32_t;
struct Actor {
    Ref ref=absent;
    uintptr_t ptr=0;
    bool car=false;
    bool live()const{return ptr && (car?cars:peds).object(ref)==ptr;}
    bool operator==(const Actor& b)const{return ptr==b.ptr && ref==b.ref && car==b.car;}
    Vec position()const{return readAt<Vec>(ptr+0x38);}
    Vec forward()const{return readAt<Vec>(ptr+0x18);}
    int model()const{return readAt<uint16>(ptr+0x6c);}
};
Actor player(){
    const Ref id=playerHandle();
    return {id,peds.object(id),false};
}
Actor vehicle(Actor p,bool driver=true){
    if(!p.ptr || !readAt<uint8>(p.ptr+0x4e0))return {};
    uintptr_t obj=readAt<uintptr_t>(p.ptr+0x4d8);
    // GET_DRIVER_OF_CAR and the v2 car pool lookup, stride 0x768.
    uintptr_t pool=reinterpret_cast<uintptr_t(*)()>(cars.getPool)();
    if(!pool || !obj) return {};
    auto first=readAt<uintptr_t>(pool), flags=readAt<uintptr_t>(pool+8);
    if(!first || !flags || obj<first || (obj-first)%0x768)return {};
    auto index=(obj-first)/0x768;
    if(index>=readAt<Ref>(pool+16))return {};
    Ref id=Ref(index<<8)|readAt<uint8>(flags+index,0xff);
    if(cars.object(id)!=obj || (driver && readAt<uintptr_t>(obj+0x230)!=p.ptr))return {};
    return {id,obj,true};
}
Actor driving(){
    auto c=vehicle(player());
    if(!c.ptr)notify("Drive a vehicle first");
    return c;
}
bool waterModel(int model){
    switch(model){
#define VEHICLE(id,group,label,water) case id:return water;
#include "vehicles.inc"
#undef VEHICLE
    default:return false;
    }
}
bool aircraft(int model){
    switch(model){
#define VEHICLE(id,group,label,water) case id:return !strcmp(group,"Helicopters") || !strcmp(group,"Airplanes");
#include "vehicles.inc"
#undef VEHICLE
    default:return false;
    }
}
struct Flags {
    uint8 coords,heading,speed,memory,collision;
    uint8 god,carGod,oxygen,stamina,never,ammo,noReload;
    uint8 clock,lockWeather,withVehicle=1,freeCam,freeze,wire,hideFog,hideHud,hideRadar;
} opt;
int32 cash=10000,model=170,paint1,paint2,clockRate=1;
float carSpeed=30,gravity=1,traffic=1,crowds=1,simulation=1,lod=1;
uint8 lodOverride;
uintptr_t lodAddress;
using GravityFn=void(*)(uintptr_t);
GravityFn originalGravity;
void applyGravity(uintptr_t body){
    if(gravity==1){originalGravity(body);return;}
    Vec before=readAt<Vec>(body+0x84);
    originalGravity(body);
    auto change=readAt<Vec>(body+0x84)-before;
    if(change.len()>0)writeAt(body+0x84,before+change*gravity);
}
using GroundFn=float(*)(float,float,float,uint8*);
GroundFn groundQuery;
using InfoFn=uintptr_t(*)(uintptr_t);
InfoFn infoFor;
Actor parkedJet;
using RenderFn=void(*)(uintptr_t);
RenderFn renderPlane,renderEntity;
void drawPlane(uintptr_t ptr){
    // Missions can disable all air traffic (0534). Draw only our parked
    // aircraft through the engine's entity renderer, leaving traffic alone.
    if(parkedJet.ptr==ptr && parkedJet.live() && !readAt<uint8>(imageBase+0xcce280)){
        renderEntity(ptr);
        return;
    }
    renderPlane(ptr);
}
Ref createAirtrain(){
    const auto base=imageBase;
    if(!remoteSupported() ||
       !vcs_check_pattern(base+0x90ed60,"48 89 4C 24 08 55 57 48 81 EC E8 00 00 00") ||
       !vcs_check_pattern(base+0x906440,"44 88 44 24 18 89 54 24 10 48 89 4C 24 08") ||
       !vcs_check_pattern(base+0x6d2260,"48 89 4C 24 08 55 56 57 48 81 EC E0 00 00 00") ||
       !vcs_check_pattern(base+0x6a5750,"48 89 4C 24 08 55 57 48 81 EC E8 00 00 00") ||
       !vcs_check_pattern(base+0x682eb0,"48 89 4C 24 08 55 57 48 81 EC E8 00 00 00") ||
       !vcs_check_pattern(base+0x4be1c0,"48 89 54 24 10 48 89 4C 24 08 55 57"))return absent;
    // Mirror the engine's air traffic allocation at 906EB0. This is an
    // unpiloted scenery aircraft. Keep it static so it cannot inherit
    // a global flight path belonging to one of the three regular jets.
    if(!renderPlane){
        void* trampoline=nullptr;
        renderEntity=RenderFn(called(base+0x90bd6f));
        if(renderEntity!=RenderFn(base+0x6a4a60) ||
           !vcs_install_hook(base,base+0x90bd30,"48 89 4C 24 08 55 57 48 81 EC E8 00 00 00",
                             (void*)drawPlane,&trampoline))return absent;
        renderPlane=RenderFn(trampoline);
    }
    auto& previous=parkedJet;
    static Ref remove;
    auto pool=reinterpret_cast<uintptr_t(*)()>(cars.getPool)();
    if(!pool)return absent;
    auto storage=reinterpret_cast<uintptr_t(*)(size_t)>(base+0x90ed60)(0x3c0);
    if(!storage)return absent;
    auto plane=reinterpret_cast<uintptr_t(*)(uintptr_t,int,uint8)>(base+0x906440)(storage,280,4);
    if(!plane)return absent;
    auto ref=reinterpret_cast<Ref(*)(uintptr_t,uintptr_t)>(base+0x4be1c0)(pool,plane);
    if(cars.object(ref)!=plane)return absent;
    float yaw=job.heading*rad;
    writeAt(plane+8,Vec{cosf(yaw),sinf(yaw),0});
    writeAt(plane+0x18,Vec{-sinf(yaw),cosf(yaw),0});
    writeAt(plane+0x28,Vec{0,0,1});
    writeAt(plane+0x38,Vec{job.x,job.y,job.z+4.f});
    writeAt<uint16>(plane+0x3ac,0);
    writeAt<uint16>(plane+0x3b0,0);
    // Keep the parked plane in the local world sectors instead of
    // the special distant-flight list. Mirror the flight status bits.
    auto flags=readAt<Ref>(plane+0x60);
    writeAt(plane+0x60,(flags&~0x4000f8u)|0x4420u);
    writeAt<uint8>(plane+0x2ad,readAt<uint8>(plane+0x2ad)|8);
    // Push the final transform to the attached RenderWare frame as
    // CPlane::ProcessControl does at 90AE8A for aircraft in flight.
    reinterpret_cast<void(*)(uintptr_t)>(base+0x6d2260)(plane+8);
    reinterpret_cast<void(*)(uintptr_t)>(base+0x6a5750)(plane);
    reinterpret_cast<void(*)(uintptr_t)>(base+0x682eb0)(plane);
    if(previous.live() && previous.model()==280){
        remove=previous.ref;
        issue(scm_delete_car,&remove);
    }
    previous={ref,plane,true};
    return ref;
}
void finishRemoteCancel(){
    // 03A8 clears the remote car immediately but also arms its delayed
    // destruction. Cancel that timer only for our completed cancellation.
    auto ped=playerPed();
    auto info=ped && infoFor?infoFor(ped):0;
    if(info && !readAt<uintptr_t>(info+8,1) && !readAt<uint8>(info+0x10a,1) &&
       readAt<uint8>(info+0x108)==1 && writeAt<uint8>(info+0x108,0))
        logMessage("Remote cancellation complete");
}
using FogFn=uintptr_t(*)(uintptr_t,float);
FogFn originalFog;
uintptr_t setFogStart(uintptr_t rw,float distance){
    // Set RenderWare fog at the far clip for programmable pipelines.
    float farClip=opt.hideFog?readAt<float>(rw+0x4c):0;
    return originalFog(rw,farClip>1?farClip-0.01f:distance);
}
using FovFn=float(*)();
FovFn originalFov;
float readFov(){
    float overrideFov=cameraFov();
    return overrideFov>0?overrideFov:originalFov();
}
bool resolveTools(uintptr_t base){
    imageBase=base;
    // Verified against 01BB, 01FB, 0532 and the map's waypoint toggle.
    if(!vcs_check_pattern(base+0x89e780,"48 89 4C 24 08 55 57 48 81 EC 78 01 00 00") ||
       !vcs_check_pattern(base+0x8cf1a0,"48 89 4C 24 08 55 57 48 81 EC E8 00 00 00") ||
       !vcs_check_pattern(base+0x6a1050,"48 89 4C 24 08 55 57 48 81 EC F8 00 00 00") ||
       !vcs_check_pattern(base+0x644752,"0F B6 05 99 C1 46 01 48 69 C0 B0 01 00 00") ||
       !vcs_check_pattern(base+0x6851c0,"4C 89 4C 24 20 F3 0F 11 54 24 18 F3 0F 11 4C 24 10 F3 0F 11 44 24 08") ||
       !vcs_check_pattern(base+0x6415c0,"48 89 4C 24 08 55 57 48 81 EC F8 00 00 00 48 8D 6C 24 20") ||
       !vcs_check_pattern(base+0x659999,"83 3D 90 31 65 00 FF 0F 85 9A 01 00 00") ||
       !vcs_check_pattern(base+0x6abfec,"F3 0F 10 05 08 91 4C 00 F3 0F 59 00"))return false;
    groundQuery=GroundFn(base+0x6851c0);
    infoFor=InfoFn(base+0x6415c0);
    uintptr_t hit=0;
    if(!vcs_find_pattern_image(base,"48 8B 85 20 01 00 00 F3 0F 10 40 28 F3 0F 11 05 ?? ?? ?? ??",&hit))return false;
    lodAddress=vcs_resolve_rip32(hit+12,8,4);
    void* trampoline=nullptr;
    // Scale only the gravity contribution. The 0.008 constant is shared by
    // suspension and projectile code and must never be edited globally.
    if(!vcs_memory_readable(lodAddress,4) ||
       !vcs_install_hook(base,base+0x6abc00,"48 89 4C 24 08 55 56 57 48 81 EC F0 03 00 00",
                         (void*)applyGravity,&trampoline))return false;
    originalGravity=GravityFn(trampoline);
    if(!vcs_install_hook(base,base+0x5c18b0,"40 55 57 48 81 EC F8 00 00 00",
                         (void*)readFov,&trampoline))return false;
    originalFov=FovFn(trampoline);
    if(!vcs_install_hook(base,base+0x6c8970,"F3 0F 11 4C 24 10 48 89 4C 24 08",
                         (void*)setFogStart,&trampoline))return false;
    originalFog=FogFn(trampoline);
    return true;
}

// Snapshot only bits changed by this plugin. Never restore an entire flag word
// or write through a stale handle after a pool slot has been reused.
template<class T> struct Override {
    Actor owner{};
    uintptr_t address=0;
    T mask{},original{},last{};
    void release(){
        if(address && owner.live()){
            T cur=readAt<T>(address);
            if((cur&mask)==last)writeAt<T>(address,(cur&~mask)|original);
        }
        address=0;
    }
    void set(Actor a,uintptr_t addr,T m,T v,bool enabled){
        if(address && (!(owner==a) || address!=addr || !enabled))release();
        if(!enabled || !a.ptr || !addr)return;
        T cur;
        if(!vcs_read_bytes(addr,&cur,sizeof cur))return;
        if(!address){owner=a;address=addr;mask=m;original=cur&m;}
        last=v&m;
        if((cur&m)!=last)writeAt<T>(addr,(cur&~m)|last);
    }
};
struct Protections {
    Override<Ref> pedProofs,carProofs;
    Override<uint8> damage,carDamage,air,endurance;
    void tick(Actor p,Actor c){
        // 04F0 sets the player damage flag and six proof bits. 01B2
        // covers five vehicle proofs, 0275 governs damage separately.
        pedProofs.set(p,p.ptr+0x60,0x3e020000,0x3e020000,opt.god);
        damage.set(p,p.ptr+0x841,1,0,opt.god);
        carProofs.set(c,c.ptr+0x60,0x1e020000,0x1e020000,opt.god||opt.carGod);
        carDamage.set(c,c.ptr+0x2af,0x40,0,opt.god||opt.carGod);
        auto info=p.ptr?infoFor(p.ptr):0;
        air.set(p,info?info+0x180:0,1,1,opt.god||opt.oxygen);
        endurance.set(p,info?info+0x174:0,1,1,opt.stamina);
    }
} protection;
Ref armourPed,armour=unknown,moneyPed,queryPed,score=unknown;
void giveArmour(){
    if(!ready())return;
    armourPed=queryPed=playerHandle();armour=unknown;
    if(issue(scm_add_armour_to_char,&armourPed,100))
        issue(scm_get_char_armour,&queryPed,&armour);
}
void addMoney(){
    if(!ready())return;
    moneyPed=queryPed=playerHandle();score=unknown;
    if(issue(scm_add_score,&moneyPed,cash))issue(scm_store_score,&queryPed,&score);
}
void pollPlayer(){
    if(armour!=unknown){notify("Armour: %u",armour);armour=unknown;}
    if(score!=unknown){notify("Money: $%u",score);score=unknown;}
    static Tick next;
    if(opt.never && now>=next){
        next=now+400;
        wanted=0;results.wantedPlayer=playerHandle();
        issue(scm_clear_wanted_level,&results.wantedPlayer);
    }
}
void toggleEntry(const char* path,const char* title,uint8& flag,TriggerFunc change=nullptr){
    auto entry=DebugMenuAddUInt8(path,title,&flag,change,1,0,1,switches);
    DebugMenuEntrySetWrap(entry,true);
    extraToggles.push_back(entry);
}
void cmd(const char* path,const char* label,TriggerFunc fn){DebugMenuAddCmd(path,label,fn);}
void integer(const char* path,const char* label,int32& n,int min,int max,int step=1,TriggerFunc fn=nullptr){
    DebugMenuAddInt32(path,label,&n,fn,step,min,max,nullptr);
}
void decimal(const char* path,const char* label,float& n,float step,float min,float max,TriggerFunc fn=nullptr){
    DebugMenuAddFloat32(path,label,&n,fn,step,min,max);
}
void registerPlayer(){
    toggleEntry("Debug","Show Coordinates",opt.coords);
    toggleEntry("Debug","Show Heading",opt.heading);
    toggleEntry("Debug","Show Speed",opt.speed);
    toggleEntry("Debug","Show Memory",opt.memory);
    toggleEntry("Debug","Show Collision",opt.collision);
    cmd("Player","Give Armour",giveArmour);
    toggleEntry("Player","God Mode",opt.god);
    toggleEntry("Player","Infinite Stamina",opt.stamina);
    toggleEntry("Player","Infinite Oxygen",opt.oxygen);
    integer("Player","Cash Amount",cash,-1000000,1000000,1000);
    cmd("Player","Add Money",addMoney);
    toggleEntry("Player","Never Wanted",opt.never);
    cmd("Player","Clear Wanted Level",[]{wanted=0;setWanted();});
    cmd("Player","Add Two Stars",[]{wanted=std::min(6,wanted+2);setWanted();});
}
