//////////////////////////////////////////////////////////////////////////////////////
// fvk_frame.h - The picture that the game draws, from its first command to the window.
//
// The game draws in an image of its own, which has the size of FVid_Mode. At the end of a
// frame, it is copied to the window, and made larger or smaller to fit. What is in it stays
// for the next frame, until something clears it.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVK_FRAME_H_
#define _FVK_FRAME_H_ 1

#include "fvk_device.h"


// How many frames the card can still be busy with, counting the one that is being made.
constexpr u32 FVK_FRAMES_IN_FLIGHT = 2;

// The picture's. The order of the colours is the one that screenshots have.
constexpr VkFormat FVK_COLOR_FORMAT = VK_FORMAT_B8G8R8A8_UNORM;
extern VkFormat fvk_frame_GetDepthFormat( void );

struct FVkClear_t {
	bool bColor, bDepth, bStencil;
	VkClearColorValue Color;
	VkClearDepthStencilValue DepthStencil;
};

// For the device of now. bVsync: wait for the monitor before showing a picture.
extern bool fvk_frame_Create( bool bVsync );
extern void fvk_frame_Destroy( void );

// Starts the next frame if it hasn't started, which can mean waiting for the card. Everything that
// makes or uses memory calls this first. FALSE if this renderer can't draw any more.
extern bool fvk_frame_Prepare( void );

// Where the commands go that draw in the picture, or NULL if this renderer can't draw any more. Nothing is
// known about the states that were set before, and the commands aren't valid after the next call to
// anything in this file.
extern VkCommandBuffer fvk_frame_BeginDrawing( void );

// Clears a part of the picture.
extern void fvk_frame_Clear( const FVkClear_t &Clear, VkRect2D Area );

// Sends the frame to the graphics card, and shows it in the window if it can be seen. FALSE if
// something went wrong, and then this renderer can't draw any more.
extern bool fvk_frame_Show( void );

// Copies what has been drawn so far, and waits for it. Each pixel is 4 bytes: blue, green, red and alpha.
extern bool fvk_frame_ReadPicture( void *pPixels, u32 nBytes );

#endif
