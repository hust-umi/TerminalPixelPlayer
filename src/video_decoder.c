#include "video_decoder.h"

#include <stdio.h>
#include <stdlib.h>

int decoder_init(VideoDecoder *decoder, const char *filename) {
    decoder->pFormatCtx = NULL;
    if (avformat_open_input(&decoder->pFormatCtx, filename, NULL, NULL) != 0) {
        fprintf(stderr, "Could not open input file %s\n", filename);
        return -1;
    }
    fprintf(stdout, "Opened input file %s\n", filename);

    if (avformat_find_stream_info(decoder->pFormatCtx, NULL) < 0) {
        fprintf(stderr, "Could not find stream information\n");
        decoder_close(decoder);
        return -1;
    }

    decoder->videoStreamIndex = -1;
    for (int i = 0; i < decoder->pFormatCtx->nb_streams; i++) {
        if (decoder->pFormatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            decoder->videoStreamIndex = i;
            break;
        }
    }
    if (decoder->videoStreamIndex == -1) {
        fprintf(stderr, "Didn't find a video stream\n");
        decoder_close(decoder);
        return -1;
    }
    fprintf(stdout, "Video stream #%d found\n", decoder->videoStreamIndex);

    AVCodecParameters *codecParameters = decoder->pFormatCtx->streams[decoder->videoStreamIndex]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(codecParameters->codec_id);
    decoder->pCodecCtx = avcodec_alloc_context3(codec);
    if (!decoder->pCodecCtx) {
        fprintf(stderr, "Failed to allocate codec\n");
        decoder_close(decoder);
        return -1;
    }

    if (avcodec_parameters_to_context(decoder->pCodecCtx, codecParameters) < 0) {
        fprintf(stderr, "Failed to copy codec parameters to codec context\n");
        decoder_close(decoder);
        return -1;
    }

    if (avcodec_open2(decoder->pCodecCtx, codec, NULL) < 0) {
        fprintf(stderr, "Failed to open codec\n");
        decoder_close(decoder);
        return -1;
    }

    decoder->sws_ctx = sws_getContext(
        decoder->pCodecCtx->width, decoder->pCodecCtx->height, decoder->pCodecCtx->pix_fmt,
        decoder->pCodecCtx->width, decoder->pCodecCtx->height, AV_PIX_FMT_RGB24,
        SWS_BILINEAR, NULL, NULL, NULL);
    if (!decoder->sws_ctx) {
        fprintf(stderr, "Failed to initialize SWS context\n");
        decoder_close(decoder);
        return -1;
    }

    decoder->pFrame = av_frame_alloc();
    decoder->pFrameRGB = av_frame_alloc();
    if (!decoder->pFrame || !decoder->pFrameRGB) {
        fprintf(stderr, "Failed to allocate frame\n");
        decoder_close(decoder);
        return -1;
    }

    int numBytes = av_image_get_buffer_size(AV_PIX_FMT_RGB24, decoder->pCodecCtx->width, decoder->pCodecCtx->height, 32);
    uint8_t *buffer = (uint8_t *)av_malloc(numBytes * sizeof(uint8_t));
    if (!buffer) {
        fprintf(stderr, "Failed to allocate buffer\n");
        decoder_close(decoder);
        return -1;
    }
    av_image_fill_arrays(decoder->pFrameRGB->data, decoder->pFrameRGB->linesize, buffer, AV_PIX_FMT_RGB24, decoder->pCodecCtx->width, decoder->pCodecCtx->height, 32);

    decoder->packet = av_packet_alloc();
    if (!decoder->packet) {
        fprintf(stderr, "Failed to allocate packet\n");
        decoder_close(decoder);
        return -1;
    }

    decoder->frameIndex = 0;

    AVRational time_base = decoder->pFormatCtx->streams[decoder->videoStreamIndex]->time_base;
    AVRational frame_rate = decoder->pFormatCtx->streams[decoder->videoStreamIndex]->avg_frame_rate;
    decoder->fps = av_q2d(frame_rate);

    int64_t duration = decoder->pFormatCtx->streams[decoder->videoStreamIndex]->duration;
    if (duration != AV_NOPTS_VALUE) {
        int64_t total_frames = (int64_t)((double)duration * decoder->fps * av_q2d(time_base));
        decoder->totalFrames = total_frames;
    } else {
        decoder->totalFrames = 0; // Unknown total frames
    }

    return 0;
}

AVFrame* decoder_get_frame(VideoDecoder *decoder) {
    while (av_read_frame(decoder->pFormatCtx, decoder->packet) >= 0) {
        if (decoder->packet->stream_index == decoder->videoStreamIndex) {
            avcodec_send_packet(decoder->pCodecCtx, decoder->packet);
            if (avcodec_receive_frame(decoder->pCodecCtx, decoder->pFrame) == 0) {
                sws_scale(decoder->sws_ctx, (uint8_t const * const *)decoder->pFrame->data, decoder->pFrame->linesize, 0, decoder->pCodecCtx->height, decoder->pFrameRGB->data, decoder->pFrameRGB->linesize);
                decoder->pFrameRGB->width = decoder->pCodecCtx->width;
                decoder->pFrameRGB->height = decoder->pCodecCtx->height;
                av_packet_unref(decoder->packet);
                decoder->frameIndex++;
                return decoder->pFrameRGB;
            }
        }
        av_packet_unref(decoder->packet);
    }
    return NULL; // No more frames or an error occurred
    while (av_read_frame(decoder->pFormatCtx, decoder->packet) >= 0) {
        if (decoder->packet->stream_index == decoder->videoStreamIndex) {
            int send_result = avcodec_send_packet(decoder->pCodecCtx, decoder->packet);
            if (send_result < 0) {
                fprintf(stderr, "Error sending a packet for decoding\n");
            } else {
                while (avcodec_receive_frame(decoder->pCodecCtx, decoder->pFrame) == 0) {

                    sws_scale(decoder->sws_ctx, (uint8_t const * const *)decoder->pFrame->data, 
                            decoder->pFrame->linesize, 0, decoder->pCodecCtx->height, 
                            decoder->pFrameRGB->data, decoder->pFrameRGB->linesize);
                    decoder->pFrameRGB->width = decoder->pCodecCtx->width;
                    decoder->pFrameRGB->height = decoder->pCodecCtx->height;

                    decoder->frameIndex++;
                    return decoder->pFrameRGB;
                }
            }
        }
        av_packet_unref(decoder->packet);
    }
    return NULL; // No more frames or an error occurred
}

void decoder_close(VideoDecoder *decoder) {
    if (decoder->sws_ctx) sws_freeContext(decoder->sws_ctx);
    if (decoder->pFrame) av_frame_free(&decoder->pFrame);
    if (decoder->pFrameRGB) {
        av_freep(&decoder->pFrameRGB->data[0]); // Free the buffer allocated with av_malloc
        av_frame_free(&decoder->pFrameRGB);
    }
    if (decoder->pCodecCtx) avcodec_free_context(&(decoder->pCodecCtx));
    if (decoder->pFormatCtx) avformat_close_input(&decoder->pFormatCtx);
    if (decoder->packet) av_packet_free(&decoder->packet);
}

double get_fps(VideoDecoder *decoder) {
    return decoder->fps;
}

int get_frame_index(VideoDecoder *decoder) {
    return decoder->frameIndex;
}

int get_total_frames(VideoDecoder *decoder) {
    return decoder->totalFrames;
}
