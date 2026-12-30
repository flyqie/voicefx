#pragma once

#include <stddef.h>
#include <stdint.h>

#include "voicefx_version.h"

#if defined(_WIN32) || defined(__CYGWIN__)
# if defined(VOICEFX_SHARED)
#  if defined(VOICEFX_EXPORTS)
#   define VOICEFX_API __declspec(dllexport)
#  else
#   define VOICEFX_API __declspec(dllimport)
#  endif
# else
#  define VOICEFX_API
# endif
#elif defined(VOICEFX_SHARED) && (defined(__GNUC__) || defined(__clang__))
# define VOICEFX_API __attribute__((visibility("default")))
#else
# define VOICEFX_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define VOICEFX_OK 0
#define VOICEFX_ERR_INVALID_ARG (-101)
#define VOICEFX_ERR_NO_MEMORY (-102)
#define VOICEFX_ERR_NOT_SUPPORTED (-103)

#define VOICEFX_DEFAULT_BLOCK_SIZE 1024

typedef struct voicefx_ctx voicefx_ctx;

typedef struct voicefx_effect_info {
    int id;
    const char *name;
    int channels;
    int pad_seconds;
    int is_reverse;
    int is_music;
    const char *bgm;
} voicefx_effect_info;

typedef struct voicefx_options {
    int out_sample_rate;
    int block_size;
    int no_pad;
    int no_bgm;
    const float *bgm_pcm;
    int bgm_frames;
    int bgm_sample_rate;
    const float *ir_pcm;
    int ir_frames;
    int ir_sample_rate;
} voicefx_options;

VOICEFX_API const char *voicefx_version(void);
VOICEFX_API const char *voicefx_error_string(int code);

VOICEFX_API voicefx_ctx *voicefx_create(int out_sample_rate, int block_size);
VOICEFX_API void voicefx_destroy(voicefx_ctx *ctx);

VOICEFX_API int voicefx_set_effect(voicefx_ctx *ctx, int effect_id, int source_sample_rate);
VOICEFX_API int voicefx_set_bgm(voicefx_ctx *ctx, const float *pcm, int frames, int sample_rate);
VOICEFX_API int voicefx_set_ir(const float *pcm, int frames, int sample_rate);
VOICEFX_API int voicefx_reset_ir(void);
VOICEFX_API int voicefx_render(voicefx_ctx *ctx, const float *in, int in_frames, float **out, int *out_frames);
VOICEFX_API int voicefx_process(int effect_id, const float *in, int in_frames, int in_sample_rate,
                const voicefx_options *options, float **out, int *out_frames);
VOICEFX_API void voicefx_free(void *p);

VOICEFX_API int voicefx_effect_count(void);
VOICEFX_API int voicefx_effect_id_at(int index);
VOICEFX_API int voicefx_effect_info_at(int index, voicefx_effect_info *info);
VOICEFX_API const char *voicefx_effect_name(int effect_id);
VOICEFX_API int voicefx_effect_channels(int effect_id);
VOICEFX_API int voicefx_effect_pad_seconds(int effect_id);
VOICEFX_API int voicefx_effect_is_reverse(int effect_id);
VOICEFX_API int voicefx_effect_is_music(int effect_id);
VOICEFX_API const char *voicefx_effect_bgm(int effect_id);

#ifdef __cplusplus
}
#endif
