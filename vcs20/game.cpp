// VCS20 fast_fix2. Script execution uses the stock v0.5.16 SDK queue.
// Streaming and player pose follow examples/carspawn (MIT, 2026 cds4r).
#include "platform.h"
#include <vcsplugin.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>
#include <psapi.h>

namespace {
constexpr uint32_t unknown=0x7fffffff, absent=0xffffffff;
using Tick=ULONGLONG;
Tick now;
bool scripting;
int32 hours=12,minutes,wanted,weather;
MenuEntry *fpsEntry,*versionEntry,*statusEntry;
const char* weathers[]={"Sunny","Cloudy","Rainy","Foggy","Extra Sunny","Hurricane"};
const char* switches[]={"Off","On"};
const char* robotPath="Vehicles|Special Vehicles|Domestobot";

uintptr_t getPedAddr,streaming;
uintptr_t called(uintptr_t site) {
    if(!vcs_check_pattern(site,"E8 ?? ?? ?? ??")) return 0;
    return vcs_follow_jmp(vcs_resolve_rip32(site,5,1));
}

// Verify SCM handles before submitting commands that dereference objects.
// Use the game's own pool lookups, resolved with the v2 signature helpers.
// Signatures are the lookup sites in ALTER_WANTED_LEVEL and
// OVERRIDE_CAR_REMOTE_CONTROL, verified on the hash accepted by Init.
struct Pool {
    uintptr_t getPool=0,lookup=0;
    bool resolve(uintptr_t base,const char* sig) {
        uintptr_t hit=0;
        if(vcs_find_pattern_image_all(base,sig,&hit,1)!=1) return false;
        getPool=called(hit);lookup=called(hit+25);
        return getPool && lookup && vcs_check_pattern(getPool,"40 55 57 48 81 EC E8 00 00 00");
    }
    uintptr_t object(uint32_t ref)const {
        if(!lookup || !getPool || ref==absent || ref==unknown) return 0;
        auto pool=reinterpret_cast<uintptr_t(*)()>(getPool)();
        if(!pool || !vcs_memory_readable(pool,20)) return 0;
        auto capacity=vcs_read_i32(pool+16);
        if(capacity<=0 || (ref>>8)>=uint32_t(capacity)) return 0;
        return reinterpret_cast<uintptr_t(*)(uintptr_t,uint32_t)>(lookup)(pool,ref);
    }
} peds,cars;

bool resolve(uintptr_t base) {
    uintptr_t nearSite=0,load=0;
    if(!vcs_find_pattern_image(base,
        "40 55 57 48 81 EC F8 00 00 00 48 8D 6C 24 30 48 8D 0D ?? ?? ?? ?? "
        "E8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 85 C0",&nearSite)) return false;
    auto vehicle=called(nearSite+0x1b);
    if(!vehicle || !(getPedAddr=called(vehicle+0x1b))) return false;
    if(!vcs_find_pattern_image(base,
        "89 4C 24 08 55 57 48 81 EC F8 00 00 00 48 8D 6C 24 20 48 8D 0D ?? ?? ?? ?? "
        "E8 ?? ?? ?? ?? 48 63 85 F0 00 00 00 48 6B C0 20 48 8D 0D ?? ?? ?? ?? "
        "0F B6 44 01 10 83 F8 01 75 0C",&load)) return false;
    streaming=vcs_resolve_rip32(load+0x29,7,3);
    return streaming && vcs_memory_readable(streaming+280*32+16,1) &&
        peds.resolve(base,"E8 ?? ?? ?? ?? 48 8B 95 20 14 00 00 48 8B 8D 18 14 00 00 8B 14 0A 48 8B C8 E8 7B B5 E8 FF") &&
        cars.resolve(base,"E8 ?? ?? ?? ?? 48 8B 95 B0 12 00 00 48 8B 8D A8 12 00 00 8B 14 0A 48 8B C8 E8 4B AD E5 FF");
}
uintptr_t playerPed(){
    if(!scripting || !vcs_script_space()) return 0;
    return reinterpret_cast<uintptr_t(*)()>(getPedAddr)();
}
uint32_t playerHandle(){
    auto ped=playerPed();
    if(!ped) return absent;
    // main.scm CREATE_PLAYER stores its result in global CF A5. The SDK's
    // global space is word indexed, starting at CD 00. Never write this slot.
    auto handle=uint32_t(vcs_read_i32(uintptr_t(vcs_script_space())+4*0x2a5));
    return peds.object(handle)==ped ? handle : absent;
}
struct Pose { float x,y,z,fx,fy; };
bool pose(Pose& p){
    auto obj=playerPed();
    uint8 inCar;
    if(!obj || !vcs_read_bytes(obj+0x4e0,&inCar,1)) return false;
    if(inCar) obj=vcs_read_u64(obj+0x4d8);
    return obj && vcs_read_bytes(obj+0x38,&p.x,12) && vcs_read_bytes(obj+0x18,&p.fx,8)
        && std::isfinite(p.x+p.y+p.z+p.fx+p.fy);
}
int bits(float f){int i;memcpy(&i,&f,4);return i;}
float value(uint32_t u){float f;memcpy(&f,&u,4);return f;}

// The SDK copies 'v' operands back after execution. Every pointer passed to
// vcs_script_command must outlive its queued script, including inputs.
struct Results {
    uint32_t ped,healthPlayer,wantedPlayer,checkPlayer,h=unknown,m=unknown,level=unknown,hp=unknown;
    uint32_t index=0,remote=unknown,spawn=unknown,boatX=unknown,boatY=unknown,boatZ=unknown;
    uint32_t turnCar,speedCar,cameraCar,releaseCar,controlPlayer;
} results;

template<typename... T>
bool issue(const VCSScriptCommand& cmd,T... args){
    if(scripting && vcs_script_space() && vcs_script_command(&cmd,args...)) return true;
    notify("Script queue unavailable (%04X)",cmd.opcode);
    return false;
}
bool ready(){
    if(playerHandle()!=absent) return true;
    notify(scripting?"Enter gameplay first":"Script API unavailable");
    return false;
}
void setTime(){
    if(ready() && issue(scm_set_time_of_day,hours,minutes)){
        results.h=results.m=unknown;
        issue(scm_get_time_of_day,&results.h,&results.m);
    }
}
void setWanted(){
    if(!ready()) return;
    results.wantedPlayer=results.checkPlayer=playerHandle();
    if(wanted ? issue(scm_alter_wanted_level,&results.wantedPlayer,wanted) :
                issue(scm_clear_wanted_level,&results.wantedPlayer)){
        results.level=unknown;
        issue(scm_store_wanted_level,&results.checkPlayer,&results.level);
    }
}
void restoreHealth(){
    if(!ready())return;
    results.healthPlayer=results.ped=playerHandle();
    results.hp=unknown;
    if(issue(scm_set_char_health,&results.healthPlayer,100))
        issue(scm_get_char_health,&results.ped,&results.hp);
}
void forceWeather(){
    if(ready() && issue(scm_force_weather_now,weather)) notify("Weather requested: %s",weathers[weather]);
}
void releaseWeather(){
    if(ready() && issue(scm_release_weather)) notify("Natural weather requested");
}


enum class Stage {Idle,Check,Water,Loading,Creating,Takeover,Native,Simulated,Stopping};
struct Spawn {
    Stage stage=Stage::Idle;
    int id=0;
    bool control=false;
    float x=0,y=0,z=0,heading=0;
    uint32_t handle=absent,owner=absent;
    Tick since=0,poll=0;
    void step(Stage next){stage=next;since=now;}
} job;
void releaseCar(){
    if(job.handle!=absent && cars.object(job.handle)){
        results.releaseCar=job.handle;
        issue(scm_mark_car_as_no_longer_needed,&results.releaseCar);
    }
    job=Spawn{};
}
bool queryRemote(){
    results.remote=unknown;
    return issue(scm_get_remote_controlled_car,&results.index,&results.remote);
}
void load(){
    if(issue(scm_request_model,job.id)){
        if(issue(scm_load_all_models_now)){job.step(Stage::Loading);return;}
        issue(scm_mark_model_as_no_longer_needed,job.id);
    }
    job=Spawn{};
}
bool remoteSupported();
void spawn(int id,bool water,bool control=false){
    if(control && !remoteSupported()){notify("Remote API validation failed");return;}
    if(control && freeCameraActive()){notify("Exit Free Camera first");return;}
    if(job.stage!=Stage::Idle){notify("Finish the current spawn or remote session first");return;}
    Pose p;
    if(!ready() || !pose(p)) return;
    if(control){
        uint8 inCar=1;
        vcs_read_bytes(playerPed()+0x4e0,&inCar,1);
        if(inCar){notify("Exit your vehicle before remote control");return;}
    }
    job.id=id; job.control=control; job.owner=playerHandle();
    float dist=id==208?3.f:id==280?38.f:8.f;
    job.x=p.x+p.fx*dist; job.y=p.y+p.fy*dist; job.z=p.z;
    job.heading=atan2f(-p.fx,p.fy)*57.29578f;
    logMessage("Spawn request %d remote=%d",id,int(control));
    if(water){
        results.boatX=results.boatY=results.boatZ=unknown;
        // v2 declares 'iii' for these three single-precision SCM words.
        if(issue(scm_get_closest_water_node,bits(job.x),bits(job.y),bits(job.z),
                 &results.boatX,&results.boatY,&results.boatZ)) job.step(Stage::Water);
    }else if(control){
        if(queryRemote())job.step(Stage::Check);
    }else load();
}
void stopRemote(){
    if(job.stage==Stage::Simulated){
        if(cars.object(job.handle)) issue(scm_set_car_forward_speed,&results.speedCar,0.0);
        issue(scm_restore_camera);
        if(job.owner==playerHandle()) issue(scm_set_player_control,&results.controlPlayer,1);
        releaseCar();notify("Remote control stopped");
    }else if(job.stage==Stage::Native || job.stage==Stage::Takeover){
        if(results.remote!=unknown && results.remote!=absent && results.remote!=job.handle){
            releaseCar();return;
        }
        if(issue(scm_cancel_remote_mode)){
            job.step(Stage::Stopping);
            queryRemote();
        }
    }else if(job.control && job.stage!=Stage::Stopping){
        if(job.stage==Stage::Loading) issue(scm_mark_model_as_no_longer_needed,job.id);
        if(job.stage==Stage::Creating) job.control=false;
        else job=Spawn{};
        notify("Remote request cancelled");
    }
}
void simulate(){
    if(!cars.object(job.handle) || results.remote!=absent || playerHandle()!=job.owner){
        releaseCar();return;
    }
    results.controlPlayer=job.owner;
    results.cameraCar=results.speedCar=results.turnCar=job.handle;
    if(!issue(scm_set_player_control,&results.controlPlayer,0)) {releaseCar();return;}
    job.step(Stage::Simulated);
    if(!issue(scm_point_camera_at_car,&results.cameraCar,18,2)){stopRemote();return;}
    notify("Simulated remote | WASD | F7 to exit");
}
void finishRemoteCancel();
uint32_t createAirtrain();
void updateSpawn(bool focused){
    if(job.stage==Stage::Idle)return;
    Tick age=now-job.since;
    auto& r=results;
    if(playerHandle()!=job.owner){
        logMessage("Player changed, discarding session");
        if(job.stage==Stage::Simulated && playerPed()) issue(scm_restore_camera);
        job=Spawn{};return;
    }
    if(job.control && !focused && job.stage!=Stage::Stopping) stopRemote();
    switch(job.stage){
    case Stage::Check:
        if(r.remote!=unknown){
            if(job.control && r.remote==absent) load();
            else {job=Spawn{};notify("Remote control unavailable");}
        }else if(age>4000){job=Spawn{};notify("Remote check timed out");}
        break;
    case Stage::Water:
        if(r.boatX!=unknown && r.boatY!=unknown && r.boatZ!=unknown){
            float x=value(r.boatX),y=value(r.boatY),z=value(r.boatZ);
            if(!std::isfinite(x+y+z) || hypotf(x-job.x,y-job.y)>65.f || (x==0 && y==0)){
                notify("Move closer to open water");job=Spawn{};break;
            }
            job.x=x;job.y=y;job.z=6.5f; // Data/water.dat sea level = 6
            load();
        }else if(age>4000){job=Spawn{};notify("Water node unavailable");}
        break;
    case Stage::Loading:{
        uint8 loaded=0;
        vcs_read_bytes(streaming+job.id*32+16,&loaded,1);
        if(loaded==1){
            // 0048 builds an automobile for model 280 and dereferences
            // a missing wheel frame. Only the flight system uses CPlane.
            if(job.id==280){
                auto ref=createAirtrain();
                issue(scm_mark_model_as_no_longer_needed,job.id);
                if(ref!=absent)notify("Spawned model 280");
                else notify("Airtrain creation failed");
                job=Spawn{};
                break;
            }
            r.spawn=unknown;
            bool ok=issue(scm_create_car,job.id,double(job.x),double(job.y),double(job.z),&r.spawn);
            issue(scm_mark_model_as_no_longer_needed,job.id);
            if(ok)job.step(Stage::Creating);else job=Spawn{};
        }else if(age>4500){
            issue(scm_mark_model_as_no_longer_needed,job.id);
            notify("Model %d could not load",job.id);job=Spawn{};
        }
        break;
    }
    case Stage::Creating:
        if(r.spawn==unknown){
            if(age>4500){notify("Spawn timed out");job=Spawn{};}
            break;
        }
        job.handle=r.spawn;
        if(!cars.object(job.handle)){notify("Invalid vehicle handle for %d",job.id);job=Spawn{};break;}
        notify("Spawned model %d",job.id);
        r.turnCar=job.handle;
        issue(scm_set_car_heading,&r.turnCar,double(job.heading));
        if(!job.control){releaseCar();break;}
        menuOpen=false;
        // Domo Arigato uses 03A7 <BOBO> <zero> in main.scm.
        if(issue(scm_override_car_remote_control,int(job.handle),0)){
            job.step(Stage::Takeover);queryRemote();
        }else releaseCar();
        break;
    case Stage::Takeover:
    case Stage::Native:
    case Stage::Stopping:
        if(job.stage==Stage::Stopping)finishRemoteCancel();
        if(r.remote==unknown){
            if(age>4500 && now-job.poll>500){queryRemote();job.poll=now;}
            break;
        }
        if(r.remote!=absent && r.remote!=job.handle){
            notify("Another remote session is active");releaseCar();break;
        }
        if(r.remote==job.handle){
            if(job.stage==Stage::Takeover){
                job.step(Stage::Native);notify("Domestobot remote | F7 to exit");
            }
            if(job.stage==Stage::Stopping && age>1000){
                issue(scm_cancel_remote_mode);job.since=now;
            }
            if(!cars.object(job.handle) && job.stage==Stage::Native){stopRemote();break;}
        }else if(job.stage==Stage::Takeover){
            if(age>600){simulate();break;}
        }else{
            issue(scm_restore_camera);
            releaseCar();notify("Remote control stopped");break;
        }
        if(now-job.poll>=120){job.poll=now;queryRemote();}
        break;
    case Stage::Simulated:
        if(!cars.object(job.handle)){stopRemote();break;}
        if(now-job.poll>=45){
            job.poll=now;
            auto held=[](int k){return !menuOpen && (GetAsyncKeyState(k)&0x8000)!=0;};
            int turn=held('A')-held('D');
            if(turn){
                job.heading+=4.f*turn;
                issue(scm_set_car_heading,&r.turnCar,double(job.heading));
            }
            issue(scm_set_car_forward_speed,&r.speedCar,6.0*(held('W')-held('S')));
        }
        break;
    default: break;
    }
}
#include "extension.inl"
} // namespace

int debugStyle(MenuEntry* entry,int style){
    if(entry==fpsEntry)return style|FONT_FPS;
    if(entry==versionEntry)return style|FONT_VERSION;
    return style;
}

const char* pluginStatus(){
    return scripting ? "Plugin Status: API v2 | SCM ready" : "Plugin Status: API v2 | SCM unavailable";
}
bool isHudToggle(MenuEntry* entry){
    return entry && (entry==fpsEntry || entry==versionEntry || entry==statusEntry || std::find(extraToggles.begin(),extraToggles.end(),entry)!=extraToggles.end());
}
void registerHud(){
    auto toggle=[](const char* title,uint8& flag){
        auto entry=DebugMenuAddUInt8("Debug",title,&flag,nullptr,1,0,1,switches);
        DebugMenuEntrySetWrap(entry,true);
        return entry;
    };
    fpsEntry=toggle("Show FPS",hud.fps);
    versionEntry=toggle("Show Game Version",hud.version);
    statusEntry=toggle("Show Plugin Status",hud.status);
}

void registerGame(uintptr_t base){
    scripting=resolve(base) && vcs_script_init(base);
    logMessage("v2 script API: %s",scripting?"initialized":"unavailable");
    DebugMenuAddCmd("Player","Restore Health",restoreHealth);
    DebugMenuAddInt32("Player","Wanted Level",&wanted,setWanted,1,0,6,nullptr);
    DebugMenuEntrySetWrap(DebugMenuAddInt32("Time","Hours",&hours,setTime,1,0,23,nullptr),true);
    DebugMenuEntrySetWrap(DebugMenuAddInt32("Time","Minutes",&minutes,setTime,1,0,59,nullptr),true);
    DebugMenuEntrySetWrap(DebugMenuAddInt32("Weather","Force Weather",&weather,forceWeather,1,0,5,weathers),true);
    DebugMenuAddCmd("Weather","Apply Weather",forceWeather);
    DebugMenuAddCmd("Weather","Release Weather",[]{opt.lockWeather=0;releaseWeather();});
    registerHud();
    registerTools(base);
    for(auto name:{"Cars","Motorcycles","Bicycles","Boats & Watercraft","Helicopters","Airplanes",
                   "Emergency Vehicles","Military Vehicles","Special Vehicles"}){
        char path[80];snprintf(path,sizeof path,"Vehicles|%s",name);findMenu(path);
    }
    DebugMenuAddCmd(robotPath,"Spawn",[]{spawn(208,false);});
    DebugMenuAddCmd(robotPath,"Spawn & Control",[]{spawn(208,false,true);});
    DebugMenuAddCmd(robotPath,"Stop Remote Control",stopRemote);
#define VEHICLE(id,group,label,water) if constexpr(id!=208) \
    DebugMenuAddCmd("Vehicles|" group,label,[]{spawn(id,water);});
#include "vehicles.inc"
#undef VEHICLE
}
void syncValues(){
    if(playerHandle()==absent) return;
    results.h=results.m=results.level=unknown;
    results.checkPlayer=playerHandle();
    issue(scm_get_time_of_day,&results.h,&results.m);
    issue(scm_store_wanted_level,&results.checkPlayer,&results.level);
}
void tickGame(bool focused,int mx,int my){
    now=GetTickCount64();
    static bool last;
    bool exit=focused && (GetAsyncKeyState(VK_F7)&0x8000);
    if(exit && !last && job.control)stopRemote();
    last=exit;
    auto& r=results;
    if(r.h!=unknown && r.m!=unknown){
        if(r.h<24 && r.m<60){hours=r.h;minutes=r.m;}
        logMessage("Time readback %u:%02u",r.h,r.m);r.h=r.m=unknown;
    }
    if(r.level!=unknown){
        if(r.level<=6)wanted=r.level;
        logMessage("Wanted readback %u",r.level);r.level=unknown;
    }
    if(r.hp!=unknown){notify("Health: %u",r.hp);r.hp=unknown;}
    updateSpawn(focused);
    updateTools(focused,mx,my);
}
