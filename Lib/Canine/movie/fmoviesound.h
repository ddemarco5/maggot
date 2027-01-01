//////////////////////////////////////////////////////////////////////////////////////
// fmoviesound.h - Canine movie sound, through OpenAL.
//
// Only for the movie player. It uses the OpenAL device that the game's sound has open. Without one,
// a movie is silent.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMOVIESOUND_H_
#define _FMOVIESOUND_H_ 1

#include <array>
#include <vector>

#include "fang.h"

class CFMovieFile;


class CFMovieSound {
public:
	bool Open( const CFMovieFile &File, f32 fVolume );
	void Close();

	// Keeps enough sound waiting to be played, and plays it. Call it often.
	void Update( CFMovieFile *pFile );
	void Pause();				// Update() goes on

	// Seconds of sound played since Open(). FALSE if nothing is playing: there is no sound, or
	// it has ended or run out.
	bool GetPosition( double *pfSeconds ) const;

private:
	// Enough for the longest time between two calls in normal play. If a level takes longer to do
	// something, the sound stops and the picture waits for it.
	static constexpr u32 _BUFFERS = 8;
	static constexpr u32 _BUFFERS_PER_SECOND = 10;

	bool _IsUsable() const;

	u32 m_nSource = 0;							// 0: closed
	std::array<u32, _BUFFERS> m_anBuffers{};
	std::array<u32, _BUFFERS> m_anFree{};		// The ones that are not waiting to be played
	u32 m_nFree = 0;
	u32 m_nChannels = 0;
	u32 m_nRate = 0;
	u64 m_nFramesDone = 0;						// In buffers that have been played and taken back
	std::vector<s16> m_Samples;
};


#endif
