# Projeto: Castlevania Advance Collection (PSP)
- Alvo: PSP-1000 (32MB RAM), PSP-2000, PSP-3000, PSP Go (ef0:/ e ms0:/) e PPSSPP.
- Toolchain: pspdev (PSPSDK), User Mode (BUILD_PRX = 1), PSP_HEAP_SIZE_KB(20480).
- Vídeo: src/hal_video.h -> `hal_video_render_frame(const uint16_t* gba_framebuffer, int widescreen)` recebe buffer 240x160 RGB555.
- Regra de ouro: Nunca usar alocação dinâmica pesada; manter uso total de RAM abaixo de 22 MB.
