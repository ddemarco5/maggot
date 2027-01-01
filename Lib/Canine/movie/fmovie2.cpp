//////////////////////////////////////////////////////////////////////////////////////
// fmovie2.cpp - Canine movie player.
//
// The sound is the clock. Each time a frame is asked for, it is the one that goes with the sound
// that is playing, so late frames are skipped and the two stay together. Movies without sound go by
// the computer's clock.
//
// If the game stops asking for a while, the sound that is waiting runs out, and the movie goes on
// from there afterwards.
//////////////////////////////////////////////////////////////////////////////////////

#include "fmovie2.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "ffile.h"
#include "fmoviedraw.h"
#include "fmoviefile.h"
#include "fmoviesound.h"


namespace {

using Clock_t = std::chrono::steady_clock;

constexpr double _MAX_DRIFT_SECONDS = 0.1;			// Jump to where the sound is when this far off
constexpr double _DRIFT_CORRECTION = 0.1;			// Otherwise correct this part of it for each frame
constexpr double _MAX_SKIP_SECONDS = 1.0;			// Don't skip more than this, wait instead

struct MovieFile_t {
	std::u8string sName;							// Lower case
	std::filesystem::path Path;
};

bool _bInstalled;
std::vector<MovieFile_t> _Files;

CFMovieFile _File;
CFMovieSound _Sound;
std::vector<u32> _Pixels;
std::string _sPlaying;								// For the log
bool _bLooping;
bool _bPaused;
bool _bNextFrameDue;
u64 _nFramesPlayed;									// Counts on when the movie starts again
u32 _nFramesSkipped;
Clock_t::time_point _StartTime;						// When the movie would have started, without any pauses
double _fPausedAt;


std::u8string _ToLower( std::u8string sText ) {
	for( char8_t &nChar : sText ) {
		if( nChar >= u8'A' && nChar <= u8'Z' ) {
			nChar += u8'a' - u8'A';
		}
	}
	return sText;
}


const MovieFile_t *_Find( cchar *pszFileName ) {
	const std::u8string sName = _ToLower( std::u8string( (const char8_t *)pszFileName ) );
	const auto It = std::find_if( _Files.begin(), _Files.end(), [&]( const MovieFile_t &File ) { return File.sName == sName; } );
	return It != _Files.end() ? &*It : nullptr;
}


void _FindFiles( cchar *pszFolder ) {
	std::error_code Error;
	std::filesystem::recursive_directory_iterator It( pszFolder, std::filesystem::directory_options::skip_permission_denied, Error );
	for( ; !Error && It != std::filesystem::recursive_directory_iterator(); It.increment( Error ) ) {
		std::error_code FileError;
		if( It->is_regular_file( FileError ) ) {
			_Files.push_back( { _ToLower( It->path().filename().u8string() ), It->path() } );
		}
	}
}


double _GetTime() {
	return std::chrono::duration<double>( Clock_t::now() - _StartTime ).count();
}

void _SetTime( double fSeconds ) {
	_StartTime = Clock_t::now() - std::chrono::duration_cast<Clock_t::duration>( std::chrono::duration<double>( fSeconds ) );
}


// OpenAL moves its position on in steps, so it only corrects the computer's clock.
void _FollowSound() {
	double fSound;
	if( _Sound.GetPosition( &fSound ) ) {
		const double fTime = _GetTime();
		const double fDrift = fSound - fTime;
		_SetTime( std::abs( fDrift ) > _MAX_DRIFT_SECONDS ? fSound : fTime + fDrift * _DRIFT_CORRECTION );
	}
}


bool _IsNextFrameDue() {
	return !_bPaused && (_bNextFrameDue || _GetTime() * _File.GetFramesPerSecond() >= (double)_nFramesPlayed);
}


// Decodes up to the frame that is due. FALSE if there are no more.
bool _Advance() {
	if( !_nFramesPlayed ) {
		if( !_File.DecodeFrame() ) {
			return false;
		}
		_nFramesPlayed = 1;
		_SetTime( 0.0 );
		_Sound.Update( &_File );
		return true;
	}

	_Sound.Update( &_File );
	_FollowSound();

	const double fFramesPerSecond = _File.GetFramesPerSecond();
	u64 nDue = std::max( (u64)std::max( _GetTime() * fFramesPerSecond, 0.0 ), _nFramesPlayed );		// Counted from 0
	if( (double)(nDue - _nFramesPlayed) > _MAX_SKIP_SECONDS * fFramesPerSecond ) {
		nDue = _nFramesPlayed;
		_SetTime( (double)nDue / fFramesPerSecond );
	}

	bool bDecoded = false;
	while( _nFramesPlayed <= nDue && _File.DecodeFrame() ) {
		_nFramesSkipped += bDecoded;
		++_nFramesPlayed;
		bDecoded = true;
	}
	return bDecoded;
}

}	// namespace


BOOL fmovie2_ModuleStartup( void ) {
	return TRUE;
}


void fmovie2_ModuleShutdown( void ) {
	fmovie2_Uninstall();
}


cchar *fmovie2_GetProblem( void ) {
	static const std::string _sProblem = [] {
		std::string sProblem = CFMovieFile::GetProblem();
		if( !sProblem.empty() ) {
			sProblem = "The movies need libavformat and libavcodec (FFmpeg " FMOVIEFILE_FFMPEG_VERSION ") with the Bink "
					   "decoder enabled, in a folder on the PATH. " + sProblem + ".";
		}
		return sProblem;
	}();
	return _sProblem.empty() ? nullptr : _sProblem.c_str();
}


FMovie2_Error_e fmovie2_Install( void ) {
	FASSERT( !_bInstalled );

	if( !Fang_ConfigDefs.pszMovie_BasePathName ) {
		DEVPRINTF( "[ FMOVIE2 ] The game has no folder for movies, so it runs without them.\n" );
		return FMOVIE2_NO_ERROR;
	}

	if( cchar *pszProblem = fmovie2_GetProblem() ) {
		DEVPRINTF( "[ FMOVIE2 ] ERROR: %s\n", pszProblem );
		return FMOVIE2_NO_ERROR;
	}

	_Files.clear();
	_FindFiles( Fang_ConfigDefs.pszMovie_BasePathName );
	DEVPRINTF( "[ FMOVIE2 ] %u movies in %s\n", (u32)_Files.size(), Fang_ConfigDefs.pszMovie_BasePathName );
	_bInstalled = !_Files.empty();
	return FMOVIE2_NO_ERROR;
}


void fmovie2_Uninstall( void ) {
	fmovie2_Unload();
	_Files.clear();
	_bInstalled = false;
}


BOOL fmovie2_IsInstalled( void ) {
	return _bInstalled;
}


void fmovie2_Play( cchar *pszFileName, f32 fVolume, cu32 uPlayFlags ) {
	if( !_bInstalled ) {
		return;
	}
	if( _File.IsOpen() ) {
		DEVPRINTF( "[ FMOVIE2 ] Error: Can't play %s, because %s is still playing.\n", pszFileName, _sPlaying.c_str() );
		return;
	}

	const MovieFile_t *pFile = _Find( pszFileName );
	if( !pFile ) {
		DEVPRINTF( "[ FMOVIE2 ] Error: There is no movie %s.\n", pszFileName );
		return;
	}

	// A movie that differs by language has a sound track for each one, and the track's ID is the
	// letter of the language.
	s32 nTrackID = -1;
	std::string sName( pszFileName );
	if( ffile_LocalizeFilename( sName.data(), FALSE ) ) {
		char cLanguage = 0, cSoundLanguage = 0;
		ffile_GetLanguageChars( &cLanguage, &cSoundLanguage );
		nTrackID = (u8)cLanguage;
	}

	_bLooping = (uPlayFlags & FMOVIE2_PLAYFLAGS_LOOPING) != 0;
	const std::u8string sPath = pFile->Path.u8string();
	if( !_File.Open( (cchar *)sPath.c_str(), _bLooping, nTrackID ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error: Can't play %s.\n", pszFileName );
		return;
	}
	_Sound.Open( _File, fVolume );

	_sPlaying = std::move( sName );
	_Pixels.resize( (size_t)_File.GetWidth() * _File.GetHeight() );
	_bPaused = false;
	_bNextFrameDue = true;
	_nFramesPlayed = 0;
	_nFramesSkipped = 0;
	DEVPRINTF( "[ FMOVIE2 ] Playing %s: %ux%u, %.2f fps, sound %u Hz.\n", _sPlaying.c_str(), _File.GetWidth(), _File.GetHeight(),
			   _File.GetFramesPerSecond(), _File.GetSoundRate() );
}


void fmovie2_Pause( BOOL bPause ) {
	if( !_File.IsOpen() || _bPaused == (bPause != FALSE) ) {
		return;
	}

	_bPaused = (bPause != FALSE);
	if( _bPaused ) {
		_fPausedAt = _GetTime();
		_Sound.Pause();
	} else {
		_SetTime( _fPausedAt );
		if( _nFramesPlayed ) {
			_Sound.Update( &_File );
		}
	}
}


void fmovie2_Unload( void ) {
	if( !_File.IsOpen() ) {
		return;
	}

	DEVPRINTF( "[ FMOVIE2 ] Stopped %s: %u frames, %u of them skipped.\n", _sPlaying.c_str(), (u32)_nFramesPlayed, _nFramesSkipped );
	_Sound.Close();
	_File.Close();
	fmoviedraw_Release();
	_Pixels = {};
	_bPaused = false;
	_bNextFrameDue = false;
}


FMovie2Status_e fmovie2_GetStatus( void ) {
	if( !_File.IsOpen() ) {
		return FMOVIE2_STATUS_UNLOADED;
	}
	return _bPaused ? FMOVIE2_STATUS_PAUSED : FMOVIE2_STATUS_PLAYING;
}


BOOL fmovie2_MovieExists( cchar *pszFileName ) {
	return _Find( pszFileName ) != nullptr;
}


BOOL fmovie2_Draw( BOOL bBlockTillNextFrame ) {
	if( !_File.IsOpen() || (_bPaused && !_nFramesPlayed) ) {
		return TRUE;
	}

	bool bIsLast = false;
	const u32 *pNewPixels = nullptr;
	if( _IsNextFrameDue() ) {
		_bNextFrameDue = false;
		if( _Advance() ) {
			_File.GetPixels( _Pixels.data() );
			pNewPixels = _Pixels.data();
		}
		bIsLast = !_bLooping && _File.IsLastFrame();
	}

	if( !fmoviedraw_Draw( pNewPixels, _File.GetWidth(), _File.GetHeight() ) ) {
		fmovie2_Unload();
		return FALSE;
	}

	if( bIsLast ) {
		fmovie2_Unload();
		return TRUE;
	}

	while( bBlockTillNextFrame && !_bPaused && !_IsNextFrameDue() ) {
		_Sound.Update( &_File );
		std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
	}
	return TRUE;
}


BOOL fmovie2_TimeToDraw( void ) {
	if( !_File.IsOpen() ) {
		return FALSE;
	}
	if( _nFramesPlayed && !_bPaused ) {
		_Sound.Update( &_File );
	}
	return _IsNextFrameDue();
}
