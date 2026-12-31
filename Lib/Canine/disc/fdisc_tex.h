//////////////////////////////////////////////////////////////////////////////////////
// fdisc_tex.h - Canine description of a texture (.tga) as it is on the disc.
//
// Despite the extension these aren't Targa files. Each is the header below, then the
// image: every mipmap level, largest first, with nothing in between.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_TEX_H_
#define _FDISC_TEX_H_ 1

#include "fdisc_view.h"


// Values of FDiscTexHeader::nFormat. Channels are named from the highest bit down.
enum FDiscTexFormat : uint8_t {
	FDISC_TEX_ARGB_8888,
	FDISC_TEX_XRGB_8888,
	FDISC_TEX_ARGB_4444,
	FDISC_TEX_ARGB_1555,
	FDISC_TEX_XRGB_1555,
	FDISC_TEX_RGB_565,
	FDISC_TEX_DXT1,
	FDISC_TEX_DXT3,
	FDISC_TEX_DXT5,
	FDISC_TEX_XLVU_8888,		// Bump map

	FDISC_TEX_FORMAT_COUNT
};

struct FDiscTexHeader {
	char szName[16];			// Without the extension
	uint32_t nUserPointer;		// Left over from the program that saved the file
	uint8_t nFormat;			// See FDiscTexFormat
	uint8_t nPaletteFormat;		// 0, no palette
	uint8_t nFlags;				// The engine's own flags
	uint8_t nLevels;			// Mipmap levels, counting the full-size image
	uint8_t nStencilBits;		// These two only mean something for a render target
	uint8_t nDepthBits;
	uint8_t anUnused[2];
	uint16_t nWidth;			// Of the full-size image. Both are powers of 2
	uint16_t nHeight;
};

static_assert( offsetof( FDiscTexHeader, nUserPointer ) == 16, "wrong disc layout" );
static_assert( offsetof( FDiscTexHeader, nFormat ) == 20, "wrong disc layout" );
static_assert( offsetof( FDiscTexHeader, nLevels ) == 23, "wrong disc layout" );
static_assert( offsetof( FDiscTexHeader, nWidth ) == 28, "wrong disc layout" );
static_assert( sizeof( FDiscTexHeader ) == 32, "wrong disc layout" );


// In a file the image starts at the first multiple of this after the header.
enum { FDISC_TEX_FILE_IMAGE_ALIGN = 128 };

struct FDiscTex {
	const FDiscTexHeader *pHeader;
	const void *pImage;
};

// Finds the parts of a texture. nImageAlign is FDISC_TEX_FILE_IMAGE_ALIGN for a file,
// or 1 if the image follows the header directly. Returns false if the header makes no
// sense or the image isn't all there.
extern bool fdisc_ReadTex( const FDiscView &File, uint32_t nImageAlign, FDiscTex *pTex );

#endif
