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
#include "callback.h"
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

SDL_Window *AutoMapWindow = NULL;
Uint32 AutoMapWindowID = 0;
SDL_GLContext AutoMapContext;

enum AutoMapGame { AMG_None = 0, AMG_Wizardry6, AMG_Wizardry7 } ;
AutoMapGame amGame = AMG_None;

const char *amGameName[3] = {
	"undetected",
	"Wizardry 6",
	"Wizardry 7",
};

void DrawRectGL(int x, int y, int w, int h, int colorIndex)
{
  glPushMatrix();  //Make sure our transformations don't affect any other transformations in other code
    glTranslatef(x, y, 0);  //Translate rectangle to its assigned x and y position
    //Put other transformations here
    glBegin(GL_QUADS);   //We want to draw a quad, i.e. shape with four sides

	switch (colorIndex){
	case -1: glColor3f(0.0, 	0.0, 	0.0);break;//black
	case 0: glColor3f(1.0, 	0.0, 	0.0);break;// red	   (no feature)
	case 1: glColor3f(0.0, 	1.0, 	0.0);break;// green    (stairs up)
	case 2: glColor3f(1.0,	1.0, 	0.0);break;// yellow   (stairs down)
	case 3: glColor3f(0.0, 	0.0,	1.0);break;// blue     (sconce)
	case 4: glColor3f(1.0, 	0.0, 	1.0);break;// Magenta(purple)   (fountain)
	case 5: glColor3f(0.0,	1.0, 	1.0);break;
	case 6: glColor3f(0.25, 	0.25, 	0.25);break;
	case 7: glColor3f(0.75, 	0.75, 	0.75);break;
	case 8: glColor3f(0.60, 	0.40, 	0.12);break;
	case 9: glColor3f(0.98, 	0.625, 	0.12);break;// Pumpkin orange (niche/niche with red box/)
	case 10: glColor3f(0.98, 	.04, 	0.7);break;
	case 11: glColor3f(0.60, 	0.40, 	0.70); break;
	default: glColor3f(1.0, 	1.0, 	1.0);
	};
      glVertex2f(0, 0);            //Draw the four corners of the rectangle
      glVertex2f(0, h);
      glVertex2f(w, h);
      glVertex2f(w, 0);       
    glEnd();
  glPopMatrix();
}

void DrawTexturedRectGL(int x, int y, int w, int h, float u0, float v0, float u1, float v1, GLuint tex, bool dark = false)
{
	glBindTexture(GL_TEXTURE_2D, tex);
	glEnable(GL_TEXTURE_2D);
  glPushMatrix();  //Make sure our transformations don't affect any other transformations in other code
    glTranslatef(x, y, 0);  //Translate rectangle to its assigned x and y position
    //Put other transformations here
    glBegin(GL_QUADS);   //We want to draw a quad, i.e. shape with four sides
	  if (dark)
		glColor3f(0.5f,0.5f, 0.5f);
	  else
		glColor3f(1, 1, 1);
	  glTexCoord2f(u0, v1);
      glVertex2f(0, 0);            //Draw the four corners of the rectangle
	  glTexCoord2f(u0, v0);
      glVertex2f(0, h);
	  glTexCoord2f(u1, v0);
      glVertex2f(w, h);
	  glTexCoord2f(u1, v1);
      glVertex2f(w, 0);       
    glEnd();
  glPopMatrix();
  glDisable(GL_TEXTURE_2D);
}


GLuint texName;
GLuint texW7;
TOOLINFOW g_toolItem;
HWND hAMWindow;
HWND g_hwndTrackingTT;

HWND CreateTrackingToolTip(HWND hDlg, LPWSTR pText)
{
	hAMWindow = hDlg;
    // Create a tooltip.
    HWND hwndTT = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, 
                                 WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP | WS_CHILD | WS_VISIBLE | SS_NOTIFY, 
                                 CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, 
                                 hDlg, NULL, GetModuleHandle(NULL),NULL);

    if (!hwndTT)
    {
      return NULL;
    }

	SetWindowPos(hwndTT, HWND_TOPMOST, 0, 0, 0, 0, 
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    // Set up the tool information. In this case, the "tool" is the entire parent window.
    memset((void *)&g_toolItem.cbSize,0,sizeof(g_toolItem));
    g_toolItem.cbSize   = TTTOOLINFOW_V2_SIZE; //sizeof(TOOLINFO); - bad without manifest
    g_toolItem.uFlags   = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
    g_toolItem.hwnd     = hDlg;
    g_toolItem.hinst    = GetModuleHandle(NULL);
    g_toolItem.lpszText = pText;
    g_toolItem.uId      = (UINT_PTR)hDlg;
	g_toolItem.lParam   = 0;
	g_toolItem.lpReserved = NULL;
    GetClientRect (hDlg, &g_toolItem.rect);

    // Associate the tooltip with the tool window.
    
    SendMessageW(hwndTT, TTM_ADDTOOLW, 0, (LPARAM) (LPTOOLINFOW) &g_toolItem);	
    SendMessageW(hwndTT, TTM_SETMAXTIPWIDTH, 0, 400);//Allow MULTILINE secial symbols like \n\r doesn't work without it
    return hwndTT;
}

TOOLINFOW g_toolItemM;
HWND hMWindow;
HWND g_hwndTrackingTTM;

HWND CreateTrackingToolTipM(HWND hDlg, LPWSTR pText)
{
	hMWindow = hDlg;
    // Create a tooltip.
    HWND hwndTT = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, 
                                 WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP | WS_CHILD | WS_VISIBLE | SS_NOTIFY, 
                                 CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, 
                                 hDlg, NULL, GetModuleHandle(NULL),NULL);

    if (!hwndTT)
    {
      return NULL;
    }

	SetWindowPos(hwndTT, HWND_TOPMOST, 0, 0, 0, 0, 
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    // Set up the tool information. In this case, the "tool" is the entire parent window.
	memset((void *)&g_toolItemM.cbSize,0,sizeof(g_toolItemM));
    g_toolItemM.cbSize   = TTTOOLINFOW_V2_SIZE; //sizeof(TOOLINFO); - bad without manifest
    g_toolItemM.uFlags   = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE | TTF_TRANSPARENT;
    g_toolItemM.hwnd     = hDlg;
    g_toolItemM.hinst    = GetModuleHandle(NULL);
    g_toolItemM.lpszText = pText;
    g_toolItemM.uId      = (UINT_PTR)hDlg;
    
    GetClientRect (hDlg, &g_toolItemM.rect);

    // Associate the tooltip with the tool window.
    
    SendMessageW(hwndTT, TTM_ADDTOOLW, 0, (LPARAM) (LPTOOLINFOW) &g_toolItemM);	
    SendMessageW(hwndTT, TTM_SETMAXTIPWIDTH, 0, 300);//Allow MULTILINE secial symbols like \n\r doesn't work without it
    return hwndTT;
}

void AutoMapOnMainWindowCreate(HWND hMW){
	hMWindow = hMW;
   InitCommonControls();
   g_hwndTrackingTTM = CreateTrackingToolTipM(hMW, L"test tooltip");
}

void AutoMapOnMainWindowDestroy(){

}

extern unsigned long tiles32[];
extern int tiles32_count;
extern unsigned long w7tiles32[];
extern int w7tiles32_count;
extern bool amw6_show_tooltips;
bool am_show_automap;
int am_height = 512;
int am_width = 512;
extern bool amw6_hide_in_dark_zones;
extern bool amw7_show_tooltips;
extern bool amw7_hide_in_dark_zones;
extern bool amw7_use_spellPower;
extern bool amw7_rus;

Bitu automapCallback;
Bitu AutoMapCallback();

void AutoMapInit(Section *section){
	Section_prop * sec = static_cast<Section_prop *>(section);

	amw6_show_tooltips = sec->Get_bool("show_tooltips");
	amw7_show_tooltips = amw6_show_tooltips;
	am_show_automap = sec->Get_bool("enable");
	amw6_hide_in_dark_zones = sec->Get_bool("hide_in_dark_zones");
	amw7_hide_in_dark_zones = amw6_hide_in_dark_zones;
	am_height = sec->Get_int("height");
	am_width = sec->Get_int("width");
	amw7_use_spellPower = sec->Get_bool("wiz7_sns_mode");

	automapCallback=CALLBACK_Allocate();
	CALLBACK_Setup(automapCallback,AutoMapCallback,CB_RETF,"automap");
}

void AutoMapInitGL(){
	if (!am_show_automap) return;
	SDL_GetWindowSize(AutoMapWindow,&am_width,&am_height);

	SDL_GL_MakeCurrent(AutoMapWindow, AutoMapContext);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	glGenTextures(1, &texName);
	glBindTexture(GL_TEXTURE_2D, texName);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, 
                   GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, 
                   GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 256, 
                16, 0, GL_RGBA, GL_UNSIGNED_BYTE, 
                tiles32);

	//wiz7

	glGenTextures(1, &texW7);
	glBindTexture(GL_TEXTURE_2D, texW7);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, 
                   GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, 
                   GL_NEAREST);

	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 256, 
                32, 0, GL_RGBA, GL_UNSIGNED_BYTE, 
                w7tiles32);
}

void AutoMapCreate(){
	if (!am_show_automap) return;


   for (int i = 0; i < tiles32_count; i++){
	   if (tiles32[i]!=0)
		   tiles32[i] |= 0xFF000000;
   }

 

   for (int i = 0; i < w7tiles32_count; i++){
	   if (w7tiles32[i]!=0)
		   w7tiles32[i] |= 0xFF000000;
   }

   AutoMapInitGL();

   InitCommonControls();
   SDL_SysWMinfo amwInfo;
   SDL_VERSION(&amwInfo.version);
   SDL_GetWindowWMInfo(AutoMapWindow, &amwInfo);
   g_hwndTrackingTT = CreateTrackingToolTip(amwInfo.info.win.window, L"test tooltip");

}

void W6_Update(int XSize, int YSize);
void W7_Update(int XSize, int YSize);
void SetAutomapWindowTitle(const char *title){
	static char oldTitle[1024] = {0};
	if (strcmp(oldTitle,title)!=0){
		strcpy_s(oldTitle,title);
		SDL_SetWindowTitle(AutoMapWindow,title);
	}
}

bool W7_NeedUpdate();

bool am_need_update_once = false;

void AutoMapUpdate(){
	if (!am_show_automap) return;
	int XSize = am_width,YSize = am_height;
//	SDL_GetWindowSize(AutoMapWindow, &XSize, &YSize);

	if ((amGame == AMG_Wizardry7) && (!am_need_update_once))
		if (!W7_NeedUpdate()) return;

	am_need_update_once = false;

	SDL_GL_MakeCurrent(AutoMapWindow, AutoMapContext);
	if (amGame == AMG_Wizardry6){
		W6_Update(XSize,YSize);
	} else 
	if (amGame == AMG_Wizardry7){
		W7_Update(XSize,YSize);
	} else {
		char title[100];
		sprintf(title,"%s - Automap Mod by KoriTama", amGameName[(int)amGame]);
		SetAutomapWindowTitle(title);

		static int oldTicks = 0;
		if (SDL_GetTicks()-oldTicks>1000){
			oldTicks = SDL_GetTicks();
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
		}
	}
	SDL_GL_SwapWindow(AutoMapWindow);
}

BOOL g_TrackingMouse = FALSE;
BOOL g_TrackingMouseM = FALSE;
int dragStartX;
int dragStartY;
bool dragStart = false;
int cursorState = 1;

void OnAutoMapWindowEvent(SDL_Event &event){
	switch (event.type) {
		case SDL_WINDOWEVENT:
			switch (event.window.event) {
				case SDL_WINDOWEVENT_EXPOSED:
					am_need_update_once = true;
					AutoMapUpdate();
					break;
				case SDL_WINDOWEVENT_RESIZED:
					am_width = event.window.data1;
                    am_height = event.window.data2;
					SDL_GL_DeleteContext(AutoMapContext);
					AutoMapContext = SDL_GL_CreateContext(AutoMapWindow);
					AutoMapInitGL();
					am_need_update_once = true;
					AutoMapUpdate();
					break;
				case SDL_WINDOWEVENT_ENTER:
					cursorState = SDL_ShowCursor(SDL_QUERY);
					SDL_ShowCursor(SDL_ENABLE);
					break;
				case SDL_WINDOWEVENT_LEAVE:
					SDL_ShowCursor(cursorState);
					SendMessage(g_hwndTrackingTT, TTM_TRACKACTIVATE, (WPARAM)FALSE, (LPARAM)&g_toolItem);
					g_TrackingMouse = FALSE;
					dragStart = false;
					break;
				case SDL_WINDOWEVENT_CLOSE:
					SDL_Quit();
					raise(SIGTERM);
					break;
			};
			break;
	};

}
BOOL show_tip_backup = -1;

void OnMainWindowEvent(SDL_Event &event){
	switch (event.type) {
		case SDL_WINDOWEVENT:
			switch (event.window.event) {
				case SDL_WINDOWEVENT_EXPOSED:
					break;
				case SDL_WINDOWEVENT_ENTER:
					break;
				case SDL_WINDOWEVENT_LEAVE:
					show_tip_backup = FALSE;
					SendMessage(g_hwndTrackingTTM, TTM_TRACKACTIVATE, (WPARAM)FALSE, (LPARAM)&g_toolItemM);
					g_TrackingMouseM = FALSE;
					break;
				case SDL_WINDOWEVENT_CLOSE:
					SDL_Quit();
					raise(SIGTERM);
					break;
			};
			break;
	};
}

void TooltipForMainWindow_Show(bool show){
	BOOL SHOW = (show) ? TRUE : FALSE;
	if (show_tip_backup!=SHOW){
		show_tip_backup = SHOW;
		SendMessageW(g_hwndTrackingTTM, TTM_TRACKACTIVATE, (WPARAM)(SHOW), (LPARAM)&g_toolItemM);
	}
}

void TooltipForMainWindow_SetText(wchar_t *text){
	g_toolItemM.lpszText = text;
	SendMessageW(g_hwndTrackingTTM, TTM_SETTOOLINFOW, 0, (LPARAM)&g_toolItemM);
}

void W6_OnMouseMotionInMainWindow(RECT rc, int newX, int newY);
void W7_OnMouseMotionInMainWindow(RECT rc, int newX, int newY);


void OnAutomapMouseMotionInMainWindow(SDL_MouseMotionEvent * motion){
    int newX, newY;
    if (!g_TrackingMouseM)   // The mouse has just entered the window.
    {                       // Request notification when the mouse leaves.
    
        TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT) };
        tme.hwndTrack       = hMWindow;
        tme.dwFlags         = TME_LEAVE;
        
        TrackMouseEvent(&tme);

        // Activate the tooltip.
    //    SendMessage(g_hwndTrackingTTM, TTM_TRACKACTIVATE, (WPARAM)TRUE, (LPARAM)&g_toolItemM);
	//	SendMessage(g_hwndTrackingTT, TTM_ACTIVATE, true, NULL);
        
        g_TrackingMouseM = TRUE;
    }

    newX = motion->x;
    newY = motion->y;

	RECT rc;
	GetClientRect(hMWindow,&rc);

	if (amGame == AMG_Wizardry6) W6_OnMouseMotionInMainWindow(rc,newX,newY);
	if (amGame == AMG_Wizardry7) W7_OnMouseMotionInMainWindow(rc,newX,newY);


        // Position the tooltip. The coordinates are adjusted so that the tooltip does not overlap the mouse pointer.
        
    POINT pt = { newX, newY }; 
    ClientToScreen(hMWindow, &pt);
    SendMessageW(g_hwndTrackingTTM, TTM_TRACKPOSITION, 0, (LPARAM)MAKELONG(pt.x + 20, pt.y - 30));
}


void TooltipForAutomapWindow_Show(bool show){
	BOOL SHOW = (show) ? TRUE : FALSE;
	SendMessageW(g_hwndTrackingTT, TTM_TRACKACTIVATE, (WPARAM)(SHOW), (LPARAM)&g_toolItem);
}

void TooltipForAutomapWindow_SetText(wchar_t *text){
	g_toolItem.lpszText = text;
	SendMessageW(g_hwndTrackingTT, TTM_SETTOOLINFOW, 0, (LPARAM)&g_toolItem);
}

void W6_OnAutomapDrag(int deltaX, int deltaY);
void W6_OnMouseMotionInAutomapWindow(int newX, int newY, bool alt);

void W7_OnAutomapDrag(int deltaX, int deltaY);
void W7_OnMouseMotionInAutomapWindow(int newX, int newY, bool alt);

void OnAutomapMouseMotion(SDL_MouseMotionEvent * motion) {
	if (!am_show_automap) return;
	static int oldX, oldY;
    int newX, newY;
	const Uint8 *keys = SDL_GetKeyboardState(NULL);
	bool alt = (keys[SDL_SCANCODE_LALT]) || (keys[SDL_SCANCODE_RALT]);
//	SDL_SetWindowTitle(AutoMapWindow,"move");
    if (!g_TrackingMouse)   // The mouse has just entered the window.
    {                       // Request notification when the mouse leaves.
    
        TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT) };
        tme.hwndTrack       = hAMWindow;
        tme.dwFlags         = TME_LEAVE;
        
        TrackMouseEvent(&tme);

        // Activate the tooltip.
//        SendMessage(g_hwndTrackingTT, TTM_TRACKACTIVATE, (WPARAM)TRUE, (LPARAM)&g_toolItem);
//		SendMessage(g_hwndTrackingTT, TTM_ACTIVATE, (WPARAM)TRUE, NULL);
        
        g_TrackingMouse = TRUE;
    }

    newX = motion->x;
    newY = motion->y;

    // Make sure the mouse has actually moved. The presence of the tooltip 
    // causes Windows to send the message continuously.
    
	if (!alt)
    if ((newX != oldX) || (newY != oldY))
    {
		if (dragStart){
			if (amGame == AMG_Wizardry6) W6_OnAutomapDrag(oldX - newX, oldY - newY);
			if (amGame == AMG_Wizardry7) W7_OnAutomapDrag(oldX - newX, oldY - newY);
		}

		oldX = newX;
        oldY = newY;
    }

	if (amGame == AMG_Wizardry6) W6_OnMouseMotionInAutomapWindow(newX, newY, alt);
	if (amGame == AMG_Wizardry7) W7_OnMouseMotionInAutomapWindow(newX, newY, alt);

	// Position the tooltip. The coordinates are adjusted so that the tooltip does not overlap the mouse pointer.
        
	POINT pt = { newX, newY }; 
	ClientToScreen(hAMWindow, &pt);
	SendMessageW(g_hwndTrackingTT, TTM_TRACKPOSITION, 0, (LPARAM)MAKELONG(pt.x + 20, pt.y - 30));
}

#include "InputBox.h"
#include <fstream>
#include <string>
#include <sstream>
void W6_OnMouseButtonInAutomapWindow(SDL_MouseButtonEvent * button, bool alt, bool ctrl);
void W7_OnMouseButtonInAutomapWindow(SDL_MouseButtonEvent * button, bool alt, bool ctrl);

bool InputBox(const wchar_t *title, const wchar_t *hint, wchar_t *buf, int bufSize){
	CInputBox	myinp(GetModuleHandle(NULL));
	return (myinp.ShowInputBox(hAMWindow,title,hint,buf,bufSize)==IDOK);
}

bool ChooseColorDialog(Bit32u &color, Bit32u *palette){
	CHOOSECOLOR cc;
	cc.lStructSize = sizeof(CHOOSECOLOR);
	cc.hwndOwner = hAMWindow;
	cc.hInstance = (HWND)GetModuleHandle(NULL);
	cc.lpCustColors = (COLORREF*)palette;
	cc.Flags = CC_ANYCOLOR | CC_FULLOPEN | CC_RGBINIT; 
	cc.rgbResult = color;
	if (ChooseColor(&cc)==TRUE){
		color = cc.rgbResult;
		return true;
	}
	return false;
}

void OnAutomapMouseButton(SDL_MouseButtonEvent * button){
	if (!am_show_automap) return;

	const Uint8 *keys = SDL_GetKeyboardState(NULL);
	bool alt = (keys[SDL_SCANCODE_LALT]) || (keys[SDL_SCANCODE_RALT]);
	bool ctrl = (keys[SDL_SCANCODE_LCTRL]) || (keys[SDL_SCANCODE_RCTRL]);
	if ((!alt) && (!ctrl))
	if ((button->state==SDL_PRESSED) && (button->button==SDL_BUTTON_LEFT)){
		dragStartX = button->x;
		dragStartY = button->y;
		dragStart = true;
	}
	if (button->state!=SDL_RELEASED) return;
	if ((button->button==SDL_BUTTON_LEFT) && (dragStart)){
		dragStart = false;
		if ((dragStartX != button->x) || (dragStartY != button->y)) return;
	}
		
	if (amGame == AMG_Wizardry6) W6_OnMouseButtonInAutomapWindow(button, alt, ctrl);
	if (amGame == AMG_Wizardry7) W7_OnMouseButtonInAutomapWindow(button, alt, ctrl);
}

void W6_NewGame();
void W7_NewGame();
void W6_Load();
void W7_Load(const char *fullName);
void W6_Save();
void W7_Save(const char *fullName);
extern Bit32u amw6_dataseg_addr;
extern Bit32u amw7_dataseg_addr;
PhysPt am_loadaddress; 

void AutoMapDetectGame(char * name, Bit16u loadseg, Bit16u headersize){
	AutoMapGame amGameOld = amGame;
	amGame = AMG_None;
	if (strcmpi(name,"WROOT.EXE")==0) amGame = AMG_Wizardry6;
	if ((strcmpi(name,"DS.EXE")==0)/*eng version*/ || (strcmpi(name,"DS.OVR")==0)/*rus version*/) amGame = AMG_Wizardry7;

	PhysPt loadaddress=PhysMake(loadseg,0);

	if (amGame == AMG_Wizardry6){
		char wmaze[6];
		for (int i = 0; i < 6; i++){
			Bit8u c;
			mem_readb_checked(loadaddress+0x10580+i-headersize, &c);//ds:0600
			wmaze[i] = c;
		}
		if (strncmp(wmaze,"WMAZE",6)!=0) amGame = AMG_None;//check data seg

		amw6_dataseg_addr = loadaddress+0x10580-headersize - 0x600;
		am_loadaddress = loadaddress;//ok
	}

	if (amGame == AMG_Wizardry7){
		char wmaze[6];
		for (int i = 0; i < 6; i++){
			Bit8u c;
			mem_readb_checked(loadaddress+0x10D78+i-headersize, &c);//ds:0C18
			wmaze[i] = c;
		}
		if (strncmp(wmaze,"VMAZE",6)!=0) amGame = AMG_None;//check data seg
		amw7_rus = (strcmpi(name,"DS.OVR")==0);
		amw7_dataseg_addr = loadaddress+0x10D78-headersize - 0xC18;
		am_loadaddress = loadaddress;//ok
	}
}


void AutoMapOnCreateDOSFile(const char * fileName){
	if (!am_show_automap) return;
	int l = strlen(fileName);
	if (l<1) return;
	int i = -1;
	for (i = l - 1; i >= 0; i--){
		if ((fileName[i]=='\\') || (fileName[i]=='/'))
			break;
	}
	//save game -> save map
	if (amGame == AMG_Wizardry6){
		if (stricmp(&fileName[i+1],"SAVEGAME.DBS")!=0) return;
		W6_Save();
	}
	if (amGame == AMG_Wizardry7){
		W7_Save(fileName);
	}
}

void W7_OnOverlayLoad();

void AutoMapOnOpenDOSFile(const char * fileName, Bit8u flags, Bit16u entry){
	bool isRead = (flags & OPEN_WRITE) == 0;
	int l = strlen(fileName);
	if (l<1) return;
	int i = -1;
	for (i = l - 1; i >= 0; i--){
		if ((fileName[i]=='\\') || (fileName[i]=='/'))
			break;
	}
	//Overlay load
	if (isRead)
	if (strlen(&fileName[i+1])>4){
		if (stricmp(&fileName[i+1+strlen(&fileName[i+1])-4],".OVR")==0){
			if (amGame == AMG_Wizardry7) W7_OnOverlayLoad();
		}
	}
	if (!am_show_automap || !isRead) return;
	if (amGame == AMG_Wizardry6){
		if (stricmp(&fileName[i+1],"NEWGAME.DBS")==0){
			W6_NewGame();
			return;
		}
		if (stricmp(&fileName[i+1],"SAVEGAME.DBS")!=0) return;
		W6_Load();
	}
	if (amGame == AMG_Wizardry7){
		if (stricmp(&fileName[i+1],"NEWGAME.DBS")==0){
			W7_NewGame();
			return;
		}
		W7_Load(fileName);
	}
}

//////////////////////////////////////////////////////////////////////////////
// Common
//////////////////////////////////////////////////////////////////////////////

Bit16u GetBitArrayElement(Bit8u *pArray, Bit16u index, Bit16u bitsPerElement){
	Bit16u ret;
	Bit16u elemOfs = index * bitsPerElement;
	Bit16u elemShift = elemOfs % 8;
	Bit16u elemMask = 0xFFFF;
	elemMask >>= 16 - bitsPerElement;
	elemOfs /= 8;
	ret = *((Bit16u*)(pArray + elemOfs));
	ret >>= elemShift;
	ret &= elemMask;
	return ret;
}

///////////////////////////////////////////////////////////////////////////////////
// Breakpoints
///////////////////////////////////////////////////////////////////////////////////

typedef void (*AM_BreakpointCallback)(); 

struct AM_BP {
	bool active;
	bool isInOverlay;
	PhysPt location;
	Bit8u oldData;
	AM_BreakpointCallback callback;
};

std::vector<AM_BP> am_bps;

Bit32u AM_PhysMakeProt(Bit16u selector, Bit32u offset)
{
	Descriptor desc;
	if (cpu.gdt.GetDescriptor(selector,desc)) return desc.GetBase()+offset;
	return 0;
};

Bit32u AM_GetAddress(Bit16u seg, Bit32u offset)
{
	if (seg==SegValue(cs)) return SegPhys(cs)+offset;
	if (cpu.pmode && !(reg_flags & FLAG_VM)) {
		Descriptor desc;
		if (cpu.gdt.GetDescriptor(seg,desc)) return AM_PhysMakeProt(seg,offset);
	}
	return (seg<<4)+offset;
}

int AM_AddBreakpoint(Bit32u off, bool isInOverlay = false, AM_BreakpointCallback callback = NULL){
	AM_BP bp;
	bp.active = false;
	bp.isInOverlay = isInOverlay;
	bp.location = AM_GetAddress(RealSeg(off),RealOff(off));
	bp.callback = callback;
	am_bps.push_back(bp);
	return am_bps.size()-1;
}

bool AM_DeleteBreakpoint(PhysPt where) 
{
	// Search matching breakpoint
	std::vector<AM_BP>::iterator i;
	for(i=am_bps.begin(); i != am_bps.end(); i++) {
		if (i->location==where) {
			(am_bps.erase)(i);
			return true;
		}
	};
	return false;
};

void AM_ActivateBreakpoint(int index, bool _active){
	AM_BP &bp = am_bps[index];
	if (_active) {
		// Set 0xCC and save old value
		Bit8u data = mem_readb(bp.location);
		if (data!=0xCC) {
			bp.oldData = data;
			mem_writeb(bp.location,0xCC);
		};
	} else {
		// Remove 0xCC and set old value
		if (mem_readb (bp.location)==0xCC) {
			mem_writeb(bp.location,bp.oldData);
		};
	}
	bp.active = _active;
}

void AM_ActivateBreakpoints(PhysPt excludeAddr, bool activate){
	for (int i = 0; i < am_bps.size(); i++){
		// Do not activate, when bp is an actual adress
		if (activate && (am_bps[i].location==excludeAddr)) {
			// Do not activate :)
			continue;
		}
		AM_ActivateBreakpoint(i, activate);	
	};
}

bool am_overlay_loaded = false;
bool am_ignore_overlay_cycle_once = true;

void AM_ActivateOverlayBreakpoints(PhysPt excludeAddr, bool activate){
	for (int i = 0; i < am_bps.size(); i++){
		if (am_bps[i].isInOverlay && (!am_overlay_loaded)) continue;
		// Do not activate, when bp is an actual adress
		if (activate && (am_bps[i].location==excludeAddr)) {
			// Do not activate :)
			continue;
		}
		AM_ActivateBreakpoint(i, activate);	
	};
}

Bitu am_ignoreAddressOnce = 0;

int AutomapCheckBreakpoint(PhysPt addr){
	if ((am_ignoreAddressOnce!=0) && (addr==am_ignoreAddressOnce)) {
		am_ignoreAddressOnce = 0;
		return -1;
	} else
		am_ignoreAddressOnce = 0;

	for (int i = 0; i < am_bps.size(); i++)
		if ((am_bps[i].active) && (am_bps[i].location==addr))
			return i;

	return -1;
}

bool AutomapBreakpoint(void){
	PhysPt where=AM_GetAddress(SegValue(cs),reg_eip);
	int i = AutomapCheckBreakpoint(where);
	if (i<0) return false;
	AM_ActivateBreakpoint(i, false);
	if (am_bps[i].callback)
		am_bps[i].callback();
	return true;
}

Bitu AutomapLoop(void) {
	//Run
	AM_ActivateBreakpoints(SegPhys(cs)+reg_eip,true);						
	am_ignoreAddressOnce = SegPhys(cs)+reg_eip;
	DOSBOX_SetNormalLoop();	
	return 0;
}

bool am_exitLoop = false;

bool AutoMapExitLoop(void)
{
	if (am_exitLoop) {
		am_exitLoop = false;
		return true;
	}
	return false;
};

Bitu AutoMapCallback(){
	am_exitLoop = true;
	DOSBOX_SetLoop(&AutomapLoop);
	return 0;
}

extern Bit16u W7GameStateOnOverlayLoad;

void AMBP_OnOverlayUnload(){
	if (!am_overlay_loaded && !am_ignore_overlay_cycle_once){
		LOG(LOG_MISC,LOG_ERROR)("AMBP_OnOverlayUnload: overlay load/unload sequence is broken!");
	}
	AM_ActivateOverlayBreakpoints(SegPhys(cs)+reg_eip,false);
	if (am_overlay_loaded){
		//delete all overlay breakpoints
		if (amGame==AMG_Wizardry7){
			//////////VMAZE.OVR - load map/redraw map //////////////
			if ((W7GameStateOnOverlayLoad==5) ||
				(W7GameStateOnOverlayLoad==6) ||
				(W7GameStateOnOverlayLoad==25)){
				AM_DeleteBreakpoint(am_loadaddress+0x5A12);
				AM_DeleteBreakpoint(am_loadaddress+0x5AB4); 

				AM_DeleteBreakpoint(am_loadaddress+0xA44A);
				AM_DeleteBreakpoint(am_loadaddress+0xA44F); 
			}
			//////////VMEXT.OVR - redraw map//////////////////////
			if ((W7GameStateOnOverlayLoad==23) ||
				(W7GameStateOnOverlayLoad==27)){
				AM_DeleteBreakpoint(am_loadaddress+0x8ED9);
				AM_DeleteBreakpoint(am_loadaddress+0x8EDE); 
			}
			/////////////////////////////////////////////

			if ((W7GameStateOnOverlayLoad==4) ||//VBASE.OVR - Main menu / Intro
			    (W7GameStateOnOverlayLoad==7)){//VBASE.OVR - Save game / Quit
				//Configuration
				AM_DeleteBreakpoint(am_loadaddress+0xBC0B);
				AM_DeleteBreakpoint(am_loadaddress+0xBC0F); 

				AM_DeleteBreakpoint(am_loadaddress+0xBB89);
				AM_DeleteBreakpoint(am_loadaddress+0xBB8C); 

				AM_DeleteBreakpoint(am_loadaddress+0xB32C);
				AM_DeleteBreakpoint(am_loadaddress+0xB6A8); 
	
				AM_DeleteBreakpoint(am_loadaddress+0x80D0);
				AM_DeleteBreakpoint(am_loadaddress+0x80D4); 

				AM_DeleteBreakpoint(am_loadaddress+0x7076);
				AM_DeleteBreakpoint(am_loadaddress+0x707A); 

				AM_DeleteBreakpoint(am_loadaddress+0x8209);
				AM_DeleteBreakpoint(am_loadaddress+0x820D);

				AM_DeleteBreakpoint(am_loadaddress+0xDFBB);
				AM_DeleteBreakpoint(am_loadaddress+0xE376);

				AM_DeleteBreakpoint(am_loadaddress+0xC2B0);
				AM_DeleteBreakpoint(am_loadaddress+0xC2B4);

				AM_DeleteBreakpoint(am_loadaddress+0x8AAB);
				AM_DeleteBreakpoint(am_loadaddress+0x8AAF);
			} else		
			if (W7GameStateOnOverlayLoad==12){//VPOPS.OVR
				AM_DeleteBreakpoint(am_loadaddress+0x8C90);
				AM_DeleteBreakpoint(am_loadaddress+0x8C91);

				AM_DeleteBreakpoint(am_loadaddress+0x8BF0);
				AM_DeleteBreakpoint(am_loadaddress+0x8BF1);

				AM_DeleteBreakpoint(am_loadaddress+0x934F);
				AM_DeleteBreakpoint(am_loadaddress+0x9350);

				AM_DeleteBreakpoint(am_loadaddress+0x7997);
				AM_DeleteBreakpoint(am_loadaddress+0x799A);

				AM_DeleteBreakpoint(am_loadaddress+0x79A6);
				AM_DeleteBreakpoint(am_loadaddress+0x79A9);

				AM_DeleteBreakpoint(am_loadaddress+0x85C8);
				AM_DeleteBreakpoint(am_loadaddress+0x85CB);

				AM_DeleteBreakpoint(am_loadaddress+0x85DB);
				AM_DeleteBreakpoint(am_loadaddress+0x85DE);

			} else 
			if (W7GameStateOnOverlayLoad==18){//VMNPC.OVR
				/*
				AM_DeleteBreakpoint(am_loadaddress+0xB95C);
				AM_DeleteBreakpoint(am_loadaddress+0xB95F); 

				AM_DeleteBreakpoint(am_loadaddress+0xBA0A);
				AM_DeleteBreakpoint(am_loadaddress+0xBA0D); 
				*/
				AM_DeleteBreakpoint(am_loadaddress+0xBACB);
				AM_DeleteBreakpoint(am_loadaddress+0xBAD1);

				AM_DeleteBreakpoint(am_loadaddress+0xBAD4);
				AM_DeleteBreakpoint(am_loadaddress+0xBADA);

				AM_DeleteBreakpoint(am_loadaddress+0xAF83);
				AM_DeleteBreakpoint(am_loadaddress+0xAF89); 

				AM_DeleteBreakpoint(am_loadaddress+0xAF90);
				AM_DeleteBreakpoint(am_loadaddress+0xAF9F); 

				AM_DeleteBreakpoint(am_loadaddress+0xAFB0);
				AM_DeleteBreakpoint(am_loadaddress+0xAFBC); 
				//Truce Menu
				AM_DeleteBreakpoint(am_loadaddress+0xB4AC);
				AM_DeleteBreakpoint(am_loadaddress+0xB4B8); 
			}  else 
			if ((W7GameStateOnOverlayLoad==19) || (W7GameStateOnOverlayLoad==20)){//VDOPT.OVR - Spell & Use in explore mode
				AM_DeleteBreakpoint(am_loadaddress+0x9638);
				AM_DeleteBreakpoint(am_loadaddress+0x963F);

				AM_DeleteBreakpoint(am_loadaddress+0x9352);
				AM_DeleteBreakpoint(am_loadaddress+0x9359);

				AM_DeleteBreakpoint(am_loadaddress+0x6D1C);
				AM_DeleteBreakpoint(am_loadaddress+0x6D1F);
			} else
			if (W7GameStateOnOverlayLoad==15/* loot dropped by enemy */ || W7GameStateOnOverlayLoad==21/*chest*/){//VTREA.OVR
				AM_DeleteBreakpoint(am_loadaddress+0xA0F5);
				AM_DeleteBreakpoint(am_loadaddress+0xA0F8);

				AM_DeleteBreakpoint(am_loadaddress+0xA102);
				AM_DeleteBreakpoint(am_loadaddress+0xA105);

				AM_DeleteBreakpoint(am_loadaddress+0xA1B6);
				AM_DeleteBreakpoint(am_loadaddress+0xA1BC);

				AM_DeleteBreakpoint(am_loadaddress+0xA1A7);
				AM_DeleteBreakpoint(am_loadaddress+0xA1AD);

				AM_DeleteBreakpoint(am_loadaddress+0xA398);
				AM_DeleteBreakpoint(am_loadaddress+0xA551);
			} else
			if (W7GameStateOnOverlayLoad==24){//VBASE.OVR - ESC menu
				//Configuration
				AM_DeleteBreakpoint(am_loadaddress+0xB9D9);
				AM_DeleteBreakpoint(am_loadaddress+0xB9DD); 
				//Save & Resume / Save & Quit
				AM_DeleteBreakpoint(am_loadaddress+0xB9E5);
				AM_DeleteBreakpoint(am_loadaddress+0xB9E9);

				AM_DeleteBreakpoint(am_loadaddress+0x8AAB);
				AM_DeleteBreakpoint(am_loadaddress+0x8AAF);
			} else
			if (W7GameStateOnOverlayLoad==26){//VTREA.OVR - unlock door
				//action choice
				AM_DeleteBreakpoint(am_loadaddress+0xC270);
				AM_DeleteBreakpoint(am_loadaddress+0xC271);
				//pick
				AM_DeleteBreakpoint(am_loadaddress+0xC315);
				AM_DeleteBreakpoint(am_loadaddress+0xC318); 
				//force
				AM_DeleteBreakpoint(am_loadaddress+0xC337);
				AM_DeleteBreakpoint(am_loadaddress+0xC33A); 
			}
		}
	}
	am_ignore_overlay_cycle_once = false;
	am_overlay_loaded = false;
}

void W7BP_OnShowEnemyList();
void W7BP_OnHideEnemyList();
void W7BP_OnShowSpellWindow();
void W7BP_OnHideSpellWindow();
void W7BP_OnShowUseWindow();
void W7BP_OnHideUseWindow();
void W7BP_OnHideUnlockWindow();
void W7BP_OnShowUnlockWindow();
void W7BP_OnShowDisarmWindow();
void W7BP_OnHideDisarmWindow();
void W7BP_OnShowLootWindow();
void W7BP_OnHideLootWindow();
void W7BP_OnShowBuyWindow();
void W7BP_OnHideBuyWindow();
void W7BP_OnShowSellWindow();
void W7BP_OnHideSellWindow();
void W7BP_OnShowGiveWindow();
void W7BP_OnHideGiveWindow();
void W7BP_OnShowSaveWindow();
void W7BP_OnHideSaveWindow();
void W7BP_OnShowConfigWindow();
void W7BP_OnHideConfigWindow();
void W7BP_OnShowAddCharacterWindow();
void W7BP_OnHideAddCharacterWindow();
void W7BP_OnShowSecurityWindow();
void W7BP_OnHideSecurityWindow();
void W7BP_OnShowLoadWindow();
void W7BP_OnHideLoadWindow();
void W7BP_OnShowImportWindow();
void W7BP_OnHideImportWindow();
void W7BP_OnIntroStart();
void W7BP_OnIntroEnd();
void W7BP_OnCreateSaveFileStart();
void W7BP_OnCreateSaveFileEnd();
void W7BP_OnOpenSaveFileStart();
void W7BP_OnOpenSaveFileEnd();
void W7BP_OnMapLoadStart();
void W7BP_OnMapLoadEnd();
void W7BP_OnMapRedraw();
void W7BP_OnCastSpell();

void testbp(){
	MessageBox(0,"testbp","testbp",0);
}

void AMBP_OnOverlayLoad(){
	if (am_overlay_loaded){
		LOG(LOG_MISC,LOG_ERROR)("AMBP_OnOverlayUnload: overlay load/unload sequence is broken!");
	}
	//add breakpoints for overlay
	if (amGame==AMG_Wizardry7){
		//////////VMAZE.OVR - load map/redraw map//////////////
		if ((W7GameStateOnOverlayLoad==5) ||
			(W7GameStateOnOverlayLoad==6) ||
			(W7GameStateOnOverlayLoad==25)){
			AM_AddBreakpoint(am_loadaddress+0x5A12,true,W7BP_OnMapLoadStart);
			AM_AddBreakpoint(am_loadaddress+0x5AB4,true,W7BP_OnMapLoadEnd); 

			AM_AddBreakpoint(am_loadaddress+0xA44A,true,W7BP_OnMapRedraw);
			AM_AddBreakpoint(am_loadaddress+0xA44F,true); 
		}
		//////////VMEXT.OVR - redraw map//////////////////////
		if ((W7GameStateOnOverlayLoad==23) ||
			(W7GameStateOnOverlayLoad==27)){
			AM_AddBreakpoint(am_loadaddress+0x8ED9,true,W7BP_OnMapRedraw);
			AM_AddBreakpoint(am_loadaddress+0x8EDE,true); 
		}
		/////////////////////////////////////////////
		if ((W7GameStateOnOverlayLoad==4) ||//VBASE.OVR - Main menu / Intro
		    (W7GameStateOnOverlayLoad==7)){//VBASE.OVR - Save game / Quit
			//Configuration
			AM_AddBreakpoint(am_loadaddress+0xBC0B,true,W7BP_OnShowConfigWindow);
			AM_AddBreakpoint(am_loadaddress+0xBC0F,true,W7BP_OnHideConfigWindow); 

			AM_AddBreakpoint(am_loadaddress+0xBB89,true,W7BP_OnShowAddCharacterWindow);
			AM_AddBreakpoint(am_loadaddress+0xBB8C,true,W7BP_OnHideAddCharacterWindow); 

			AM_AddBreakpoint(am_loadaddress+0xB32C,true,W7BP_OnShowSecurityWindow);
			AM_AddBreakpoint(am_loadaddress+0xB6A8,true,W7BP_OnHideSecurityWindow); 

			AM_AddBreakpoint(am_loadaddress+0x80D0,true,W7BP_OnShowLoadWindow);
			AM_AddBreakpoint(am_loadaddress+0x80D4,true,W7BP_OnHideLoadWindow); 

			AM_AddBreakpoint(am_loadaddress+0x7076,true,W7BP_OnShowImportWindow);
			AM_AddBreakpoint(am_loadaddress+0x707A,true,W7BP_OnHideImportWindow); 

			AM_AddBreakpoint(am_loadaddress+0x8209,true,W7BP_OnOpenSaveFileStart);
			AM_AddBreakpoint(am_loadaddress+0x820D,true,W7BP_OnOpenSaveFileEnd);

			AM_AddBreakpoint(am_loadaddress+0xDFBB,true,W7BP_OnIntroStart);
			AM_AddBreakpoint(am_loadaddress+0xE376,true,W7BP_OnIntroEnd);

			AM_AddBreakpoint(am_loadaddress+0xC2B0,true,W7BP_OnShowSaveWindow);
			AM_AddBreakpoint(am_loadaddress+0xC2B4,true,W7BP_OnHideSaveWindow);

			AM_AddBreakpoint(am_loadaddress+0x8AAB,true,W7BP_OnCreateSaveFileStart);
			AM_AddBreakpoint(am_loadaddress+0x8AAF,true,W7BP_OnCreateSaveFileEnd);
		} else
		if (W7GameStateOnOverlayLoad==12){//VPOPS.OVR
			AM_AddBreakpoint(am_loadaddress+0x8C90,true,W7BP_OnShowEnemyList);
			AM_AddBreakpoint(am_loadaddress+0x8C91,true);

			AM_AddBreakpoint(am_loadaddress+0x8BF0,true,W7BP_OnShowEnemyList);
			AM_AddBreakpoint(am_loadaddress+0x8BF1,true);
			//Final Options
			AM_AddBreakpoint(am_loadaddress+0x934F,true,W7BP_OnHideEnemyList);
			AM_AddBreakpoint(am_loadaddress+0x9350,true);

			AM_AddBreakpoint(am_loadaddress+0x7997,true,W7BP_OnShowSpellWindow);
			AM_AddBreakpoint(am_loadaddress+0x799A,true);

			AM_AddBreakpoint(am_loadaddress+0x79A6,true,W7BP_OnHideSpellWindow);
			AM_AddBreakpoint(am_loadaddress+0x79A9,true);

			AM_AddBreakpoint(am_loadaddress+0x85C8,true,W7BP_OnShowUseWindow);
			AM_AddBreakpoint(am_loadaddress+0x85CB,true);

			AM_AddBreakpoint(am_loadaddress+0x85DB,true,W7BP_OnHideUseWindow);
			AM_AddBreakpoint(am_loadaddress+0x85DE,true);
		} else 
		if (W7GameStateOnOverlayLoad==18){//VMNPC.OVR
			/*
			AM_AddBreakpoint(am_loadaddress+0xB95C,true,W7BP_OnShowNPCList);
			AM_AddBreakpoint(am_loadaddress+0xB95F,true); 

			AM_AddBreakpoint(am_loadaddress+0xBA0A,true,W7BP_OnHideNPCList);
			AM_AddBreakpoint(am_loadaddress+0xBA0D,true); 
			*/
			AM_AddBreakpoint(am_loadaddress+0xBACB,true,W7BP_OnShowSpellWindow);
			AM_AddBreakpoint(am_loadaddress+0xBAD1,true,W7BP_OnHideSpellWindow);

			AM_AddBreakpoint(am_loadaddress+0xBAD4,true,W7BP_OnShowUseWindow);
			AM_AddBreakpoint(am_loadaddress+0xBADA,true,W7BP_OnHideUseWindow);

			AM_AddBreakpoint(am_loadaddress+0xAF83,true,W7BP_OnShowBuyWindow);
			AM_AddBreakpoint(am_loadaddress+0xAF89,true,W7BP_OnHideBuyWindow); 

			AM_AddBreakpoint(am_loadaddress+0xAF90,true,W7BP_OnShowSellWindow);
			AM_AddBreakpoint(am_loadaddress+0xAF9F,true,W7BP_OnHideSellWindow); 

			AM_AddBreakpoint(am_loadaddress+0xAFB0,true,W7BP_OnShowGiveWindow);
			AM_AddBreakpoint(am_loadaddress+0xAFBC,true,W7BP_OnHideGiveWindow); 
			//Truce Menu
			AM_AddBreakpoint(am_loadaddress+0xB4AC,true,W7BP_OnShowGiveWindow);
			AM_AddBreakpoint(am_loadaddress+0xB4B8,true,W7BP_OnHideGiveWindow); 
		} else
		if ((W7GameStateOnOverlayLoad==19) || (W7GameStateOnOverlayLoad==20)){//VDOPT.OVR - Spell & Use in explore mode
			AM_AddBreakpoint(am_loadaddress+0x9638,true,W7BP_OnShowSpellWindow);
			AM_AddBreakpoint(am_loadaddress+0x963F,true,W7BP_OnHideSpellWindow);

			AM_AddBreakpoint(am_loadaddress+0x9352,true,W7BP_OnShowUseWindow);
			AM_AddBreakpoint(am_loadaddress+0x9359,true,W7BP_OnHideUseWindow);

			AM_AddBreakpoint(am_loadaddress+0x6D1C,true,W7BP_OnCastSpell);
			AM_AddBreakpoint(am_loadaddress+0x6D1F,true);

	//		AM_AddBreakpoint(am_loadaddress+0x71EA,true,testbp);
		} else
		if (W7GameStateOnOverlayLoad==15/* loot dropped by enemy */ || W7GameStateOnOverlayLoad==21/*chest*/){//VTREA.OVR
			AM_AddBreakpoint(am_loadaddress+0xA0F5,true,W7BP_OnShowDisarmWindow);
			AM_AddBreakpoint(am_loadaddress+0xA0F8,true);

			AM_AddBreakpoint(am_loadaddress+0xA102,true,W7BP_OnHideDisarmWindow);
			AM_AddBreakpoint(am_loadaddress+0xA105,true);

			AM_AddBreakpoint(am_loadaddress+0xA1B6,true,W7BP_OnShowUseWindow);
			AM_AddBreakpoint(am_loadaddress+0xA1BC,true,W7BP_OnHideUseWindow);

			AM_AddBreakpoint(am_loadaddress+0xA1A7,true,W7BP_OnShowSpellWindow);
			AM_AddBreakpoint(am_loadaddress+0xA1AD,true,W7BP_OnHideSpellWindow);
			
			AM_AddBreakpoint(am_loadaddress+0xA398,true,W7BP_OnShowLootWindow);
			AM_AddBreakpoint(am_loadaddress+0xA551,true,W7BP_OnHideLootWindow);
		} else
		if (W7GameStateOnOverlayLoad==24){//VBASE.OVR - ESC menu
			//Configuration
			AM_AddBreakpoint(am_loadaddress+0xB9D9,true,W7BP_OnShowConfigWindow);
			AM_AddBreakpoint(am_loadaddress+0xB9DD,true,W7BP_OnHideConfigWindow); 
			//Save & Resume / Save & Quit
			AM_AddBreakpoint(am_loadaddress+0xB9E5,true,W7BP_OnShowSaveWindow);
			AM_AddBreakpoint(am_loadaddress+0xB9E9,true,W7BP_OnHideSaveWindow);

			AM_AddBreakpoint(am_loadaddress+0x8AAB,true,W7BP_OnCreateSaveFileStart);
			AM_AddBreakpoint(am_loadaddress+0x8AAF,true,W7BP_OnCreateSaveFileEnd);
		} else
		if (W7GameStateOnOverlayLoad==26){//VTREA.OVR - unlock door
			//action choice
			AM_AddBreakpoint(am_loadaddress+0xC270,true,W7BP_OnHideUnlockWindow);
			AM_AddBreakpoint(am_loadaddress+0xC271,true); 
			//pick
			AM_AddBreakpoint(am_loadaddress+0xC315,true,W7BP_OnShowUnlockWindow);
			AM_AddBreakpoint(am_loadaddress+0xC318,true); 
			//force
			AM_AddBreakpoint(am_loadaddress+0xC337,true,W7BP_OnShowUnlockWindow);
			AM_AddBreakpoint(am_loadaddress+0xC33A,true); 
		}
	}
	am_overlay_loaded = true;
}

void AMW7BP_OnMouseLock();
void AMW7BP_OnMouseUnlock();
void AMW7BP_OnBitArrayModification();

void AutoMapSetupBreakpoints(){
	if (amGame!=AMG_Wizardry7) return;

	am_overlay_loaded = false;
	am_ignore_overlay_cycle_once = true;
	/* Hint
	   Each breakpoint must have a pair (set on next instruction) which reactivate his neighbor 
	
	*/
	//OnOverlayUnload
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x4179,false,AMBP_OnOverlayUnload),true);
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x417B,false),true);

	//OnOverlayLoad
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x425C,false,AMBP_OnOverlayLoad),true);
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x425D,false),true);

	//OnMouseLock
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x412E,false,AMW7BP_OnMouseLock),true);
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x4134,false),true);

	//OnMouseUnlock
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x413B,false,AMW7BP_OnMouseUnlock),true);
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x4141,false),true);

	//Bit Arrays
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x3CB7,false,AMW7BP_OnBitArrayModification),true);
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x3CB9,false),true);

	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x3D38,false,AMW7BP_OnBitArrayModification),true);
	AM_ActivateBreakpoint(AM_AddBreakpoint(am_loadaddress+0x3D39,false),true);
} 

void AutomapTerminate(){
	if (amGame == AMG_Wizardry7){
		AM_ActivateBreakpoints(0,false);
		am_bps.clear();
	}
	amGame = AMG_None;
}
