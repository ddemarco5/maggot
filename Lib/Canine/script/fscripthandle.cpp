//////////////////////////////////////////////////////////////////////////////////////
// fscripthandle.cpp - Canine handles for the engine objects that scripts work with.
//////////////////////////////////////////////////////////////////////////////////////

#include "fscripthandle.h"


// A handle is this plus the object's place in the table. It is positive, like a pointer was, and far
// away from the counts, indices, flags and floats that scripts use otherwise.
constexpr u32 _HANDLE_TAG = 0x7A000000;

constexpr u32 _MAX_HANDLES = 4096;
constexpr u32 _SLOTS = _MAX_HANDLES * 2;		// Must be a power of 2, and more than _MAX_HANDLES
constexpr u32 _MAX_REPORTS = 20;

static const void *_apObjects[_MAX_HANDLES];
static u32 _nObjects;

// Finds the handle of an object. Each slot has a place in _apObjects plus one, or 0 if it is free
static u16 _anSlots[_SLOTS];

static u32 _nReports;


static u32 _FirstSlot( const void *pObject ) {
	// The low bits of an address are mostly 0, and multiplying mixes the others into the top
	const u64 nMixed = ( (u64)(uintptr_t)pObject >> 2 ) * 0x9E3779B97F4A7C15ull;
	return (u32)( nMixed >> 32 ) & ( _SLOTS - 1 );
}


void fscripthandle_Reset( void ) {
	for( u16 &nSlot : _anSlots ) {
		nSlot = 0;
	}

	_nObjects = 0;
	_nReports = 0;
}


cell fscripthandle_Make( const void *pObject ) {
	if( pObject == nullptr ) {
		return 0;
	}

	u32 nSlot = _FirstSlot( pObject );
	while( _anSlots[nSlot] != 0 ) {
		const u32 nPlace = _anSlots[nSlot] - 1u;
		if( _apObjects[nPlace] == pObject ) {
			return (cell)( _HANDLE_TAG + nPlace );
		}
		nSlot = ( nSlot + 1 ) & ( _SLOTS - 1 );
	}

	if( _nObjects == _MAX_HANDLES ) {
		if( _nReports < _MAX_REPORTS ) {
			++_nReports;
			DEVPRINTF( "fscripthandle: Scripts already use %u objects, which is the limit.\n", _MAX_HANDLES );
		}
		return 0;
	}

	const u32 nPlace = _nObjects++;
	_apObjects[nPlace] = pObject;
	_anSlots[nSlot] = (u16)( nPlace + 1 );
	return (cell)( _HANDLE_TAG + nPlace );
}


BOOL fscripthandle_IsHandle( cell nCell ) {
	return (u32)nCell - _HANDLE_TAG < _nObjects;
}


void *fscripthandle_GetPointer( cell nHandle ) {
	if( fscripthandle_IsHandle( nHandle ) ) {
		return const_cast<void *>( _apObjects[(u32)nHandle - _HANDLE_TAG] );
	}

	if( nHandle != 0 && _nReports < _MAX_REPORTS ) {
		++_nReports;
		DEVPRINTF( "fscripthandle: A script used %d as an object, which it isn't.\n", (int)nHandle );
	}

	return nullptr;
}
