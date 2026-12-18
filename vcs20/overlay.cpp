// VCS20 front end. The D3D9 and DirectInput integration follows the loader's
// v0.5.16 WaterFX example (MIT, Copyright (c) 2026 cds4r).
#include "platform.h"
#include "../src/resources.h"
#include <vcsplugin.h>
#include <d3d9.h>
#include <commctrl.h>
#include <imm.h>
#include <algorithm>
#include <vector>
#include <atomic>
#include <cmath>

int fontscale=1, leftjustdown, rightjustdown, button1justdown, button3justdown;
float mouseX,mouseY;
bool menuOpen;
DebugHud hud;
char statusLine[128];
static VCSPluginFiles files;
const char* configPath(){return files.cfg_path;}
static ULONGLONG statusUntil;
void logMessage(const char* fmt,...) {
    char text[512];
    va_list v; va_start(v,fmt); vsnprintf(text,sizeof text,fmt,v); va_end(v);
    vcs_plugin_log(files.log_path,"%s",text);
}
void notify(const char* fmt,...) {
    va_list v; va_start(v,fmt); vsnprintf(statusLine,sizeof statusLine,fmt,v); va_end(v);
    statusUntil=GetTickCount64()+3300;
    logMessage("%s",statusLine);
}

namespace {
using Device=IDirect3DDevice9;
static HWND window;
static HMODULE module;
static Device* device;
static IDirect3DTexture9* atlas;
static int width,height;
struct Vertex {float x,y,z,w; DWORD color; float u,v;};
std::vector<Vertex> vertices;

// Pack the original VGA glyphs in all four src/font.cpp styles, followed
// by the cursor and arrow from the original resource script.
const BYTE* resource(int id,int w,int h){
    auto res=FindResourceW(module,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
    if(!res || SizeofResource(module,res)<DWORD(18+w*h*4)) return nullptr;
    auto p=(const BYTE*)LockResource(LoadResource(module,res));
    if(!p || p[2]!=2 || p[16]!=32 || !(p[17]&32)) return nullptr;
    return p+18;
}
bool loadAtlas(Device* d) {
    auto font=resource(IDR_FONT_VGA,128,256);
    auto cursor=resource(IDR_CURSOR,16,16);
    auto arrow=resource(IDR_ARROW,32,16);
    if(!font || !cursor || !arrow) return false;
    if(FAILED(d->CreateTexture(512,512,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&atlas,nullptr))) return false;
    D3DLOCKED_RECT r;
    if(FAILED(atlas->LockRect(0,&r,nullptr,0))) {atlas->Release(); atlas=nullptr; return false;}
    constexpr DWORD fg[]={0xffffffff,0xffc8c8c8,0xffc8c8c8,0xffffffff};
    for(int y=0;y<256;y++){
        auto line=(DWORD*)((BYTE*)r.pBits+y*r.Pitch);
        for(int st=0;st<4;st++) for(int x=0;x<128;x++)
            line[128*st+x]=font[4*(y*128+x)+3] ? fg[st] : 0;
    }
    for(int y=0;y<16;y++){
        auto line=(DWORD*)((BYTE*)r.pBits+(y+256)*r.Pitch);
        memcpy(line,cursor+64*y,64);
        memcpy(line+16,arrow+128*y,128);
        line[49]=0xff848484;line[50]=0xffffffff;
    }
    atlas->UnlockRect(0);
    return true;
}
void quad(float x,float y,float w,float h,float sx,float sy,float sw,float sh,DWORD color=0xffffffff) {
    // D3D9 pixel centers are integers. Match each VGA texel to a whole
    // pixel (or a 2x2 block), including the upside-down scroll arrow.
    x-=0.5f; y-=0.5f;
    float u=sx/512,v=sy/512,u2=u+sw/512,v2=v+sh/512;
    Vertex a{x,y,0,1,color,u,v}, b{x+w,y,0,1,color,u2,v},
           c{x+w,y+h,0,1,color,u2,v2}, e{x,y+h,0,1,color,u,v2};
    vertices.insert(vertices.end(),{a,b,c,a,c,e});
}
void flush(Device* d) {
    if(vertices.empty() || (!atlas && !loadAtlas(d))) return;
    // Draw only on the final swap-chain back buffer, never on a reflection,
    // bloom source or trail history texture.
    IDirect3DSurface9 *target=nullptr,*back=nullptr;
    if(FAILED(d->GetRenderTarget(0,&target))) return;
    bool finalTarget=SUCCEEDED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back)) && back==target;
    target->Release();
    if(back) back->Release();
    if(!finalTarget) return;
    IDirect3DStateBlock9* saved=nullptr;
    if(FAILED(d->CreateStateBlock(D3DSBT_ALL,&saved))) return;
    D3DVIEWPORT9 vp={0,0,(DWORD)width,(DWORD)height,0,1};
    d->SetViewport(&vp);
    d->SetVertexShader(nullptr); d->SetPixelShader(nullptr);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    d->SetTexture(0,atlas);
    d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID);
    for(auto flag:{D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_MULTISAMPLEANTIALIAS,D3DRS_LIGHTING,
            D3DRS_FOGENABLE,D3DRS_SCISSORTESTENABLE,D3DRS_STENCILENABLE,D3DRS_SEPARATEALPHABLENDENABLE,
            D3DRS_SRGBWRITEENABLE}) d->SetRenderState(flag,FALSE);
    d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
    // All four font styles and both original icons use binary alpha.
    d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    d->SetRenderState(D3DRS_ALPHATESTENABLE,TRUE);
    d->SetRenderState(D3DRS_ALPHAREF,128);
    d->SetRenderState(D3DRS_ALPHAFUNC,D3DCMP_GREATEREQUAL);
    d->SetSamplerState(0,D3DSAMP_SRGBTEXTURE,FALSE);
    d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);
    d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
    d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
    d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    d->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_MODULATE);
    d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
    d->SetTextureStageState(0,D3DTSS_ALPHAARG2,D3DTA_DIFFUSE);
    d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    d->SetTextureStageState(1,D3DTSS_ALPHAOP,D3DTOP_DISABLE);
    d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);
    d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
    d->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
    d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,UINT(vertices.size()/3),vertices.data(),sizeof(Vertex));
    saved->Apply(); saved->Release();
}
}

int fontGetLen(int n) {return n*8*fontscale;}
Pt fontGetStringSize(const char* str) {return {fontGetLen(int(strlen(str))),16*fontscale};}
void fontPrint(const char* str,int x,int y,int style) {
    const DWORD tint=(style&FONT_FPS)?0xff00ff00:(style&FONT_VERSION)?0xffffff00:0xffffffff;
    int selection=style&3;
    if(selection==FONT_SEL_ACTIVE || selection==FONT_MOUSE)
        quad(x,y,fontGetStringSize(str).x,16*fontscale,49.5f,256.5f,0,0);
    // All shadow pixels precede the entire foreground run. This avoids
    // covering the preceding glyph when two VGA cells touch.
    int face=tint==0xffffffff ? selection : FONT_NORMAL;
    auto run=[&](int offsetX,int offsetY,DWORD color){
        int px=x+offsetX,py=y+offsetY;
        for(auto p=(const unsigned char*)str;*p;p++){
            if(*p=='\n'){px=x+offsetX;py+=16*fontscale;continue;}
            if(*p!=' ') quad(px,py,8*fontscale,16*fontscale,
                            128*face+8*(*p%16),16*(*p/16),8,16,color);
            px+=8*fontscale;
        }
    };
    constexpr DWORD black=0xff000000;
    for(int dy=-1;dy<=1;dy++) for(int dx=-1;dx<=1;dx++)
        if(dx || dy) run(dx*fontscale,dy*fontscale,black);
    run(2*fontscale,2*fontscale,black);
    run(0,0,tint);
}
void drawArrow(RwRect r,int dir,int style) {
    if(style) quad(r.x,r.y-1,r.w,r.h+2,49.5f,256.5f,0,0);
    quad(r.x+(r.w-32)/2,r.y,32,r.h,16,dir<0?272:256,32,dir<0?-16:16);
}

namespace {
bool down(int key){return (GetAsyncKeyState(key)&0x8000)!=0;}
std::atomic<int> dx,dy,wheel;
std::atomic<bool> capture;
static bool keys[256];
bool pressed(int v,bool repeat=false) {
    static ULONGLONG next[256];
    bool held=down(v);
    auto now=GetTickCount64();
    bool hit=held && (!keys[v] || (repeat && now>=next[v]));
    if(hit) next[v]=now+(keys[v]?95:450);
    keys[v]=held;
    return hit;
}
LRESULT CALLBACK inputProc(HWND h,UINT msg,WPARAM key,LPARAM lp,UINT_PTR,DWORD_PTR) {
    if(capture){
        if(msg==WM_MOUSEWHEEL){wheel+=GET_WHEEL_DELTA_WPARAM(key)/120;return 0;}
        if(msg>=WM_MOUSEFIRST && msg<=WM_MOUSELAST) return 0;
        if((msg==WM_KEYDOWN || msg==WM_CHAR) && key!=VK_F9) return 0;
    }
    return DefSubclassProc(h,msg,key,lp);
}
void layout(){
    int top=20+16*fontscale;
    int rows=toolRows()+hud.version+hud.status+(GetTickCount64()<statusUntil);
    toplevel.r={10*fontscale,top,100,height-10-top-rows*20*fontscale};
    toplevel.update();
    if(activeMenu->numVisible>0 && (activeMenu->selection<activeMenu->scrollStart ||
            activeMenu->selection>=activeMenu->scrollStart+activeMenu->numVisible)){
        activeMenu->changeSelection(activeMenu->selection);
        toplevel.update();
    }
    // Slide the columns left only if the active branch would run off screen.
    int over=deepestMenu->r.x+deepestMenu->r.w+15-width;
    if(over>0) {toplevel.r.x-=over; toplevel.update();}
}
void input(){
    mouseX=std::clamp(mouseX+dx.exchange(0),0.f,float(width-1));
    mouseY=std::clamp(mouseY+dy.exchange(0),0.f,float(height-1));
    mouseOverEntry=nullptr; mouseOverMenu=nullptr;
    for(auto m=deepestMenu;m;m=m->parent) if(isMouseInRect(m->r)){
        mouseOverMenu=m;
        int i=0;
        for(auto e=m->entries;e;e=e->next,i++) {
            auto r=e->r;r.w=m->r.w;
            if(i>=m->scrollStart && i<m->scrollStart+m->numVisible && isMouseInRect(r)){
                mouseOverEntry=e; break;
            }
        }
        break;
    }
    button1justdown=pressed(VK_LBUTTON);
    button3justdown=pressed(VK_RBUTTON);
    int lines=wheel.exchange(0);
    if(mouseOverMenu && (lines || button1justdown || button3justdown)){
        activeMenu=mouseOverMenu;
        if(mouseOverEntry) activeMenu->changeSelection(mouseOverEntry);
        else if(button1justdown){
            if(isMouseInRect(activeMenu->scrollUpR)) lines=1;
            if(isMouseInRect(activeMenu->scrollDownR)) lines=-1;
        }
    }
    int shift=down(VK_SHIFT)?5:1;
    int move=shift*(pressed(VK_DOWN,true)-pressed(VK_UP,true)) - lines*3 +
        (pressed(VK_NEXT,true)-pressed(VK_PRIOR,true))*std::max(1,activeMenu->numVisible-1);
    if(move) {activeMenu->changeSelection(activeMenu->selection+move);layout();}
    auto entry=activeMenu->selectedEntry;
    bool cmd=entry && entry->type==MENUVAR && static_cast<MenuEntry_Var*>(entry)->vartype==MENUVAR_CMD;
    bool singlePress=cmd || isHudToggle(entry);
    bool enter=pressed(VK_RETURN);
    leftjustdown=pressed(VK_LEFT,!singlePress);
    rightjustdown=pressed(VK_RIGHT,!singlePress);
    if(pressed(VK_BACK)){
        if(activeMenu->parent) activeMenu=activeMenu->parent;
        else menuOpen=false;
    }else if(entry && entry->type==MENUSUB){
        if(enter || rightjustdown || (button1justdown && mouseOverEntry==entry))
            activeMenu=static_cast<MenuEntry_Sub*>(entry)->submenu;
        else if(leftjustdown && activeMenu->parent) activeMenu=activeMenu->parent;
    }else if(entry && entry->type==MENUVAR){
        if(enter && singlePress) rightjustdown=1;
        if(enter || leftjustdown || rightjustdown || button1justdown || button3justdown) logMessage("Menu action: %s",entry->name);
        if(leftjustdown || rightjustdown || (mouseOverEntry==entry && (button1justdown || button3justdown)))
            static_cast<MenuEntry_Var*>(entry)->processInput(mouseOverEntry==entry,true);
    }
}
void drawHud(int fps,ULONGLONG now){
    if(hud.fps){
        char text[32];snprintf(text,sizeof text,"%d FPS",fps);
        fontPrint(text,width-84*fontscale,10,FONT_FPS);
    }
    // Pack persistent lines up from the lower left. Transient notifications
    // stack above them and never replace either persistent line.
    int x=10*fontscale, y=height-20*fontscale;
    if(hud.status){
        fontPrint(pluginStatus(),x,y,FONT_NORMAL);
        y-=20*fontscale;
    }
    if(hud.version){
        fontPrint("Game Version: VCS20 fast_fix2 (x64)",x,y,FONT_VERSION);
        y-=20*fontscale;
    }
    x=std::max(x,width/5);
    drawTools(x,y);
    if(now<statusUntil) fontPrint(statusLine,x,y,FONT_NORMAL);
}
#include "rendering.inl"
void frame(Device* d) {
    static ULONGLONG fpsStart=GetTickCount64();
    static int frames,fps;
    auto now=GetTickCount64();
    ++frames;
    if(now-fpsStart>=500){
        fps=int(frames*1000/(now-fpsStart));fpsStart=now;frames=0;
    }
    bool focused=GetForegroundWindow()==window;
    if(!focused) menuOpen=false;
    if(pressed('M') && down(VK_CONTROL) && focused) {
        menuOpen=!menuOpen;
        logMessage("Menu %s",menuOpen?"open":"closed");
        if(menuOpen) syncValues();
    }
    tickGame(focused,menuOpen?0:dx.exchange(0),menuOpen?0:dy.exchange(0));
    vertices.clear();
    if(collisionEnabled())collisionMesh(meshLine);
    if(menuOpen){
        layout();
        input();
    }
    bool nextCapture=menuOpen || (focused && cameraInput());
    if(capture.exchange(nextCapture)!=nextCapture){
        static HIMC savedIME;
        if(nextCapture)savedIME=ImmAssociateContext(window,nullptr);
        else if(savedIME)ImmAssociateContext(window,savedIME);
    }
    if(menuOpen){
        layout();
        fontPrint("Debug Menu",10*fontscale,10,FONT_NORMAL);
        toplevel.draw();
        quad(mouseX,mouseY,16,16,0,256,16,16);
    }
    drawHud(fps,now);
    if(!vertices.empty() && SUCCEEDED(d->BeginScene())){
        flush(d);
        d->EndScene();
    }
}

#include "devices.inl"
}

EXPORT void VCSPLUGIN_Init(const VCSPLUGIN_Context* ctx) {
    static_assert(sizeof(void*)==8 && VCSPLUGIN_API_VERSION==2);
    if(!vcs_plugin_files_init(&files,(const void*)&VCSPLUGIN_Init,"debugmenu")) return;
    if(!ctx || ctx->api_version!=VCSPLUGIN_API_VERSION || ctx->struct_size<sizeof(*ctx) ||
       ctx->module!=GetModuleHandleW(nullptr) || uintptr_t(ctx->module)!=ctx->base ||
       ctx->image_size!=0x2609000 || ctx->binary_hash!=0x4c051b2262126954ULL) {
        logMessage("Unsupported executable or loader. Expected fast_fix2 and API v2.");return;
    }
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        (LPCWSTR)&VCSPLUGIN_Init,&module);
    if(!installDevices(ctx->base)) {logMessage("Direct3DCreate9 unavailable");return;}
    registerGame(ctx->base);
    logMessage("DebugMenu initialized for fast_fix2 (Plugin Loader API v2)");
}
