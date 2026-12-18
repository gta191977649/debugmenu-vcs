// Separate API consumer. No game or loader needed.
#include "../debugmenu_public.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <inttypes.h>

DebugMenuAPI gDebugMenuAPI{};
static int calls;
void trigger(){++calls;}

// Verify the opaque handle against the internal tree with the same compiler.
using int8=int8_t; using int16=int16_t; using int32=int32_t; using int64=int64_t;
using uint8=uint8_t; using uint16=uint16_t; using uint32=uint32_t; using uint64=uint64_t;
using bool8=uint8_t;
struct RwRect {int x,y,w,h;};
#include "../src/menu.h"

int main(){
    assert(DebugMenuLoad() && DebugMenuLoad());
    assert(GetProcAddress(gDebugMenuAPI.module,"VCSPLUGIN_Init"));
    const char* names[]={"A","B"};
    int8_t x=0,y=1;
    auto entry=DebugMenuAddVarBool8("Tests|Nested","Switch",&x,trigger);
    assert(entry);
    DebugMenuEntrySetStrings(entry,names);
    DebugMenuEntrySetAddress(entry,&y);
    auto item=static_cast<MenuEntry_Var*>(reinterpret_cast<MenuEntry*>(entry));
    char buf[32]{};
    item->getValStr(buf,sizeof buf);
    assert(!strcmp(buf,"B") && item->wrapAround);
    assert(!DebugMenuAddCmd("Tests|Nested|Switch","Invalid",trigger));
    auto cmd=DebugMenuAddCmd("Tests|Nested","Trigger",trigger);
    assert(cmd);
    DebugMenuEntrySetAddress(cmd,&y);
    DebugMenuEntrySetStrings(cmd,names);
    auto command=static_cast<MenuEntry_Cmd*>(reinterpret_cast<MenuEntry*>(cmd));
    assert(command->vartype==MENUVAR_CMD && command->triggerFunc==trigger);
    command->triggerFunc();
    assert(calls==1);
    double a=1,b=2;
    auto fp=DebugMenuAddFloat64("Tests","Double",&a,trigger,0.5,0,4);
    DebugMenuEntrySetAddress(fp,&b);
    auto f=static_cast<MenuEntry_Var*>(reinterpret_cast<MenuEntry*>(fp));
    f->getValStr(buf,sizeof buf);
    assert(f->vartype==MENUVAR_FLOAT && strstr(buf,"2.000"));
    int count=0;
    bool seen[281]{};
#define VEHICLE(id,group,label,water) \
    assert(id>=170 && id<=280 && !seen[id]);seen[id]=true;count++; \
    assert(DebugMenuAddCmd("Catalog|" group,label,trigger));
#include "vehicles.inc"
#undef VEHICLE
    assert(count==111);
    puts("PASS: API imports, registration, callbacks, wrap, strings, addresses and 111 unique vehicle IDs");
}
