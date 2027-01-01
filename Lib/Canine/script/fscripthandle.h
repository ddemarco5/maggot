//////////////////////////////////////////////////////////////////////////////////////
// fscripthandle.h - Canine handles for the engine objects that scripts work with.
//
// A variable of a script is a 32-bit cell, which has no room for a 64-bit pointer. So scripts
// get a handle for an object, and natives turn that back into the pointer.
//
// An object keeps its handle until the next level loads. Scripts can compare handles, and the
// ones in a checkpoint are still good after it is restored. NULL is always 0.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FSCRIPTHANDLE_H_
#define _FSCRIPTHANDLE_H_ 1

#include <type_traits>

#include "fang.h"
#include "amx.h"


// Forgets all handles. Only for when no script is left that could have one.
extern void fscripthandle_Reset( void );

// The handle for an object. Like the pointer, it says nothing about the type or about whether the
// object still exists. Returns 0 if there are too many, and says so in the log.
extern cell fscripthandle_Make( const void *pObject );

// TRUE if the cell is a handle that was given out. Other numbers in scripts don't look like one.
extern BOOL fscripthandle_IsHandle( cell nCell );

// The pointer behind a handle. Returns NULL for 0, and also for anything that isn't a handle, which
// it says in the log.
extern void *fscripthandle_GetPointer( cell nHandle );

template <class T> inline T *fscripthandle_Get( cell nHandle ) {
	return static_cast<T *>( fscripthandle_GetPointer( nHandle ) );
}


// One of the three values that come with an event. Takes numbers and pointers as they are, and
// keeps them the way that scripts see them.
struct FScriptEventData {
	cell nCell;

	FScriptEventData() : nCell( 0 ) {}
	FScriptEventData( const void *pObject ) : nCell( fscripthandle_Make( pObject ) ) {}

	template <class T, typename std::enable_if<( std::is_integral<T>::value || std::is_enum<T>::value ) && sizeof( T ) <= sizeof( cell ), int>::type = 0>
	FScriptEventData( T nNumber ) : nCell( (cell)nNumber ) {}

	// Most likely a pointer cast to a number, which would be cut. Pass the pointer itself.
	template <class T, typename std::enable_if<std::is_integral<T>::value && ( sizeof( T ) > sizeof( cell ) ), int>::type = 0>
	FScriptEventData( T nNumber ) = delete;

	// For listeners in C++, which cast pointers back themselves
	uintptr_t GetForListener( void ) const {
		return fscripthandle_IsHandle( nCell ) ? (uintptr_t)fscripthandle_GetPointer( nCell ) : (uintptr_t)nCell;
	}
};

#endif
