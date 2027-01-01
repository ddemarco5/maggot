//////////////////////////////////////////////////////////////////////////////////////
// fvk_upload.h - Fills buffers and images on the graphics card.
//
// This can be done at any time, also in the middle of a frame. The data is copied at once, so the
// caller can throw it away. The card gets it before it draws the frame. So if something is
// drawn, changed and drawn again in one frame, both show the change.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVK_UPLOAD_H_
#define _FVK_UPLOAD_H_ 1

#include "fvk_memory.h"


struct FVkLevel_t {
	const void *pPixels;		// Row after row, without gaps
	u32 nBytes;
};

extern bool fvk_upload_Create( void );
extern void fvk_upload_Destroy( void );

// The card is done with the last frame that had this number.
extern void fvk_upload_BeginFrame( u32 nFrame );

// The commands of this frame's uploads, to send before the frame's own. NULL if there are none.
extern VkCommandBuffer fvk_upload_Finish( void );


extern bool fvk_upload_Buffer( const FVkBuffer_t &Buffer, u32 nOffset, const void *pData, u32 nBytes );

// Replaces the whole image. paLevels has as many levels as the image, with the largest one first. After
// this, shaders can read it.
extern bool fvk_upload_Image( const FVkImage_t &Image, const FVkLevel_t *paLevels );

#endif
