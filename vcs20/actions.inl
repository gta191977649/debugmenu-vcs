// Slot, clip and model data from fast_fix2 weapon.dat. Rocket and HeliCannon
// are projectile/vehicle types, not selectable inventory items.
struct Weapon {const char* name;int model,clip,slot;};
constexpr Weapon weapons[]={
    {"Unarmed",-1,0,0},{"Brass Knuckles",331,0,0},{"Butterfly Knife",332,0,1},
    {"Golf Club",333,0,1},{"Nightstick",334,0,1},{"Knife",335,0,1},{"Baseball Bat",336,0,1},
    {"Axe",337,0,1},{"Gaff Hook",338,0,1},{"Machete",339,0,1},{"Katana",340,0,1},
    {"Chainsaw",341,0,1},{"Grenades",342,1,2},{"Remote Grenades",342,1,2},
    {"Land Mine",368,1,2},{"Sea Mine",369,1,2},{"Tear Gas",343,1,2},{"Molotovs",344,1,2},
    {nullptr,345,0,2},{"Pistol",346,17,3},{"Python",347,6,3},
    {"Shotgun",349,1,4},{"SPAS-12",350,7,4},{"Stubby Shotgun",351,1,4},
    {"Skorpion",353,50,5},{"Uzi",354,30,5},{"Silenced Ingram",355,30,5},
    {"MP5",356,30,5},{"M16",352,30,6},{"AK-47",348,30,6},
    {"Sniper Rifle",357,1,8},{"Laser Sight Sniper",358,7,8},
    {"Rocket Launcher",359,1,7},{"Flamethrower",360,500,7},{"M249",361,100,7},
    {"Minigun",362,500,7},{"Detonator",363,0,9},{nullptr,361,0,7},
    {"Camera",364,36,9},{"Binoculars",367,0,9}
};
constexpr int kits[][10]={
    {1,6,12,19,21,25,29,32,30,38},{1,10,17,20,23,26,28,33,31,39},{1,11,16,20,22,27,28,35,31,38}
};
const char* weaponNames[40];
int32 weaponIndex,weaponCount,ammoCount=500;
int weaponIds[40];
// Both mine models have a null animation dependency in default.ide, but
// weapon.dat uses the grenade throw. 0443 resolves group 22 to "grenade".
constexpr int throwGroup=22;
bool throwAnimationsReady(){
    // The game's association lookup at 3E2530 uses this group's array.
    const auto groups=readAt<uintptr_t>(imageBase+0xcc2ae8);
    return groups && readAt<uintptr_t>(groups+throwGroup*0x20+8)!=0;
}
bool enableSeaMineThrow(){
    // fast_fix2's Fire switch sends type 15 to "Unknown weapon type",
    // leaving fired uninitialized. Its projectile routine handles 14 and
    // 15 separately. Share the throw entry and keep the actual weapon ID.
    // Validate the dispatch and only change the one in-memory table entry.
    auto table=imageBase+0x92f294;
    if(!vcs_check_pattern(imageBase+0x92e737,"8B 84 81 94 F2 92 00 48 03 C1 FF E0") ||
       !vcs_check_pattern(table,"CB E9 92 00 CB E9 92 00 09 EC 92 00 ?? ?? ?? ?? CB E9 92 00") ||
       !vcs_check_pattern(imageBase+0x9253d2,"83 BD 88 07 00 00 0F"))return false;
    auto entry=table+3*sizeof(uint32);
    auto target=readAt<uint32>(table+2*sizeof(uint32));
    auto current=readAt<uint32>(entry);
    return current==target || (current==0x92eda5 && writeAt(entry,target));
}
struct Arsenal {
    int list[40]{},length=0,cursor=0;
    bool loading=false;
    Tick deadline=0;
    Actor owner;
    Ref target[40]{};
    void start(int mode){
        if(length || !ready())return;
        owner=player();cursor=0;
        if(mode==-1)list[length++]=weaponIds[weaponIndex];
        else if(mode==-2){
            for(int i=0;i<weaponCount;i++)list[length++]=weaponIds[i];
            notify("Giving all weapons - one per slot remains");
        }else for(int w:kits[mode])list[length++]=w;
    }
    void tick(Actor p){
        if(!length)return;
        auto id=list[cursor];
        auto& w=weapons[id];
        const bool mine=id==14 || id==15;
        if(!(p==owner)){
            if(loading)issue(scm_mark_model_as_no_longer_needed,w.model);
            length=cursor=0;loading=false;return;
        }
        if(!loading){
            if(id==15 && !enableSeaMineThrow()){
                notify("Sea Mine dispatch check failed");length=0;return;
            }
            // Keep the shared animation block available after weapon swaps.
            // REMOVE_ANIMS would forcibly unload it for other users too.
            if(mine && !issue(scm_request_anims,throwGroup)){length=0;return;}
            if(!issue(scm_request_model,w.model)){length=0;return;}
            if(!issue(scm_load_all_models_now)){issue(scm_mark_model_as_no_longer_needed,w.model);length=0;return;}
            deadline=now+5000;loading=true;return;
        }
        if(readAt<uint8>(streaming+w.model*32+16)!=1 || (mine && !throwAnimationsReady())){
            if(now<deadline)return;
            issue(scm_mark_model_as_no_longer_needed,w.model);
            notify("Weapon load failed: %s",w.name);length=0;loading=false;return;
        }
        target[id]=p.ref;
        bool ok=issue(scm_give_weapon_to_char,&target[id],id,w.clip?ammoCount:1);
        issue(scm_mark_model_as_no_longer_needed,w.model);
        loading=false;
        if(!ok){length=0;return;}
        if(++cursor==length){
            if(length==1)notify("Given: %s",w.name);
            else notify("Weapon set complete (%d)",length);
            length=0;
        }
    }
} arsenal;
void ammoTick(Actor p){
    if(!opt.noReload && !opt.ammo)return;
    // 02C0 and 03FA use the current slot. 028B reads total ammo at +12.
    unsigned slot=readAt<uint8>(p.ptr+0x66c,255);
    if(slot>=10)return;
    auto addr=p.ptr+0x570+slot*24;
    unsigned id=readAt<unsigned>(addr,99);
    if(id>=std::size(weapons) || !weapons[id].clip || unsigned(weapons[id].slot)!=slot)return;
    int total=readAt<int>(addr+12);
    int clip=readAt<int>(addr+8);
    if(opt.ammo && total<9999){total=9999;writeAt(addr+12,total);}
    if(opt.noReload && clip<std::min(weapons[id].clip,total))
        writeAt(addr+8,std::min(weapons[id].clip,total));
}
void registerWeapons(){
    for(int i=1;i<int(std::size(weapons));i++)if(weapons[i].name){
        weaponNames[weaponCount]=weapons[i].name;weaponIds[weaponCount++]=i;
    }
    const char* w="Weapons";
    DebugMenuEntrySetWrap(DebugMenuAddInt32(w,"Weapon",&weaponIndex,nullptr,1,0,weaponCount-1,weaponNames),true);
    integer(w,"Ammo Amount",ammoCount,10,9990,10);
    cmd(w,"Give Weapon",[]{arsenal.start(-1);});
    cmd(w,"Give All Weapons",[]{arsenal.start(-2);});
    cmd(w,"Weapon Set 1",[]{arsenal.start(0);});
    cmd(w,"Weapon Set 2",[]{arsenal.start(1);});
    cmd(w,"Weapon Set 3",[]{arsenal.start(2);});
    toggleEntry(w,"Infinite Ammo",opt.ammo);
    toggleEntry(w,"No Reload",opt.noReload);
}

struct CarAction {
    Actor target,owner;
    Ref repair,paint,boost,exit,remove;
    Tick deadline=0;
    void erase(){
        if(deadline || job.control || opt.freeCam){notify("Finish the current control session first");return;}
        target=driving();if(!target.ptr)return;
        owner=player();exit=owner.ref;
        Vec f=target.forward();
        auto v=target.position()+Vec{f.y*3,-f.x*3,1};
        if(issue(scm_warp_char_from_car_to_coord,&exit,v.x,v.y,v.z))deadline=now+3000;
    }
    void tick(Actor p){
        if(!deadline)return;
        if(now>deadline || !(p==owner) || !target.live()){
            deadline=0;notify("Vehicle deletion cancelled");return;
        }
        if(readAt<uint8>(p.ptr+0x4e0))return;
        deadline=0;
        // Do not delete an occupied vehicle.
        for(int i=0;i<9;i++)if(readAt<uintptr_t>(target.ptr+0x230+8*i)){
            notify("Vehicle still occupied");return;
        }
        remove=target.ref;issue(scm_delete_car,&remove);
    }
} carAction;
void registerVehicles(){
    const char* v="Vehicles";
    integer(v,"Model ID",model,170,280);
    cmd(v,"Spawn by ID",[]{spawn(model,waterModel(model));});
    toggleEntry(v,"Vehicle God Mode",opt.carGod);
    cmd(v,"Repair Vehicle",[]{
        auto c=driving();if(!c.ptr)return;
        carAction.repair=c.ref;
        float maximum=readAt<float>(c.ptr+0x2bc);
        if(maximum<1 || maximum>100000 || !std::isfinite(maximum))maximum=1000;
        if(issue(scm_set_car_health,&carAction.repair,int(maximum)))repairBody(c);
    });
    cmd(v,"Flip Upright",[]{
        auto c=driving();if(!c.ptr)return;
        Vec f=c.forward();f.z=0;
        f=f.len()<0.001f?Vec{0,1,0}:f*(1.f/f.len());
        writeAt(c.ptr+8,Vec{f.y,-f.x,0});writeAt(c.ptr+0x18,f);
        writeAt(c.ptr+0x28,Vec{0,0,1});writeAt(c.ptr+0x90,Vec{});
        auto pos=c.position();pos.z+=0.6f;writeAt(c.ptr+0x38,pos);
    });
    integer(v,"Primary Colour",paint1,0,94);
    integer(v,"Secondary Colour",paint2,0,94);
    cmd(v,"Apply Colours",[]{
        auto c=driving();if(!c.ptr)return;
        carAction.paint=c.ref;issue(scm_change_car_colour,&carAction.paint,paint1,paint2);
    });
    decimal(v,"Forward Speed",carSpeed,1,0,120);
    cmd(v,"Boost",[]{
        auto c=driving();if(!c.ptr)return;
        carAction.boost=c.ref;issue(scm_set_car_forward_speed,&carAction.boost,carSpeed);
    });
    cmd(v,"Delete Current Vehicle",[]{carAction.erase();});
}
void displayHUD(){if(ready())issue(scm_display_hud,int(!opt.hideHud));}
void setScale(){if(ready())issue(scm_set_time_scale,opt.freeze && opt.freeCam?0.0:double(simulation));}
void setClockRate(){
    static unsigned normal;
    if(!ready())return;
    auto interval=imageBase+0x19a7c88;
    if(!normal)normal=readAt<unsigned>(interval);
    if(normal>=20 && normal<=60000)writeAt(interval,normal/unsigned(clockRate));
}
void worldTick(){
    static Tick lastWeather;
    static float lastLod;
    if(opt.lockWeather && now>=lastWeather){
        lastWeather=now+1000;issue(scm_force_weather_now,weather);
    }
    if(lodOverride){
        float current=readAt<float>(lodAddress);
        if(!lastLod || current!=lod)lastLod=current;
        if(current!=lod)writeAt(lodAddress,lod);
    }else if(lastLod){writeAt(lodAddress,lastLod);lastLod=0;}
}
void registerEnvironment(){
    decimal("World","Traffic Density",traffic,0.1f,0,3,[]{if(ready())issue(scm_set_car_density_multiplier,traffic);});
    decimal("World","Pedestrian Density",crowds,0.1f,0,3,[]{if(ready())issue(scm_set_ped_density_multiplier,crowds);});
    decimal("World","Gravity Scale",gravity,0.1f,0,3);
    decimal("World","Game Speed",simulation,0.1f,0.1f,3,setScale);
    cmd("World","Restore Defaults",[]{
        if(!ready())return;
        gravity=simulation=traffic=crowds=1;
        issue(scm_set_car_density_multiplier,1.0);issue(scm_set_ped_density_multiplier,1.0);setScale();
    });
    toggleEntry("Time","Freeze Clock",opt.clock,[]{if(ready())issue(scm_freeze_time,int(opt.clock));});
    integer("Time","Clock Speed",clockRate,1,10,1,setClockRate);
    cmd("Time","Dawn",[]{hours=6;minutes=0;setTime();});
    cmd("Time","Noon",[]{hours=12;minutes=0;setTime();});
    cmd("Time","Dusk",[]{hours=18;minutes=0;setTime();});
    cmd("Time","Midnight",[]{hours=minutes=0;setTime();});
    toggleEntry("Weather","Lock Weather",opt.lockWeather,[]{if(opt.lockWeather)forceWeather();else releaseWeather();});
    const char* r="Rendering";
    toggleEntry(r,"Override Draw Distance",lodOverride);
    decimal(r,"Draw Distance",lod,0.1f,0.1f,10,[]{lodOverride=1;});
    toggleEntry(r,"Disable Fog",opt.hideFog);
    toggleEntry(r,"Hide Game HUD",opt.hideHud,displayHUD);
    toggleEntry(r,"Hide Radar",opt.hideRadar,[]{if(ready())issue(scm_display_radar,int(!opt.hideRadar));});
    toggleEntry(r,"Wireframe",opt.wire);
}
