//////////////////////////////////////////////////////////////////////////////////////
// fdisc_font.cpp - Canine description of a font (.fnt) as it is on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_font.h"

#include <algorithm>
#include <cstring>
#include <span>


bool fdisc_ReadFont( const FDiscView &File, FDiscFont *pFont ) {
	const FDiscFontHeader *pHeader = File.Get<FDiscFontHeader>( 0 );
	if( !pHeader || !std::memchr( pHeader->szName, 0, sizeof( pHeader->szName ) ) ) {
		return false;
	}

	const FDiscFontHeader &Header = *pHeader;
	const auto *pBuckets = File.GetArray<FDiscFontBucket>( Header.nBucketsOffset, Header.nBuckets );
	const auto *pChars = File.GetArray<FDiscFontChar>( Header.nCharsOffset, Header.nChars );
	const auto *pGlyphs = File.GetArray<FDiscFontGlyph>( Header.nGlyphsOffset, Header.nGlyphs );
	if( !pBuckets || !pChars || !pGlyphs ) {
		return false;
	}

	const bool bAllExist =
		std::ranges::all_of( Header.anBucket, [&]( uint16_t nBucket ) {
			return nBucket < Header.nBuckets || nBucket == FDISC_FONT_NO_BUCKET;
		} ) &&
		std::ranges::all_of( std::span( pBuckets, Header.nBuckets ), [&]( const FDiscFontBucket &Bucket ) {
			return Bucket.nFirstChar + Bucket.nChars <= Header.nChars;
		} ) &&
		std::ranges::all_of( std::span( pChars, Header.nChars ), [&]( const FDiscFontChar &Char ) {
			return Char.nGlyph < Header.nGlyphs;
		} ) &&
		std::ranges::all_of( std::span( pGlyphs, Header.nGlyphs ), [&]( const FDiscFontGlyph &Glyph ) {
			return Glyph.nPage < Header.nPages;
		} );
	if( !bAllExist ) {
		return false;
	}

	*pFont = { pHeader, pBuckets, pChars, pGlyphs };
	return true;
}
