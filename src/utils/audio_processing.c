#include "audio_processing.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_audio.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

void audio_callback(void* userdata, Uint8* stream, int len)
{
    UserData* ud = (UserData*)userdata;

    // हमेशा संपूर्ण अनुरोधित स्ट्रीम भरें; सुरक्षा के लिए zero
    SDL_memset(stream, 0, len);

    if (ud->position == 0 || ud->length == 0)
        return;

    int to_copy = len;
    if (to_copy > (int)ud->length) to_copy = (int)ud->length;

    // प्रतिलिपि उपलब्ध bytes
    SDL_memcpy(stream, ud->position, to_copy);

    // अग्रिम स्रोत
    ud->position += to_copy;
    ud->length   -= to_copy;

    // कॉपी किए गए PCM16 नमूनों को हमारे रिंग बफर में सटीक रूप से डालें
    int sample_count = to_copy / (int)sizeof(int16_t);
    int16_t* input = (int16_t*)stream;
    for (int i = 0; i < sample_count; i++)
    {
        ud->buffer[ud->idx] = input[i];
        ud->idx++;
        ud->idx %= BUFFER_SIZE;
    }
}

int load_file(char* file_path, UserData* ud, AudioData* ad)
{
    ad->buffer = NULL;
    ad->length = 0;
    ad->buffer_from_loadwav = 0;

    if (SDL_LoadWAV(file_path, &(ad->spec), &(ad->buffer), &(ad->length)) == NULL) {
        printf("Could not load the file provided.\n%s\n", SDL_GetError());
        return 1;
    }
    ad->buffer_from_loadwav = 1;

    SDL_AudioSpec desired;
    SDL_zero(desired);
    desired.freq = ad->spec.freq;      // मूल नमूना दर रखें
    desired.format = AUDIO_S16SYS;     // बल 16-bit PCM
    desired.channels = 1;              // बल mono
    desired.samples = ad->spec.samples;
    desired.callback = audio_callback;
    desired.userdata = ud;

    // किसी भी WAV प्रारूप को हमारे इच्छित प्रारूप में परिवर्तित करें यदि आवश्यक हो
    SDL_AudioCVT cvt;
    if (SDL_BuildAudioCVT(&cvt,
                          ad->spec.format, ad->spec.channels, ad->spec.freq,
                          desired.format, desired.channels, desired.freq) < 0) {
        printf("Failed to build audio converter: %s\n", SDL_GetError());
        if (ad->buffer_from_loadwav && ad->buffer)
            SDL_FreeWAV(ad->buffer);
        return 1;
    }

    if (cvt.needed) {
        cvt.len = ad->length;
        cvt.buf = (Uint8*)SDL_malloc(cvt.len * cvt.len_mult);
        if (!cvt.buf) {
            printf("Audio conversion allocation failed.\n");
            if (ad->buffer_from_loadwav && ad->buffer)
                SDL_FreeWAV(ad->buffer);
            return 1;
        }
        SDL_memcpy(cvt.buf, ad->buffer, ad->length);
        if (ad->buffer_from_loadwav) {
            SDL_FreeWAV(ad->buffer);
            ad->buffer = NULL;
        }

        if (SDL_ConvertAudio(&cvt) < 0) {
            printf("Audio conversion failed: %s\n", SDL_GetError());
            SDL_free(cvt.buf);
            return 1;
        }

        ad->buffer = cvt.buf;
        ad->length = cvt.len_cvt;
        ad->buffer_from_loadwav = 0; // अब SDL_malloc के स्वामित्व में
    }

    ad->spec = desired;
    ud->position = ad->buffer;
    ud->length = ad->length;

    if (SDL_OpenAudio(&(ad->spec), NULL) != 0) {
        printf("SDL_OpenAudio failed: %s\n", SDL_GetError());
        if (ad->buffer) {
            if (ad->buffer_from_loadwav)
                SDL_FreeWAV(ad->buffer);
            else
                SDL_free(ad->buffer);
        }
        ad->buffer = NULL;
        ad->length = 0;
        return 1;
    }

    return 0;
}

int copy_audio_buffer(struct userdata* ud, int16_t* temp_samples)
{
    // रिंग बफ़र कॉपी करते समय ऑडियो कॉलबैक के साथ RACE CONDITIONS से बचें
    SDL_LockAudio();
    int start_index = (ud->idx - SAMPLE_SIZE + BUFFER_SIZE) % BUFFER_SIZE;
    if (start_index + SAMPLE_SIZE < BUFFER_SIZE)
        memcpy(temp_samples, &(ud->buffer)[start_index], SAMPLE_SIZE * sizeof(int16_t));
    else
    {
        int first_half = BUFFER_SIZE - start_index;
        memcpy(temp_samples, &(ud->buffer)[start_index], first_half * sizeof(int16_t));
        memcpy(&temp_samples[first_half], ud->buffer, (SAMPLE_SIZE - first_half) * sizeof(int16_t));
    }
    SDL_UnlockAudio();

    return 0;
}

int create_samples(float* smoothed_samples, float* input_samples, int16_t* temp_samples)
{
    // RECTANGLE_COUNT को [1, SAMPLE_SIZE] पर क्लैम्प करते समय, avg >= 1
    const int avg = SAMPLE_SIZE / RECTANGLE_COUNT;
    for (int i = 0; i < RECTANGLE_COUNT; i++) 
    {
        float sum = 0.0f;
        for (int j = 0; j < avg; j++) 
        {
            int sample = temp_samples[i * avg + j];
            sum += fabsf(sample / 32768.0f);
        }
        input_samples[i] = sum / (float)avg;

        smoothed_samples[i] = smoothed_samples[i] + SMOOTHING_FACTOR * (input_samples[i] - smoothed_samples[i]);
    }

    return 0;
}
