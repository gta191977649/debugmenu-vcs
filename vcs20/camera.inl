struct Camera {
    View view;
    Actor owner;
    float speed=14,sensitivity=0.18f,previousScale=1,scaleSetting=1;
    bool active=false,control=false,frozen=false;
    Tick last=0;
    Override<uint8> fixed,carFix;
    void lock(Actor p){
        auto c=vehicle(p);
        Actor a=c.ptr?c:p;
        // 02F8 and 0325. Preserve pre-existing mission locks.
        fixed.set(a,a.ptr+0x157,1,1,active && !control);
        carFix.set(c,c.ptr+0x156,4,4,active && !control);
    }
    void freeze(){
        bool desired=active && opt.freeze;
        if(frozen==desired)return;
        auto address=imageBase+0x1a9f338;
        if(desired){previousScale=readAt<float>(address,1);scaleSetting=simulation;}
        writeAt<float>(address,desired?0.f:previousScale);
        frozen=desired;
    }
    void stop(){
        opt.freeCam=opt.freeze=0;
        if(!active)return;
        active=false;control=false;
        freeze();fixed.release();carFix.release();
        if(playerPed())issue(scm_restore_camera_jumpcut);
        notify("Free camera off");
    }
    void change(){
        if(!opt.freeCam){stop();return;}
        if(active)return;
        if(!ready() || job.control){
            opt.freeCam=0;notify("Enter gameplay and stop remote control first");return;
        }
        owner=player();
        Vec position=readAt<Vec>(imageBase+0x19a5f80+0x844);
        Vec forward=readAt<Vec>(imageBase+0x19a5f80+0x10);
        if(!position.valid() || forward.len()<0.8f || forward.len()>1.2f){
            opt.freeCam=0;notify("Camera not ready");return;
        }
        view.pos=position;
        view.yaw=atan2f(-forward.x,forward.y);
        view.pitch=asinf(std::clamp(forward.z,-0.999f,0.999f));
        active=true;last=now;
        lock(owner);freeze();
        notify("Free camera | WASD Q/E | Ctrl+B to exit");
    }
    void recall(int direction){
        if(direction)for(int i=0;i<16;i++){
            views.slot=(views.slot-1+direction+16)%16+1;
            if(views.selected().stored)break;
        }
        if(!views.selected().stored){notify("Empty camera slot");return;}
        if(!active){opt.freeCam=1;change();}
        if(active){view=views.selected().view;notify("Camera %d",views.slot);}
    }
    void tick(bool focus,Actor p,int mx,int my){
        static bool wasB,wasC,wasH,wasEnter;
        auto held=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
        auto hit=[&](int k,bool& old){bool down=held(k),edge=down && !old;old=down;return edge && focus && !menuOpen;};
        bool b=hit('B',wasB),c=hit('C',wasC),h=hit('H',wasH),enter=hit(VK_RETURN,wasEnter);
        if(active && (!focus || !(owner==p) || job.control)){stop();return;}
        if(held(VK_CONTROL)){
            if(b){opt.freeCam=!opt.freeCam;change();}
            if(h && p.ptr){opt.hideHud=!opt.hideHud;displayHUD();}
            if(c && active){control=!control;notify(control?"Player control":"Camera control");}
        }
        if(!active)return;
        lock(p);freeze();
        float dt=std::min(0.1f,float(now-last)*0.001f);last=now;
        if(!menuOpen && !control){
            view.yaw-=mx*sensitivity*rad;
            view.pitch=std::clamp(view.pitch-my*sensitivity*rad,-1.55f,1.55f);
            Vec right{cosf(view.yaw),sinf(view.yaw),0};
            Vec dir=view.front()*float(held('W')-held('S'))+right*float(held('D')-held('A'));
            dir.z+=held('E')-held('Q');
            auto next=view.pos+dir*(speed*dt*(held(VK_SHIFT)?5.f:1.f));
            if(next.valid())view.pos=next;
            if(enter)travel.start(view,!held(VK_SHIFT),false);
        }
        // The pause menu may suspend SCM while Present continues to run.
        if(g_vcs_script_rt.queue_count>0)return;
        auto v=view.pos,aim=v+view.front()*12;
        if(!issue(scm_set_fixed_camera_position,v.x,v.y,v.z,0.0,0.0,0.0) ||
           !issue(scm_point_camera_at_point,aim.x,aim.y,aim.z,2))stop();
    }
} camera;
void registerCamera(){
    auto path="Camera";
    toggleEntry(path,"Free Camera",opt.freeCam,[]{camera.change();});
    toggleEntry(path,"Freeze World",opt.freeze,[]{
        if(!camera.active){opt.freeze=0;notify("Enable Free Camera first");}
        camera.freeze();
    });
    decimal(path,"Movement Speed",camera.speed,1,1,100);
    decimal(path,"Sensitivity",camera.sensitivity,0.01f,0.01f,1);
    decimal(path,"Field of View",camera.view.fov,1,20,120);
    auto saved="Camera|Bookmarks";
    integer(saved,"Slot",views.slot,1,16);
    cmd(saved,"Save Camera",[]{
        if(camera.active)views.write(&camera.view);
        else notify("Enable Free Camera first");
    });
    cmd(saved,"Recall Camera",[]{camera.recall(0);});
    cmd(saved,"Next Camera",[]{camera.recall(1);});
    cmd(saved,"Previous Camera",[]{camera.recall(-1);});
    cmd(saved,"Delete Camera",[]{views.write(nullptr);});
}
