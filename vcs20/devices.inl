// Based on examples/waterfx/src/waterfx.c at v0.5.16. Called during
// VCSPLUGIN_Init, before the game creates Direct3D or DirectInput devices.
template<class Fn>
bool replaceSlot(void** slot,Fn hook,Fn& previous){
    if(!slot || !*slot) return false;
    if(*slot==(void*)hook) return true;
    if(previous && previous!=(Fn)*slot) return false;
    previous=(Fn)*slot;
    return vcs_write_bytes(uintptr_t(slot),&hook,sizeof hook);
}
void** vtable(void* obj){return *static_cast<void***>(obj);}
void** gameImport(uintptr_t base,const char* lib,const char* name){
    auto nt=(IMAGE_NT_HEADERS64*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto imp=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    auto desc=(IMAGE_IMPORT_DESCRIPTOR*)(base+imp.VirtualAddress);
    for(;desc->Name;desc++){
        if(!desc->OriginalFirstThunk || _stricmp((char*)(base+desc->Name),lib)) continue;
        auto entries=(IMAGE_THUNK_DATA64*)(base+desc->OriginalFirstThunk);
        for(int i=0;entries[i].u1.AddressOfData;i++){
            auto rva=entries[i].u1.AddressOfData;
            if(!IMAGE_SNAP_BY_ORDINAL64(rva) && !strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(base+rva))->Name,name))
                return (void**)(base+desc->FirstThunk)+i;
        }
    }
    return nullptr;
}
HRESULT (WINAPI *present)(Device*,const RECT*,const RECT*,HWND,const RGNDATA*);
HRESULT (WINAPI *reset)(Device*,D3DPRESENT_PARAMETERS*);
HRESULT (WINAPI *createDevice)(IDirect3D9*,UINT,D3DDEVTYPE,HWND,DWORD,D3DPRESENT_PARAMETERS*,Device**);
IDirect3D9* (WINAPI *createD3D)(UINT);
// EndScene may run several times, including before SkyGfx reads the scene
// for radiosity. Submit the menu and HUD only at the final Present boundary.
HRESULT WINAPI onPresent(Device* d,const RECT* src,const RECT* dest,HWND overrideWindow,const RGNDATA* dirty){
    if(d==device) frame(d);
    return present(d,src,dest,overrideWindow,dirty);
}
void getSize(Device* d){
    D3DVIEWPORT9 vp{};
    if(FAILED(d->GetViewport(&vp))) return;
    width=vp.Width;height=vp.Height;
    fontscale=height>1080 ? 2 : 1;
    mouseX=width/2;mouseY=height/2;
    logMessage("D3D9 viewport %d x %d",width,height);
}
HRESULT WINAPI onReset(Device* d,D3DPRESENT_PARAMETERS* pp){
    if(d==device && atlas){atlas->Release();atlas=nullptr;}
    HRESULT hr=reset(d,pp);
    if(d==device && SUCCEEDED(hr)) getSize(d);
    return hr;
}
HRESULT WINAPI onCreateDevice(IDirect3D9* api,UINT a,D3DDEVTYPE t,HWND hwnd,DWORD flags,
                              D3DPRESENT_PARAMETERS* pp,Device** out){
    HRESULT hr=createDevice(api,a,t,hwnd,flags,pp,out);
    if(SUCCEEDED(hr) && out && *out){
        if(atlas){atlas->Release();atlas=nullptr;}
        device=*out;
        window=pp->hDeviceWindow ? pp->hDeviceWindow : hwnd;
        if(!SetWindowSubclass(window,inputProc,1,0)) logMessage("Window input unavailable");
        getSize(device);
        if(!replaceSlot(vtable(device)+16,onReset,reset) ||
           !replaceSlot(vtable(device)+17,onPresent,present) ||
           !replaceSlot(vtable(device)+81,onPrimitive,primitive) ||
           !replaceSlot(vtable(device)+82,onIndexed,indexed)) logMessage("D3D9 callbacks unavailable");
    }
    return hr;
}
IDirect3D9* WINAPI onCreateD3D(UINT sdk){
    auto api=createD3D(sdk);
    if(api && !replaceSlot(vtable(api)+16,onCreateDevice,createDevice)) logMessage("CreateDevice unavailable");
    return api;
}
struct InputTable {
    void** vt;
    HRESULT (WINAPI *state)(void*,DWORD,void*);
    HRESULT (WINAPI *data)(void*,DWORD,void*,DWORD*,DWORD);
};
InputTable inputs[8];
HRESULT WINAPI onState(void* self,DWORD n,void* data){
    for(auto& i:inputs) if(i.vt==vtable(self)){
        HRESULT hr=i.state(self,n,data);
        if(SUCCEEDED(hr) && capture && data){
            if(n==16 || n==20){
                LONG delta[3];memcpy(delta,data,sizeof delta);
                dx+=delta[0];dy+=delta[1];wheel+=delta[2]/120;
                memset(data,0,n);
            }else if(n==256) memset(data,0,n);
        }
        return hr;
    }
    return E_FAIL;
}
HRESULT WINAPI onData(void* self,DWORD size,void* data,DWORD* count,DWORD flags){
    for(auto& i:inputs) if(i.vt==vtable(self)){
        HRESULT hr=i.data(self,size,data,count,flags);
        if(SUCCEEDED(hr) && count && capture) *count=0;
        return hr;
    }
    return E_FAIL;
}
HRESULT (WINAPI *createInputDevice)(void*,const GUID&,void**,IUnknown*);
HRESULT (WINAPI *createInput)(HINSTANCE,DWORD,const GUID&,void**,IUnknown*);
HRESULT WINAPI onCreateInputDevice(void* api,const GUID& guid,void** out,IUnknown* unk){
    HRESULT hr=createInputDevice(api,guid,out,unk);
    if(SUCCEEDED(hr) && out && *out){
        auto vt=vtable(*out);
        for(auto& i:inputs){
            if(i.vt==vt) break;
            if(i.vt) continue;
            i.vt=vt;
            if(!replaceSlot(vt+9,onState,i.state) || !replaceSlot(vt+10,onData,i.data))
                logMessage("DirectInput capture unavailable");
            break;
        }
    }
    return hr;
}
HRESULT WINAPI onCreateInput(HINSTANCE h,DWORD ver,const GUID& guid,void** out,IUnknown* unk){
    HRESULT hr=createInput(h,ver,guid,out,unk);
    if(SUCCEEDED(hr) && out && *out)
        replaceSlot(vtable(*out)+3,onCreateInputDevice,createInputDevice);
    return hr;
}
bool installDevices(uintptr_t base){
    if(!replaceSlot(gameImport(base,"d3d9.dll","Direct3DCreate9"),onCreateD3D,createD3D)) return false;
    if(!replaceSlot(gameImport(base,"dinput8.dll","DirectInput8Create"),onCreateInput,createInput))
        logMessage("DirectInput8Create unavailable");
    return true;
}
