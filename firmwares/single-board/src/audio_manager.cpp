#include <Arduino.h>
#include <LittleFS.h>
#include <driver/i2s.h>
#include "config.h"

extern SystemConfig sysConfig;

static int16_t *audioBuffer = nullptr;
static size_t audioSampleCount = 0;
TaskHandle_t audioTaskHandle = nullptr;

// Helper untuk mencari chunk "data" di dalam file WAV
static bool findWavDataChunk(File &file, uint32_t &dataSize) {
    if (file.size() < 44) return false;
    file.seek(12); // Lewati header "RIFF" (12 byte)

    char chunkId[4];
    uint32_t chunkSize = 0;

    while (file.available() >= 8) {
        file.readBytes(chunkId, 4);
        file.read((uint8_t *)&chunkSize, 4);

        if (memcmp(chunkId, "data", 4) == 0) {
            dataSize = chunkSize;
            return true;
        }
        // Lompati chunk lain (mis. fmt, LIST, INFO)
        file.seek(file.position() + chunkSize);
    }
    return false;
}

bool audio_init() {
    // 1. Mount LittleFS & Preload WAV ke SRAM
    if (!LittleFS.begin(true)) {
        Serial.println("[AUDIO] Gagal mount LittleFS!");
        return false;
    }

    File wavFile = LittleFS.open(AUDIO_FILE_PATH, "r");
    if (!wavFile) {
        Serial.printf("[AUDIO] File %s tidak ditemukan!\n", AUDIO_FILE_PATH);
        return false;
    }

    uint32_t dataSize = 0;
    if (!findWavDataChunk(wavFile, dataSize) || dataSize == 0) {
        Serial.println("[AUDIO] Format WAV tidak valid!");
        wavFile.close();
        return false;
    }

    audioBuffer = (int16_t *)malloc(dataSize);
    if (!audioBuffer) {
        Serial.println("[AUDIO] Gagal alokasi SRAM untuk audio!");
        wavFile.close();
        return false;
    }

    size_t bytesRead = wavFile.read((uint8_t *)audioBuffer, dataSize);
    wavFile.close();
    audioSampleCount = bytesRead / sizeof(int16_t);
    Serial.printf("[AUDIO] Loaded %u samples (%u bytes) ke SRAM.\n", audioSampleCount, bytesRead);

    // 2. Konfigurasi Driver I2S untuk PCM5102A
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = AUDIO_SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 4,
        .dma_buf_len = 256,
        .use_apll = false,
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0
    };

    i2s_pin_config_t pin_config = {
        .bck_io_num = I2S_BCK,
        .ws_io_num = I2S_LCK,
        .data_out_num = I2S_DIN,
        .data_in_num = I2S_PIN_NO_CHANGE
    };

    if (i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL) != ESP_OK) {
        Serial.println("[AUDIO] Gagal install driver I2S!");
        return false;
    }
    i2s_set_pin(I2S_NUM_0, &pin_config);
    i2s_zero_dma_buffer(I2S_NUM_0);

    return true;
}

void audio_play_start() {
    if (!audioBuffer || audioSampleCount == 0) return;

    const size_t CHUNK_SAMPLES = 256;
    int16_t stereoChunk[CHUNK_SAMPLES * 2]; // L & R
    float vol = constrain(sysConfig.audio_volume, 0, 100) / 100.0f;

    size_t offset = 0;
    while (offset < audioSampleCount) {
        size_t toProcess = min(CHUNK_SAMPLES, audioSampleCount - offset);
        for (size_t i = 0; i < toProcess; i++) {
            int16_t sample = (int16_t)(audioBuffer[offset + i] * vol);
            stereoChunk[i * 2]     = sample; // Left
            stereoChunk[i * 2 + 1] = sample; // Right
        }

        size_t bytesWritten = 0;
        i2s_write(I2S_NUM_0, stereoChunk, toProcess * 2 * sizeof(int16_t), &bytesWritten, portMAX_DELAY);
        offset += toProcess;
    }

    i2s_zero_dma_buffer(I2S_NUM_0);
}

// Task prioritas tinggi yang tidur sampai dibangunkan oleh starter_isr
void TaskAudio(void *pvParameters) {
    audio_init();
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        audio_play_start();
    }
}
