//////////////////////////////////////////////////////////////////////////////////////
// fdisc_tex.cpp - Canine description of a texture (.tga) as it is on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_tex.h"

#include <algorithm>
#include <bit>
#include <cstring>


namespace {

struct FormatSize {
	uint32_t nBitsPerPixel;		// 0 for an unknown format
	uint32_t nMinSide;			// Compressed images are made of 4x4 blocks
};

FormatSize GetFormatSize( uint8_t nFormat ) {
	switch( nFormat ) {
		case FDISC_TEX_ARGB_8888:
		case FDISC_TEX_XRGB_8888:
		case FDISC_TEX_XLVU_8888:
			return { 32, 1 };

		case FDISC_TEX_ARGB_4444:
		case FDISC_TEX_ARGB_1555:
		case FDISC_TEX_XRGB_1555:
		case FDISC_TEX_RGB_565:
			return { 16, 1 };

		case FDISC_TEX_DXT1:
			return { 4, 4 };

		case FDISC_TEX_DXT3:
		case FDISC_TEX_DXT5:
			return { 8, 4 };

		default:
			return { 0, 0 };
	}
}

// Size of all levels together, or 0 if the header can't be right.
uint64_t GetImageBytes( const FDiscTexHeader &Header ) {
	const FormatSize Format = GetFormatSize( Header.nFormat );
	uint32_t nWidth = Header.nWidth, nHeight = Header.nHeight;

	if( Format.nBitsPerPixel == 0 || !std::has_single_bit( nWidth ) || !std::has_single_bit( nHeight ) ||
		nWidth < Format.nMinSide || nHeight < Format.nMinSide ) {
		return 0;
	}

	uint64_t nBytes = 0;
	for( uint32_t i = 0; i < Header.nLevels; i++ ) {
		nBytes += (uint64_t)nWidth * nHeight * Format.nBitsPerPixel / 8;
		nWidth = std::max( nWidth / 2, Format.nMinSide );
		nHeight = std::max( nHeight / 2, Format.nMinSide );
	}

	return nBytes;
}

}	// namespace


bool fdisc_ReadTex( const FDiscView &File, uint32_t nImageAlign, FDiscTex *pTex ) {
	const FDiscTexHeader *pHeader = File.Get<FDiscTexHeader>( 0 );
	if( !pHeader || !std::memchr( pHeader->szName, 0, sizeof( pHeader->szName ) ) ) {
		return false;
	}

	const uint64_t nImageBytes = GetImageBytes( *pHeader );
	if( nImageBytes == 0 || nImageBytes > SIZE_MAX ) {
		return false;
	}

	const size_t nImageOffset = (sizeof( FDiscTexHeader ) + nImageAlign - 1) / nImageAlign * nImageAlign;
	const uint8_t *pImage = File.GetArray<uint8_t>( nImageOffset, (size_t)nImageBytes );
	if( !pImage ) {
		return false;
	}

	*pTex = { pHeader, pImage };
	return true;
}
