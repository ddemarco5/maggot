//////////////////////////////////////////////////////////////////////////////////////
// scriptconv.cpp - Converts the game's compiled scripts to ones that Pawn 4.2 can run.
//
// Takes every script (.sma) out of the master file and writes the converted one (.amx) to
// a folder. The conversion itself is in Lib/Canine/script/fscriptconv.cpp.
//
// TODO: This goes away once the game converts the scripts itself, the first time it runs.
// See "Later: convert at first run" in docs/PORT_PLAN.md.
//
// Usage: scriptconv <mettlearms_xb.mst> <output folder> <list file>
//
// The list gets the name and size of each script. It is written last, so the build can
// tell from it that everything is there.
//////////////////////////////////////////////////////////////////////////////////////

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "fdisc_view.h"
#include "fscriptconv.h"


// The start of the master file. nEntries of MasterEntry follow it.
struct MasterHeader {
	char acSignature[4];				// "FANG"
	uint32_t nVersion;
	uint32_t nBytes;
	uint32_t nEntries;
	uint32_t anOther[23];				// Free entries, and versions of the original tools
};

struct MasterEntry {
	char szName[16];
	uint32_t nFlags;
	uint32_t nOffset;
	uint32_t nBytes;
	uint32_t nModifiedTime;
	uint32_t nCrc;
};

static_assert( sizeof( MasterHeader ) == 108, "wrong disc layout" );
static_assert( sizeof( MasterEntry ) == 36, "wrong disc layout" );


static int _Fail( const std::string &sWhere, const std::string &sWhat ) {
	// Visual Studio shows lines of this form in its list of errors.
	std::fprintf( stderr, "%s : error : scriptconv: %s\n", sWhere.c_str(), sWhat.c_str() );
	return 1;
}


static bool _WriteFile( const std::filesystem::path &Path, const void *pData, size_t nBytes ) {
	std::ofstream File( Path, std::ios::binary );
	File.write( (const char *)pData, (std::streamsize)nBytes );
	File.close();
	return !File.fail();
}


// The name of a script without its ending, or an empty string if this isn't one. The name
// becomes part of a path, so nothing but plain names will do.
static std::string _GetScriptName( const MasterEntry &Entry ) {
	if( !std::memchr( Entry.szName, 0, sizeof( Entry.szName ) ) ) {
		return {};
	}

	const std::string sName = Entry.szName;
	const size_t nEnding = sName.rfind( ".sma" );
	if( nEnding == std::string::npos || nEnding == 0 || nEnding + 4 != sName.size() ||
		sName.find_first_not_of( "abcdefghijklmnopqrstuvwxyz0123456789_-" ) != nEnding ) {
		return {};
	}
	return sName.substr( 0, nEnding );
}


int main( int nArgs, char **ppszArgs ) {
	if( nArgs != 4 ) {
		std::fprintf( stderr, "usage: scriptconv <mettlearms_xb.mst> <output folder> <list file>\n" );
		return 1;
	}

	const std::string sMaster = ppszArgs[1];
	const std::filesystem::path OutputFolder = ppszArgs[2];
	const std::filesystem::path ListPath = ppszArgs[3];

	std::error_code Error;
	const uint64_t nMasterBytes = std::filesystem::file_size( sMaster, Error );
	std::ifstream Master( sMaster, std::ios::binary );
	if( Error || !Master ) {
		return _Fail( sMaster, "can't open the file" );
	}

	MasterHeader Header;
	if( !Master.read( (char *)&Header, sizeof( Header ) ) || std::memcmp( Header.acSignature, "FANG", 4 ) != 0 ||
		Header.nEntries > (nMasterBytes - sizeof( Header )) / sizeof( MasterEntry ) ) {
		return _Fail( sMaster, "not a master file" );
	}

	std::vector<MasterEntry> Entries( Header.nEntries );
	if( !Master.read( (char *)Entries.data(), (std::streamsize)(Entries.size() * sizeof( MasterEntry )) ) ) {
		return _Fail( sMaster, "can't read the directory" );
	}

	std::filesystem::create_directories( OutputFolder, Error );
	if( Error ) {
		return _Fail( OutputFolder.string(), "can't create the folder" );
	}

	std::string sList;
	size_t nScripts = 0;
	for( const MasterEntry &Entry : Entries ) {
		const std::string sName = _GetScriptName( Entry );
		if( sName.empty() ) {
			continue;
		}

		const std::string sWhere = sMaster + "/" + sName + ".sma";
		if( Entry.nOffset > nMasterBytes || Entry.nBytes > nMasterBytes - Entry.nOffset ) {
			return _Fail( sWhere, "lies outside the file" );
		}

		std::vector<uint8_t> Script( Entry.nBytes );
		Master.seekg( Entry.nOffset );
		if( !Master.read( (char *)Script.data(), (std::streamsize)Script.size() ) ) {
			return _Fail( sWhere, "can't read it" );
		}

		FConvertedScript Converted;
		if( const char *pszProblem = fscriptconv_Convert( FDiscView( Script.data(), Script.size() ), &Converted ) ) {
			return _Fail( sWhere, pszProblem );
		}

		const std::filesystem::path Path = OutputFolder / (sName + ".amx");
		if( !_WriteFile( Path, Converted.pFile.get(), Converted.nFileBytes ) ) {
			return _Fail( Path.string(), "can't write the file" );
		}

		sList += sName + ".amx " + std::to_string( Converted.nFileBytes ) + "\n";
		++nScripts;
	}

	if( nScripts == 0 ) {
		return _Fail( sMaster, "there are no scripts in it" );
	}
	if( !_WriteFile( ListPath, sList.data(), sList.size() ) ) {
		return _Fail( ListPath.string(), "can't write the file" );
	}

	std::printf( "Converted %zu scripts\n", nScripts );
	return 0;
}
