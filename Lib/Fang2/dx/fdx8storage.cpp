//////////////////////////////////////////////////////////////////////////////////////
// fdx8storage.cpp - 
//
// Author: Albert Yale
//////////////////////////////////////////////////////////////////////////////////////
// THIS CODE IS PROPRIETARY PROPERTY OF SWINGIN' APE STUDIOS, INC.
// Copyright (c) 2001
//
// The contents of this file may not be disclosed to third
// parties, copied or duplicated in any form, in whole or in part,
// without the prior written permission of Swingin' Ape Studios, Inc.
//////////////////////////////////////////////////////////////////////////////////////
// Modification History:
//
// Date     Who         Description
// -------- ----------  --------------------------------------------------------------
// 02/11/02 ayale       Created.
//////////////////////////////////////////////////////////////////////////////////////

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

#include <windows.h>	// PC port: came with fdx8.h
#include "fang.h"
#include "fclib.h"
#include "floop.h"
#include "fstorage.h"

#include <stdio.h>
#include <io.h>

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

//#define _DEVICE_POLL_DELAY	( 0.00f ) // full fps.
//#define _DEVICE_POLL_DELAY	( 0.05f ) // 20 fps.
//#define _DEVICE_POLL_DELAY	( 0.10f ) // 10 fps.
//#define _DEVICE_POLL_DELAY	( 0.20f ) //  5 fps.
#define _DEVICE_POLL_DELAY		( 0.25f ) //  4 fps.

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

// Module.
static BOOL _bModuleStarted = FALSE;
static BOOL _bModuleInstalled = FALSE;

// Devices.
static FStorage_DeviceInfo_t _oDeviceInfo;
static u32 _uInserted;
static u64 _uDevicePollDelay, _uDevicePollTimeStamp;

// PC port: profiles are "profile-<name>" files. They used to be created in
// whatever the current directory happened to be; they now live in a "saves"
// folder beside the executable, and characters Windows won't accept in a file
// name are written as %XXXX (hex UTF-16).
#define _PROFILE_PREFIX			L"profile-"
#define _PROFILE_PREFIX_LEN		8

static wchar_t _wszSavesDir[ MAX_PATH ];	// with trailing backslash

static void _InitSavesDir( void ) {
	wchar_t wszExe[ MAX_PATH ];
	if( !GetModuleFileNameW( NULL, wszExe, MAX_PATH ) ) {
		_wszSavesDir[ 0 ] = 0;
		return;
	}
	wchar_t *pwszSlash = wcsrchr( wszExe, L'\\' );
	if( pwszSlash ) {
		pwszSlash[ 1 ] = 0;
	} else {
		wszExe[ 0 ] = 0;
	}
	if( wcslen( wszExe ) + 7 >= MAX_PATH ) {
		_wszSavesDir[ 0 ] = 0;
		return;
	}
	wsprintfW( _wszSavesDir, L"%ssaves\\", wszExe );
	CreateDirectoryW( _wszSavesDir, NULL );
}

static BOOL _IsEscapedChar( wchar_t wc, BOOL bLast ) {
	return ( wc < 0x20 ) || wcschr( L"<>:\"/\\|?*%", wc ) || ( bLast && ( wc == L' ' || wc == L'.' ) );
}

// Full path of the file for profile pwszName.
static void _ProfilePath( const u16 *pwszName, wchar_t *pwszPath ) {
	wchar_t wszFile[ FSTORAGE_MAX_NAME_LEN * 5 + _PROFILE_PREFIX_LEN + 1 ];
	u32 uOut = 0;

	wcscpy( wszFile, _PROFILE_PREFIX );
	uOut = _PROFILE_PREFIX_LEN;
	for( u32 i = 0; pwszName[ i ] && i < FSTORAGE_MAX_NAME_LEN; i++ ) {
		wchar_t wc = (wchar_t)pwszName[ i ];
		if( _IsEscapedChar( wc, !pwszName[ i + 1 ] ) ) {
			wsprintfW( &wszFile[ uOut ], L"%%%04X", (u32)wc );
			uOut += 5;
		} else {
			wszFile[ uOut++ ] = wc;
		}
	}
	wszFile[ uOut ] = 0;

	wsprintfW( pwszPath, L"%s%s", _wszSavesDir, wszFile );
}

// Profile name from a file name found by _wfindfirst (undoes the escaping).
static void _NameFromFileName( const wchar_t *pwszFile, u16 *pwszName ) {
	const wchar_t *pwszIn = pwszFile + _PROFILE_PREFIX_LEN;
	u32 uOut = 0;

	while( *pwszIn && uOut < FSTORAGE_MAX_NAME_LEN - 1 ) {
		if( pwszIn[ 0 ] == L'%' && iswxdigit( pwszIn[ 1 ] ) && iswxdigit( pwszIn[ 2 ] ) && iswxdigit( pwszIn[ 3 ] ) && iswxdigit( pwszIn[ 4 ] ) ) {
			wchar_t wszHex[ 5 ] = { pwszIn[ 1 ], pwszIn[ 2 ], pwszIn[ 3 ], pwszIn[ 4 ], 0 };
			pwszName[ uOut++ ] = (u16)wcstoul( wszHex, NULL, 16 );
			pwszIn += 5;
		} else {
			pwszName[ uOut++ ] = (u16)*pwszIn++;
		}
	}
	pwszName[ uOut ] = 0;
}

static void _ProfileSearchPattern( wchar_t *pwszPattern ) {
	wsprintfW( pwszPattern, L"%s" _PROFILE_PREFIX L"*", _wszSavesDir );
}

// Profiles made before the saves folder existed sit in the current directory;
// move them over once so nobody loses a save.
static void _MigrateOldProfiles( void ) {
	wchar_t wszCurDir[ MAX_PATH ];
	_wfinddata_t oFindData;

	if( !_wszSavesDir[ 0 ] || !GetCurrentDirectoryW( MAX_PATH, wszCurDir ) ) {
		return;
	}
	wcscat( wszCurDir, L"\\" );
	if( !_wcsicmp( wszCurDir, _wszSavesDir ) ) {
		return;
	}

	intptr_t hFind = _wfindfirst( _PROFILE_PREFIX L"*", &oFindData );
	if( -1 == hFind ) {
		return;
	}
	do {
		wchar_t wszTo[ MAX_PATH ];
		wsprintfW( wszTo, L"%s%s", _wszSavesDir, oFindData.name );
		if( MoveFileW( oFindData.name, wszTo ) ) {
			DEVPRINTF( "[ FSTORAGE ] Moved profile '%ls' into the saves folder.\n", oFindData.name );
		}
	} while( 0 == _wfindnext( hFind, &oFindData ) );
	_findclose( hFind );
}

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e _fstorage_ReadWriteProfile( BOOL bRead, FStorage_DeviceID_e oeID, const u16 *pwszName, u32 uPosition, void *puBuff, u32 uBuffSize )
{
	FASSERT_MSG( _bModuleInstalled,                          "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID,        "[ FSTORAGE ] Error: Invalid device ID !!!" );
	FASSERT_MSG( pwszName,                                   "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( *pwszName,                                  "[ FSTORAGE ] Error: Zero length !!!" );
	FASSERT_MSG( FSTORAGE_MAX_NAME_LEN > wcslen( (unsigned short *)pwszName ), "[ FSTORAGE ] Error: String too long !!!" );
	FASSERT_MSG( puBuff,                                     "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( uBuffSize,                                  "[ FSTORAGE ] Error: Zero size !!!" );

	//// Open.
	//
	wchar_t wszPath[ MAX_PATH ];
	_ProfilePath( pwszName, wszPath );

	FILE *pFile = _wfopen( wszPath, L"rb+" );
	if( ! pFile )
	{
		DEVPRINTF( "[ FSTORAGE ] Error %u: _wfopen() failed for device #%u ('%ls', errno %d) !!!\n", __LINE__, 0, wszPath, errno );	// PC port: which file
		return FSTORAGE_ERROR;
	}
	//
	////

	//// Size.
	//
	u32 uIndex = _filelength( _fileno( pFile ) );
	if( -1 == uIndex )
	{
		DEVPRINTF( "[ FSTORAGE ] Error %u: _filelength() failed for device #%u !!!\n", __LINE__, 0 );
		fclose( pFile );
		return FSTORAGE_ERROR;
	}

	if( ( uPosition + uBuffSize ) > uIndex )
	{
		DEVPRINTF( "[ FSTORAGE ] Error %u: File size not adequate for operation on device #%u !!!\n", __LINE__, 0 );
		fclose( pFile );
		return FSTORAGE_ERROR;
	}
	//
	////

	//// Seek.
	//
	if( fseek( pFile, uPosition, SEEK_SET ) )
	{
		DEVPRINTF( "[ FSTORAGE ] Error %u: fseek() failed for device #%u !!!\n", __LINE__, 0 );
		fclose( pFile );
		return FSTORAGE_ERROR;
	}
	//
	////

	if( bRead )
	{
		//// Read.
		//
		if( uBuffSize != fread( puBuff, 1, uBuffSize, pFile ) )
		{
			DEVPRINTF( "[ FSTORAGE ] Error %u: WriteFile() failed for device #%u !!!\n", __LINE__, 0 );
			fclose( pFile );
			return FSTORAGE_ERROR;
		}
		//
		////
	}
	else
	{
		//// Write.
		//
		if( uBuffSize != fwrite( puBuff, 1, uBuffSize, pFile ) )
		{
			DEVPRINTF( "[ FSTORAGE ] Error %u: WriteFile() failed for device #%u !!!\n", __LINE__, 0 );
			fclose( pFile );
			return FSTORAGE_ERROR;
		}
		//
		////
	}

	fclose( pFile );

	return FSTORAGE_ERROR_NONE;

} // _fstorage_ReadWriteProfile

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL fstorage_ModuleStartup( void )
{
	FASSERT_MSG( ! _bModuleStarted, "[ FSTORAGE ] Error: System already started !!!" );

	_bModuleStarted = TRUE;
	_bModuleInstalled = FALSE;

	return TRUE;

} // fstorage_ModuleStartup

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void fstorage_ModuleShutdown( void )
{
	fstorage_Uninstall();

	_bModuleStarted = FALSE;

} // fstorage_ModuleShutdown

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e fstorage_Install( const FStorage_Init_t *poInit /* = NULL */ )
{
	FASSERT_MSG( _bModuleStarted,     "[ FSTORAGE ] Error: System not started !!!" );
	FASSERT_MSG( ! _bModuleInstalled, "[ FSTORAGE ] Error: System already installed !!!" );

	fang_MemZero( &_oDeviceInfo, sizeof( _oDeviceInfo ) );

	////
	//
	wcscpy( (unsigned short *)_oDeviceInfo.wszName, L"PC Hard Disk" );
	_oDeviceInfo.uStatus = FSTORAGE_DEVICE_STATUS_CONNECTED | FSTORAGE_DEVICE_STATUS_AVAILABLE;
	_uInserted = _oDeviceInfo.oeID = FSTORAGE_DEVICE_ID_XB_PC_HD;
	//
	////

	_uDevicePollDelay     = (u64)( _DEVICE_POLL_DELAY * FLoop_fTicksPerSec );
	_uDevicePollTimeStamp = 0;

	_InitSavesDir();
	_MigrateOldProfiles();
	DEVPRINTF( "[ FSTORAGE ] Profiles are saved in '%ls'.\n", _wszSavesDir );

	_bModuleInstalled = TRUE;

	return FSTORAGE_ERROR_NONE;

} // fstorage_Install

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void fstorage_Uninstall( void )
{
	if( ! _bModuleInstalled )
	{
		return;
	}

	_bModuleInstalled = FALSE;

} // fstorage_Uninstall

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL fstorage_IsInstalled( void )
{
	return _bModuleInstalled;

} // fstorage_IsInstalled

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
FStorage_Error_e fstorage_CalcSaveGameSize( FStorage_DeviceID_e oeID, u32 uDataBytes, u32 *puTotalBytes ) {
	FASSERT_MSG( _bModuleInstalled,                   "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID, "[ FSTORAGE ] Error: Invalid device ID !!!" );
	FASSERT_MSG( puTotalBytes,                        "[ FSTORAGE ] Error: NULL pointer !!!" );

	*puTotalBytes = 0;

	if( ! uDataBytes )
	{
		return FSTORAGE_ERROR_NONE;
	}

	if( ! ( FSTORAGE_DEVICE_STATUS_AVAILABLE & _oDeviceInfo.uStatus ) )
	{
		DEVPRINTF( "[ FSTORAGE ] Error %u: Device #%u unavailable !!!\n", __LINE__, FSTORAGE_DEVICE_ID_XB_PC_HD );
		return FSTORAGE_ERROR;
	}

	////
	//
	*puTotalBytes = uDataBytes;
	//
	////

	return FSTORAGE_ERROR_NONE;
} // fstorage fstorage_CalcSaveGameSize


FStorage_Error_e fstorage_BytesToBlocks( FStorage_DeviceID_e oeID, u32 uBytes, u32 *puBlocks )
{
	FASSERT_MSG( _bModuleInstalled,                   "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID, "[ FSTORAGE ] Error: Invalid device ID !!!" );
	FASSERT_MSG( puBlocks,                            "[ FSTORAGE ] Error: NULL pointer !!!" );

	*puBlocks = 0;

	if( ! uBytes )
	{
		return FSTORAGE_ERROR_NONE;
	}

	if( ! ( FSTORAGE_DEVICE_STATUS_AVAILABLE & _oDeviceInfo.uStatus ) )
	{
		DEVPRINTF( "[ FSTORAGE ] Error %u: Device #%u unavailable !!!\n", __LINE__, FSTORAGE_DEVICE_ID_XB_PC_HD );
		return FSTORAGE_ERROR;
	}

	////
	//
	*puBlocks =  ( ( uBytes / 10240 ) + ( ( uBytes % 10240 ) ? 1 : 0 ) );
	//
	////

	return FSTORAGE_ERROR_NONE;

} // fstorage_BytesToBlocks

void _fstorage_UpdateNumProfiles( void ) {
	
	_oDeviceInfo.uNumProfiles = 0;

	_wfinddata_t oFindData;
	wchar_t wszPattern[ MAX_PATH ];
	_ProfileSearchPattern( wszPattern );
	intptr_t uHandle = _wfindfirst( wszPattern, &oFindData );

	if( -1 != uHandle )
	{
		do
		{
			++( _oDeviceInfo.uNumProfiles );

		} while( 0 == _wfindnext( uHandle, &oFindData ) );

		_findclose( uHandle );
	}
}

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void fstorage_UpdateDeviceInfos( u32 *puConnected, u32 *puInserted, u32 *puRemoved, BOOL bForceUpdate )
{
	FASSERT_MSG( _bModuleInstalled, "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( puConnected,       "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( puInserted,        "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( puRemoved,         "[ FSTORAGE ] Error: NULL pointer !!!" );

	*puConnected = FSTORAGE_DEVICE_ID_XB_PC_HD;
	*puInserted = _uInserted;
	*puRemoved = 0;

	////
	//
	if( _uDevicePollDelay > ( FLoop_nRealTotalLoopTicks - _uDevicePollTimeStamp ) )
	{
		return;
	}

	_uDevicePollTimeStamp = FLoop_nRealTotalLoopTicks;
	//
	////

	//// HD.
	//
	_oDeviceInfo.uBytesAvailable = 10000000;
	_oDeviceInfo.uBytesTotal = 12000000;
	_oDeviceInfo.uBytesUsed = _oDeviceInfo.uBytesTotal - _oDeviceInfo.uBytesAvailable;

	_fstorage_UpdateNumProfiles();

	_uInserted = 0;

} // fstorage_UpdateDeviceInfos

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e fstorage_FormatDevice( FStorage_DeviceID_e oeID )
{
	FASSERT_MSG( _bModuleInstalled,                   "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID, "[ FSTORAGE ] Error: Invalid device ID !!!" );

	DEVPRINTF( "[ FSTORAGE ] Error %u: fstorage_FormatDevice() unavailable on PC !!!\n", __LINE__ );

	return FSTORAGE_ERROR;

} // fstorage_FormatDevice

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

const FStorage_DeviceInfo_t *fstorage_GetDeviceInfo( FStorage_DeviceID_e oeID )
{
	FASSERT_MSG( _bModuleInstalled,                   "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID, "[ FSTORAGE ] Error: Invalid device ID !!!" );

	return &_oDeviceInfo;

} // fstorage_GetDeviceInfo

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

const FStorage_DeviceInfo_t *fstorage_GetDeviceInfo( u32 uIndex )
{
	FASSERT_MSG( _bModuleInstalled,             "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( uIndex >= 0,                   "[ FSTORAGE ] Error: Invalid device ID !!!" );
	FASSERT_MSG( uIndex < FSTORAGE_MAX_DEVICES, "[ FSTORAGE ] Error: Invalid device ID !!!" );

	return &_oDeviceInfo;

} // fstorage_GetDeviceInfo


// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e fstorage_CreateProfile( FStorage_DeviceID_e oeID, const u16 *pwszName, u32 uSize )
{
	FASSERT_MSG( _bModuleInstalled,                            "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID,          "[ FSTORAGE ] Error: Invalid device ID !!!" );
	FASSERT_MSG( pwszName,                                     "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( *pwszName,                                    "[ FSTORAGE ] Error: Zero length !!!" );
	FASSERT_MSG( FSTORAGE_MAX_NAME_LEN > lstrlenW( (unsigned short *)pwszName ), "[ FSTORAGE ] Error: String too long !!!" );
	FASSERT_MSG( uSize,                                        "[ FSTORAGE ] Error: Zero size !!!" );

	////
	//
	wchar_t wszPath[ MAX_PATH ];
	_ProfilePath( pwszName, wszPath );

	FILE *pFile = _wfopen( wszPath, L"wb" );
	if( ! pFile )
	{
		DEVPRINTF( "[ FSTORAGE ] Error %u: _wfopen() failed for device #%u ('%ls', errno %d) !!!\n", __LINE__, 0, wszPath, errno );	// PC port: which file
		return FSTORAGE_ERROR;
	}
	//
	////

	//// Expand.
	//
	// PC port: this wrote uSize bytes out of a 260-byte stack buffer with only
	// its first byte cleared - stack garbage past the buffer for any real
	// profile. Write zeros in chunks instead.
	u8 au8Zeros[ 4096 ];
	fang_MemZero( au8Zeros, sizeof( au8Zeros ) );

	for( u32 uLeft = uSize; uLeft; )
	{
		u32 uChunk = ( uLeft < sizeof( au8Zeros ) ) ? uLeft : sizeof( au8Zeros );
		if( uChunk != fwrite( au8Zeros, 1, uChunk, pFile ) )
		{
			DEVPRINTF( "[ FSTORAGE ] Error %u: fwrite() failed for device #%u !!!\n", __LINE__, 0 );
			fclose( pFile );
			DeleteFileW( wszPath );
			return FSTORAGE_ERROR;
		}
		uLeft -= uChunk;
	}
	//
	////

	fclose( pFile );

	_fstorage_UpdateNumProfiles();

	return FSTORAGE_ERROR_NONE;

} // fstorage_CreateProfile

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e fstorage_DeleteProfile( FStorage_DeviceID_e oeID, const u16 *pwszName )
{
	FASSERT_MSG( _bModuleInstalled,                            "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID,          "[ FSTORAGE ] Error: Invalid device ID !!!" );
	FASSERT_MSG( pwszName,                                     "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( *pwszName,                                    "[ FSTORAGE ] Error: Zero length !!!" );
	FASSERT_MSG( FSTORAGE_MAX_NAME_LEN > lstrlenW( (unsigned short *)pwszName ), "[ FSTORAGE ] Error: String too long !!!" );

	////
	//
	wchar_t wszPath[ MAX_PATH ];
	_ProfilePath( pwszName, wszPath );

	if( ! DeleteFileW( wszPath ) )
	{
		DEVPRINTF( "[ FSTORAGE ] Error %u: DeleteFile() failed for device #%u !!!\n", __LINE__, 0 );
		return FSTORAGE_ERROR;
	}
	//
	////

	_fstorage_UpdateNumProfiles();

	return FSTORAGE_ERROR_NONE;

} // fstorage_DeleteProfile

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e fstorage_ValidateProfile( FStorage_DeviceID_e oeID, const u16 *pwszName, BOOL bUpdateSignature, BOOL *pbIsValid /* = NULL */ )
{
	FASSERT_MSG( _bModuleInstalled,                            "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID,          "[ FSTORAGE ] Error: Invalid device ID !!!" );
	FASSERT_MSG( pwszName,                                     "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( *pwszName,                                    "[ FSTORAGE ] Error: Zero length !!!" );
	FASSERT_MSG( FSTORAGE_MAX_NAME_LEN > lstrlenW( (unsigned short *)pwszName ), "[ FSTORAGE ] Error: String too long !!!" );

	if( pbIsValid )
	{
		*pbIsValid = TRUE;
	}

	return FSTORAGE_ERROR_NONE;

} // fstorage_ValidateProfile

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e fstorage_GetProfileInfos( FStorage_DeviceID_e oeID,
										  FStorage_ProfileInfo_t *paoProfile,
										  u32 uNumProfiles,
										  u32 *puNumProfilesReturned,
										  u32 nStartOffset/*=0*/ )
{
	FASSERT_MSG( _bModuleInstalled,                   "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID, "[ FSTORAGE ] Error: Invalid device ID !!!" );
	FASSERT_MSG( paoProfile,                          "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( uNumProfiles,                        "[ FSTORAGE ] Error: Zero length !!!" );
	FASSERT_MSG( puNumProfilesReturned,               "[ FSTORAGE ] Error: NULL pointer !!!" );

	*puNumProfilesReturned = 0;

	////
	//
	if( ! _oDeviceInfo.uNumProfiles )
	{
		DEVPRINTF( "[ FSTORAGE ] Error %u: Device #%u has no profiles !!!\n", __LINE__, 0 );
		return FSTORAGE_ERROR_NO_PROFILES;
	}
	//
	////

	////
	//
	_wfinddata_t oFindData;
	wchar_t wszPattern[ MAX_PATH ];
	_ProfileSearchPattern( wszPattern );
	intptr_t uHandle = _wfindfirst( wszPattern, &oFindData );
	u32 nIndex = 0;

	if( -1 != uHandle )
	{
		do
		{
			if( nIndex >= nStartOffset ) {
				_NameFromFileName( oFindData.name, (u16 *)paoProfile[ *puNumProfilesReturned ].wszName );
				paoProfile[ *puNumProfilesReturned ].uBytesTotal = oFindData.size;

				if( ++( *puNumProfilesReturned ) >= uNumProfiles ) {
					break;
				}
			}
			nIndex++;

		} while( 0 == _wfindnext( uHandle, &oFindData ) );

		_findclose( uHandle );
	}
	//
	////

	return FSTORAGE_ERROR_NONE;

} // fstorage_GetProfileInfos

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e fstorage_SetProfileIcon( FStorage_DeviceID_e oeID, const u16 *pwszName, void *puIcon, u32 uIconSize )
{
	FASSERT_MSG( _bModuleInstalled,                            "[ FSTORAGE ] Error: System not installed !!!" );
	FASSERT_MSG( FSTORAGE_DEVICE_ID_XB_PC_HD == oeID,          "[ FSTORAGE ] Error: Invalid device ID !!!" );
	FASSERT_MSG( pwszName,                                     "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( *pwszName,                                    "[ FSTORAGE ] Error: Zero length !!!" );
	FASSERT_MSG( FSTORAGE_MAX_NAME_LEN > lstrlenW( (unsigned short *)pwszName ), "[ FSTORAGE ] Error: String too long !!!" );
	FASSERT_MSG( puIcon,                                       "[ FSTORAGE ] Error: NULL pointer !!!" );
	FASSERT_MSG( uIconSize,                                    "[ FSTORAGE ] Error: Zero size !!!" );

	return FSTORAGE_ERROR_NONE;

} // fstorage_SetProfileIcon

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e fstorage_ReadProfile( FStorage_DeviceID_e oeID, const u16 *pwszName, u32 uPosition, void *puBuff, u32 uBuffSize )
{
	return _fstorage_ReadWriteProfile( TRUE, oeID, pwszName, uPosition, puBuff, uBuffSize );

} // fstorage_ReadProfile

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FStorage_Error_e fstorage_WriteProfile( FStorage_DeviceID_e oeID, const u16 *pwszName, u32 uPosition, void *puBuff, u32 uBuffSize )
{
	return _fstorage_ReadWriteProfile( FALSE, oeID, pwszName, uPosition, puBuff, uBuffSize );

} // fstorage_WriteProfile

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
