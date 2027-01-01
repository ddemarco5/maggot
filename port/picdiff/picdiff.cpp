//////////////////////////////////////////////////////////////////////////////////////
// picdiff.cpp - Compares two folders of pictures.
//
// Pictures with the same name are compared pixel by pixel. The program prints how much
// they differ. If there is an output folder, it gets a PNG for each pair that differs, with
// the first picture, the second, and the difference next to each other.
//
// Usage: picdiff <first folder> <second folder> [<output folder>] [limit=N] [share=N]
//
//   limit=N  A pixel counts as different if its red, green or blue is off by more than N,
//            out of 255. 0 if not given.
//   share=N  How many percent of a picture's pixels may be different. 0 if not given.
//
// The result is 0 if all pictures match within these limits, 1 if some don't or are
// missing, and 2 if something went wrong.
//
// It reads what the game and port/rendertest save: TGA with 24 bits, uncompressed.
//////////////////////////////////////////////////////////////////////////////////////

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#pragma warning( push, 0 )
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include <stb_image_write.h>
#pragma warning( pop )

namespace fs = std::filesystem;


enum { MATCH = 0, DIFFERENT = 1, FAILED = 2 };

struct Picture {
	uint32_t nWidth = 0;
	uint32_t nHeight = 0;
	std::vector<uint8_t> Rgb;			// From the top left, without gaps
};

struct Limits {
	int nChannel = 0;
	double fPercent = 0.0;
};

struct Result {
	int nLargest = 0;
	double fAverage = 0.0;				// Over all channels of all pixels
	uint64_t nDifferent = 0;			// Pixels off by more than the limit
	uint64_t nAny = 0;					// Pixels that aren't identical
};


static std::optional<Picture> _ReadTga( const fs::path &Path ) {
	std::ifstream File( Path, std::ios::binary );
	const std::vector<uint8_t> Data{ std::istreambuf_iterator<char>( File ), {} };

	constexpr size_t HEADER_BYTES = 18;
	if( Data.size() < HEADER_BYTES ) {
		return std::nullopt;
	}

	// No palette, uncompressed colour, 24 bits.
	const size_t nIdBytes = Data[0];
	if( Data[1] != 0 || Data[2] != 2 || Data[16] != 24 ) {
		return std::nullopt;
	}

	Picture Pic;
	Pic.nWidth = Data[12] | Data[13] << 8;
	Pic.nHeight = Data[14] | Data[15] << 8;
	const bool bTopFirst = ( Data[17] & 0x20 ) != 0;

	const size_t nRowBytes = size_t( Pic.nWidth ) * 3;
	const size_t nStart = HEADER_BYTES + nIdBytes;
	if( nRowBytes == 0 || Pic.nHeight == 0 || Data.size() < nStart + nRowBytes * Pic.nHeight ) {
		return std::nullopt;
	}

	Pic.Rgb.resize( nRowBytes * Pic.nHeight );
	for( uint32_t y = 0; y < Pic.nHeight; y++ ) {
		const uint8_t *pSrc = &Data[nStart + nRowBytes * ( bTopFirst ? y : Pic.nHeight - 1 - y )];
		uint8_t *pDest = &Pic.Rgb[nRowBytes * y];
		for( size_t x = 0; x < nRowBytes; x += 3 ) {
			pDest[x + 0] = pSrc[x + 2];
			pDest[x + 1] = pSrc[x + 1];
			pDest[x + 2] = pSrc[x + 0];
		}
	}
	return Pic;
}


// Both have to be the same size.
static Result _Compare( const Picture &A, const Picture &B, const Limits &Limit ) {
	Result Res;
	uint64_t nSum = 0;

	for( size_t i = 0; i < A.Rgb.size(); i += 3 ) {
		int nPixel = 0;
		for( size_t c = i; c < i + 3; c++ ) {
			const int nOff = std::abs( int( A.Rgb[c] ) - int( B.Rgb[c] ) );
			nSum += nOff;
			nPixel = std::max( nPixel, nOff );
		}
		Res.nLargest = std::max( Res.nLargest, nPixel );
		Res.nAny += nPixel > 0;
		Res.nDifferent += nPixel > Limit.nChannel;
	}

	Res.fAverage = double( nSum ) / double( A.Rgb.size() );
	return Res;
}


// The two pictures and their difference, side by side. The difference is made 16 times as bright,
// because a small one would be invisible.
static bool _WriteSheet( const fs::path &Path, const Picture &A, const Picture &B ) {
	constexpr uint32_t GAP = 8;
	constexpr int BRIGHTER = 16;

	const uint32_t nWidth = A.nWidth * 3 + GAP * 2;
	std::vector<uint8_t> Sheet( size_t( nWidth ) * A.nHeight * 3, 255 );

	for( uint32_t y = 0; y < A.nHeight; y++ ) {
		const size_t nRow = size_t( A.nWidth ) * 3 * y;
		uint8_t *pFirst = &Sheet[size_t( nWidth ) * 3 * y];
		uint8_t *pSecond = pFirst + size_t( A.nWidth + GAP ) * 3;
		uint8_t *pDifference = pSecond + size_t( A.nWidth + GAP ) * 3;
		for( size_t x = 0; x < size_t( A.nWidth ) * 3; x++ ) {
			const int a = A.Rgb[nRow + x];
			const int b = B.Rgb[nRow + x];
			pFirst[x] = uint8_t( a );
			pSecond[x] = uint8_t( b );
			pDifference[x] = uint8_t( std::min( 255, std::abs( a - b ) * BRIGHTER ) );
		}
	}

	return stbi_write_png( Path.string().c_str(), int( nWidth ), int( A.nHeight ), 3, Sheet.data(), int( nWidth * 3 ) ) != 0;
}


// The names of the pictures in a folder, each with its path.
static std::optional<std::map<std::string, fs::path>> _ListPictures( const fs::path &Folder ) {
	std::error_code Error;
	std::map<std::string, fs::path> Pictures;

	for( const fs::directory_entry &Entry : fs::directory_iterator( Folder, Error ) ) {
		std::string sEnding = Entry.path().extension().string();
		std::transform( sEnding.begin(), sEnding.end(), sEnding.begin(), []( unsigned char c ) { return char( std::tolower( c ) ); } );
		if( sEnding == ".tga" ) {
			Pictures[Entry.path().stem().string()] = Entry.path();
		}
	}

	if( Error ) {
		return std::nullopt;
	}
	return Pictures;
}


template< class T >
static bool _ReadNumber( std::string_view sText, T *pNumber ) {
	const char *pEnd = sText.data() + sText.size();
	const auto Parsed = std::from_chars( sText.data(), pEnd, *pNumber );
	return Parsed.ec == std::errc() && Parsed.ptr == pEnd && *pNumber >= 0;
}


int main( int nArgs, char **apszArgs ) {
	std::vector<fs::path> Folders;
	Limits Limit;

	for( int i = 1; i < nArgs; i++ ) {
		const std::string_view sArg = apszArgs[i];
		bool bOK = true;
		if( sArg.starts_with( "limit=" ) ) {
			bOK = _ReadNumber( sArg.substr( 6 ), &Limit.nChannel );
		} else if( sArg.starts_with( "share=" ) ) {
			bOK = _ReadNumber( sArg.substr( 6 ), &Limit.fPercent );
		} else {
			Folders.emplace_back( sArg );
		}
		if( !bOK ) {
			std::fprintf( stderr, "picdiff: '%s' needs a number that isn't negative.\n", apszArgs[i] );
			return FAILED;
		}
	}

	if( Folders.size() < 2 || Folders.size() > 3 ) {
		std::fprintf( stderr, "Usage: picdiff <first folder> <second folder> [<output folder>] [limit=N] [share=N]\n" );
		return FAILED;
	}

	const auto FirstPictures = _ListPictures( Folders[0] );
	const auto SecondPictures = _ListPictures( Folders[1] );
	for( int i = 0; i < 2; i++ ) {
		if( !( i == 0 ? FirstPictures : SecondPictures ) ) {
			std::fprintf( stderr, "picdiff: Can't read the folder '%s'.\n", Folders[i].string().c_str() );
			return FAILED;
		}
	}

	if( Folders.size() == 3 ) {
		std::error_code Error;
		fs::create_directories( Folders[2], Error );
		if( Error ) {
			std::fprintf( stderr, "picdiff: Can't make the folder '%s'.\n", Folders[2].string().c_str() );
			return FAILED;
		}
	}

	auto AllPictures = *FirstPictures;
	AllPictures.insert( SecondPictures->begin(), SecondPictures->end() );
	if( AllPictures.empty() ) {
		std::fprintf( stderr, "picdiff: There are no .tga files in these folders.\n" );
		return FAILED;
	}

	std::printf( "%-32s %8s %9s %12s %12s\n", "", "largest", "average", "not the same", "over limit" );

	size_t nMatching = 0;
	bool bFailed = false;

	for( const auto &[sName, Path] : AllPictures ) {
		const auto First = FirstPictures->find( sName );
		const auto Second = SecondPictures->find( sName );
		if( First == FirstPictures->end() || Second == SecondPictures->end() ) {
			std::printf( "%-32s only in the %s folder\n", sName.c_str(), First == FirstPictures->end() ? "second" : "first" );
			continue;
		}

		const auto A = _ReadTga( First->second );
		const auto B = _ReadTga( Second->second );
		if( !A || !B ) {
			std::printf( "%-32s can't be read\n", sName.c_str() );
			bFailed = true;
			continue;
		}
		if( A->nWidth != B->nWidth || A->nHeight != B->nHeight ) {
			std::printf( "%-32s %ux%u and %ux%u\n", sName.c_str(), A->nWidth, A->nHeight, B->nWidth, B->nHeight );
			continue;
		}

		const Result Res = _Compare( *A, *B, Limit );
		const double fPixels = double( A->nWidth ) * A->nHeight;
		const double fPercent = 100.0 * double( Res.nDifferent ) / fPixels;
		const bool bMatch = fPercent <= Limit.fPercent;
		nMatching += bMatch;

		std::printf( "%-32s %8d %9.4f %11.4f%% %11.4f%%%s\n", sName.c_str(), Res.nLargest, Res.fAverage,
			100.0 * double( Res.nAny ) / fPixels, fPercent, bMatch ? "" : "  DIFFERENT" );

		if( Folders.size() == 3 && Res.nAny > 0 ) {
			const fs::path SheetPath = Folders[2] / ( sName + ".png" );
			if( !_WriteSheet( SheetPath, *A, *B ) ) {
				std::fprintf( stderr, "picdiff: Can't write '%s'.\n", SheetPath.string().c_str() );
				bFailed = true;
			}
		}
	}

	std::printf( "%zu of %zu match\n", nMatching, AllPictures.size() );
	return bFailed ? FAILED : nMatching == AllPictures.size() ? MATCH : DIFFERENT;
}
