std::vector<MenuEntry*> extraToggles;
bool initialized=false;
#include "runtime.inl"
void repairBody(Actor);
#include "actions.inl"
#include "travel.inl"
#include "camera.inl"

void repairBody(Actor c){
    // Garage repair path at 4CFEE6. Only use the corresponding class
    // routine on an automobile or bike. Other classes get health only.
    const int type=readAt<int>(c.ptr+0x360,-1);
    if(type!=0 && type!=5)return;
    writeAt(c.ptr+(type==0?0x6d4:0x5c4),0.f);
    auto fix=reinterpret_cast<void(*)(uintptr_t)>(imageBase+(type==0?0x89e780:0x8cf1a0));
    fix(c.ptr);
}
void registerTools(uintptr_t base){
    initialized=scripting && resolveTools(base) &&
        vcs_check_pattern(base+0x68c1b0,"4C 89 4C 24 20 4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 55 57");
    if(!initialized){logMessage("Extended API validation failed");return;}
    registerPlayer();registerWeapons();registerVehicles();registerEnvironment();
    registerTravel();registerCamera();
    logMessage("Extended tools ready");
}
bool remoteSupported(){return initialized;}
Actor current;
void updateTools(bool focused,int mx,int my){
    if(!initialized)return;
    Actor p=player(),c=vehicle(p,false);
    if(!(p==current)){
        travel.back={};travel.phase=Travel::Idle;
        logMessage("Player session %08X",p.ref);current=p;
    }
    camera.tick(focused,p,mx,my);
    if(camera.frozen && simulation!=camera.scaleSetting){
        camera.previousScale=camera.scaleSetting=simulation;
    }
    protection.tick(p,c);
    arsenal.tick(p);
    carAction.tick(p);
    if(!p.ptr)return;
    travel.tick(p);pollPlayer();ammoTick(p);worldTick();
}
} // namespace

bool cameraInput(){return camera.active && !camera.control;}
float cameraFov(){return camera.active?camera.view.fov:0.f;}
bool noFog(){return opt.hideFog;}
bool wireframe(){return opt.wire;}
bool collisionEnabled(){return opt.collision && current.ptr;}
bool freeCameraActive(){return camera.active;}
void collisionMesh(void (*segment)(float*,float*)){
    if(!collisionEnabled())return;
    auto cam=imageBase+0x19a5f80;
    auto rw=readAt<uintptr_t>(imageBase+0x1b124c8);
    if(!rw)return;
    Vec pos=readAt<Vec>(cam+0x844),left=readAt<Vec>(cam),up=readAt<Vec>(cam+32),forward=readAt<Vec>(cam+16);
    float w=readAt<float>(rw+0x38),h=readAt<float>(rw+0x3c);
    if(!(w>0 && h>0))return;
    auto project=[&](Vec p,float* out){
        Vec delta=p-pos;
        auto dot=[&](Vec b){return delta.x*b.x+delta.y*b.y+delta.z*b.z;};
        float z=dot(forward);
        if(z<=0.1f)return false;
        out[0]=-dot(left)/(z*w);out[1]=dot(up)/(z*h);
        return fabsf(out[0])<3 && fabsf(out[1])<3;
    };
    Vec center=camera.active?pos+forward*6:current.position();
    // Intersect game collision surfaces, without relying on visible mesh bounds.
    constexpr int n=15;
    static Vec samples[n][n];
    static bool ok[n][n];
    constexpr int rays=72,levels=4;
    static Vec sides[rays][levels];
    static bool walls[rays][levels];
    static Tick fresh;
    if(now>=fresh){
        fresh=now+100;
        Vec eye=camera.active?pos:current.position();
        for(int i=0;i<rays;i++){
            Vec dir{cosf(i*5*rad)*9,sinf(i*5*rad)*9,0};
            for(int j=0;j<levels;j++){
                Vec a=eye+Vec{0,0,float(j)-0.45f};
                walls[i][j]=trace(a,a+dir,sides[i][j]);
            }
        }
        for(int i=0;i<n;i++)for(int j=0;j<n;j++){
            auto start=center+Vec{float(i-n/2),float(j-n/2),4};
            ok[i][j]=trace(start,start-Vec{0,0,35},samples[i][j]);
        }
    }
    auto join=[&](Vec a,Vec b){
        float s[2],t[2];
        if((a-b).len()<1.65f && project(a,s) && project(b,t))segment(s,t);
    };
    for(int i=0;i<rays;i++)for(int j=0;j<levels;j++)if(walls[i][j]){
        int next=(i+1)%rays;
        if(walls[next][j])join(sides[i][j],sides[next][j]);
        if(j && walls[i][j-1])join(sides[i][j],sides[i][j-1]);
    }
    for(int i=0;i<n;i++)for(int j=0;j<n;j++)if(ok[i][j]){
        auto edge=[&](int x,int y){
            auto a=samples[i][j],b=samples[x][y];
            if(ok[x][y])join(a,b);
        };
        if(i)edge(i-1,j);
        if(j)edge(i,j-1);
    }
}
int toolRows(){return int(opt.coords)+opt.heading+opt.speed+opt.memory+camera.active;}
void drawTools(int x,int& y){
    if(!initialized || !current.ptr || !toolRows())return;
    auto c=vehicle(current,false),a=c.ptr?c:current;
    auto v=currentView(a);
    auto line=[&](const char* fmt,auto... args){
        char s[128];snprintf(s,sizeof s,fmt,args...);fontPrint(s,x,y,FONT_NORMAL);y-=20*fontscale;
    };
    if(opt.coords)line("XYZ: %.2f  %.2f  %.2f",v.pos.x,v.pos.y,v.pos.z);
    if(opt.heading)line("Heading: %.1f deg",fmodf(v.yaw/rad+360,360));
    if(opt.speed)line("Speed: %.1f km/h",readAt<Vec>(a.ptr+0x84).len()*180);
    if(opt.memory){
        PROCESS_MEMORY_COUNTERS m{};
        if(GetProcessMemoryInfo(GetCurrentProcess(),&m,sizeof m))line("Memory: %.1f MiB",m.WorkingSetSize/1048576.);
    }
    if(camera.active){
        auto pos=camera.view.pos;line("Camera: %.1f %.1f %.1f | FOV %.0f | %s",pos.x,pos.y,pos.z,camera.view.fov,
            camera.frozen?"Frozen":camera.control?"Player":"Free");
    }
}
namespace {
