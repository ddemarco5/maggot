//////////////////////////////////////////////////////////////////////////////////////
// fdisc_view.h - Canine bounds-checked view of a file loaded from the disc.
//
// The game's files were saved by a 32-bit little-endian program. Where that program
// had a pointer, the file holds the 4-byte distance from the start of the file to the
// data. Describe such a file with structs of fixed-width types, with a uint32_t in
// place of each pointer, and look the data up through a view.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_VIEW_H_
#define _FDISC_VIEW_H_ 1

#include <cstddef>
#include <cstdint>
#include <type_traits>


// Doesn't copy or own the file, which has to outlive the view and everything it returns.
class FDiscView {
public:
	FDiscView( const void *pFile, size_t nFileBytes )
		: m_pFile( (const uint8_t *)pFile ), m_nFileBytes( pFile ? nFileBytes : 0 ) {}

	// The nCount structs or values that start nOffset bytes into the file. Returns NULL
	// if any of them is outside the file, or if they aren't aligned for the type.
	template< class T >
	const T *GetArray( size_t nOffset, size_t nCount ) const {
		static_assert( std::is_trivially_copyable<T>::value, "only plain data can be read from a file" );

		if( m_pFile == nullptr || nOffset > m_nFileBytes || nCount > (m_nFileBytes - nOffset) / sizeof(T) ) {
			return nullptr;
		}

		const uint8_t *pData = m_pFile + nOffset;
		if( (uintptr_t)pData % alignof(T) ) {
			return nullptr;
		}

		return (const T *)pData;
	}

	// The same for a single one.
	template< class T >
	const T *Get( size_t nOffset ) const {
		return GetArray<T>( nOffset, 1 );
	}

	size_t GetBytes() const { return m_nFileBytes; }

private:
	const uint8_t *m_pFile;
	size_t m_nFileBytes;
};

#endif
