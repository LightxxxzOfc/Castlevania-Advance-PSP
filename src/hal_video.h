#ifndef HAL_VIDEO_H
#define HAL_VIDEO_H

#include <stdint.h>

#define GBA_WIDTH  240
#define GBA_HEIGHT 160

void hal_video_init(void);
void hal_video_shutdown(void);
void hal_video_free_title(void);
void hal_video_render_frame(const uint16_t* gba_framebuffer, int widescreen);
void hal_video_render_pause_prompt(int selected_yes);
void hal_video_render_warning(float alpha);
void hal_video_render_fan_disclaimer(float alpha);
void hal_video_render_title(int timer);
void hal_video_render_menu(int selected_game, float slide_offset, int widescreen, const char* status_msg);
void hal_video_draw_gadget(int soul_type, int unlocked, const char* drop_name);
void hal_video_draw_achievement(const char* title, const char* desc);
void hal_video_reset_overlays(void);
void hal_video_render_trophies(int game, int selected);

#endif
