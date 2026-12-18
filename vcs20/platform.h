#pragma once
#include <windows.h>
#include <stdint.h>
#include <inttypes.h>
#include <cstdio>
#include <cstring>
#define nil nullptr
#define EXPORT extern "C" __declspec(dllexport)
using int8=int8_t; using int16=int16_t; using int32=int32_t; using int64=int64_t;
using uint8=uint8_t; using uint16=uint16_t; using uint32=uint32_t; using uint64=uint64_t;
using bool8=uint8_t;
struct RwRect { int x,y,w,h; };
struct Pt { int x,y; };
enum { FONT_NORMAL, FONT_SEL_ACTIVE, FONT_SEL_INACTIVE, FONT_MOUSE, FONT_FPS=4, FONT_VERSION=8 };
extern int fontscale, leftjustdown, rightjustdown, button1justdown, button3justdown;
extern float mouseX, mouseY;
extern bool menuOpen;
extern char statusLine[128];
struct DebugHud {
    uint8 fps=1,version=1,status=1;
};
extern DebugHud hud;
int fontGetLen(int n);
Pt fontGetStringSize(const char*);
void fontPrint(const char*,int,int,int);
const char* pluginStatus();
void logMessage(const char*,...);
void notify(const char*,...);
void registerGame(uintptr_t base);
void tickGame(bool focused,int mx,int my);
const char* configPath();
bool freeCameraActive();
bool cameraInput();
float cameraFov();
bool noFog();
bool wireframe();
bool collisionEnabled();
void collisionMesh(void (*segment)(float*,float*));
int toolRows();
void drawTools(int x,int& y);
void syncValues();
#include "../src/debugmenu_api.h"
#include "../src/menu.h"
int debugStyle(MenuEntry* entry,int style);
bool isHudToggle(MenuEntry* entry);
void registerHud();
extern Menu *activeMenu, *deepestMenu, *mouseOverMenu;
extern MenuEntry *mouseOverEntry;
bool isMouseInRect(RwRect r);
