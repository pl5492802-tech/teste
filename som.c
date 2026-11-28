#include <stdint.h>
#include "som.h"
#include "xsdk/audio.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"

static HANDLE alimentador;

/* thread propria: enche um quadro cada vez que o console libera espaco */
static uint32_t alimentar(void *contexto)
{
    (void)contexto;
    static float mono[XSDK_AUDIO_FRAME_SAMPLES];
    for (;;) {
        float *quadro;
        NTSTATUS st = xsdk_audio_next_frame(100, &quadro);
        if (st == STATUS_IO_TIMEOUT) continue;
        if (st != STATUS_SUCCESS) return 0;          /* audio fechado */
        som_misturar(mono, XSDK_AUDIO_FRAME_SAMPLES);
        for (int c = 0; c < XSDK_AUDIO_CHANNELS; c++) {
            int frente = c == XSDK_AUDIO_FRONT_LEFT || c == XSDK_AUDIO_FRONT_RIGHT;
            for (int i = 0; i < XSDK_AUDIO_FRAME_SAMPLES; i++)
                quadro[c * XSDK_AUDIO_FRAME_SAMPLES + i] = frente ? mono[i] : 0.0f;
        }
        xsdk_audio_queue_frame();
    }
}

void som_abrir(void)
{
    sintese_criar();
    if (!NT_SUCCESS(xsdk_audio_open(0))) {
        xsdk_log_write("som: nao abriu o audio");
        return;
    }
    /* no hardware thread 4, longe do laco do jogo */
    if (!NT_SUCCESS(xsdk_thread_create_on(&alimentador, 64 * 1024, alimentar, 0, 4))) {
        xsdk_log_write("som: nao criou a thread");
        alimentador = 0;
        (void)xsdk_audio_close();
    }
}

void som_fechar(void)
{
    if (!alimentador) return;
    (void)xsdk_audio_close();
    const int64_t limite = -50000000;                /* 5 segundos */
    (void)NtWaitForSingleObjectEx(alimentador, USER_MODE, 0, &limite);
    (void)NtClose(alimentador);
    alimentador = 0;
}
