#include "./video_decoder.h"
#include <libavutil/frame.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

int max(int a, int b) {
    return a > b ? a : b;
}

char* lineBuffer = NULL;

void output_ASCII_frame_to_terminal(const AVFrame *pFrameRGB) {
    static const char *ASCII_MAP = " .:-=+*#%%@";
    static const int ASCII_MAP_LEN = 10;

    int width = pFrameRGB->width;
    int height = pFrameRGB->height;
    int linesize = pFrameRGB->linesize[0];
    int channels = linesize / width;
    uint8_t *data = pFrameRGB->data[0];

    int downsample_factor = 1;

    system("clear");
    for (int y = 0; y < height; y += downsample_factor) {
        for (int x = 0; x < width; x += downsample_factor) {
            uint8_t *pixel = data + y * linesize + x * channels;
            int brightness = (pixel[0] + pixel[1] + pixel[2]) / channels;
            int index = (brightness * ASCII_MAP_LEN) / 255;
            printf("%c%c", ASCII_MAP[index], ASCII_MAP[index]);
        }
        printf("\n");
    }
}

void output_RGBframe_to_terminal(const AVFrame *pFrameRGB, int downsample_factor) {
    int width = pFrameRGB->width;
    int height = pFrameRGB->height;
    int linesize = pFrameRGB->linesize[0];
    uint8_t *data = pFrameRGB->data[0];

    // int downsample_factor = 8;
    if (lineBuffer == NULL)
        lineBuffer = malloc(height* (width * 24 + 10));

    // system("clear");
    // nyw: the clear command is slow, use cursor re-placement
    int lineBufferIndex = snprintf(lineBuffer, 24, "\x1b[%d;0H", 0);
    for (int y = 0; y < height; y += downsample_factor) {
        for (int x = 0; x < width; x += downsample_factor) {
            uint8_t *pixel = data + y * linesize + x * 3;
            int len = snprintf(lineBuffer + lineBufferIndex, 24, "\x1b[48;2;%d;%d;%dm  ", pixel[0], pixel[1], pixel[2]);
            if (len > 0) {
                lineBufferIndex += len;
            }
        }
        lineBuffer[lineBufferIndex++] = '\n';
    }
    snprintf(lineBuffer + lineBufferIndex, 5, "\x1b[0m");
    write(STDOUT_FILENO, lineBuffer, lineBufferIndex+5);
    // free(lineBuffer);
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <video_file> <down_sample_factor>\n", argv[0]);
        return -1;
    }

    const char *filename = argv[1];
    const int downsample_factor = atoi(argv[2]);
    VideoDecoder decoder;

    if (decoder_init(&decoder, filename) != 0) {
        fprintf(stderr, "Failed to initialize decoder\n");
        return -1;
    }

    printf("fps: [%lf], total frame: [%d]\n", get_fps(&decoder), get_total_frames(&decoder));
    getchar();

    AVFrame *frame = NULL;

    long int start_time = 0;
    long int end_time = 0;
    long int counter = 0;
    long int delta = 0;
    long int sum = 0;
    while ((frame = decoder_get_frame(&decoder)) != NULL) {
        
        counter += 1;
        start_time = clock();
        output_RGBframe_to_terminal(frame, downsample_factor);
        end_time = clock();

        delta = (end_time - start_time) * 1000000 / CLOCKS_PER_SEC;
        sum += delta;
        usleep(max(1000000 / decoder.fps - delta, 0));
    }
    free(lineBuffer);
    printf("mean get frame time %ld us\n", sum / counter);

    decoder_close(&decoder);

    return 0;
}
