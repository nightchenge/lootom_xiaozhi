#include <alsa/asoundlib.h>
#include <opus/opus_multistream.h>
#include <stdio.h>
#include <stdlib.h>

#define SAMPLE_RATE 16000
#define CHANNELS 6      // 硬件6通道
#define ACTIVE_CHANNELS 4 // 实际4通道有效
#define FRAME_SIZE 320   // 20ms帧（48000Hz）
#define BITRATE 24000    // 64kbps

int main() {
    // 1. ALSA初始化
    snd_pcm_t *pcm_handle;
    snd_pcm_open(&pcm_handle, "default", SND_PCM_STREAM_CAPTURE, 0);
    snd_pcm_set_params(pcm_handle, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED,
                       CHANNELS, SAMPLE_RATE, 1, 50000);

    // 2. Opus多流编码器初始化
    int error;
    unsigned char mapping[ACTIVE_CHANNELS] = {0, 1, 2, 3}; // 假设CH0-3有效
    OpusMSEncoder *encoder = opus_multistream_encoder_create(
        SAMPLE_RATE, ACTIVE_CHANNELS, 1, ACTIVE_CHANNELS, mapping, OPUS_APPLICATION_AUDIO, &error);

    opus_encoder_ctl(encoder, OPUS_SET_BITRATE(BITRATE));

    // 3. 缓冲区分配
    short pcm_in[FRAME_SIZE * CHANNELS];          // 原始6通道输入
    short pcm_active[FRAME_SIZE * ACTIVE_CHANNELS]; // 提取的4通道有效数据
    unsigned char opus_out[4000];                  // Opus输出缓冲区

    // 4. 录音&编码循环
    FILE *opus_file = fopen("output.opus", "wb");
    while (1) {
        // 从ALSA读取6通道PCM
        snd_pcm_readi(pcm_handle, pcm_in, FRAME_SIZE);

        // 提取有效4通道（示例：CH0-3）
        for (int i = 0; i < FRAME_SIZE; i++) {
            for (int ch = 0; ch < ACTIVE_CHANNELS; ch++) {
                pcm_active[i * ACTIVE_CHANNELS + ch] = pcm_in[i * CHANNELS + mapping[ch]];
            }
        }

        // 编码为Opus
        int len = opus_multistream_encode(encoder, pcm_active, FRAME_SIZE, opus_out, sizeof(opus_out));
        if (len > 0) {
            fwrite(opus_out, 1, len, opus_file);
        }
    }

    // 5. 清理资源
    opus_multistream_encoder_destroy(encoder);
    snd_pcm_close(pcm_handle);
    fclose(opus_file);
    return 0;
}