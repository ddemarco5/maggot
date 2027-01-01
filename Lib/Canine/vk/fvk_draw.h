//////////////////////////////////////////////////////////////////////////////////////
// fvk_draw.h - Where things are in the picture, for everything that draws.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVK_DRAW_H_
#define _FVK_DRAW_H_ 1

#include "fmath.h"
#include "fvk_device.h"


// From the model space of now to the camera's, with the mirror if there is one
extern void fxfm_vk_GetModelToView( CFMtx43A *pModelToView );

// Adds the projection of the active viewport. The result is for a shader, as a mat4.
extern void fviewport_vk_GetToPicture( const CFMtx43A &ToView, f32 (&aafToPicture)[4][4] );

// Draws in the area of the active viewport from now on. FALSE if nothing can be drawn there.
extern bool fviewport_vk_Apply( VkCommandBuffer hCommands );

#endif
