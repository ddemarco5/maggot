//////////////////////////////////////////////////////////////////////////////////////
// fdisc_font.h - Canine description of a font (.fnt) as it is on the disc.
//
// To find a character's glyph, take the low byte of its code and look up the bucket
// for it in the header. The bucket names a run of characters, and the one with the
// right code gives the glyph. Several characters can share a glyph, as capitals and
// small letters do in some fonts.
//
// The glyphs' images are in separate textures, or pages. A page's name is the font's
// with the page number after it.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_FONT_H_
#define _FDISC_FONT_H_ 1

#include "fdisc_view.h"


enum {
	FDISC_FONT_LOW_BYTES = 256,
	FDISC_FONT_NO_BUCKET = 0xFFFF		// The font has no character with this low byte
};

struct FDiscFontHeader {
	uint32_t nNextPointer;				// Only used in memory
	uint8_t nHandle;					// Only used in memory
	char szName[32];
	uint8_t anGap1[3];

	float fLetterSpacing;
	float fWordSpacing;
	float fItalicSlant;
	float fRuler;
	float fWidth;
	float fHeight;

	uint16_t anBucket[FDISC_FONT_LOW_BYTES];	// By low byte of the character code

	uint16_t nChars;
	uint16_t nGlyphs;
	uint8_t nBuckets;
	uint8_t nPages;
	uint8_t anGap2[2];

	uint32_t nBucketsOffset;			// To nBuckets of FDiscFontBucket
	uint32_t nCharsOffset;				// To nChars of FDiscFontChar
	uint32_t nGlyphsOffset;				// To nGlyphs of FDiscFontGlyph
	uint32_t anMemoryPointers[2];		// Only used in memory
};

struct FDiscFontBucket {
	uint16_t nChars;
	uint16_t nFirstChar;
};

struct FDiscFontChar {
	uint16_t nCode;
	uint16_t nGlyph;
};

struct FDiscFontGlyph {
	uint32_t nPage;
	float fTop;							// Gaps above and to the left
	float fLeft;
	float fU0, fV0, fU1, fV1;			// Corners in the page
	float fWidth;
	float fHeight;
	float afSlant[4];					// Sideways shift of the top and bottom edge in italics,
										// for a positive slant and then for a negative one
};

static_assert( offsetof( FDiscFontHeader, szName ) == 5, "wrong disc layout" );
static_assert( offsetof( FDiscFontHeader, fLetterSpacing ) == 40, "wrong disc layout" );
static_assert( offsetof( FDiscFontHeader, anBucket ) == 64, "wrong disc layout" );
static_assert( offsetof( FDiscFontHeader, nChars ) == 576, "wrong disc layout" );
static_assert( offsetof( FDiscFontHeader, nBucketsOffset ) == 584, "wrong disc layout" );
static_assert( sizeof( FDiscFontHeader ) == 604, "wrong disc layout" );
static_assert( sizeof( FDiscFontBucket ) == 4, "wrong disc layout" );
static_assert( sizeof( FDiscFontChar ) == 4, "wrong disc layout" );
static_assert( sizeof( FDiscFontGlyph ) == 52, "wrong disc layout" );


struct FDiscFont {
	const FDiscFontHeader *pHeader;
	const FDiscFontBucket *pBuckets;
	const FDiscFontChar *pChars;
	const FDiscFontGlyph *pGlyphs;
};

// Finds the parts of a font file. Returns false if one of them isn't all there, or if a
// bucket, character, glyph or page is referred to that the font doesn't have.
extern bool fdisc_ReadFont( const FDiscView &File, FDiscFont *pFont );

#endif
