// Draw with the production overlay and verify the exact back-buffer colors.
// No game executable, global input hooks or visible window are needed.
#include "overlay.cpp"
#include <cassert>
#include <set>

int main(){
    module=GetModuleHandleW(nullptr);
    window=CreateWindowW(L"STATIC",L"DebugMenu render test",WS_POPUP,
                         0,0,720,360,nullptr,nullptr,module,nullptr);
    auto api=Direct3DCreate9(D3D_SDK_VERSION);
    assert(api && window);
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.BackBufferWidth=width=720;pp.BackBufferHeight=height=360;
    pp.BackBufferFormat=D3DFMT_X8R8G8B8;pp.hDeviceWindow=window;
    assert(SUCCEEDED(api->CreateDevice(0,D3DDEVTYPE_HAL,window,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device)));
    registerHud();
    Menu* debug=findMenu("Debug");
    assert(debug->numEntries==3 && hud.fps && hud.version && hud.status);
    uint8* flags[]={&hud.fps,&hud.version,&hud.status};
    int index=0;
    for(auto e=debug->entries;e;e=e->next,index++){
        assert(isHudToggle(e));
        auto option=static_cast<MenuEntry_Var*>(e);
        for(int click=0;click<2;click++){
            button1justdown=1;
            option->processInput(true,false);
            button1justdown=0;
            for(int k=0;k<3;k++) assert(*flags[k]==(k!=index || click==1));
        }
    }
    // Model expired notifications with an independently persistent HUD.
    for(int mask=0;mask<8;mask++){
        hud={uint8(mask&1),uint8((mask>>1)&1),uint8((mask>>2)&1)};
        vertices.clear();
        drawHud(120,GetTickCount64()+10000);
        bool fps=false,version=false,status=false;
        for(auto& v:vertices){
            fps|=v.color==0xff00ff00;
            version|=v.color==0xffffff00;
            status|=v.color==0xffffffff;
        }
        assert(fps==hud.fps && version==hud.version && status==hud.status);
    }
    puts("PASS: three default-on toggles, repeated clicks and all eight HUD combinations");
    for(int scale:{1,2}){
        fontscale=scale;
        device->Clear(0,nullptr,D3DCLEAR_TARGET,0xfffff6c0,1,0);
        assert(SUCCEEDED(device->BeginScene()));
        vertices.clear();
        fontPrint("Debug Menu",10*scale,10,FONT_NORMAL);
        int y=38+16*scale;
        fontPrint("Debug",10*scale,y,FONT_SEL_INACTIVE);
        fontPrint("Player",10*scale,y+20*scale,FONT_NORMAL);
        fontPrint("Time",10*scale,y+40*scale,FONT_NORMAL);
        fontPrint("Vehicles",10*scale,y+60*scale,FONT_NORMAL);
        fontPrint("Weather",10*scale,y+80*scale,FONT_NORMAL);
        fontPrint("Show FPS",220,y,FONT_FPS|FONT_SEL_ACTIVE);
        fontPrint("Show Game Version",220,y+20*scale,FONT_VERSION);
        fontPrint("Show Plugin Status",220,y+40*scale,FONT_NORMAL);
        drawHud(120,GetTickCount64()+10000);
        flush(device);
        assert(SUCCEEDED(device->EndScene()));
        IDirect3DSurface9 *back,*copy;
        assert(SUCCEEDED(device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back)));
        assert(SUCCEEDED(device->CreateOffscreenPlainSurface(width,height,pp.BackBufferFormat,
            D3DPOOL_SYSTEMMEM,&copy,nullptr)));
        assert(SUCCEEDED(device->GetRenderTargetData(back,copy)));
        D3DLOCKED_RECT r;
        assert(SUCCEEDED(copy->LockRect(&r,nullptr,D3DLOCK_READONLY)));
        std::set<DWORD> colors;
        char path[64];snprintf(path,sizeof path,"build/render-%d.bmp",scale);
        auto fp=fopen(path,"wb");assert(fp);
        BITMAPINFOHEADER info{};
        info.biSize=sizeof info;info.biWidth=width;info.biHeight=-height;
        info.biPlanes=1;info.biBitCount=32;
        BITMAPFILEHEADER file{};
        file.bfType=0x4d42;file.bfOffBits=sizeof info+sizeof file;
        file.bfSize=file.bfOffBits+width*height*4;
        fwrite(&file,sizeof file,1,fp);fwrite(&info,sizeof info,1,fp);
        for(int j=0;j<height;j++){
            auto line=(DWORD*)((BYTE*)r.pBits+j*r.Pitch);
            fwrite(line,4,width,fp);
            for(int x=0;x<width;x++) colors.insert(line[x]&0xffffff);
        }
        fclose(fp);
        for(auto c:colors) printf("%06lx ",c);
        puts("");
        assert(colors==std::set<DWORD>({0,0xff00,0xffff00,0xffffff,0xc8c8c8,0x848484,0xfff6c0}));
        copy->UnlockRect();copy->Release();back->Release();
    }
    atlas->Release();device->Release();api->Release();DestroyWindow(window);
    puts("PASS: Direct3D 9 at 1x and 2x. No intermediate colors.");
}
