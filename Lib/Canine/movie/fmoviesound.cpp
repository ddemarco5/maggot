//////////////////////////////////////////////////////////////////////////////////////
// fmoviesound.cpp - Canine movie sound, through OpenAL.
//////////////////////////////////////////////////////////////////////////////////////

#include "fmoviesound.h"

#include <algorithm>
#include <cmath>

#include "dx/fdx8openal.h"
#include "fmoviefile.h"


// The game closes its sound before its movies when it ends. The source is gone with it then.
bool CFMovieSound::_IsUsable() const {
	return m_nSource && fdx8openal_IsOpen();
}


bool CFMovieSound::Open( const CFMovieFile &File, f32 fVolume ) {
	Close();
	if( !File.GetSoundChannels() ) {
		return false;
	}
	if( !fdx8openal_IsOpen() ) {
		DEVPRINTF( "[ FMOVIE2 ] The movie plays without sound, because OpenAL isn't open.\n" );
		return false;
	}

	FDX8AL.alGetError();
	FDX8AL.alGenSources( 1, &m_nSource );
	if( FDX8AL.alGetError() != AL_NO_ERROR ) {
		DEVPRINTF( "[ FMOVIE2 ] The movie plays without sound, because OpenAL has no free source.\n" );
		m_nSource = 0;
		return false;
	}
	FDX8AL.alGenBuffers( _BUFFERS, m_anBuffers.data() );
	if( FDX8AL.alGetError() != AL_NO_ERROR ) {
		DEVPRINTF( "[ FMOVIE2 ] The movie plays without sound, because OpenAL has no memory for it.\n" );
		FDX8AL.alDeleteSources( 1, &m_nSource );
		m_nSource = 0;
		return false;
	}

	// Straight to the speakers, like the game's music
	FDX8AL.alSourcei( m_nSource, AL_SOURCE_RELATIVE, AL_TRUE );
	FDX8AL.alSource3f( m_nSource, AL_POSITION, 0.0f, 0.0f, 0.0f );
	FDX8AL.alSourcef( m_nSource, AL_ROLLOFF_FACTOR, 0.0f );
	if( fdx8openal_HasDirectChannels() ) {
		FDX8AL.alSourcei( m_nSource, AL_DIRECT_CHANNELS_SOFT, AL_TRUE );
	}
	if( fdx8openal_HasSpatialize() ) {
		FDX8AL.alSourcei( m_nSource, AL_SOURCE_SPATIALIZE_SOFT, AL_FALSE );
	}

	// The game's volumes were chosen for Bink, and this is its curve, measured: 10 dB quieter for
	// each halving.
	FDX8AL.alSourcef( m_nSource, AL_GAIN, std::pow( std::clamp( fVolume, 0.0f, 1.0f ), 5.0f / 3.0f ) );

	m_anFree = m_anBuffers;
	m_nFree = _BUFFERS;
	m_nChannels = File.GetSoundChannels();
	m_nRate = File.GetSoundRate();
	m_nFramesDone = 0;
	m_Samples.resize( (size_t)(m_nRate / _BUFFERS_PER_SECOND) * m_nChannels );
	return true;
}


void CFMovieSound::Close() {
	if( _IsUsable() ) {
		FDX8AL.alSourceStop( m_nSource );
		FDX8AL.alSourcei( m_nSource, AL_BUFFER, 0 );
		FDX8AL.alDeleteSources( 1, &m_nSource );
		FDX8AL.alDeleteBuffers( _BUFFERS, m_anBuffers.data() );
	}
	m_nSource = 0;
}


void CFMovieSound::Update( CFMovieFile *pFile ) {
	if( !_IsUsable() ) {
		return;
	}

	ALint nProcessed = 0;
	FDX8AL.alGetSourcei( m_nSource, AL_BUFFERS_PROCESSED, &nProcessed );
	for( ; nProcessed > 0; --nProcessed ) {
		ALuint nBuffer = 0;
		FDX8AL.alSourceUnqueueBuffers( m_nSource, 1, &nBuffer );
		m_nFramesDone += m_Samples.size() / m_nChannels;	// Only the movie's very last one is shorter
		m_anFree[m_nFree++] = nBuffer;
	}

	while( m_nFree ) {
		const u32 nFrames = pFile->ReadSound( m_Samples.data(), (u32)m_Samples.size() / m_nChannels );
		if( !nFrames ) {
			break;
		}
		const ALuint nBuffer = m_anFree[--m_nFree];
		FDX8AL.alBufferData( nBuffer, m_nChannels == 2 ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16, m_Samples.data(),
							 (ALsizei)(nFrames * m_nChannels * sizeof( s16 )), (ALsizei)m_nRate );
		FDX8AL.alSourceQueueBuffers( m_nSource, 1, &nBuffer );
	}

	ALint nState = 0;
	FDX8AL.alGetSourcei( m_nSource, AL_SOURCE_STATE, &nState );
	if( nState != AL_PLAYING && m_nFree < _BUFFERS ) {
		FDX8AL.alSourcePlay( m_nSource );
	}
}


void CFMovieSound::Pause() {
	if( _IsUsable() ) {
		FDX8AL.alSourcePause( m_nSource );
	}
}


bool CFMovieSound::GetPosition( double *pfSeconds ) const {
	if( !_IsUsable() ) {
		return false;
	}
	ALint nState = 0, nOffset = 0;
	FDX8AL.alGetSourcei( m_nSource, AL_SOURCE_STATE, &nState );
	FDX8AL.alGetSourcei( m_nSource, AL_SAMPLE_OFFSET, &nOffset );
	*pfSeconds = (double)(m_nFramesDone + (u32)nOffset) / m_nRate;
	return nState == AL_PLAYING;
}
