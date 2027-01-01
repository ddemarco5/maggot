/* Run by CMake to see if the FFmpeg it found can play the game's movies. See CMakeLists.txt. */
#include <stdio.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>

static int missing = 0;

static void need(const char *name, const void *found) {
	if(!found) printf("%s%s", missing++ ? ", " : "", name);
}

int main(void) {
	need("the bink demuxer (libavformat)", av_find_input_format("bink"));
	need("the bink decoder (libavcodec)", avcodec_find_decoder(AV_CODEC_ID_BINKVIDEO));
	need("the binkaudio_dct decoder (libavcodec)", avcodec_find_decoder(AV_CODEC_ID_BINKAUDIO_DCT));
	return missing;
}
