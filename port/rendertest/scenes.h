//////////////////////////////////////////////////////////////////////////////////////
// scenes.h - The scenes that rendertest draws.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _SCENES_H_
#define _SCENES_H_ 1

#include "fang.h"

struct Scene_t {
	cchar *pszName;					// Also the picture's file name
	BOOL bNeedsRetailData;
	BOOL (*pFcnLoad)( void );		// Makes or loads what the scene draws. NULL if there's nothing to do
	void (*pFcnDraw)( void );		// Draws a frame. The screen is already black, and the depth buffer clear
};

extern const Scene_t Scenes_aScenes[];
extern const u32 Scenes_nCount;

// Makes what several scenes share. Call once, when there is a window.
extern BOOL scenes_Init( void );

#endif
