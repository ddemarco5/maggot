//////////////////////////////////////////////////////////////////////////////////////
// fmoviefile.h - Canine movie files: reads and decodes them with FFmpeg.
//
// Only for the movie player. It has no timing of its own: it gives the next frame and the next
// piece of sound when asked.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMOVIEFILE_H_
#define _FMOVIEFILE_H_ 1

#include <deque>
#include <string>
#include <vector>

#include "fang.h"

struct AVCodecContext;
struct AVFormatContext;
struct AVFrame;
struct AVPacket;


// The version whose DLL names the game asks for. Any 9.x has the same ones.
#define FMOVIEFILE_FFMPEG_VERSION "9"


class CFMovieFile {
public:
	CFMovieFile() = default;
	~CFMovieFile() { Close(); }
	CFMovieFile( const CFMovieFile & ) = delete;
	CFMovieFile &operator=( const CFMovieFile & ) = delete;

	// What is wrong with the FFmpeg on this computer, or an empty string if it can play the game's
	// movies. FFmpeg's DLLs are only loaded when they are first used, and if one is missing then, the
	// game crashes. So nothing else here may be called unless this finds nothing wrong.
	static std::string GetProblem();

	// nTrackID: the sound track to play, or -1 for the first one. The path is in UTF-8.
	bool Open( cchar *pszPath, bool bLoop, s32 nTrackID );
	void Close();
	bool IsOpen() const { return m_pFormat != nullptr; }

	u32 GetWidth() const { return m_nWidth; }
	u32 GetHeight() const { return m_nHeight; }
	double GetFramesPerSecond() const { return m_fFramesPerSecond; }

	// 0 if the movie has no sound
	u32 GetSoundChannels() const { return m_nChannels; }
	u32 GetSoundRate() const { return m_nSoundRate; }

	// Moves on to the next frame. FALSE after the last one.
	bool DecodeFrame();
	// TRUE if there is no frame after the current one
	bool IsLastFrame();
	// Writes the current frame as 0xffRRGGBB, without gaps between the rows
	void GetPixels( u32 *pPixels ) const;

	// Gives up to nMaxFrames samples of each channel, and returns how many. 0 at the end.
	u32 ReadSound( s16 *pSamples, u32 nMaxFrames );

private:
	bool _ReadPacket();
	void _DecodeSound( const AVPacket *pPacket );

	AVFormatContext *m_pFormat = nullptr;
	AVCodecContext *m_pVideo = nullptr;
	AVCodecContext *m_pSound = nullptr;
	AVFrame *m_pFrame = nullptr;			// The current frame
	AVFrame *m_pSoundFrame = nullptr;
	s32 m_nVideoStream = -1;
	s32 m_nSoundStream = -1;

	std::deque<AVPacket *> m_Packets;		// Video that is read but not decoded. NULL: the movie starts again
	std::vector<s16> m_Samples;				// Sound that is decoded but not asked for
	size_t m_nSamplesUsed = 0;

	u32 m_nWidth = 0;
	u32 m_nHeight = 0;
	u32 m_nChannels = 0;
	u32 m_nSoundRate = 0;
	double m_fFramesPerSecond = 0.0;
	bool m_bLoop = false;
	bool m_bHasReadVideo = false;			// Since the start, or since starting again
	bool m_bAtEnd = false;
};


#endif
