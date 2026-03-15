#ifndef __VIDEO_DECODER_HEADER__
#define __VIDEO_DECODER_HEADER__

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
#include <libavutil/frame.h>

typedef struct VideoDecoder {
    AVFormatContext *pFormatCtx;
    AVCodecContext *pCodecCtx;
    struct SwsContext *sws_ctx;
    int videoStreamIndex;
    AVFrame *pFrameRGB;
    AVPacket *packet;
    AVFrame *pFrame;
    int frameIndex;
    double fps;
    int totalFrames;
} VideoDecoder;

int decoder_init(VideoDecoder *decoder, const char *filename);
AVFrame* decoder_get_frame(VideoDecoder *decoder);
void decoder_close(VideoDecoder *decoder);
double get_fps(VideoDecoder *decoder);
int get_frame_index(VideoDecoder *decoder);
int get_total_frames(VideoDecoder *decoder);

#endif // !__VIDEO_DECODER_HEADER__