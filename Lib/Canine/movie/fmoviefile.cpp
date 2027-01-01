//////////////////////////////////////////////////////////////////////////////////////
// fmoviefile.cpp - Canine movie files: reads and decodes them with FFmpeg.
//////////////////////////////////////////////////////////////////////////////////////

#include "fmoviefile.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#pragma warning( push )
#pragma warning( disable : 4244 )		// FFmpeg's inline functions cut numbers on purpose
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/pixdesc.h>
}
#pragma warning( pop )


namespace {

void _LogError( cchar *pszWhat, int nError ) {
	char szError[AV_ERROR_MAX_STRING_SIZE] = "";
	av_strerror( nError, szError, sizeof( szError ) );
	DEVPRINTF( "[ FMOVIE2 ] Error: %s: %s\n", pszWhat, szError );
}


// FFmpeg would write its warnings to the console, which the game doesn't have.
void _LogFromFFmpeg( void *, int nLevel, const char *pszFormat, va_list Args ) {
	if( nLevel <= AV_LOG_WARNING ) {
		char szText[512];
		vsnprintf( szText, sizeof( szText ), pszFormat, Args );
		DEVPRINTF( "[ FMOVIE2 ] FFmpeg: %s", szText );
	}
}


AVCodecContext *_OpenDecoder( const AVStream *pStream ) {
	const AVCodec *pCodec = avcodec_find_decoder( pStream->codecpar->codec_id );
	if( !pCodec ) {
		DEVPRINTF( "[ FMOVIE2 ] Error: FFmpeg has no decoder for %s.\n", avcodec_get_name( pStream->codecpar->codec_id ) );
		return nullptr;
	}

	AVCodecContext *pContext = avcodec_alloc_context3( pCodec );
	int nError = pContext ? avcodec_parameters_to_context( pContext, pStream->codecpar ) : AVERROR( ENOMEM );
	if( nError >= 0 ) {
		pContext->thread_count = 1;
		nError = avcodec_open2( pContext, pCodec, nullptr );
	}
	if( nError < 0 ) {
		_LogError( "Could not start a decoder", nError );
		avcodec_free_context( &pContext );
	}
	return pContext;
}


s16 _ToSample( float fSample ) {
	return (s16)std::clamp( std::lround( fSample * 32768.0f ), -32768L, 32767L );
}


// The movies are BT.601 in limited range: black is 16 and white is 235. In 16.16 fixed point.
struct YuvTables_t {
	std::array<s32, 256> anY, anRedFromV, anGreenFromU, anGreenFromV, anBlueFromU;
};

constexpr YuvTables_t _MakeYuvTables() {
	constexpr double fOne = 65536.0;
	constexpr double fLumaScale = 255.0 / 219.0;
	constexpr double fChromaScale = 255.0 / 224.0;
	constexpr double fRed = 0.299, fBlue = 0.114, fGreen = 1.0 - fRed - fBlue;

	YuvTables_t Tables{};
	for( s32 i = 0; i < 256; ++i ) {
		const double fChroma = (i - 128) * fChromaScale * fOne;
		Tables.anY[i] = (s32)((i - 16) * fLumaScale * fOne + fOne / 2);		// Half, to round
		Tables.anRedFromV[i] = (s32)(fChroma * 2.0 * (1.0 - fRed));
		Tables.anBlueFromU[i] = (s32)(fChroma * 2.0 * (1.0 - fBlue));
		Tables.anGreenFromV[i] = (s32)(fChroma * -2.0 * (1.0 - fRed) * fRed / fGreen);
		Tables.anGreenFromU[i] = (s32)(fChroma * -2.0 * (1.0 - fBlue) * fBlue / fGreen);
	}
	return Tables;
}

constexpr YuvTables_t _YUV = _MakeYuvTables();

u32 _ToByte( s32 nFixed ) {
	return (u32)std::clamp( nFixed >> 16, 0, 255 );
}

}	// namespace


std::string CFMovieFile::GetProblem() {
	// avutil first, because the others need it
	for( cchar *pszName : { "avutil-" AV_STRINGIFY( LIBAVUTIL_VERSION_MAJOR ) ".dll",
							"avcodec-" AV_STRINGIFY( LIBAVCODEC_VERSION_MAJOR ) ".dll",
							"avformat-" AV_STRINGIFY( LIBAVFORMAT_VERSION_MAJOR ) ".dll" } ) {
		if( !LoadLibraryA( pszName ) ) {
			return std::string( pszName ) + " could not be loaded (error " + std::to_string( GetLastError() ) + ")";
		}
	}

	if( !av_find_input_format( "bink" ) ) {
		return "libavformat has no bink demuxer";
	}
	if( !avcodec_find_decoder( AV_CODEC_ID_BINKVIDEO ) ) {
		return "libavcodec has no bink decoder";
	}
	if( !avcodec_find_decoder( AV_CODEC_ID_BINKAUDIO_DCT ) ) {
		return "libavcodec has no binkaudio_dct decoder";
	}
	return {};
}


bool CFMovieFile::Open( cchar *pszPath, bool bLoop, s32 nTrackID ) {
	Close();
	av_log_set_callback( _LogFromFFmpeg );

	int nError = avformat_open_input( &m_pFormat, pszPath, nullptr, nullptr );
	if( nError < 0 ) {
		_LogError( "Could not open the movie", nError );
		return false;
	}

	for( u32 i = 0; i < m_pFormat->nb_streams; ++i ) {
		const AVStream *pStream = m_pFormat->streams[i];
		if( pStream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && m_nVideoStream < 0 ) {
			m_nVideoStream = (s32)i;
		} else if( pStream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO ) {
			// The first track, if the one asked for isn't there
			if( m_nSoundStream < 0 || (nTrackID >= 0 && pStream->id == nTrackID) ) {
				m_nSoundStream = (s32)i;
			}
		}
	}

	if( m_nVideoStream >= 0 ) {
		m_pVideo = _OpenDecoder( m_pFormat->streams[m_nVideoStream] );
	}
	m_pFrame = av_frame_alloc();
	m_pSoundFrame = av_frame_alloc();
	if( !m_pVideo || !m_pFrame || !m_pSoundFrame ) {
		Close();
		return false;
	}

	const AVRational Rate = m_pFormat->streams[m_nVideoStream]->avg_frame_rate;
	m_nWidth = (u32)m_pVideo->width;
	m_nHeight = (u32)m_pVideo->height;
	m_fFramesPerSecond = (Rate.num > 0 && Rate.den > 0) ? av_q2d( Rate ) : 0.0;
	if( m_pVideo->pix_fmt != AV_PIX_FMT_YUV420P || !m_nWidth || !m_nHeight || m_fFramesPerSecond <= 0.0 ) {
		DEVPRINTF( "[ FMOVIE2 ] Error: Can't show this movie: %ux%u, %.2f fps, pixel format %s.\n", m_nWidth, m_nHeight,
				   m_fFramesPerSecond, av_get_pix_fmt_name( m_pVideo->pix_fmt ) ? av_get_pix_fmt_name( m_pVideo->pix_fmt ) : "unknown" );
		Close();
		return false;
	}

	// Without its sound a movie still plays.
	if( m_nSoundStream >= 0 ) {
		m_pSound = _OpenDecoder( m_pFormat->streams[m_nSoundStream] );
		if( m_pSound && m_pSound->ch_layout.nb_channels <= 2 && m_pSound->sample_rate > 0 ) {
			m_nChannels = (u32)m_pSound->ch_layout.nb_channels;
			m_nSoundRate = (u32)m_pSound->sample_rate;
		} else {
			m_nSoundStream = -1;
		}
	}

	m_bLoop = bLoop;
	return true;
}


void CFMovieFile::Close() {
	for( AVPacket *pPacket : m_Packets ) {
		av_packet_free( &pPacket );
	}
	m_Packets.clear();
	m_Samples.clear();
	m_nSamplesUsed = 0;

	// Nothing else is there without this. FFmpeg may be missing then, and calling it would crash.
	if( m_pFormat ) {
		av_frame_free( &m_pSoundFrame );
		av_frame_free( &m_pFrame );
		avcodec_free_context( &m_pSound );
		avcodec_free_context( &m_pVideo );
		avformat_close_input( &m_pFormat );
	}

	m_nVideoStream = m_nSoundStream = -1;
	m_nWidth = m_nHeight = m_nChannels = m_nSoundRate = 0;
	m_fFramesPerSecond = 0.0;
	m_bLoop = m_bHasReadVideo = m_bAtEnd = false;
}


// Reads the next packet, and keeps it or decodes it. FALSE at the end.
bool CFMovieFile::_ReadPacket() {
	if( m_bAtEnd ) {
		return false;
	}

	AVPacket *pPacket = av_packet_alloc();
	const int nError = pPacket ? av_read_frame( m_pFormat, pPacket ) : AVERROR( ENOMEM );
	if( nError < 0 ) {
		av_packet_free( &pPacket );
		if( nError != AVERROR_EOF ) {
			_LogError( "Could not read the movie", nError );
		} else if( m_bLoop && m_bHasReadVideo && av_seek_frame( m_pFormat, m_nVideoStream, 0, AVSEEK_FLAG_BACKWARD ) >= 0 ) {
			if( m_nSoundStream >= 0 ) {
				avcodec_flush_buffers( m_pSound );
			}
			m_Packets.push_back( nullptr );
			m_bHasReadVideo = false;
			return true;
		}
		m_bAtEnd = true;
		return false;
	}

	if( pPacket->stream_index == m_nVideoStream ) {
		m_Packets.push_back( pPacket );
		m_bHasReadVideo = true;
		return true;
	}
	if( pPacket->stream_index == m_nSoundStream ) {
		_DecodeSound( pPacket );
	}
	av_packet_free( &pPacket );
	return true;
}


void CFMovieFile::_DecodeSound( const AVPacket *pPacket ) {
	const int nError = avcodec_send_packet( m_pSound, pPacket );
	if( nError < 0 ) {
		_LogError( "Could not decode the sound", nError );
		return;
	}

	while( avcodec_receive_frame( m_pSound, m_pSoundFrame ) >= 0 ) {
		const u32 nFrames = (u32)m_pSoundFrame->nb_samples;
		const AVSampleFormat nFormat = (AVSampleFormat)m_pSoundFrame->format;
		if( nFormat == AV_SAMPLE_FMT_FLT ) {
			const float *pSource = (const float *)m_pSoundFrame->extended_data[0];
			for( u32 i = 0; i < nFrames * m_nChannels; ++i ) {
				m_Samples.push_back( _ToSample( pSource[i] ) );
			}
		} else if( nFormat == AV_SAMPLE_FMT_FLTP ) {
			for( u32 i = 0; i < nFrames; ++i ) {
				for( u32 nChannel = 0; nChannel < m_nChannels; ++nChannel ) {
					m_Samples.push_back( _ToSample( ((const float *)m_pSoundFrame->extended_data[nChannel])[i] ) );
				}
			}
		}
	}
}


bool CFMovieFile::DecodeFrame() {
	for( ;; ) {
		if( m_Packets.empty() ) {
			if( !_ReadPacket() ) {
				return false;
			}
			continue;
		}

		AVPacket *pPacket = m_Packets.front();
		m_Packets.pop_front();
		if( !pPacket ) {
			avcodec_flush_buffers( m_pVideo );
			continue;
		}

		int nError = avcodec_send_packet( m_pVideo, pPacket );
		av_packet_free( &pPacket );
		if( nError >= 0 ) {
			nError = avcodec_receive_frame( m_pVideo, m_pFrame );
		}
		if( nError < 0 ) {
			// The picture stays as it was, but this still counts as a frame, so the timing is right.
			_LogError( "Could not decode a frame", nError );
		}
		return true;
	}
}


bool CFMovieFile::IsLastFrame() {
	while( std::none_of( m_Packets.begin(), m_Packets.end(), []( const AVPacket *pPacket ) { return pPacket != nullptr; } ) ) {
		if( !_ReadPacket() ) {
			return true;
		}
	}
	return false;
}


void CFMovieFile::GetPixels( u32 *pPixels ) const {
	if( !m_pFrame->data[0] || (u32)m_pFrame->width != m_nWidth || (u32)m_pFrame->height != m_nHeight ) {
		std::fill_n( pPixels, (size_t)m_nWidth * m_nHeight, 0xff000000u );
		return;
	}

	for( u32 y = 0; y < m_nHeight; ++y ) {
		const u8 *pY = m_pFrame->data[0] + (ptrdiff_t)y * m_pFrame->linesize[0];
		const u8 *pU = m_pFrame->data[1] + (ptrdiff_t)(y / 2) * m_pFrame->linesize[1];
		const u8 *pV = m_pFrame->data[2] + (ptrdiff_t)(y / 2) * m_pFrame->linesize[2];
		for( u32 x = 0; x < m_nWidth; ++x ) {
			const u32 nU = pU[x / 2], nV = pV[x / 2];
			const s32 nY = _YUV.anY[pY[x]];
			*pPixels++ = 0xff000000u |
						 _ToByte( nY + _YUV.anRedFromV[nV] ) << 16 |
						 _ToByte( nY + _YUV.anGreenFromU[nU] + _YUV.anGreenFromV[nV] ) << 8 |
						 _ToByte( nY + _YUV.anBlueFromU[nU] );
		}
	}
}


u32 CFMovieFile::ReadSound( s16 *pSamples, u32 nMaxFrames ) {
	if( !m_nChannels ) {
		return 0;
	}

	const size_t nWanted = (size_t)nMaxFrames * m_nChannels;
	while( m_Samples.size() - m_nSamplesUsed < nWanted && _ReadPacket() ) {
	}

	const size_t nGiven = std::min( nWanted, m_Samples.size() - m_nSamplesUsed );
	std::copy_n( m_Samples.begin() + (ptrdiff_t)m_nSamplesUsed, nGiven, pSamples );
	m_nSamplesUsed += nGiven;
	if( m_nSamplesUsed == m_Samples.size() || m_nSamplesUsed > 65536 ) {
		m_Samples.erase( m_Samples.begin(), m_Samples.begin() + (ptrdiff_t)m_nSamplesUsed );
		m_nSamplesUsed = 0;
	}
	return (u32)(nGiven / m_nChannels);
}
