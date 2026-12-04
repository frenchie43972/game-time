/*
 * Minimal libretro core for tests.
 *
 * Video: a 4x2 XRGB8888 frame. Every pixel is the frame counter (low byte),
 *        or pure green (0x00ff00) while joypad B on port 0 is held.
 * Audio: 800 silent stereo frames per run (48 kHz / 60 fps).
 * State: the 8-byte frame counter.
 * SRAM:  16 bytes; byte 0 holds the low byte of the frame counter.
 * Options: declares "dummy_speed" with values "normal|fast".
 * System RAM: 64 bytes; byte 0 holds the low byte of the frame counter, byte 1
 *        starts at 3 ("lives") and is otherwise left alone.
 * Cheats: retro_cheat_set calls are logged as "index:enabled:code;" and can be
 *        read with dummy_cheat_log(); retro_cheat_reset clears the log.
 */
#include <libretro.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static retro_environment_t env_cb;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_batch_cb;
static retro_input_poll_t input_poll_cb;
static retro_input_state_t input_state_cb;

/* Like Mesen, insist on libretro's call order: set_environment, retro_init,
 * then the other callbacks. A frontend that gets this wrong can't load games. */
static int init_called;
static int callbacks_before_init;
#define NOTE_CALLBACK() do { if (!init_called) callbacks_before_init = 1; } while (0)

static uint64_t frame_count;
static uint8_t sram[16];
static uint8_t system_ram[64];
static char cheat_log[1024];
static uint32_t pixels[4 * 2];
static int16_t silence[800 * 2];

void retro_set_environment(retro_environment_t cb) { env_cb = cb; }
void retro_set_video_refresh(retro_video_refresh_t cb) { NOTE_CALLBACK(); video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { NOTE_CALLBACK(); (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { NOTE_CALLBACK(); audio_batch_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { NOTE_CALLBACK(); input_poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { NOTE_CALLBACK(); input_state_cb = cb; }

void retro_init(void)
{
    init_called = 1;
    frame_count = 0;
    memset(sram, 0, sizeof(sram));
    memset(system_ram, 0, sizeof(system_ram));
    system_ram[1] = 3;
    cheat_log[0] = 0;
}

void retro_deinit(void)
{
    init_called = 0;
    callbacks_before_init = 0;
}
unsigned retro_api_version(void) { return RETRO_API_VERSION; }

void retro_get_system_info(struct retro_system_info *info)
{
    memset(info, 0, sizeof(*info));
    info->library_name = "Dummy Core";
    info->library_version = "1.2.3";
    info->valid_extensions = "NES|fds|unf";
    info->need_fullpath = true;
    info->block_extract = false;
}

void retro_get_system_av_info(struct retro_system_av_info *info)
{
    memset(info, 0, sizeof(*info));
    info->geometry.base_width = 4;
    info->geometry.base_height = 2;
    info->geometry.max_width = 4;
    info->geometry.max_height = 2;
    info->geometry.aspect_ratio = 2.0f;
    info->timing.fps = 60.0;
    info->timing.sample_rate = 48000.0;
}

void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port; (void)device; }
void retro_reset(void) { frame_count = 0; }

#ifndef DUMMY_OMIT_RUN
void retro_run(void)
{
    int i;
    uint32_t color;
    input_poll_cb();
    frame_count++;
    color = input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B)
                ? 0x00ff00u
                : (uint32_t)(frame_count & 0xffu);
    for (i = 0; i < 8; ++i)
        pixels[i] = color;
    video_cb(pixels, 4, 2, 4 * sizeof(uint32_t));
    audio_batch_cb(silence, 800);
    sram[0] = (uint8_t)frame_count;
    system_ram[0] = (uint8_t)frame_count;
}
#endif

size_t retro_serialize_size(void) { return sizeof(frame_count); }

bool retro_serialize(void *data, size_t size)
{
    if (size < sizeof(frame_count))
        return false;
    memcpy(data, &frame_count, sizeof(frame_count));
    return true;
}

bool retro_unserialize(const void *data, size_t size)
{
    if (size < sizeof(frame_count))
        return false;
    memcpy(&frame_count, data, sizeof(frame_count));
    return true;
}

void retro_cheat_reset(void) { cheat_log[0] = 0; }

void retro_cheat_set(unsigned index, bool enabled, const char *code)
{
    char entry[256];
    snprintf(entry, sizeof(entry), "%u:%d:%s;", index, enabled ? 1 : 0, code ? code : "");
    size_t used = strlen(cheat_log);
    size_t len = strlen(entry);
    if (used + len < sizeof(cheat_log))
        memcpy(cheat_log + used, entry, len + 1);
}

RETRO_API const char *dummy_cheat_log(void) { return cheat_log; }

bool retro_load_game(const struct retro_game_info *game)
{
    enum retro_pixel_format format = RETRO_PIXEL_FORMAT_XRGB8888;
    struct retro_variable vars[] = {
        {"dummy_speed", "Speed; normal|fast"},
        {NULL, NULL},
    };
    if (!game || !game->path || callbacks_before_init)
        return false;
    if (!env_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format))
        return false;
    env_cb(RETRO_ENVIRONMENT_SET_VARIABLES, vars);
    /* Real cores (Genesis Plus GX) clear the disk interface with NULL for cartridges. */
    env_cb(RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE, NULL);
    env_cb(RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE, NULL);
    return true;
}

bool retro_load_game_special(unsigned type, const struct retro_game_info *info, size_t num)
{
    (void)type; (void)info; (void)num;
    return false;
}

void retro_unload_game(void) {}
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }

void *retro_get_memory_data(unsigned id)
{
    return id == RETRO_MEMORY_SAVE_RAM ? (void *)sram : id == RETRO_MEMORY_SYSTEM_RAM ? (void *)system_ram : NULL;
}

size_t retro_get_memory_size(unsigned id)
{
    return id == RETRO_MEMORY_SAVE_RAM ? sizeof(sram) : id == RETRO_MEMORY_SYSTEM_RAM ? sizeof(system_ram) : 0;
}
