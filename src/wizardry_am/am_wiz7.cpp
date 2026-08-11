/*
 *  Copyright (C) 2014 KoriTama
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */


#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <stdarg.h>
#include <sys/types.h>
#ifdef WIN32
#include <signal.h>
#include <process.h>
#endif

#include "cross.h"
#include "SDL.h"

#include "dosbox.h"
#include "video.h"
#include "mouse.h"
#include "pic.h"
#include "timer.h"
#include "setup.h"
#include "support.h"
#include "debug.h"
#include "mapper.h"
#include "vga.h"
#include "keyboard.h"
#include "cpu.h"
#include "cross.h"
#include "control.h"
#include "paging.h"

#define MAPPERFILE "mapper-" VERSION ".map"
//#define DISABLE_JOYSTICK

#if C_OPENGL
#include "SDL_opengl.h"

#ifndef APIENTRY
#define APIENTRY
#endif
#ifndef APIENTRYP
#define APIENTRYP APIENTRY *
#endif

#ifdef __WIN32__
#define NVIDIA_PixelDataRange 1

#ifndef WGL_NV_allocate_memory
#define WGL_NV_allocate_memory 1
typedef void * (APIENTRY * PFNWGLALLOCATEMEMORYNVPROC) (int size, float readfreq, float writefreq, float priority);
typedef void (APIENTRY * PFNWGLFREEMEMORYNVPROC) (void *pointer);
#endif

extern PFNWGLALLOCATEMEMORYNVPROC db_glAllocateMemoryNV;
extern PFNWGLFREEMEMORYNVPROC db_glFreeMemoryNV;

#else

#endif

#if defined(NVIDIA_PixelDataRange)

#ifndef GL_NV_pixel_data_range
#define GL_NV_pixel_data_range 1
#define GL_WRITE_PIXEL_DATA_RANGE_NV      0x8878
typedef void (APIENTRYP PFNGLPIXELDATARANGENVPROC) (GLenum target, GLsizei length, GLvoid *pointer);
typedef void (APIENTRYP PFNGLFLUSHPIXELDATARANGENVPROC) (GLenum target);
#endif

extern PFNGLPIXELDATARANGENVPROC glPixelDataRangeNV;

#endif

#endif //C_OPENGL

#if !(ENVIRON_INCLUDED)
extern char** environ;
#endif

#ifdef WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <SDL_syswm.h>
#include <windows.h>
#if (HAVE_DDRAW_H)
#include <ddraw.h>
struct private_hwdata {
	LPDIRECTDRAWSURFACE3 dd_surface;
	LPDIRECTDRAWSURFACE3 dd_writebuf;
};
#endif
#include <commctrl.h>
#include <commdlg.h>
#define STDOUT_FILE	TEXT("stdout.txt")
#define STDERR_FILE	TEXT("stderr.txt")
#define DEFAULT_CONFIG_FILE "/dosbox.conf"
#elif defined(MACOSX)
#define DEFAULT_CONFIG_FILE "/Library/Preferences/DOSBox Preferences"
#else /*linux freebsd*/
#define DEFAULT_CONFIG_FILE "/.dosboxrc"
#endif

#if C_SET_PRIORITY
#include <sys/resource.h>
#define PRIO_TOTAL (PRIO_MAX-PRIO_MIN)
#endif

#ifdef OS2
#define INCL_DOS
#define INCL_WIN
#include <os2.h>
#endif

//#define SHOWALL
//#define DEVMODE

bool amw7_show_tooltips = true;
bool amw7_hide_in_dark_zones = true;
bool amw7_use_spellPower = false;
bool amw7_rus = false;
extern int am_height;
extern int am_width;
#define SCREENH am_height
#define SCREENW am_width

#define W7_SQUARE_SIZE 22
#define W7_QUADRANT_COUNT 16
#define W7_LEVEL_COUNT 32

bool amw7_show_enemylist = false;
bool amw7_show_spellwindow = false;
bool amw7_show_usewindow = false;
bool amw7_show_unlockwindow = false;
bool amw7_show_disarmwindow = false;
bool amw7_show_lootwindow = false;
bool amw7_show_buywindow = false;
bool amw7_show_sellwindow = false;
bool amw7_show_givewindow = false;
bool amw7_show_savewindow = false;
bool amw7_show_configwindow = false;
bool amw7_show_addcharacterwindow = false;
bool amw7_show_securitywindow = false;
bool amw7_show_loadwindow = false;
bool amw7_show_importwindow = false;
bool amw7_intro = false;
bool amw7_isSaving = false;
bool amw7_isLoading = false;
bool amw7_mouseIsLocked = false;
Bit32u amw7_dataseg_addr;
Bit16u W7GameStateOnOverlayLoad = 0xFF0F;
Bit16u prevW7GameStateOnOverlayLoad = 0xF0FF;
Bit16u oW7GameStateOnOverlayLoad = 0xFF0F;
Bit8u amw7_visdata[W7_LEVEL_COUNT][W7_QUADRANT_COUNT][8][8];
Bit8u amw7_spellPower[W7_LEVEL_COUNT][W7_QUADRANT_COUNT][8][8];
Bit8u amw7_spellPowerLO[W7_LEVEL_COUNT][W7_QUADRANT_COUNT][8][8];
Bit8s amw7_solid_tiles[W7_LEVEL_COUNT][W7_QUADRANT_COUNT][8][8];//DON'T SAVE THIS

Bit16u amw7_current_level = 0xFFFF; // Party position: map index 
Bit16u amw7_current_quadrant = 0; // Party position: quadrant
Bit16u amw7_current_qX = 0;
Bit16u amw7_current_qY = 0;
Bit16u amw7_current_dir = 0;

Bit16u oamw7_current_level = 0xFFFF;
Bit16u oamw7_current_quadrant = 0;
Bit16u oamw7_current_qX = 0;
Bit16u oamw7_current_qY = 0;
Bit16u oamw7_current_dir = 0;


Bit16u amw7_level = 0; // for rendering / notes
//link target:
Bit16u amw7_jLevel = 0xFFFF;
Bit8u amw7_jX = 0;
Bit8u amw7_jY = 0;
/* Wizardry 7 Cache */
Bit8u amw7_cache_hwalls[W7_LEVEL_COUNT][W7_QUADRANT_COUNT*64*4/8];
Bit8u amw7_cache_vwalls[W7_LEVEL_COUNT][W7_QUADRANT_COUNT*64*4/8];
Bit8u amw7_cache_qsx[W7_LEVEL_COUNT][W7_QUADRANT_COUNT];
Bit8u amw7_cache_qsy[W7_LEVEL_COUNT][W7_QUADRANT_COUNT];
Bit8u amw7_cache_features[W7_LEVEL_COUNT][W7_QUADRANT_COUNT*64*6/8];
Bit8u amw7_cache_features_dirs[W7_LEVEL_COUNT][W7_QUADRANT_COUNT*64*2/8];
Bit8u amw7_cache_floor0[W7_LEVEL_COUNT][W7_QUADRANT_COUNT * 64 / 8];
Bit8u amw7_cache_floor1[W7_LEVEL_COUNT][W7_QUADRANT_COUNT * 64 / 8];
Bit8u amw7_cache_floor2[W7_LEVEL_COUNT][W7_QUADRANT_COUNT * 64 / 8];
Bit8u amw7_cache_visited_cells[W7_LEVEL_COUNT][W7_QUADRANT_COUNT * 64 / 8];
bool amw7_map_data_dirty = false;
bool amw7_mapIsLoading = false;

Bit32u wiz7_palette[16];

struct AMW7Note {
	Bit16u quadrant;
	Bit16u qX;
	Bit16u qY;
	Bit32u color;
	std::wstring str;
};

std::vector<AMW7Note> amw7_notes[W7_LEVEL_COUNT];

const char *amw7MapNames[W7_LEVEL_COUNT] = {
	"West of New City, Orchid Field, Road to Dane Tower and Nyctalinth",
	"Road to Nyctalinth",
	"Road connecting Nyctalinth, Rattkin Ruins and Orkogre Forest",
	"Orkogre Forest",
	"East of New City, Munkharama Bridge, Road to Munkharama and Orkogre Forest",
	"Road from Munkharama to Ukpyr",
	"Road from Ukpyr to Mountains",
	"Mountain Steps",
	"Eryn River",
	"Sea of Sorrows Center",
	"Sea of Sorrows West",
	"Sea of Sorrows East",
	"Sea of Sorrows South",
	"Myrmideon Forest and Lesser Wilds",
	"New City",
	"Dane Tower",
	"Nyctalinth",
	"Beginners Dungeon and Orkogre Castle",
	"Rattkin Ruins",
	"Munkharama and Land of Dreams",
	"Sky City",
	"Ukpyr",
	"Witch Cave, Giants Cave and Sphinx Cave",
	"Munkharama Underground Temple",
	"Crypt (Hall of the Dead and Chamber of Gorrors)",
	"Brombadeg Watery Cave",
	"Astral Dominae Tomb (Teleporter Levels and the Tomb)",
	"High Mountains",
	"Nyctalinth Dungeon",
	"Funhouse",
	"Old City, Abbey Cellar, Mountain Exit from Funhouse, Dane Tower Top Levels (5,6,7 and 8)",
	"New City (T'Rang building, Umpani Building, Security Staion and Mysterious Courtyard)",
};

//////////////////////////////////////////////////////////////////////////////////////////////
// Offsets in data segment:
//    0x5B6E: word     -  tileset Index
//    0x8D12: word     -  max 240 used with q qx qy
//    0x82EE: word     -  view dir
//	  0x8F24: word	   -  old view dir
//    0x830C: word     -  current map/game level number
//    0x8F3E: word     -  quadrant Index
//    0x8F40: word     -  qX
//    0x8F42: word     -  qY
//	  0x8F44: word	   -  absolute x position
//    0x8F46: word	   -  absolute y position
//    0xE12: pointer to current map data
//			  + 0x5A0 : size 0xF0       byte Array[240]
//			  + 0x690 : size 0xF0       byte Array[240]  ??qX??
//			  + 0x780 : size 0xF0       byte Array[240]  ??qY??
//			  + 0x870 : size 0xF0       byte Array[240]  ??quadrantIndex??
//			  + 0x960 : size 0xF0       byte Array[240]
//            + 0xB40 : size 0x10       byte Array[W7_QUADRANT_COUNT]
//    0xE14: pointer to current map data
//            + 0x90 : size 0x200       4 bit Array[W7_QUADRANT_COUNT * 64] horizontal walls
//            + 0x290 : size 0x200      4 bit Array[W7_QUADRANT_COUNT * 64] vertical walls
//            + 0x490 : size 0x10       byte Array[W7_QUADRANT_COUNT] quadrant start Y 
//            + 0x4A0 : size 0x10       byte Array[W7_QUADRANT_COUNT] quadrant start X 
//            + 0x4B0 : size 0x300      6 bit Array[W7_QUADRANT_COUNT * 64] "feature" map 
//            + 0x7B0 : size 0x100      2 bit Array[W7_QUADRANT_COUNT * 64] "feature direction" map 
//            + 0x8B0 : size 0x80       1 bit Array[W7_QUADRANT_COUNT * 64]       layer 0 [0=no tile;1=tile]                       
//            + 0x930 : size 0x80       1 bit Array[W7_QUADRANT_COUNT * 64]		  layer 1 [0=no tile;1=tile]	
//            + 0x9B0 : size 0x80       1 bit Array[W7_QUADRANT_COUNT * 64]       layer 2 [0=no tile;1=tile]
//    0x8AFE: 1 bit Array[W7_QUADRANT_COUNT * 64]  - current map data - visited cells
//    0x8B7E: 1 bit Array[W7_QUADRANT_COUNT * 64]
//    0x8D14+(level*0x10): 1 bit Array[W7_QUADRANT_COUNT * 64]  - map data - ??? - used by Locate Object spell
///////////////////////////////////////////////////////////////////////////////////////////////

Bit16u GetBitArrayElement(Bit8u *pArray, Bit16u index, Bit16u bitsPerElement);

extern GLuint texW7;
void DrawTexturedRectGL(int x, int y, int w, int h, float u0, float v0, float u1, float v1, GLuint tex, bool dark = false);


//////////////////////////////////////////////////////////////////////////////////////////////////////

void W7_DrawCursorUp(int x, int y, int w, int h){
	DrawTexturedRectGL(x,y,w,h,174.0f/256.0f,14.0f/32.0f,185.0f/256.0f,0,texW7,false);
}

void W7_DrawCursorDown(int x, int y, int w, int h){
	DrawTexturedRectGL(x,y,w,h,174.0f/256.0f,0,185.0f/256.0f,14.0f/32.0f,texW7,false);
}


void W7_DrawCursorRight(int x, int y, int w, int h){
	DrawTexturedRectGL(x,y,w,h,157.0f/256.0f,2.0f/32.0f,171.0f/256.0f,13.0f/32.0f,texW7,false);
}

void W7_DrawCursorLeft(int x, int y, int w, int h){
	DrawTexturedRectGL(x,y,w,h,171.0f/256.0f,2.0f/32.0f,157.0f/256.0f,13.0f/32.0f,texW7,false);
}



typedef void (*DrawTileFunc)(int x, int y, int w, int h, int index, bool dark);

	
void W7_DrawFloorTile(int x, int y, int w, int h, int index, bool dark){
	DrawTexturedRectGL(x,y,w,h,(index*8.0f)/256.0f,0,(index*8.0f+7.0f)/256.0f,7.0f/32.0f,texW7,dark);
}

void W7_DrawHWallTile(int x, int y, int w, int h, int index, bool dark){
	DrawTexturedRectGL(x,y,w,h,(index*10.0f)/256.0f,8.0f/32.0f,(index*10.0f+9.0f)/256.0f,10.0f/32.0f,texW7,dark);
}

void W7_DrawVWallTile(int x, int y, int w, int h, int index, bool dark){
	DrawTexturedRectGL(x,y,w,h,(index*4.0f)/256.0f,12.0f/32.0f,(index*4.0f+2.0f)/256.0f,21.0f/32.0f,texW7,dark);
}

void W7_DrawPitOrLadder(int x, int y, int w, int h, int index, bool dark){
	DrawTexturedRectGL(x,y,w,h,(16.0f+index*8.0f)/256.0f,24.0f/32.0f,(index*8.0f+21.0f)/256.0f,29.0f/32.0f,texW7,dark);
}

void W7_DrawStairs(int x, int y, int w, int h, int index, bool dark){
	DrawTexturedRectGL(x,y,w,h,(index*8.0f)/256.0f,30.0f/32.0f,(index*8.0f+7.0f)/256.0f,24.0f/32.0f,texW7,dark);
}

void W7_DrawFountain(int x, int y, int w, int h, bool dark){
	DrawTexturedRectGL(x,y,w,h,142.0f/256.0f,21.0f/32.0f,152.0f/256.0f,12.0f/32.0f,texW7,dark);
}


//Tileset index for each map(see in VMAZE.OVR: cs:0x5431 sub_5431)
int map2tileset[32] = {
	2,//0
	2,
	2,
	2,
	2,
	2,
	2,//6
	4,        
	6,
	6,
	6,
	6,
	6,
	2,//13
	3,//14
	1,
	3,//16
	1,
	3,//18
	3,
	3,
	3,//21
	5,//22
	1,
	1,
	5,//25
	1,
	4,//special
	5,//28
	1,
	1,
	3,
};

//////////////////////////////////////////////////////////////////////////////
// Tilesets
//////////////////////////////////////////////////////////////////////////////
// Num  Type[DS:5B6C]   Index=TexName;..
//  1       0           0=MAZEDATA.VGA;5=WATRDATA.VGA;
//  2		1			1=TREEDATA.VGA;4=OTWNDATA.VGA;6=TILEDATA.VGA;
//  3	    2           2=TOWNDATA.VGA;4=OTWNDATA.VGA;5=WATRDATA.VGA;6=TILEDATA.VGA;
//  4		1		    1=TREEDATA.VGA;4=OCAVDATA.VGA;
//  5		2			2=CAVEDATA.VGA;4=OCAVDATA.VGA;5=WATRDATA.VGA;
//  6		1           1=TREEDATA.VGA;4=OTWNDATA.VGA;5=WATRDATA.VGA;


//Precipice(map 27 - blocks visibility like "darkness" )/Partial darkness(map 7 - unused)
#define AMW7_PDARK -2
#define AMW7_DARK -2
#define AMW7_ROOF -1
#define AMW7_ORCHID -1
#define AMW7_NO_TILE -1
#define AMW7_DUNGEON_TILE 0             
#define AMW7_CAVE_TILE 0
#define AMW7_WATER_TILE 1
#define AMW7_SLABS_TILE 2
#define AMW7_GRASS_TILE 3
#define AMW7_ROAD_TILE 4
#define AMW7_FOG_TILE 5
#define AMW7_DUNGEON_SOLID_TILE 5
#define AMW7_CITY_SOLID_TILE 6
#define AMW7_FOREST_SOLID_TILE 7
#define AMW7_CAVE_SOLID_TILE 8
#define AMW7_BAD_TILE 9
#define AMW7_BAD_TILE2 10
#define AMW7_DARK_TILE 11

#define AMW7_DUNGEON_SOLID 0
#define AMW7_DUNGEON_PASSAGE 1
#define AMW7_DUNGEON_PORTCULLIS 2
#define AMW7_CITY_SOLID 3
#define AMW7_CITY_PASSAGE 4
#define AMW7_CITY_DOOR 5
#define AMW7_FOREST_SOLID 6
#define AMW7_CAVE_SOLID 7
#define AMW7_BAD_WALL 8
#define AMW7_BAD_WALL2 9
#define AMW7_CITY_WINDOW 10
#define AMW7_CAVE_PASSAGE 11


struct W7TileSet {
	int defTile;
	int altTile;
	int addTile0;
	int addTile1;

	int defWall;
	int passage;
	int solid0;
	int solid1;

	int solidTile0;
	int solidTile1;

	int noSolidTileCoeff;
	int solidTile1Coeff;
};

W7TileSet w7tilesets[7] = {
	{AMW7_BAD_TILE,		AMW7_BAD_TILE,		AMW7_BAD_TILE,		AMW7_BAD_TILE,		AMW7_BAD_WALL,			AMW7_BAD_WALL,			AMW7_BAD_WALL,		AMW7_BAD_WALL,		AMW7_BAD_TILE,				AMW7_BAD_TILE,			0,	3},//Invalid
	{AMW7_DUNGEON_TILE,	AMW7_WATER_TILE,	AMW7_DARK,			AMW7_BAD_TILE,		AMW7_DUNGEON_SOLID,		AMW7_DUNGEON_PASSAGE,	AMW7_DUNGEON_SOLID,	AMW7_BAD_WALL,		AMW7_DUNGEON_SOLID_TILE,	AMW7_BAD_TILE,			0,	3},
	{AMW7_ROAD_TILE,	AMW7_GRASS_TILE,	AMW7_SLABS_TILE,	AMW7_ORCHID,		AMW7_FOREST_SOLID,		AMW7_BAD_WALL,			AMW7_CITY_SOLID,	AMW7_FOREST_SOLID,	AMW7_CITY_SOLID_TILE,		AMW7_FOREST_SOLID_TILE,	0,	3}, 
	{AMW7_GRASS_TILE,	AMW7_SLABS_TILE,	AMW7_ROOF,			AMW7_WATER_TILE,	AMW7_CITY_SOLID,		AMW7_CITY_PASSAGE,		AMW7_CITY_SOLID,	AMW7_BAD_WALL,		AMW7_CITY_SOLID_TILE,		AMW7_BAD_TILE,			0,	3},
	{AMW7_CAVE_TILE,	AMW7_GRASS_TILE,	AMW7_PDARK,			AMW7_BAD_TILE,		AMW7_FOREST_SOLID,		AMW7_BAD_WALL,			AMW7_CAVE_SOLID,	AMW7_FOREST_SOLID,	AMW7_CAVE_SOLID_TILE,		AMW7_FOREST_SOLID_TILE, 0,	1},
	{AMW7_CAVE_TILE,	AMW7_WATER_TILE,	AMW7_ROOF,			AMW7_FOG_TILE,		AMW7_CAVE_SOLID,		AMW7_BAD_WALL,			AMW7_CAVE_SOLID,	AMW7_BAD_WALL,		AMW7_CAVE_SOLID_TILE,		AMW7_BAD_TILE,			0,	3},
	{AMW7_ROAD_TILE,	AMW7_GRASS_TILE,	AMW7_WATER_TILE,	AMW7_FOG_TILE,		AMW7_FOREST_SOLID,		AMW7_BAD_WALL,			AMW7_CITY_SOLID,	AMW7_FOREST_SOLID,	AMW7_CITY_SOLID_TILE,		AMW7_FOREST_SOLID_TILE,	0,	3},
};

W7TileSet *GetTS(Bit16u level){
	if ((level<0) || (level>31))
		return &w7tilesets[0];
	return &w7tilesets[map2tileset[level]];
}

W7TileSet *GetTS(){
	return GetTS(amw7_level);
}

bool W7C_PointInQuadrant(Bit16u x, Bit16u y, Bit16u quadrant){
	Bit8u qsx,qsy;
	qsx = amw7_cache_qsx[amw7_level][quadrant];
	qsy = amw7_cache_qsy[amw7_level][quadrant];
	if ((x>=qsx) && (y>=qsy) && (x<=qsx+7) && (y<=qsy+7))
		return true;
	return false;
}

bool W7C_PointAtLeftSideOfQuadrant(Bit16u x, Bit16u y, Bit16u quadrant){
	Bit8u qsx,qsy;
	qsx = amw7_cache_qsx[amw7_level][quadrant];
	qsy = amw7_cache_qsy[amw7_level][quadrant];
	if ((x==qsx) && (y>=qsy) && (y<=qsy+7))
		return true;
	return false;
}

bool W7C_PointInAnyQuadrant(Bit16u x, Bit16u y){
	for (int q = 0; q < W7_QUADRANT_COUNT; q++){
		if (W7C_PointInQuadrant(x, y, q))
			return true;
	}
	return false;
}

bool W7C_AbsToQuadrant(int x, int y, Bit16u &quadrant, Bit16u &qx, Bit16u &qy){
	for (int q = 0; q < W7_QUADRANT_COUNT; q++){
		if (W7C_PointInQuadrant(x, y, q)){
			Bit8u qsx,qsy;
			qsx = amw7_cache_qsx[amw7_level][q];
			qsy = amw7_cache_qsy[amw7_level][q];


			quadrant = q;
			qx = x - qsx;
			qy = y - qsy;

			return true;
		}
	}
	return false;
}

bool W7C_PointAtLeftSideOfAnyQuadrant(Bit16u x, Bit16u y){
	for (int q = 0; q < W7_QUADRANT_COUNT; q++){
		if (W7C_PointAtLeftSideOfQuadrant(x, y, q))
			return true;
	}
	return false;
}

bool W7VIS_IsTransparent(int val){
	if ((val==0) || (val==1) || (val==5))
		return true;
	return false;
}

bool W7C_TopIsVisible(Bit16u x, Bit16u y){
	Bit16u tq,tqx,tqy;
	if (!W7C_AbsToQuadrant(x,y,tq,tqx,tqy)) return false;

	return W7VIS_IsTransparent(GetBitArrayElement(amw7_cache_hwalls[amw7_current_level],tq*64 + tqy*8 + tqx,4));
}

bool W7C_BottomIsVisible(Bit16u x, Bit16u y){
	return W7C_TopIsVisible(x,y-1);
}

bool W7C_RightIsVisible(Bit16u x, Bit16u y){
	Bit16u tq,tqx,tqy;
	if (!W7C_AbsToQuadrant(x,y,tq,tqx,tqy)) return false;

	return W7VIS_IsTransparent(GetBitArrayElement(amw7_cache_vwalls[amw7_current_level],tq*64 + tqy*8 + tqx,4));
}

bool W7C_LeftIsVisible(Bit16u x, Bit16u y){
	return W7C_RightIsVisible(x-1,y);
}

bool W7C_IsDarkZone(Bit16u quadrant, Bit16u qx, Bit16u qy){
	if (GetTS()->addTile0==AMW7_DARK){
		if (GetBitArrayElement(amw7_cache_floor0[amw7_current_level],quadrant*64 + qy*8 + qx,1)!=0)
			return amw7_hide_in_dark_zones;
	}
	return false;
}

bool W7C_IsDarkZone(Bit16u level, Bit16u quadrant, Bit16u qx, Bit16u qy){
	if (GetTS(level)->addTile0==AMW7_DARK){
		if (GetBitArrayElement(amw7_cache_floor0[level],quadrant*64 + qy*8 + qx,1)!=0)
			return true;
	}
	return false;
}

int W7_FindNote(Bit16u quadrant, Bit16u qx, Bit16u qy){
	for (int i = 0; i < amw7_notes[amw7_level].size(); i++){
		if ((amw7_notes[amw7_level][i].quadrant==quadrant) && 
			(amw7_notes[amw7_level][i].qX==qx) &&
			(amw7_notes[amw7_level][i].qY==qy))
			return i;
	}
	return -1;
}

int W7_GetVis(Bit16u level, Bit16u quadrant, Bit16u qx, Bit16u qy){
	if (amw7_use_spellPower){
		if (amw7_spellPower[level][quadrant][qx][qy]<=4)
			return GetBitArrayElement(amw7_cache_visited_cells[level],quadrant*64 + qy*8 + qx,1);
		else
			return 1;
	}
	return amw7_visdata[level][quadrant][qx][qy];
}


void W7_DrawQuadrantFirstPass(int x, int y, Bit16u quadrant){
	//all tiles & fake water are some at all spell power levels
	int defTile = GetTS()->defTile;
	int altTile = GetTS()->altTile;
	int addTile0 = GetTS()->addTile0;
	int addTile1 = GetTS()->addTile1;
	for (int i = 0; i < 8; i++){
		for (int j = 0; j < 8; j++){
			if (W7C_IsDarkZone(amw7_level, quadrant, j, i)) continue;
			int v = W7_GetVis(amw7_level, quadrant, j, i);
			if (v==0) continue;
			Bit16u q = GetBitArrayElement(amw7_cache_floor2[amw7_level],quadrant*64 + i*8 + j,1);
			Bit16u qx =  W7_SQUARE_SIZE*j;
			Bit16u qy = (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*i;
			if (q!=0)
				W7_DrawFloorTile(x + qx+1,y + qy+1,W7_SQUARE_SIZE-1,W7_SQUARE_SIZE-1,altTile,v!=1);//grass
			else
				W7_DrawFloorTile(x + qx+1,y + qy+1,W7_SQUARE_SIZE-1,W7_SQUARE_SIZE-1,defTile,v!=1);//Default tile: Road
		}
	}
	if (addTile0>=0)
	for (int i = 0; i < 8; i++){
		for (int j = 0; j < 8; j++){
			if (W7C_IsDarkZone(amw7_level, quadrant, j, i)) continue;
			int v = W7_GetVis(amw7_level, quadrant, j, i);
			if (v==0) continue;
			Bit16u q = GetBitArrayElement(amw7_cache_floor0[amw7_level],quadrant*64 + i*8 + j,1);
			Bit16u qx =  W7_SQUARE_SIZE*j;
			Bit16u qy = (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*i;
			if (q!=0)
				W7_DrawFloorTile(x + qx+1,y + qy+1,W7_SQUARE_SIZE-1,W7_SQUARE_SIZE-1,addTile0,v!=1);//Slabs, etc
		}
	}
	if (addTile1>=0)
	for (int i = 0; i < 8; i++){
		for (int j = 0; j < 8; j++){
			if (W7C_IsDarkZone(amw7_level, quadrant, j, i)) continue;
			int v = W7_GetVis(amw7_level, quadrant, j, i);
			if (v==0) continue;
			Bit16u q = GetBitArrayElement(amw7_cache_floor1[amw7_level],quadrant*64 + i*8 + j,1);
			Bit16u qx =  W7_SQUARE_SIZE*j;
			Bit16u qy = (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*i;
			if (q!=0)
				W7_DrawFloorTile(x + qx+1,y + qy+1,W7_SQUARE_SIZE-1,W7_SQUARE_SIZE-1,addTile1,v!=1);//Slabs, etc
		}
	}
	for (int i = 0; i < 8; i++){
		for (int j = 0; j < 8; j++){
			if (W7C_IsDarkZone(amw7_level, quadrant, j, i)) continue;
			int v = W7_GetVis(amw7_level, quadrant, j, i);
			if (v==0) continue;
			Bit16u q = GetBitArrayElement(&amw7_cache_features[amw7_level][0],quadrant*64 + i*8 + j,6);
			Bit16u d = GetBitArrayElement(&amw7_cache_features_dirs[amw7_level][0],quadrant*64 + i*8 + j,2);
			Bit16u qx =  W7_SQUARE_SIZE*j;
			Bit16u qy = (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*i;
			switch (q){
			//Fake Water
			case 13: W7_DrawFloorTile(x + qx+1,y + qy+1,W7_SQUARE_SIZE-1,W7_SQUARE_SIZE-1,AMW7_WATER_TILE,v!=1);
				break;
			};
		}
	}
	for (int i = 0; i < 8; i++){
		for (int j = 0; j < 8; j++){
			if (W7C_IsDarkZone(amw7_level, quadrant, j, i)) continue;
			int v = W7_GetVis(amw7_level, quadrant, j, i);
			if (v==0) continue;
			Bit8s st = amw7_solid_tiles[amw7_level][quadrant][j][i];
			if (st==AMW7_NO_TILE) continue;
			Bit16u qx =  W7_SQUARE_SIZE*j;
			Bit16u qy = (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*i;
			
			W7_DrawFloorTile(x + qx+1,y + qy+1,W7_SQUARE_SIZE-1,W7_SQUARE_SIZE-1,st,v!=1);
		}
	}
}

int w7wallRemap[16] = {
	0,
	3,//sand
	2,
	6,//grass
	4,
	5,
	6,
	7,
	8,
	9,
	10,
	11,
	12,
	13,
	14,
	15,
};

DrawTileFunc drawwallfunc[2] = {
	W7_DrawHWallTile,
	W7_DrawVWallTile,
};

void W7_DrawQuadrantSecondPassEx(int x, int y, Bit16u quadrant, int xDir, int yDir, Bit8u *amw7_cache_dwalls){
	Bit8u cqsx,cqsy;
	cqsx = amw7_cache_qsx[amw7_level][quadrant];
	cqsy = amw7_cache_qsy[amw7_level][quadrant];

	int defWall = GetTS()->defWall;
	int passage = GetTS()->passage;
	int solid0 = GetTS()->solid0;
	int solid1 = GetTS()->solid1;
	int solidTile1 = GetTS()->solidTile1;

	x--;
	y--;
	for (int i = 0; i < 8; i++){
		for (int j = 0; j < 8; j++){
			Bit8u sp = 0;
			Bit16u tq,tqx,tqy;
			bool v = false;

			if (amw7_use_spellPower){
				sp = amw7_spellPower[amw7_level][quadrant][j][i];
				if (W7C_AbsToQuadrant(cqsx + j + yDir,cqsy + i + xDir,tq,tqx,tqy)){
					sp = (amw7_spellPower[amw7_level][tq][tqx][tqy]>sp) ? amw7_spellPower[amw7_level][tq][tqx][tqy] : sp;
				}
			}

			//Common vis
			bool d = (W7_GetVis(amw7_level,quadrant,j,i)!=1);
			if (W7C_AbsToQuadrant(cqsx + j + yDir,cqsy + i + xDir,tq,tqx,tqy)){
				v = (W7_GetVis(amw7_level,tq,tqx,tqy)!=0);
				d = ((W7_GetVis(amw7_level,tq,tqx,tqy)!=1) && d);
			}
			if ((!v) && W7_GetVis(amw7_level,quadrant,j,i)==0) continue;
			if (amw7_use_spellPower){
				if (sp<=1) continue;
			}

			Bit16u q = GetBitArrayElement(amw7_cache_dwalls,quadrant*64 + i*8 + j,4);
			Bit16u qx =  W7_SQUARE_SIZE*yDir + W7_SQUARE_SIZE*j;
			Bit16u qy = (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*i;

			//q:
			//     0  - no wall
			//     1  - passage 0
			//     2  - solid wall 0
			//     3  - door
			//     4  - solid wall 1
			//     5  - cave passage
			//     6  - portcullis
			//     7  - window
			if (q!=0){

				switch (q){
					case 1://passage
						q = (amw7_use_spellPower && sp<=2) ? solid0 : passage;
						break;
					case 2://solid 0
						q = solid0;
						break;
					case 3://door
						q = (amw7_use_spellPower && sp<=2) ? AMW7_CITY_SOLID : AMW7_CITY_DOOR;
						break;
					case 4://solid 1
						q = solid1;
						break;
					case 5://Cave passage
						q = (amw7_use_spellPower && sp<=2) ? AMW7_CAVE_SOLID : AMW7_CAVE_PASSAGE;
						break;
					case 6://Dungeon portcullis
						q = (amw7_use_spellPower && sp<=2) ? AMW7_DUNGEON_SOLID : AMW7_DUNGEON_PORTCULLIS;
						break;
					case 7://City window
						q = (amw7_use_spellPower && sp<=2) ? AMW7_CITY_SOLID : AMW7_CITY_WINDOW;
						break;
				};
				 
				drawwallfunc[yDir](x + qx,y + qy,(W7_SQUARE_SIZE+2)*xDir + 3*yDir,3*xDir + (W7_SQUARE_SIZE+2)*yDir,q,d);
			}
		}
	}

	for (int i = 0; i < 8; i++){
		bool d = (W7_GetVis(amw7_level,quadrant,i*xDir,i*yDir)!=1);
		Bit8u sp = 0;
		if (amw7_use_spellPower){
			sp = amw7_spellPower[amw7_level][quadrant][i*xDir][i*yDir];
			if (sp<=1) continue;
		} 
		if (W7_GetVis(amw7_level,quadrant,i*xDir,i*yDir)==0)
			continue;
		if (((!W7C_PointInAnyQuadrant(cqsx+i,cqsy-1)) && (xDir)) || ((!W7C_PointAtLeftSideOfAnyQuadrant(cqsx-8,cqsy+i)) && (yDir))){
			Bit16u qx =(W7_SQUARE_SIZE*i)*xDir;
			Bit16u qy =(W7_SQUARE_SIZE*8)*xDir + ((W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*i)*yDir;

			Bit8s st = amw7_solid_tiles[amw7_level][quadrant][i*xDir][i*yDir];

			bool water = (((GetTS()->altTile==AMW7_WATER_TILE) && (GetBitArrayElement(amw7_cache_floor2[amw7_level],quadrant*64 + i*yDir*8 + i*xDir,1)!=0)) ||
						  ((GetTS()->addTile0==AMW7_WATER_TILE) && (GetBitArrayElement(amw7_cache_floor0[amw7_level],quadrant*64 + i*yDir*8 + i*xDir,1)!=0)) ||
						  ((GetTS()->addTile1==AMW7_WATER_TILE) && (GetBitArrayElement(amw7_cache_floor1[amw7_level],quadrant*64 + i*yDir*8 + i*xDir,1)!=0)) ||
						  (GetBitArrayElement(&amw7_cache_features[amw7_level][0],quadrant*64 + i*yDir*8 + i*xDir,6)==13 /* Fake Water */ ));
			if (!water || solid0==AMW7_DUNGEON_SOLID || solid0==AMW7_CAVE_SOLID)
				drawwallfunc[yDir](x + qx,y + qy,(W7_SQUARE_SIZE+2)*xDir + 3*yDir,3*xDir + (W7_SQUARE_SIZE+2)*yDir,(st==solidTile1 || st==AMW7_NO_TILE) ? defWall : solid0,d);
		}
	}
}

void W7_DrawQuadrantSecondPass(int x, int y, Bit16u quadrant){
	W7_DrawQuadrantSecondPassEx(x,y,quadrant,0,1,&amw7_cache_vwalls[amw7_level][0]);
	W7_DrawQuadrantSecondPassEx(x,y,quadrant,1,0,&amw7_cache_hwalls[amw7_level][0]);
}

void W7_DrawQuadrantThirdPass(int x, int y, Bit16u quadrant){
	//stairs
	static const int direction[4][2] = {
		{0,-W7_SQUARE_SIZE},
		{W7_SQUARE_SIZE,0},
		{0,W7_SQUARE_SIZE},
		{-W7_SQUARE_SIZE,0},
	};

	for (int i = 0; i < 8; i++){
		for (int j = 0; j < 8; j++){
			if (W7C_IsDarkZone(amw7_level, quadrant, j, i)) continue;
			Bit8u sp = 0;
			bool dark = (W7_GetVis(amw7_level,quadrant,j,i)!=1);
			if (amw7_use_spellPower){
				sp = amw7_spellPower[amw7_level][quadrant][j][i];
				if (sp<=3) continue;
			}
			if (W7_GetVis(amw7_level,quadrant,j,i)==0) continue;
			Bit16u q = GetBitArrayElement(&amw7_cache_features[amw7_level][0],quadrant*64 + i*8 + j,6);
			Bit16u d = GetBitArrayElement(&amw7_cache_features_dirs[amw7_level][0],quadrant*64 + i*8 + j,2);
			Bit16u qx =  W7_SQUARE_SIZE*j;
			Bit16u qy = (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*i;
			switch (q){
			//Stairs Up
			case 1: W7_DrawStairs(x + qx+3 + direction[d][0], y + qy+3 + direction[d][1],W7_SQUARE_SIZE-5,W7_SQUARE_SIZE-5,0,dark);
				break;
			//Stairs Down
			case 2: W7_DrawStairs(x + qx+3 + direction[d][0], y + qy+3 + direction[d][1],W7_SQUARE_SIZE-5,W7_SQUARE_SIZE-5,1,dark);
				break;
			//Sconce
			case 3: 
				break;
			//Fountain
			case 4: 
				W7_DrawFountain(x + qx+3, y + qy+3,W7_SQUARE_SIZE-5,W7_SQUARE_SIZE-5,dark);
				break;
			//Secret Button
			case 5:
				break;
			//Hole
			case 6:
				break;
			//Chest
			case 7:
				break;
			//Ladder Down
			case 8:
				W7_DrawPitOrLadder(x + qx+3, y + qy+3,W7_SQUARE_SIZE-5,W7_SQUARE_SIZE-5,3,dark);
				break;
			//Ladder Up
			case 9:
				W7_DrawPitOrLadder(x + qx+3, y + qy+3,W7_SQUARE_SIZE-5,W7_SQUARE_SIZE-5,1,dark);
				break;
			//Lever Left/Right
			case 10://invisible on map in-game
				break;
			//Lever Up/Down
			case 11://invisible on map in-game
				break;
			//Statue
			case 12://invisible on map in-game
				break;
			//Fake Water
			case 13: //Render in first pass as water tile
				break;
			//Pit Down
			case 14:
				W7_DrawPitOrLadder(x + qx+3, y + qy+3,W7_SQUARE_SIZE-5,W7_SQUARE_SIZE-5,2,dark); 
				break;
			//Pit Up
			case 15: 
				W7_DrawPitOrLadder(x + qx+3, y + qy+3,W7_SQUARE_SIZE-5,W7_SQUARE_SIZE-5,0,dark);
				break;
			//????????????
			case 16:
				break;
			//Pit Up AND Down
			case 17: 
				W7_DrawPitOrLadder(x + qx+3, y + qy+3,W7_SQUARE_SIZE-5,W7_SQUARE_SIZE-5,4,dark);
				break;
			//>=18           nothing?
			};
		}
	}
}


Bit8u LocateObject(Bit16u quadrant, Bit16u qX, Bit16u qY, Bit8u loIndex){
	Bit16u lodataOfs;
	mem_readw_checked(amw7_dataseg_addr + 0xE12, &lodataOfs);
	Bit8u bitArray[16]; 
	MEM_BlockRead(amw7_dataseg_addr + 0x8D14 + amw7_current_level*16, &bitArray[0], sizeof(bitArray));
	for (Bit8u i = loIndex; i < 240; i++){
		Bit8u quadrantIndex;
		mem_readb_checked(amw7_dataseg_addr + lodataOfs + 0x870 + i, &quadrantIndex);
		if (quadrantIndex!=quadrant) return 0xFF;
		Bit8u iqX;
		mem_readb_checked(amw7_dataseg_addr + lodataOfs + 0x690 + i, &iqX);
		if (iqX==qX){
			Bit8u iqY;
			mem_readb_checked(amw7_dataseg_addr + lodataOfs + 0x780 + i, &iqY);
			if (iqY==qY){
				union {
					Bit8u udata;
					Bit8s sdata;
				};
				mem_readb_checked(amw7_dataseg_addr + lodataOfs + 0x5A0 + i, &udata);
				if (sdata>0){
					Bit8u unkIndex;
					mem_readb_checked(amw7_dataseg_addr + lodataOfs + 0x960 + i, &unkIndex);
					
					if (GetBitArrayElement(bitArray,unkIndex,1)==0)
						return i; 
				}
			}
		}
	}
	return 0xFF;
}

void W7_DrawQuadrantFourthPass(int x, int y, Bit16u quadrant, Bit16u qX, Bit16u qY, bool showMark){
	///////////////////////////////////////////Locate Object/////////////////////////////////////////////////
	if (amw7_level==amw7_current_level){
		Bit16u lodataOfs;
		mem_readw_checked(amw7_dataseg_addr + 0xE12, &lodataOfs);
		Bit8u sloIndex;
		mem_readb_checked(amw7_dataseg_addr + lodataOfs + 0xB40 + quadrant, &sloIndex);
		for (int i = 0; i < 8; i++){
			for (int j = 0; j < 8; j++){
				if (W7C_IsDarkZone(amw7_level, quadrant, j, i)) continue;
				if (W7_GetVis(amw7_level,quadrant,j,i)==0) continue;
				if (amw7_use_spellPower && amw7_spellPowerLO[amw7_level][quadrant][j][i]==0) continue;
				bool dark = (W7_GetVis(amw7_level,quadrant,j,i)!=1);
				Bit8u loIndex = sloIndex;
				while ((loIndex=LocateObject(quadrant,j,i,loIndex))!=0xFF){
					Bit8u objType = 0;
					mem_readb_checked(amw7_dataseg_addr + lodataOfs + 0x5A0 + loIndex, &objType);
					if ((objType==3/*chest*/) || (amw7_use_spellPower && objType==8/*hidden thing*/)){
						Bit16u qx = x + W7_SQUARE_SIZE*j;
						Bit16u qy = y + (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*i;
						float w = W7_SQUARE_SIZE/4;
						float h = W7_SQUARE_SIZE/4;

						glPushMatrix();  //Make sure our transformations don't affect any other transformations in other code
						glTranslatef(qx + W7_SQUARE_SIZE/2, qy + W7_SQUARE_SIZE/2 + 1, 0);  //Translate rectangle to its assigned x and y position
						//Put other transformations here
						glPointSize(3.0f);
						glBegin(GL_POINTS);  
							Bit32u cl = (dark) ? 0x88088088 : 0xFF0FF0FF;
							glColor3f((cl & 0xFF)/255.0f, 	((cl >> 8) & 0xFF)/255.0f, 	((cl >> 16) & 0xFF)/255.0f);
							glVertex2f(0, 0);           
						glEnd();
						glPopMatrix();
					}

					loIndex++;
				}
			}
		}
	}
	/////////////////////////////////////////////////////////////////////////////////////////////////////////
	for (int i = 0; i < amw7_notes[amw7_level].size(); i++){
		if (amw7_notes[amw7_level][i].quadrant==quadrant){
			Bit16u qx = x + W7_SQUARE_SIZE*amw7_notes[amw7_level][i].qX;
			Bit16u qy = y + (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*amw7_notes[amw7_level][i].qY;
			float w = W7_SQUARE_SIZE-6;
			float h = W7_SQUARE_SIZE-7;

			glPushMatrix();  //Make sure our transformations don't affect any other transformations in other code
			glTranslatef(qx+4, qy+4, 0);  //Translate rectangle to its assigned x and y position
			//Put other transformations here
			glLineWidth(3.0f);
			glBegin(GL_LINES);  
				Bit32u cl = amw7_notes[amw7_level][i].color;
				glColor3f((cl & 0xFF)/255.0f, 	((cl >> 8) & 0xFF)/255.0f, 	((cl >> 16) & 0xFF)/255.0f);
				glVertex2f(0, 0);           
				glVertex2f(0, h);

				glVertex2f(0, h);
				glVertex2f(w, h);

				glVertex2f(w, h);
				glVertex2f(w, 0);       

				glVertex2f(w, 0);
				glVertex2f(0, 0);
			glEnd();
			glPopMatrix();
		}
	}

	if ((showMark) && (amw7_current_level==amw7_level) && (!W7C_IsDarkZone(quadrant,qX,qY))){
		glEnable(GL_BLEND); 
		glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
		Bit16u qx = W7_SQUARE_SIZE*qX;
		Bit16u qy = (W7_SQUARE_SIZE*7) - W7_SQUARE_SIZE*qY;
		Bit16u tsize = W7_SQUARE_SIZE;
		switch (amw7_current_dir){
			case 0: W7_DrawCursorUp(x+qx,y+qy,tsize,tsize); break;
			case 1: W7_DrawCursorRight(x+qx,y+qy,tsize,tsize); break;
			case 3: W7_DrawCursorLeft(x+qx,y+qy,tsize,tsize); break;
			default:
				W7_DrawCursorDown(x+qx,y+qy,tsize,tsize);
		};
		glDisable(GL_BLEND); 
	}
}

extern int map_draw_x;
extern int map_draw_y;
extern int map_scroll_x;
extern int map_scroll_y;
bool amW7inGame = true;

void SetAutomapWindowTitle(const char *title);
void AutoMapUpdate();

bool W7VIS_IsWall(int val){
	if ((val==0) || (val==1) || (val==3) || (val==5) || (val==6))
		return false;
	//2 4 7
	return true;
}

bool W7_IsInGame(){
	return ((amw7_current_level>=0) && (amw7_current_level<=31) && (W7GameStateOnOverlayLoad>4) && (W7GameStateOnOverlayLoad!=7) && (W7GameStateOnOverlayLoad!=8) && (W7GameStateOnOverlayLoad!=16) && !((prevW7GameStateOnOverlayLoad==4) && (W7GameStateOnOverlayLoad==17)/*called from main menu*/));
}

bool amw7_need_update_once = false;

bool W7_NeedUpdate(){
	if (amw7_need_update_once){
		amw7_need_update_once = false;
		return true;
	}
	amW7inGame = W7_IsInGame();
	if (amW7inGame){
		if (amw7_map_data_dirty){
			return true;
		}
	}
	return false;
}

void W7_DetectSolidTiles(Bit16u level){
	Bit16u blvl = amw7_level;
	amw7_level = level;
	int solidTile0 = GetTS()->solidTile0;
	int solidTile1 = GetTS()->solidTile1;
	int noSolidTileCoeff = GetTS()->noSolidTileCoeff;
	int solidTile1Coeff  = GetTS()->solidTile1Coeff;
	for (int q = 0; q < W7_QUADRANT_COUNT; q++){
		Bit8u cqsx,cqsy;
		cqsx = amw7_cache_qsx[amw7_level][q];
		cqsy = amw7_cache_qsy[amw7_level][q];
		for (int i = 0; i < 8; i++){
			for (int j = 0; j < 8; j++){
				bool lw = false;
				bool rw = false;
				bool tw = false;
				bool bw = false;
				Bit16u l = 0;
				Bit16u r = GetBitArrayElement(&amw7_cache_vwalls[amw7_level][0],q*64 + i*8 + j,4);
				Bit16u t = GetBitArrayElement(&amw7_cache_hwalls[amw7_level][0],q*64 + i*8 + j,4);
				Bit16u b = 0;

				rw = W7VIS_IsWall(r);
				tw = W7VIS_IsWall(t);
				if (j==0){
					if (!W7C_PointAtLeftSideOfAnyQuadrant(cqsx-8,cqsy+i)){
						lw = true;
						l = r;
					} else {
						Bit16u nq,nqx,nqy;
						if (W7C_AbsToQuadrant(cqsx-1,cqsy+i,nq,nqx,nqy)){
							l = GetBitArrayElement(&amw7_cache_vwalls[amw7_level][0],nq*64 + nqy*8 + nqx,4);
							lw = W7VIS_IsWall(l);
						}
					}
				} else {
					l = GetBitArrayElement(&amw7_cache_vwalls[amw7_level][0],q*64 + i*8 + j-1,4);
					lw = W7VIS_IsWall(l);
				}
				if (i==0){
					if (!W7C_PointInAnyQuadrant(cqsx+j,cqsy-1)){
						bw = true;
						b = t;
					} else {
						Bit16u nq,nqx,nqy;
						if (W7C_AbsToQuadrant(cqsx+j,cqsy-1,nq,nqx,nqy)){
							b = GetBitArrayElement(&amw7_cache_hwalls[amw7_level][0],nq*64 + nqy*8 + nqx,4);
							bw = W7VIS_IsWall(b);
						}
					}
				} else {
					b = GetBitArrayElement(&amw7_cache_hwalls[amw7_level][0],q*64 + (i-1)*8 + j,4);
					bw = W7VIS_IsWall(b);
				}
				if (lw && rw && tw && bw){
					int s1c = 0;
					if (r==4) s1c++;
					if (l==4) s1c++;
					if (b==4) s1c++;
					if (t==4) s1c++;
					if (s1c<=noSolidTileCoeff)
						amw7_solid_tiles[amw7_level][q][j][i] = solidTile0;
					else
					if (s1c>=solidTile1Coeff)
						amw7_solid_tiles[amw7_level][q][j][i] = solidTile1;
					else
						amw7_solid_tiles[amw7_level][q][j][i] = AMW7_NO_TILE;
				} else
					amw7_solid_tiles[amw7_level][q][j][i] = AMW7_NO_TILE;
		//		amw7_solid_tiles[amw7_level][q][j][i] = (lw && rw && tw && bw) ? (((r==4) && (l==4) /*&& (b==4)*/ && (t==4)) ? solidTile1 : solidTile0) : AMW7_NO_TILE;
			}
		}
	}
	amw7_level = blvl;
}

void W7_CopyVisData(Bit16u level){
	Bit16u blevel = amw7_level;
	amw7_level = level;
	for (int quadrant = 0; quadrant < W7_QUADRANT_COUNT; quadrant++){
		Bit8u qsx = amw7_cache_qsx[amw7_level][quadrant];
		Bit8u qsy = amw7_cache_qsy[amw7_level][quadrant];
		
		for (int qY = 0; qY < 8; qY++){
			for (int qX = 0; qX < 8; qX++){
				if (W7C_IsDarkZone(quadrant,qX,qY)) continue;
				Bit16u v = GetBitArrayElement(amw7_cache_visited_cells[level],quadrant*64 + qY*8 + qX,1);
				if ((v!=1) || (amw7_visdata[amw7_level][quadrant][qX][qY]==1)) continue;
				amw7_visdata[amw7_level][quadrant][qX][qY] = 1;

				Bit16u hvq,hvqx,hvqy;
				if ((W7C_AbsToQuadrant(qsx+qX,  qsy+qY-1,hvq,hvqx,hvqy)) && (amw7_visdata[amw7_level][hvq][hvqx][hvqy]==0)){
					if (W7C_BottomIsVisible(qsx+qX,  qsy+qY))
						if (!W7C_IsDarkZone(hvq,hvqx,hvqy))
							amw7_visdata[amw7_level][hvq][hvqx][hvqy] = 2;
				}
				if ((W7C_AbsToQuadrant(qsx+qX-1,qsy+qY,hvq,hvqx,hvqy)) && (amw7_visdata[amw7_level][hvq][hvqx][hvqy]==0)){
					if (W7C_LeftIsVisible(qsx+qX,  qsy+qY))
						if (!W7C_IsDarkZone(hvq,hvqx,hvqy))
							amw7_visdata[amw7_level][hvq][hvqx][hvqy] = 2;
				}
				if ((W7C_AbsToQuadrant(qsx+qX+1,qsy+qY,hvq,hvqx,hvqy)) && (amw7_visdata[amw7_level][hvq][hvqx][hvqy]==0)){
					if (W7C_RightIsVisible(qsx+qX,  qsy+qY))
						if (!W7C_IsDarkZone(hvq,hvqx,hvqy))
							amw7_visdata[amw7_level][hvq][hvqx][hvqy] = 2;
				}
				if ((W7C_AbsToQuadrant(qsx+qX,  qsy+qY+1,hvq,hvqx,hvqy)) && (amw7_visdata[amw7_level][hvq][hvqx][hvqy]==0)){
					if (W7C_TopIsVisible(qsx+qX,  qsy+qY))
						if (!W7C_IsDarkZone(hvq,hvqx,hvqy))
							amw7_visdata[amw7_level][hvq][hvqx][hvqy] = 2;	
				}
			}
		}
	}
	amw7_level = blevel;
}

void W7_UpdateCache(Bit16u uArray){
	if (amw7_current_level>31) return;

	Bit16u mapdataOfs;
	mem_readw_checked(amw7_dataseg_addr + 0xE14, &mapdataOfs);

	if ((uArray==0) || (uArray==mapdataOfs + 0x90))  MEM_BlockRead(amw7_dataseg_addr + mapdataOfs + 0x90, &amw7_cache_hwalls[amw7_current_level][0], sizeof(amw7_cache_hwalls)/W7_LEVEL_COUNT);
	if ((uArray==0) || (uArray==mapdataOfs + 0x290)) MEM_BlockRead(amw7_dataseg_addr + mapdataOfs + 0x290, &amw7_cache_vwalls[amw7_current_level][0], sizeof(amw7_cache_vwalls)/W7_LEVEL_COUNT);
	if ((uArray==0) || (uArray==mapdataOfs + 0x490)) MEM_BlockRead(amw7_dataseg_addr + mapdataOfs + 0x490, &amw7_cache_qsx[amw7_current_level][0], sizeof(amw7_cache_qsx)/W7_LEVEL_COUNT);
	if ((uArray==0) || (uArray==mapdataOfs + 0x4A0)) MEM_BlockRead(amw7_dataseg_addr + mapdataOfs + 0x4A0, &amw7_cache_qsy[amw7_current_level][0], sizeof(amw7_cache_qsy)/W7_LEVEL_COUNT);
	if ((uArray==0) || (uArray==mapdataOfs + 0x4B0)) MEM_BlockRead(amw7_dataseg_addr + mapdataOfs + 0x4B0, &amw7_cache_features[amw7_current_level][0], sizeof(amw7_cache_features)/W7_LEVEL_COUNT);
	if ((uArray==0) || (uArray==mapdataOfs + 0x7B0)) MEM_BlockRead(amw7_dataseg_addr + mapdataOfs + 0x7B0, &amw7_cache_features_dirs[amw7_current_level][0], sizeof(amw7_cache_features_dirs)/W7_LEVEL_COUNT);
	if ((uArray==0) || (uArray==mapdataOfs + 0x8B0)) MEM_BlockRead(amw7_dataseg_addr + mapdataOfs + 0x8B0, &amw7_cache_floor0[amw7_current_level][0], sizeof(amw7_cache_floor0)/W7_LEVEL_COUNT);
	if ((uArray==0) || (uArray==mapdataOfs + 0x930)) MEM_BlockRead(amw7_dataseg_addr + mapdataOfs + 0x930, &amw7_cache_floor1[amw7_current_level][0], sizeof(amw7_cache_floor1)/W7_LEVEL_COUNT);
	if ((uArray==0) || (uArray==mapdataOfs + 0x9B0)) MEM_BlockRead(amw7_dataseg_addr + mapdataOfs + 0x9B0, &amw7_cache_floor2[amw7_current_level][0], sizeof(amw7_cache_floor2)/W7_LEVEL_COUNT);
	if ((uArray==0) || (uArray==0x8AFE)) MEM_BlockRead(amw7_dataseg_addr + 0x8AFE, &amw7_cache_visited_cells[amw7_current_level][0], sizeof(amw7_cache_visited_cells)/W7_LEVEL_COUNT);

	if ((uArray==0) || (uArray==mapdataOfs + 0x90) || (uArray==mapdataOfs + 0x290)){
		W7_DetectSolidTiles(amw7_current_level);
	}
	if ((uArray==0) || (uArray==0x8AFE)){
		W7_CopyVisData(amw7_current_level);
	}

#ifdef SHOWALL
	for (int q = 0; q < W7_QUADRANT_COUNT; q++){
		for (int i = 0; i < 8; i++)
			for (int j = 0; j < 8; j++)
				amw7_spellPower[amw7_current_level][q][i][j] = 7;
	}
#endif
}

void W7_Mapping(int spellPower, bool useSkill, bool isLocateObjectActive){
	if (W7C_IsDarkZone(amw7_current_quadrant,amw7_current_qX,amw7_current_qY)) return;


	int EffectSizeInSquares = (useSkill) ? 15 : ((spellPower<=4) ? spellPower*2+3 : spellPower*2-7);
	int HalfOfEffectSizeInSquares = EffectSizeInSquares / 2;

	Bit8u qsx,qsy;
	qsx = amw7_cache_qsx[amw7_current_level][amw7_current_quadrant];
	qsy = amw7_cache_qsy[amw7_current_level][amw7_current_quadrant];

	Bit16u saved_level = amw7_level;
	amw7_level = amw7_current_level;
	if (isLocateObjectActive)
		spellPower = 1;
	for (int y = 0; y < EffectSizeInSquares; y++){
		for (int x = 0; x < EffectSizeInSquares; x++){
			int absX = qsx + amw7_current_qX - HalfOfEffectSizeInSquares + x;
			int absY = qsy + amw7_current_qY - HalfOfEffectSizeInSquares + y;

			Bit16u cquadrant;
			Bit16u cqX;
			Bit16u cqY;
			if (W7C_AbsToQuadrant(absX,absY,cquadrant,cqX,cqY)){
				//if (W7C_IsDarkZone(cquadrant,cqX,cqY)) continue;
				if (isLocateObjectActive)
				if (spellPower>amw7_spellPowerLO[amw7_current_level][cquadrant][cqX][cqY])
					amw7_spellPowerLO[amw7_current_level][cquadrant][cqX][cqY] = spellPower;
				if (spellPower>amw7_spellPower[amw7_current_level][cquadrant][cqX][cqY])
					amw7_spellPower[amw7_current_level][cquadrant][cqX][cqY] = spellPower;
			}
		}
	}
	amw7_level = saved_level;
}

void W7_Update(int XSize, int YSize){
	Bit16u W7GameStateNext = 0;
	mem_readw_checked(amw7_dataseg_addr + 0x905E, &W7GameStateNext);
	Bit16u W7GameState = 0;
	mem_readw_checked(amw7_dataseg_addr + 0x830A, &W7GameState);
	Bit16u tilesetIndex = 0;
	mem_readw_checked(amw7_dataseg_addr + 0x5B6E, &tilesetIndex);
	amW7inGame = W7_IsInGame();
	if (amW7inGame){
		if (!amw7_mapIsLoading)
		if (amw7_map_data_dirty){
				amw7_map_data_dirty = false;
#ifdef SHOWALL
				for (int q = 0; q < W7_QUADRANT_COUNT; q++){
						Bit8u cqsx,cqsy;
						cqsx = amw7_cache_qsx[amw7_level][q];
						cqsy = amw7_cache_qsy[amw7_level][q];
						for (int i = 0; i < 8; i++){
							for (int j = 0; j < 8; j++){
								bool lw = false;
								bool rw = false;
								bool tw = false;
								bool bw = false;

								if (j==0){
									if (!W7C_PointAtLeftSideOfAnyQuadrant(cqsx-8,cqsy+i)){
										lw = true;
									} else {
										Bit16u nq,nqx,nqy;
										if (W7C_AbsToQuadrant(cqsx-1,cqsy+i,nq,nqx,nqy)){
											lw = W7VIS_IsWall( GetBitArrayElement(&amw7_cache_vwalls[amw7_level][0],nq*64 + nqy*8 + nqx,4));//ok
										}
									}
								} else {
									 lw = W7VIS_IsWall(GetBitArrayElement(&amw7_cache_vwalls[amw7_level][0],q*64 + i*8 + j-1,4));
								}
								rw = W7VIS_IsWall( GetBitArrayElement(&amw7_cache_vwalls[amw7_level][0],q*64 + i*8 + j,4));
								tw = W7VIS_IsWall( GetBitArrayElement(&amw7_cache_hwalls[amw7_level][0],q*64 + i*8 + j,4));
								if (i==0){
									if (!W7C_PointInAnyQuadrant(cqsx+j,cqsy-1)){
										bw = true;
									} else {
										Bit16u nq,nqx,nqy;
										if (W7C_AbsToQuadrant(cqsx+j,cqsy-1,nq,nqx,nqy)){
											bw = W7VIS_IsWall(GetBitArrayElement(&amw7_cache_hwalls[amw7_level][0],nq*64 + nqy*8 + nqx,4));
										}
									}
								} else {
									 bw = W7VIS_IsWall(GetBitArrayElement(&amw7_cache_hwalls[amw7_level][0],q*64 + (i-1)*8 + j,4));
								}
								

								amw7_visdata[amw7_level][q][j][i] = (lw && rw && tw && bw) ? 0 : 1;
							}
						}
				}
#endif
		}
	}

	char title[200]={0};
#ifdef DEVMODE
	static int tmp1tick = 0;
	tmp1tick = SDL_GetTicks();
	sprintf(title,"Wizardry 7 - prevGS:%d GS:%d m:%d q:%d qX:%d qY:%d ts:%d t1t:%d- Automap Mod by KoriTama",prevW7GameStateOnOverlayLoad, W7GameStateOnOverlayLoad, amw7_current_level, amw7_current_quadrant, amw7_current_qX, amw7_current_qY, tilesetIndex,tmp1tick);
#else
	if (amW7inGame){
		sprintf(title,"Wizardry 7 - Map:[%d]%s - Automap Mod by KoriTama", amw7_level, amw7MapNames[amw7_level]);
	} else {
		sprintf(title,"Wizardry 7 - Automap Mod by KoriTama");
	}
#endif
	SetAutomapWindowTitle(title);


	glMatrixMode (GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, XSize, YSize, 0, 0, 1);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glClearColor (0.0, 0.0, 0.0, 1.0);
	glShadeModel (GL_FLAT);
	glDisable (GL_DEPTH_TEST);
	glDisable (GL_LIGHTING);
	glDisable(GL_CULL_FACE);
	glClear(GL_COLOR_BUFFER_BIT);

	if (amW7inGame){
		Bit8u tlcqx = amw7_cache_qsx[amw7_current_level][amw7_current_quadrant];
		Bit8u tlcqy = amw7_cache_qsy[amw7_current_level][amw7_current_quadrant];

		map_draw_x = -(((tlcqx+amw7_current_qX)*W7_SQUARE_SIZE) - ((SCREENW/2)-(W7_SQUARE_SIZE/2)));
		map_draw_y = -(((255+7)*W7_SQUARE_SIZE - (tlcqy+amw7_current_qY)*W7_SQUARE_SIZE) - ((SCREENH/2)-(W7_SQUARE_SIZE/2)));

		if (!W7C_IsDarkZone(amw7_current_quadrant,amw7_current_qX,amw7_current_qY)){
			for (int q = 0; q < W7_QUADRANT_COUNT; q++){
				Bit8u tlqx,tlqy;
				tlqx = amw7_cache_qsx[amw7_level][q];
				tlqy = amw7_cache_qsy[amw7_level][q];
				W7_DrawQuadrantFirstPass(map_draw_x + map_scroll_x + tlqx*W7_SQUARE_SIZE, map_draw_y + map_scroll_y + 255*W7_SQUARE_SIZE - tlqy*W7_SQUARE_SIZE, q);
			}

			for (int q = 0; q < W7_QUADRANT_COUNT; q++){
				Bit8u tlqx,tlqy;
				tlqx = amw7_cache_qsx[amw7_level][q];
				tlqy = amw7_cache_qsy[amw7_level][q];
				W7_DrawQuadrantSecondPass(map_draw_x + map_scroll_x + tlqx*W7_SQUARE_SIZE, map_draw_y + map_scroll_y + 255*W7_SQUARE_SIZE - tlqy*W7_SQUARE_SIZE, q);
			}

			for (int q = 0; q < W7_QUADRANT_COUNT; q++){
				Bit8u tlqx,tlqy;
				tlqx = amw7_cache_qsx[amw7_level][q];
				tlqy = amw7_cache_qsy[amw7_level][q];
				W7_DrawQuadrantThirdPass(map_draw_x + map_scroll_x + tlqx*W7_SQUARE_SIZE, map_draw_y + map_scroll_y + 255*W7_SQUARE_SIZE - tlqy*W7_SQUARE_SIZE, q);
			}

			for (int q = 0; q < W7_QUADRANT_COUNT; q++){
				Bit8u tlqx,tlqy;
				tlqx = amw7_cache_qsx[amw7_level][q];
				tlqy = amw7_cache_qsy[amw7_level][q];
				W7_DrawQuadrantFourthPass(map_draw_x + map_scroll_x + tlqx*W7_SQUARE_SIZE, map_draw_y + map_scroll_y + 255*W7_SQUARE_SIZE - tlqy*W7_SQUARE_SIZE, q, amw7_current_qX, amw7_current_qY, ((amw7_current_quadrant==q) && (amw7_current_level==amw7_level)) );
			}

			if (amw7_jLevel==amw7_level){
				Bit16u qx = map_draw_x + map_scroll_x + amw7_jX*W7_SQUARE_SIZE;
				Bit16u qy = map_draw_y + map_scroll_y+ (255+7)*W7_SQUARE_SIZE - amw7_jY*W7_SQUARE_SIZE;
				float w = W7_SQUARE_SIZE-3;
				float h = W7_SQUARE_SIZE-3;

				glPushMatrix();  //Make sure our transformations don't affect any other transformations in other code
				glTranslatef(qx+3, qy+3, 0);  //Translate rectangle to its assigned x and y position
				//Put other transformations here
				glLineWidth(2.0f);
				glBegin(GL_LINES);  
					glColor3f(0.98, 	0.625, 	0.12);
					glVertex2f(0, 0);           
					glVertex2f(0, h);

					glVertex2f(0, h);
					glVertex2f(w, h);

					glVertex2f(w, h);
					glVertex2f(w, 0);       

					glVertex2f(w, 0);
					glVertex2f(0, 0);
				glEnd();
				glPopMatrix();
			}


		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////
// User Input
////////////////////////////////////////////////////////////////////////////////////////

bool W7_MousePositionToQuadrantPosition(int mx, int my, Bit16u &quadrant, Bit16u &qx, Bit16u &qy){
	int selAbsX = ((-map_draw_x-map_scroll_x) + mx) / W7_SQUARE_SIZE;
	int selAbsY = ((-map_draw_y-map_scroll_y) + my) / W7_SQUARE_SIZE;
	selAbsY -= 7;
	selAbsY = 255 - selAbsY; 
	if (selAbsY < 0)
		selAbsY = 0;

	return W7C_AbsToQuadrant(selAbsX,selAbsY,quadrant,qx,qy);
}

void W7_OnAutomapDrag(int deltaX, int deltaY){
	if (!amW7inGame) return;

	map_scroll_x -= deltaX;
	map_scroll_y -= deltaY;
	if (map_scroll_x<W7_SQUARE_SIZE*(-256))
		map_scroll_x = W7_SQUARE_SIZE*(-256);
	if (map_scroll_x>W7_SQUARE_SIZE*256)
		map_scroll_x = W7_SQUARE_SIZE*256;
	if (map_scroll_y<W7_SQUARE_SIZE*(-256))
		map_scroll_y = W7_SQUARE_SIZE*(-256);
	if (map_scroll_y>W7_SQUARE_SIZE*256)
		map_scroll_y = W7_SQUARE_SIZE*256;
	amw7_need_update_once = true;
	AutoMapUpdate();
}


void TooltipForMainWindow_Show(bool show);
void TooltipForMainWindow_SetText(wchar_t *text);

char      rus[128]={
                     0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
                    10,11,12,13,14,15,16,17,18,19,
                    20,21,22,'X','Ó',25,'x',27,'Ü','Í',
                    'Å','°',
                    ' ','!','ö','#','$','%','&','\'','(',')','*','+',',','-','.','/',
                    '0','1','2','3','4','5','6','7','8','9',':',';','ù','û','Ì','?',
                    '@','î','à','ë','Ç','ì','Ä','è','ê','ò','é','ã','Ñ','ú','í','ô',
                    'á','â','ä','õ','Ö','É','å','ñ','ó','ç','ü','[','\\',']','^','_',
                    '¶','‰','®','·','¢','„','†','Ø','‡','Ë','Æ','´','§','Ï','‚','È',
                    'ß','©','™','Î','•','£','¨','Ê','Á','≠','Ô','{','|','}','~',127
          };

void W7_Translate(wchar_t *outBuf, char *inBuf){
	if (amw7_rus){
		char *in = inBuf;
		while (*in){
			if (*in<128)
				*in = rus[*in];
			in++;
		}
		const Bit32u codepage = 866;
		//Ansi to wide char
		int bufLen;
	    if ((bufLen=MultiByteToWideChar( codepage, 0, inBuf, strlen(inBuf), NULL, 0 ))!=0){
	        if (MultiByteToWideChar( codepage, 0, inBuf, strlen(inBuf), (WCHAR*)outBuf, bufLen ) ){
			    return;
			}
		}
	}
	while (*inBuf){
		*outBuf = *inBuf;
		outBuf++;
		inBuf++;
	}
	*outBuf = *inBuf;
}

void W7_OnMouseMotionInMainWindow(RECT rc, int newX, int newY){
	if (!amw7_show_tooltips){
		TooltipForMainWindow_Show(false);
		return;
	}
	Bit16u W7GameState = 0;
	mem_readw_checked(amw7_dataseg_addr + 0x830A, &W7GameState);

	bool mouseInPopupWindow = false;
#define CONFIGWIN_X (35.0f / 640.0f)
#define CONFIGWIN_Y (84.0f / 400.0f)
#define CONFIGWIN_WIDTH (570.0f / 640.0f)
#define CONFIGWIN_HEIGHT (300.0f / 400.0f)
	int cwsx = (int)(rc.right * CONFIGWIN_X);
	int cwsy = (int)(rc.bottom * CONFIGWIN_Y);
	int cww = (int)(rc.right * CONFIGWIN_WIDTH);
	int cwh = (int)(rc.bottom * CONFIGWIN_HEIGHT);
	if (amw7_show_configwindow && (newY>cwsy) && (newX>cwsx) && (newX<cwsx+cww) && (newY<cwsy+cwh))
		mouseInPopupWindow = true;

#define SPELLWIN_X (98.0f / 640.0f)
#define SPELLWIN_Y (228.0f / 400.0f)
#define SPELLWIN_WIDTH (444.0f / 640.0f)
	int swsx = (int)(rc.right * SPELLWIN_X);
	int swsy = (int)(rc.bottom * SPELLWIN_Y);
	int sww = (int)(rc.right * SPELLWIN_WIDTH);	
	if (amw7_show_spellwindow && (newY>swsy) && (newX>swsx) && (newX<swsx+sww))
		mouseInPopupWindow = true;
#define USEWIN_X (108.0f / 640.0f)
#define USEWIN_Y (284.0f / 400.0f)
#define USEWIN_WIDTH (424.0f / 640.0f)
	int uwsx = (int)(rc.right * USEWIN_X);
	int uwsy = (int)(rc.bottom * USEWIN_Y);
	int uww = (int)(rc.right * USEWIN_WIDTH);	
	if (amw7_show_usewindow && (newY>uwsy) && (newX>uwsx) && (newX<uwsx+uww))
		mouseInPopupWindow = true;
	if (amw7_show_lootwindow && (newY>uwsy) && (newX>uwsx) && (newX<uwsx+uww))
		mouseInPopupWindow = true;
	if (amw7_show_sellwindow && (newY>uwsy) && (newX>uwsx) && (newX<uwsx+uww))
		mouseInPopupWindow = true;
	if (amw7_show_givewindow && (newY>uwsy) && (newX>uwsx) && (newX<uwsx+uww))
		mouseInPopupWindow = true;
	if (amw7_show_savewindow && (newY>uwsy) && (newX>uwsx) && (newX<uwsx+uww))
		mouseInPopupWindow = true;
	if (amw7_show_addcharacterwindow && (newY>uwsy) && (newX>uwsx) && (newX<uwsx+uww))
		mouseInPopupWindow = true;
	if (amw7_show_securitywindow && (newY>uwsy) && (newX>uwsx) && (newX<uwsx+uww))
		mouseInPopupWindow = true;
	if (amw7_show_loadwindow && (newY>uwsy) && (newX>uwsx) && (newX<uwsx+uww))
		mouseInPopupWindow = true;
	if (amw7_show_importwindow && (newY>uwsy) && (newX>uwsx) && (newX<uwsx+uww))
		mouseInPopupWindow = true;
#define UNLOCKWIN_X (108.0f / 640.0f)
#define UNLOCKWIN_Y (284.0f / 400.0f)
#define UNLOCKWIN_WIDTH (424.0f / 640.0f)
	int ulwsx = (int)(rc.right * UNLOCKWIN_X);
	int ulwsy = (int)(rc.bottom * UNLOCKWIN_Y);
	int ulww = (int)(rc.right * UNLOCKWIN_WIDTH);	
	if ((W7GameStateOnOverlayLoad==26) && (amw7_show_unlockwindow) && (newY>ulwsy) && (newX>ulwsx) && (newX<ulwsx+ulww))//explore mode
		mouseInPopupWindow = true;
	if ((W7GameStateOnOverlayLoad==21) && (amw7_show_disarmwindow) && (newY>ulwsy) && (newX>ulwsx) && (newX<ulwsx+ulww))//explore mode
		mouseInPopupWindow = true;
#define BUYWIN_X (68.0f / 640.0f)
#define BUYWIN_Y (284.0f / 400.0f)
#define BUYWIN_WIDTH (504.0f / 640.0f)
	int bwsx = (int)(rc.right * BUYWIN_X);
	int bwsy = (int)(rc.bottom * BUYWIN_Y);
	int bww = (int)(rc.right * BUYWIN_WIDTH);	
	if ((W7GameStateOnOverlayLoad==18) && (amw7_show_buywindow) && (newY>bwsy) && (newX>bwsx) && (newX<bwsx+bww))//explore mode
		mouseInPopupWindow = true;

	if (amw7_intro || amw7_mouseIsLocked || (!amW7inGame && (W7GameStateOnOverlayLoad!=4 /* Main Menu / Intro */) && (W7GameStateOnOverlayLoad!=7 /* Save / Quit */)) || (W7GameStateOnOverlayLoad==17 /* VPCVW.OVR Character Screen */) || (W7GameStateOnOverlayLoad==22 /* VPCLV.OVR Level Up Screen */) || mouseInPopupWindow) {
		TooltipForMainWindow_Show(false);
		return;
	}
#define PY (32.0f / 400.0f)
#define PWIDTH (142.0f / 640.0f)
#define PHEIGHT (92.0f / 400.0f)
	int psx = rc.right - (int)(rc.right * PWIDTH);
	int psy = (int)(rc.bottom * PY);
	int pw = (int)(rc.right * PWIDTH);
	int ph = (int)(rc.bottom * PHEIGHT);

	static wchar_t *nums[6] = {
		L"1",
		L"2",
		L"3",
		L"4",
		L"5",
		L"6",
	};
	static char *magicCats[6] = {
		"Fire",
		"Water",
		"Air",
		"Earth",
		"Mental",
		"Magic",
	};
	static char *neffects[10] = {
		"Silenced",
		"Frightened",
		"Falls asleep",
		"Paralyzed",
		"Blinded",
		"Poisoned",
		"Diseased",
		"Veggified!",
		"Nauseous",
		"Cursed",
	};
	int num = -1;
	int nEnemy = -1;
	if ((newY>psy) && (newY<psy+ph*3)){
		num = ((newY-psy) / ph);
		if (num>2) num = 2;
		if (newX<pw){
			num *= 2;
		} else
		if (newX>psx){
			num = num * 2 + 1;
		} else
			num = -1;
	}


	Bit16u chaCount = 0;
	mem_readw_checked(amw7_dataseg_addr + 0x69C8, &chaCount);

	static wchar_t char_tip[1024*10];
	char_tip[0] = 0;
	if ((num>=0) && (num<chaCount)){
		//num++;
		char name[8];
		Bit16u cofs = 0x5BF4 + num*0x248;
		MEM_BlockRead(amw7_dataseg_addr + cofs, &name[0], 8);
		Bit16u chp,mhp;
		mem_readw_checked(amw7_dataseg_addr + cofs + 0x18,&chp);//Current HP
		mem_readw_checked(amw7_dataseg_addr + cofs + 0x1A,&mhp);//Maximum HP
		name[7] = 0;
		wchar_t wname[16];
		memset(wname,0,sizeof(wname));
		W7_Translate(wname,name);
		swprintf(char_tip,L"Name: %ls\r\nHP: %d/%d",&wname[0],chp,mhp);
		if ((W7GameState>=11) && (W7GameState<=14)) {
			Bit8u d;
			Bit16u pGroup;
			mem_readw_checked(amw7_dataseg_addr + 0x8482, &pGroup);
			mem_readb_checked(amw7_dataseg_addr + pGroup + 0x2C*num + 0x29,&d);
			swprintf(&char_tip[wcslen(char_tip)],L"\r\nInitiative: %d",(Bit8s)d);
		}
		bool fc = true;
		for (int i = 0; i < 6; i++){
			Bit16u cmp,mmp;
			mem_readw_checked(amw7_dataseg_addr + cofs + 0x28 + i*4,&cmp);//Current MP
			mem_readw_checked(amw7_dataseg_addr + cofs + 0x28 + i*4 + 2,&mmp);//Maximum MP
			if (mmp>0){
				if (fc){
					swprintf(&char_tip[wcslen(char_tip)],L"\r\nMana points:");
					fc = false;
				}
				swprintf(&char_tip[wcslen(char_tip)],L"\r\n  %s %d/%d",&magicCats[i][0],cmp,mmp);
			}
		}
		//Offsets for characters:
		//  0xC - Exp
		//  0x10  - MKS
		//	0x14  - Money
		//  0x18  - Current HP
		//  0x1A  - Maximum HP
		//  0x1C  - Current Stamina
		//  0x1E  - Maximum Stamina
		//	0x20  - Current CC
		//  0x22  - Maximum CC
		//  0x24  - Level
		//  0x26  - Live
		//  0x28-0x3F  - MPs
		//  0x40  - Items(0x5C34,0x5C3B)
		//  0x166-0x17F  - Negative effects(bytes)
		//  0x170-0x177  - Attributes(bytes)
		//  0x178-0x199  - Skills(bytes)
		fc = true;
		for (int i = 0; i < 10; i++){
			Bit8u d;
			mem_readb_checked(amw7_dataseg_addr + cofs + 0x166 + i,&d);
			if (d>0){
				if (fc){
					swprintf(&char_tip[wcslen(char_tip)],L"\r\nNegative effects:");
					fc = false;
				}
				swprintf(&char_tip[wcslen(char_tip)],L"\r\n  %s(%d rounds)",&neffects[i][0],d);
			}
		}

		if ((W7GameStateOnOverlayLoad>=11) && (W7GameStateOnOverlayLoad<=14)) {
			Bit8u d;
			Bit16u pGroup;
			mem_readw_checked(amw7_dataseg_addr + 0x8482, &pGroup);
			mem_readb_checked(amw7_dataseg_addr + pGroup + 0x2C*num + 0x28,&d);
			if ((d & 0x80)!=0){
				if (fc){
					swprintf(&char_tip[wcslen(char_tip)],L"\r\nNegative effects:");
					fc = false;
				}
				swprintf(&char_tip[wcslen(char_tip)],L"\r\n  Weakened");
			}
		}
	} else {
#define EX (197.0f / 640.0f)
#define EWIDTH (248.0f / 640.0f)
#define EY (327.0f / 400.0f)
#define EHEIGHT ((60.0f) / 400.0f)
		int esx = (int)(rc.right * EX);
		int esy = (int)(rc.bottom * EY);
		int ew = (int)(rc.right * EWIDTH);
		int eh = (int)(rc.bottom * EHEIGHT);

		if (amw7_show_enemylist && (W7GameStateOnOverlayLoad==12))
		if ((newX>esx) && (newX<esx+ew))
		if ((newY>esy) && (newY<esy+eh)){
			nEnemy = ((newY-esy) / (eh/5));
			if (nEnemy>4) nEnemy = 4;
			Bit16u gtAddr = 0x8492 + nEnemy*2;//Template
			Bit16u pTemplate = 0;
			Bit16u gAddr = 0x8484 + nEnemy*2;
			Bit16u pGroup = 0;
			Bit8u eCount = 0;
			mem_readw_checked(amw7_dataseg_addr + gtAddr, &pTemplate);
			mem_readw_checked(amw7_dataseg_addr + gAddr, &pGroup);
			mem_readb_checked(amw7_dataseg_addr + pGroup + 0x1A1,&eCount);

			Bit8u dn = 0;
			mem_readb_checked(amw7_dataseg_addr + pGroup + 0x1A0, &dn);//0x1A0: 0=known monster; 1=unknown monster  

			/* Groub Member Array [gAddr]
			       0x0       word        Level
				   0x2       word        Current HP
				   0x4       word        Maximum HP

				   0xE       byte[10]    negative effects
				   0x18		 ?

				   0x29		 byte        Current Initiative

				   0x18C     byteArray[6]
				   0x192     byteArray[6]
				   0x198     byteArray[6]

				   0x1A1     byte		 Count of members
				   0x1A2     byte        ?? Count of ready to fight members ??
			*/

			if (eCount>0){
				int nSubEnemy = (newX-esx) / (ew / eCount);
				Bit16u curHP = 0, maxHP = 0, curStamina = 0, maxStamina = 0;
				char ename[16];
				MEM_BlockRead(amw7_dataseg_addr + pTemplate + 32*dn, &ename[0], 16);
				mem_readw_checked(amw7_dataseg_addr + pGroup + 0x2C*nSubEnemy + 0x2,&curHP);
				mem_readw_checked(amw7_dataseg_addr + pGroup + 0x2C*nSubEnemy + 0x4,&maxHP);
				mem_readw_checked(amw7_dataseg_addr + pGroup + 0x2C*nSubEnemy + 0x6,&curStamina);
				mem_readw_checked(amw7_dataseg_addr + pGroup + 0x2C*nSubEnemy + 0x8,&maxStamina);
				wchar_t wename[32];
				memset(wename,0,sizeof(wename));
				W7_Translate(wename,ename);
				char_tip[0] = 0;
				if (eCount>1){
					swprintf(&char_tip[wcslen(char_tip)],L"%ls[%d/%d]",&wename[0],nSubEnemy+1,eCount);
				} else {
					swprintf(&char_tip[wcslen(char_tip)],L"%ls",&wename[0]);
				}
				swprintf(&char_tip[wcslen(char_tip)],L"\r\nHP: %d/%d",curHP,maxHP);

				Bit8u d;
				mem_readb_checked(amw7_dataseg_addr + pGroup + 0x2C*nSubEnemy + 0x29,&d);
				swprintf(&char_tip[wcslen(char_tip)],L"\r\nInitiative: %d",(Bit8s)d);

				bool fc = true;
				for (int i = 0; i < 10; i++){
					mem_readb_checked(amw7_dataseg_addr + pGroup + 0x2C*nSubEnemy + 0xE + i,&d);
					if (d>0){
						if (fc){
							swprintf(&char_tip[wcslen(char_tip)],L"\r\nNegative effects:");
							fc = false;
						}
						swprintf(&char_tip[wcslen(char_tip)],L"\r\n  %s(%d rounds)",&neffects[i][0],d);
					}
				}
				mem_readb_checked(amw7_dataseg_addr + pGroup + 0x2C*nSubEnemy + 0x28,&d);
				if ((d & 0x80)!=0){
					if (fc){
						swprintf(&char_tip[wcslen(char_tip)],L"\r\nNegative effects:");
						fc = false;
					}
					swprintf(&char_tip[wcslen(char_tip)],L"\r\n  Weakened");
				}
			} else
				nEnemy = -1;
		}
	}

	static wchar_t char_tip_backup[1024*10];
	bool tipUpdated = (wcscmp(&char_tip[0],&char_tip_backup[0])!=0);
	if (tipUpdated){
		wcscpy(&char_tip_backup[0],&char_tip[0]);
	}
	if ((((num>=0) && (num<chaCount)) || (nEnemy>=0)) && (tipUpdated))
		TooltipForMainWindow_SetText(&char_tip_backup[0]);
	TooltipForMainWindow_Show(((num>=0) && (num<chaCount)) || (nEnemy>=0));
}

void TooltipForAutomapWindow_Show(bool show);
void TooltipForAutomapWindow_SetText(wchar_t *text);

void W7_OnMouseMotionInAutomapWindow(int newX, int newY, bool alt){
	if (!amW7inGame){
		TooltipForAutomapWindow_Show(false);
		return;
	}

	if (W7C_IsDarkZone(amw7_current_quadrant,amw7_current_qX,amw7_current_qY)){
		TooltipForAutomapWindow_Show(false);
		return;
	}

	if (!alt){
		Bit16u squadrant = 0;
		Bit16u sqx = 0;
		Bit16u sqy = 0;
		bool qexists = W7_MousePositionToQuadrantPosition(newX,newY,squadrant,sqx,sqy);
		bool selc = (qexists && (amw7_level==amw7_current_level) && (squadrant==amw7_current_quadrant) && (sqx==amw7_current_qX) && (sqy==amw7_current_qY));
		int n = (qexists) ? W7_FindNote(squadrant,sqx,sqy) : -1;
        // Update the text.
        wchar_t *text = (selc) ? (wchar_t*)L"Current Position" : (wchar_t*)L"Invisible";// coords;
		if (n>=0)
			text = &amw7_notes[amw7_level][n].str[0];
		TooltipForAutomapWindow_SetText(text);
		TooltipForAutomapWindow_Show(selc || (n>=0));
	}

	if (alt){
		Bit16u squadrant = 0;
		Bit16u sqx = 0;
		Bit16u sqy = 0;
		if (W7_MousePositionToQuadrantPosition(newX,newY,squadrant,sqx,sqy)){
			static wchar_t buf[100];
			swprintf(buf,L"Quadrant: %d qX: %d qY: %d",squadrant,sqx,sqy);
			TooltipForAutomapWindow_SetText(&buf[0]);
			TooltipForAutomapWindow_Show(true);
		} else
			TooltipForAutomapWindow_Show(false);
	}
}

bool InputBox(const wchar_t *title, const wchar_t *hint, wchar_t *buf, int bufSize);
bool ChooseColorDialog(Bit32u &color, Bit32u *palette);

void W7_OnMouseButtonInAutomapWindow(SDL_MouseButtonEvent * button, bool alt, bool ctrl){
	if (!amW7inGame) return;

	if (W7C_IsDarkZone(amw7_current_quadrant,amw7_current_qX,amw7_current_qY)){
		TooltipForAutomapWindow_Show(false);
		return;
	}

	if (button->button==SDL_BUTTON_MIDDLE){
		amw7_level = amw7_current_level;
		map_scroll_x = 0;
		map_scroll_y = 0;
		amw7_need_update_once = true;
		AutoMapUpdate();
	}
	Bit16u squadrant = 0;
	Bit16u sqx = 0;
	Bit16u sqy = 0;
	if ((alt) && (!ctrl))
	if (button->clicks!=0)
	if (W7_MousePositionToQuadrantPosition(button->x, button->y, squadrant, sqx, sqy)){
		if ((button->button==SDL_BUTTON_LEFT)){
			char buf[100];
			sprintf(buf,"{%d:%d:%d:%d}",amw7_level,squadrant,sqx,sqy);
			SDL_SetClipboardText(buf);
		}
	}

	if ((!alt) && (ctrl))
	if (button->clicks!=0)
	if (W7_MousePositionToQuadrantPosition(button->x, button->y, squadrant, sqx, sqy)){
		if ((button->button==SDL_BUTTON_LEFT)){
			int n = W7_FindNote(squadrant,sqx,sqy);
			if (n>=0){
				const wchar_t *str = amw7_notes[amw7_level][n].str.c_str();
				int start = -1;
				int end = -1;
				for (int i = 0; i < wcslen(str); i++)
					if (str[i]==L'{'){
						start = i;
						break;
					}

				for (int i = 0; i < wcslen(str); i++)
					if (str[i]==L'}'){
						end = i;
						break;
					}

				if ((start>=0) && (end>start)){
					wchar_t buf[100];
					buf[end-start+1]=0;
					wcsncpy(&buf[0], &str[start], end-start+1);
					int jLevel = 0;
					int jQuadrant = 0;
					int jqX = 0;
					int jqY = 0;
					if (swscanf(&buf[0],L"{%d:%d:%d:%d}",&jLevel,&jQuadrant,&jqX,&jqY)==4){
						if ((jLevel>=0) && (jLevel<W7_LEVEL_COUNT) && (jQuadrant>=0) && (jQuadrant<W7_QUADRANT_COUNT) && (jqX>=0) && (jqX<8) && (jqY>=0) && (jqY<8)){
							amw7_level = jLevel;
							W7_DetectSolidTiles(jLevel);
							Bit8u tlcqx,tlcqy;
							tlcqx = amw7_cache_qsx[amw7_level][jQuadrant];
							tlcqy = amw7_cache_qsy[amw7_level][jQuadrant];
							amw7_jLevel = amw7_level;
							amw7_jX = tlcqx + jqX;
							amw7_jY = tlcqy + jqY;

							int JDX = ( -(((tlcqx+jqX)*W7_SQUARE_SIZE) - ((SCREENW/2)-(W7_SQUARE_SIZE/2))) );
							int JDY = ( -(((255+8)*W7_SQUARE_SIZE - (tlcqy+jqY)*W7_SQUARE_SIZE) - ((SCREENH/2)-(W7_SQUARE_SIZE/2))) );
							map_scroll_x = JDX - map_draw_x;
							map_scroll_y = JDY - map_draw_y;

							amw7_need_update_once = true;
							AutoMapUpdate();
						}
					}
				}
			}
		}
	}

	if ((!alt) && (!ctrl))
	if (button->clicks!=0)
	if (W7_MousePositionToQuadrantPosition(button->x, button->y, squadrant, sqx, sqy)){
		int n = W7_FindNote(squadrant,sqx,sqy);
		if ((button->button==SDL_BUTTON_LEFT)){
				TooltipForAutomapWindow_Show(false);

				std::wstring ibuf;
				ibuf.resize(1024);
				ibuf[0] = 0;
				if (n>=0){
					wcscpy(&ibuf[0],amw7_notes[amw7_level][n].str.c_str());
				}
				if (InputBox(L"Enter comment",L"if you leave it blank, it will remove marker from map",&ibuf[0],1023)){
					if (n>=0){
						if (wcslen(&ibuf[0])>0)
							amw7_notes[amw7_level][n].str = std::wstring(&ibuf[0]);
						else {
							amw7_notes[amw7_level].erase(amw7_notes[amw7_level].begin() + n);
						}
					} else 
					if (wcslen(&ibuf[0])>0)
					{
						AMW7Note note;
						note.quadrant = squadrant;
						note.qX = sqx;
						note.qY = sqy;
						note.str = &ibuf[0];
						note.color = 0xFF0000FF;
						amw7_notes[amw7_level].push_back(note);
					}
					amw7_need_update_once = true;
					AutoMapUpdate();
				}
		} else
		if ((button->button==SDL_BUTTON_RIGHT) && (n>=0)){
				TooltipForAutomapWindow_Show(false);

				if (ChooseColorDialog(amw7_notes[amw7_level][n].color,wiz7_palette)){
					amw7_need_update_once = true;
					AutoMapUpdate();
				}
		}
	}
}

void W7_OnOverlayLoad(){
	prevW7GameStateOnOverlayLoad = W7GameStateOnOverlayLoad;
	mem_readw_checked(amw7_dataseg_addr + 0x830A, &W7GameStateOnOverlayLoad); 
	if (oW7GameStateOnOverlayLoad!=W7GameStateOnOverlayLoad){
		oW7GameStateOnOverlayLoad = W7GameStateOnOverlayLoad;
		amw7_need_update_once = true;
	}
#ifdef DEVMODE
	if ((W7GameStateOnOverlayLoad==3) || (W7GameStateOnOverlayLoad==9) || (W7GameStateOnOverlayLoad==25) || (W7GameStateOnOverlayLoad==29) || (W7GameStateOnOverlayLoad==30)){
		char buf[100];
		sprintf(buf,"Unknown W7GameStateOnOverlayLoad=%d",W7GameStateOnOverlayLoad);
		MessageBoxA(0,buf,"Unknown Game State",0);
	}
#endif
}

////////////////////////////////////////////////////////////////////////////////////////////////
// Save/Load 
////////////////////////////////////////////////////////////////////////////////////////////////

void W7_NewGame(){
	
	amw7_current_level = 0xFFFF; // Party position: map index 
	amw7_current_quadrant = 0; // Party position: quadrant
	amw7_current_qX = 0;
	amw7_current_qY = 0;
	amw7_current_dir = 0;

	oamw7_current_level = 0xFFFF;
	oamw7_current_quadrant = 0;
	oamw7_current_qX = 0;
	oamw7_current_qY = 0;
	oamw7_current_dir = 0;

	memset(wiz7_palette, 0, sizeof(wiz7_palette));
	memset(amw7_visdata, 0, sizeof(amw7_visdata));
	memset(amw7_spellPower, 0, sizeof(amw7_spellPower));
	memset(amw7_spellPowerLO, 0, sizeof(amw7_spellPowerLO));

//link target:
	amw7_jLevel = 0xFFFF;
	amw7_jX = 0;
	amw7_jY = 0;
/* Wizardry 7 Cache */
	memset(amw7_cache_hwalls, 0, sizeof(amw7_cache_hwalls));
	memset(amw7_cache_vwalls, 0, sizeof(amw7_cache_vwalls));
	memset(amw7_cache_qsx, 0, sizeof(amw7_cache_qsx));
	memset(amw7_cache_qsy, 0, sizeof(amw7_cache_qsy));
	memset(amw7_cache_features, 0, sizeof(amw7_cache_features));
	memset(amw7_cache_features_dirs, 0, sizeof(amw7_cache_features_dirs));
	memset(amw7_cache_floor0, 0, sizeof(amw7_cache_floor0));
	memset(amw7_cache_floor1, 0, sizeof(amw7_cache_floor1));
	memset(amw7_cache_floor2, 0, sizeof(amw7_cache_floor2));
	memset(amw7_cache_visited_cells, 0, sizeof(amw7_cache_visited_cells));

	for (int i = 0; i < W7_LEVEL_COUNT; i++){
		amw7_notes[i].clear();
	}
}

void W7_ChangeExt(char *outBuf, const char *fullName, const char *newExt){
	int l = strlen(fullName);
	if (l<1) return;
	int i = -1;
	for (i = l - 1; i >= 0; i--){
		if ((fullName[i]=='\\') || (fullName[i]=='/'))
			break;
	}
	//There can be only one dot. Maximum length of extension with dot = 4
	int j = 0;
	int sl = strlen(&fullName[i+1]);
	for (j = 0; j < sl; j++){
		if (fullName[i+1+j]=='.') break;
	}
	strncpy(outBuf,fullName,i+1+j);
	strcpy(&outBuf[i+1+j],newExt);
}

bool amw7_saveLock = false;

void W7_Save(const char *fullName){
	if (!amw7_isSaving) return;
	if (amw7_saveLock) return;
	amw7_saveLock = true;
	char fileName[DOS_PATHLENGTH+DOS_NAMELENGTH_ASCII];

	memset(fileName,0,sizeof(fileName));
	W7_ChangeExt(fileName,fullName,".PAL");

	Bit16u handle = 0;
	if (DOS_CreateFile(fileName,0,&handle)){
		Bit16u towrite = sizeof(wiz7_palette);
		DOS_WriteFile(handle,(Bit8u*)&wiz7_palette[0],&towrite);
		DOS_FlushFile(handle);
		DOS_CloseFile(handle);
	}

	memset(fileName,0,sizeof(fileName));
	W7_ChangeExt(fileName,fullName,".VSS");

	handle = 0;
	if (DOS_CreateFile(fileName,0,&handle)){
		Bit16u towrite = sizeof(amw7_visdata);
		DOS_WriteFile(handle,&amw7_visdata[0][0][0][0],&towrite);
		towrite = sizeof(amw7_spellPower);
		DOS_WriteFile(handle,&amw7_spellPower[0][0][0][0],&towrite);
		towrite = sizeof(amw7_spellPowerLO);
		DOS_WriteFile(handle,&amw7_spellPowerLO[0][0][0][0],&towrite);
		DOS_FlushFile(handle);
		DOS_CloseFile(handle);
	}

	memset(fileName,0,sizeof(fileName));
	W7_ChangeExt(fileName,fullName,".NTS");

	handle = 0;
	if (DOS_CreateFile(fileName,0,&handle)){
		Bit16u towrite = 4;
		Bit32u dwbuf = 0;
		for (int i = 0; i < W7_LEVEL_COUNT; i++){
			towrite = 4;
			dwbuf = amw7_notes[i].size();
			DOS_WriteFile(handle,(Bit8u*)&dwbuf,&towrite);
			for (int j = 0; j < amw7_notes[i].size(); j++){
				towrite = 2;
				DOS_WriteFile(handle,(Bit8u*)&amw7_notes[i][j].quadrant,&towrite);
				towrite = 2;
				DOS_WriteFile(handle,(Bit8u*)&amw7_notes[i][j].qX,&towrite);
				towrite = 2;
				DOS_WriteFile(handle,(Bit8u*)&amw7_notes[i][j].qY,&towrite);
				towrite = 4;
				DOS_WriteFile(handle,(Bit8u*)&amw7_notes[i][j].color,&towrite);
				towrite = 4;
				dwbuf = amw7_notes[i][j].str.length();
				DOS_WriteFile(handle,(Bit8u*)&dwbuf,&towrite);
				towrite = (dwbuf + 1) * 2;
				DOS_WriteFile(handle,(Bit8u*)&amw7_notes[i][j].str[0],&towrite);
			}
		}
		DOS_FlushFile(handle);
		DOS_CloseFile(handle);
	}

	memset(fileName,0,sizeof(fileName));
	W7_ChangeExt(fileName,fullName,".CAC");

	handle = 0;
	if (DOS_CreateFile(fileName,0,&handle)){
		Bit16u towrite = sizeof(amw7_cache_qsx);
		DOS_WriteFile(handle,&amw7_cache_qsx[0][0],&towrite);

		towrite = sizeof(amw7_cache_qsy);
		DOS_WriteFile(handle,&amw7_cache_qsy[0][0],&towrite);

		towrite = sizeof(amw7_cache_hwalls);
		DOS_WriteFile(handle,&amw7_cache_hwalls[0][0],&towrite);

		towrite = sizeof(amw7_cache_vwalls);
		DOS_WriteFile(handle,&amw7_cache_vwalls[0][0],&towrite);

		towrite = sizeof(amw7_cache_features);
		DOS_WriteFile(handle,&amw7_cache_features[0][0],&towrite);

		towrite = sizeof(amw7_cache_features_dirs);
		DOS_WriteFile(handle,&amw7_cache_features_dirs[0][0],&towrite);

		towrite = sizeof(amw7_cache_floor0);
		DOS_WriteFile(handle,&amw7_cache_floor0[0][0],&towrite);

		towrite = sizeof(amw7_cache_floor1);
		DOS_WriteFile(handle,&amw7_cache_floor1[0][0],&towrite);

		towrite = sizeof(amw7_cache_floor2);
		DOS_WriteFile(handle,&amw7_cache_floor2[0][0],&towrite);

		towrite = sizeof(amw7_cache_visited_cells);
		DOS_WriteFile(handle,&amw7_cache_visited_cells[0][0],&towrite);

		DOS_FlushFile(handle);
		DOS_CloseFile(handle);
	}
	amw7_saveLock = false;
}

bool amw7_loadLock = false;

void W7_Load(const char *fullName){
	if (!amw7_isLoading) return;
	if (amw7_loadLock) return;
	amw7_loadLock = true;
	W7_NewGame();

	char fileName[DOS_PATHLENGTH+DOS_NAMELENGTH_ASCII];
	
	memset(fileName,0,sizeof(fileName));
	W7_ChangeExt(fileName,fullName,".PAL");

	memset(wiz7_palette, 0, sizeof(wiz7_palette));
	if (DOS_FileExists(fileName)){
		Bit16u handle = 0;
		if (DOS_OpenFile(fileName,OPEN_READ,&handle)){
			Bit16u toread = sizeof(wiz7_palette);
			DOS_ReadFile(handle,(Bit8u*)&wiz7_palette[0],&toread);

			DOS_CloseFile(handle);
		}
	}

	memset(fileName,0,sizeof(fileName));
	W7_ChangeExt(fileName,fullName,".VSS");

	memset(amw7_visdata, 0, sizeof(amw7_visdata));
	if (DOS_FileExists(fileName)){
		Bit16u handle = 0;
		if (DOS_OpenFile(fileName,OPEN_READ,&handle)){
			Bit16u toread = sizeof(amw7_visdata);
			DOS_ReadFile(handle,&amw7_visdata[0][0][0][0],&toread);
			toread = sizeof(amw7_spellPower);
			DOS_ReadFile(handle,&amw7_spellPower[0][0][0][0],&toread);
			toread = sizeof(amw7_spellPowerLO);
			DOS_ReadFile(handle,&amw7_spellPowerLO[0][0][0][0],&toread);

			DOS_CloseFile(handle);
		}
	}

	memset(fileName,0,sizeof(fileName));
	W7_ChangeExt(fileName,fullName,".NTS");

	for (int i = 0; i < W7_LEVEL_COUNT; i++){
		amw7_notes[i].clear();
	}
	if (DOS_FileExists(fileName)){
		Bit16u handle = 0;
		if (DOS_OpenFile(fileName,OPEN_READ,&handle)){
			Bit16u toread = 4;
			Bit32u dwbuf = 0;
			for (int i = 0; i < W7_LEVEL_COUNT; i++){
				toread = 4;
				Bit32u ncount = 0;
				DOS_ReadFile(handle,(Bit8u*)&ncount,&toread);
				for (int j = 0; j < ncount; j++){
					AMW7Note note;
					toread = 2;
					DOS_ReadFile(handle,(Bit8u*)&note.quadrant,&toread);
					toread = 2;
					DOS_ReadFile(handle,(Bit8u*)&note.qX,&toread);
					toread = 2;
					DOS_ReadFile(handle,(Bit8u*)&note.qY,&toread);
					toread = 4;
					DOS_ReadFile(handle,(Bit8u*)&note.color,&toread);
					toread = 4;
					dwbuf = 0;
					DOS_ReadFile(handle,(Bit8u*)&dwbuf,&toread);
					toread = (dwbuf + 1) * 2;
					note.str.resize(dwbuf);
					DOS_ReadFile(handle,(Bit8u*)&note.str[0],&toread);

					amw7_notes[i].push_back(note);
				}
			}
			DOS_CloseFile(handle);
		}
	}

	memset(fileName,0,sizeof(fileName));
	W7_ChangeExt(fileName,fullName,".CAC");

	if (DOS_FileExists(fullName)){
		Bit16u handle = 0;
		if (DOS_OpenFile(fullName,OPEN_READ,&handle)){
			Bit16u toread = sizeof(amw7_cache_qsx);
			DOS_ReadFile(handle,&amw7_cache_qsx[0][0],&toread);

			toread = sizeof(amw7_cache_qsy);
			DOS_ReadFile(handle,&amw7_cache_qsy[0][0],&toread);

			toread = sizeof(amw7_cache_hwalls);
			DOS_ReadFile(handle,&amw7_cache_hwalls[0][0],&toread);

			toread = sizeof(amw7_cache_vwalls);
			DOS_ReadFile(handle,&amw7_cache_vwalls[0][0],&toread);

			toread = sizeof(amw7_cache_features);
			DOS_ReadFile(handle,&amw7_cache_features[0][0],&toread);

			toread = sizeof(amw7_cache_features_dirs);
			DOS_ReadFile(handle,&amw7_cache_features_dirs[0][0],&toread);

			toread = sizeof(amw7_cache_floor0);
			DOS_ReadFile(handle,&amw7_cache_floor0[0][0],&toread);

			toread = sizeof(amw7_cache_floor1);
			DOS_ReadFile(handle,&amw7_cache_floor1[0][0],&toread);

			toread = sizeof(amw7_cache_floor2);
			DOS_ReadFile(handle,&amw7_cache_floor2[0][0],&toread);

			toread = sizeof(amw7_cache_visited_cells);
			DOS_ReadFile(handle,&amw7_cache_visited_cells[0][0],&toread);

			DOS_CloseFile(handle);
		}
	}

	amw7_loadLock = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////
// Breakpoints/Interrupts
////////////////////////////////////////////////////////////////////////////////////////////////

void W7BP_OnShowEnemyList(){
	amw7_show_enemylist = true;
}

void W7BP_OnHideEnemyList(){
	amw7_show_enemylist = false;
}

void W7BP_OnShowSpellWindow(){
	amw7_show_spellwindow = true;
}

void W7BP_OnHideSpellWindow(){
	amw7_show_spellwindow = false;
}

void W7BP_OnShowUseWindow(){
	amw7_show_usewindow = true;
}

void W7BP_OnHideUseWindow(){
	amw7_show_usewindow = false;
}

void W7BP_OnHideUnlockWindow(){
	amw7_show_unlockwindow = false;
}

void W7BP_OnShowUnlockWindow(){
	amw7_show_unlockwindow = true;
}

void W7BP_OnShowDisarmWindow(){
	amw7_show_disarmwindow = true;
}

void W7BP_OnHideDisarmWindow(){
	amw7_show_disarmwindow = false;
}

void W7BP_OnShowLootWindow(){
	amw7_show_lootwindow = true;
}

void W7BP_OnHideLootWindow(){
	amw7_show_lootwindow = false;
}

void W7BP_OnShowBuyWindow(){
	amw7_show_buywindow = true;
}

void W7BP_OnHideBuyWindow(){
	amw7_show_buywindow = false;
}

void W7BP_OnShowSellWindow(){
	amw7_show_sellwindow = true;
}

void W7BP_OnHideSellWindow(){
	amw7_show_sellwindow = false;
}

void W7BP_OnShowGiveWindow(){
	amw7_show_givewindow = true;
}

void W7BP_OnHideGiveWindow(){
	amw7_show_givewindow = false;
}

void W7BP_OnShowSaveWindow(){
	amw7_show_savewindow = true;
}

void W7BP_OnHideSaveWindow(){
	amw7_show_savewindow = false;
}

void W7BP_OnShowConfigWindow(){
	amw7_show_configwindow = true;
}

void W7BP_OnHideConfigWindow(){
	amw7_show_configwindow = false;
}

void W7BP_OnShowAddCharacterWindow(){
	amw7_show_addcharacterwindow = true;
}

void W7BP_OnHideAddCharacterWindow(){
	amw7_show_addcharacterwindow = false;
}

void W7BP_OnShowSecurityWindow(){
	amw7_show_securitywindow = true;
}

void W7BP_OnHideSecurityWindow(){
	amw7_show_securitywindow = false;
}

void W7BP_OnShowLoadWindow(){
	amw7_show_loadwindow = true;
}

void W7BP_OnHideLoadWindow(){
	amw7_show_loadwindow = false;
}

void W7BP_OnShowImportWindow(){
	amw7_show_importwindow = true;
}

void W7BP_OnHideImportWindow(){
	amw7_show_importwindow = false;
}

void W7BP_OnIntroStart(){
	amw7_intro = true;
}

void W7BP_OnIntroEnd(){
	amw7_intro = false;
}

void W7BP_OnCreateSaveFileStart(){
	amw7_isSaving = true;
}

void W7BP_OnCreateSaveFileEnd(){
	amw7_isSaving = false;
}

void W7BP_OnOpenSaveFileStart(){
	amw7_isLoading = true;
}

void W7BP_OnOpenSaveFileEnd(){
	amw7_isLoading = false;
}

void AMW7BP_OnMouseLock(){
	amw7_mouseIsLocked = true;
}

void AMW7BP_OnMouseUnlock(){
	amw7_mouseIsLocked = false;
}

void AMW7BP_OnBitArrayModification(){
	Bit16u pArray = 0;
	Bit16u mapdataOfs = 0;
	mem_readw_checked(SegPhys(ss)+reg_bp+4,&pArray);
	mem_readw_checked(amw7_dataseg_addr + 0xE14, &mapdataOfs);
	if ((pArray==mapdataOfs+0x90) || //h. walls
		(pArray==mapdataOfs+0x290) || //v. walls
		(pArray==mapdataOfs+0x4B0) || //features
		(pArray==mapdataOfs+0x7B0) || //dirs of features
		(pArray==mapdataOfs+0x8B0) || //floor0
		(pArray==mapdataOfs+0x930) || //floor1
		(pArray==mapdataOfs+0x9B0) || // floor2
		(pArray==0x8AFE)){
		W7_UpdateCache(pArray);
		amw7_map_data_dirty = true;
	}
}

void W7BP_OnMapLoadStart(){
	amw7_mapIsLoading = true;
}

void W7BP_OnMapLoadEnd(){
	amw7_mapIsLoading = false;
	oamw7_current_level = amw7_current_level;
	mem_readw_checked(amw7_dataseg_addr + 0x830C, &amw7_current_level);
	amw7_map_data_dirty = true;
	W7_UpdateCache(0);

	//Reset scroll
	amw7_level = amw7_current_level;
	map_scroll_x = 0;
	map_scroll_y = 0;
}

bool W7_PChasJourneyMapKit(Bit16u pcIndex){
	for (int i = 0; i < 20; i++){//Inv+Swag
		Bit16u itemID = 0;
		mem_readw_checked(amw7_dataseg_addr + 0x5C34 + pcIndex*0x248 + i*0xC,&itemID);
		if (itemID==411) return true; 
	}
	return false;
}

void W7_ApplyMappingSkill(){
	Bit8u maxMappingSkill = 0;
	Bit16u chaCount = 0;
	mem_readw_checked(amw7_dataseg_addr + 0x69C8, &chaCount);
	for (Bit16u c = 0; c < chaCount; c++){
		if (!W7_PChasJourneyMapKit(c)) continue;

		Bit8u skill = 0;
		mem_readb_checked(amw7_dataseg_addr + 0x5D86 + c*0x248, &skill);
		if (skill > maxMappingSkill)
			maxMappingSkill = skill;
	}
	if (maxMappingSkill==0) return;
	Bit16u spellPower = 1;
	Bit8u skillLevel = 10;
	for (int i = 0; i < 3; i++){
		if (maxMappingSkill>=skillLevel)
			spellPower++;
		skillLevel = (skillLevel*2) + 10;
	}
	W7_Mapping(spellPower, true, false);
}

void W7_UpdateVisData(){
	if (!W7C_IsDarkZone(amw7_current_level, amw7_current_quadrant, amw7_current_qX,amw7_current_qY))
		amw7_visdata[amw7_current_level][amw7_current_quadrant][amw7_current_qX][amw7_current_qY] = 1;

	Bit8u qsx = amw7_cache_qsx[amw7_current_level][amw7_current_quadrant];
	Bit8u qsy = amw7_cache_qsy[amw7_current_level][amw7_current_quadrant];

	Bit16u hvq,hvqx,hvqy;
	if ((W7C_AbsToQuadrant(qsx+amw7_current_qX,  qsy+amw7_current_qY-1,hvq,hvqx,hvqy)) && (amw7_visdata[amw7_level][hvq][hvqx][hvqy]==0)){
		if (W7C_BottomIsVisible(qsx+amw7_current_qX,  qsy+amw7_current_qY))
			if (!W7C_IsDarkZone(hvq,hvqx,hvqy))
				amw7_visdata[amw7_level][hvq][hvqx][hvqy] = 2;
	}
	if ((W7C_AbsToQuadrant(qsx+amw7_current_qX-1,qsy+amw7_current_qY,hvq,hvqx,hvqy)) && (amw7_visdata[amw7_level][hvq][hvqx][hvqy]==0)){
		if (W7C_LeftIsVisible(qsx+amw7_current_qX,  qsy+amw7_current_qY))
			if (!W7C_IsDarkZone(hvq,hvqx,hvqy))
				amw7_visdata[amw7_level][hvq][hvqx][hvqy] = 2;
	}
	if ((W7C_AbsToQuadrant(qsx+amw7_current_qX+1,qsy+amw7_current_qY,hvq,hvqx,hvqy)) && (amw7_visdata[amw7_level][hvq][hvqx][hvqy]==0)){
		if (W7C_RightIsVisible(qsx+amw7_current_qX,  qsy+amw7_current_qY))
			if (!W7C_IsDarkZone(hvq,hvqx,hvqy))
				amw7_visdata[amw7_level][hvq][hvqx][hvqy] = 2;
	}
	if ((W7C_AbsToQuadrant(qsx+amw7_current_qX,  qsy+amw7_current_qY+1,hvq,hvqx,hvqy)) && (amw7_visdata[amw7_level][hvq][hvqx][hvqy]==0)){
		if (W7C_TopIsVisible(qsx+amw7_current_qX,  qsy+amw7_current_qY))
			if (!W7C_IsDarkZone(hvq,hvqx,hvqy))
				amw7_visdata[amw7_level][hvq][hvqx][hvqy] = 2;	
	}
}

void W7BP_OnMapRedraw(){
	mem_readw_checked(amw7_dataseg_addr + 0x8F42, &amw7_current_qX);
	mem_readw_checked(amw7_dataseg_addr + 0x8F40, &amw7_current_qY);
	mem_readw_checked(amw7_dataseg_addr + 0x8F3E, &amw7_current_quadrant);
	mem_readw_checked(amw7_dataseg_addr + 0x82ee, &amw7_current_dir);

	if ((oamw7_current_quadrant != amw7_current_quadrant) ||
		(oamw7_current_qX != amw7_current_qX) ||
		(oamw7_current_qY != amw7_current_qY) ||
		(oamw7_current_dir != amw7_current_dir)){

		oamw7_current_quadrant = amw7_current_quadrant;
		oamw7_current_qX = amw7_current_qX;
		oamw7_current_qY = amw7_current_qY;
		oamw7_current_dir = amw7_current_dir;

		//Reset scroll
		amw7_level = amw7_current_level;
		map_scroll_x = 0;
		map_scroll_y = 0;

		W7_ApplyMappingSkill();
		W7_UpdateVisData();

		amw7_map_data_dirty = true;
	}
}

void W7BP_OnCastSpell(){
	Bit16u playerIndex = 0;
	Bit16u spellID = 0;
	Bit16u spellPower = 0;
	Bit16u unknown = 0;
	mem_readw_checked(SegPhys(ss)+reg_bp+4,&playerIndex);
	mem_readw_checked(SegPhys(ss)+reg_bp+6,&spellID);
	mem_readw_checked(SegPhys(ss)+reg_bp+8,&spellPower);
	mem_readw_checked(SegPhys(ss)+reg_bp+0xA,&unknown);

	if (spellID==72){//Wizard's Eye      (unknown==0) ?
		W7_Mapping(spellPower,false,false);
		amw7_need_update_once = true;
	} else
	if (spellID==75){//Locate Object       
		W7_Mapping(spellPower,false,true);
		amw7_need_update_once = true;
	} else
	if (spellID==99){//Map      -  Kit      (SpellPower==0)      (unknown==0) ?

	}
}