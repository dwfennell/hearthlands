#include <libdragon.h>

#define FONT_ID 1

int main(void)
{
    debug_init_usblog();
    debug_init_emulog();
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE);
    rdpq_init();
    joypad_init();
    rdpq_text_register_font(FONT_ID, rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO));

    while (1) {
        joypad_poll();
        joypad_inputs_t in = joypad_get_inputs(JOYPAD_PORT_1);

        rdpq_attach_clear(display_get(), NULL);
        rdpq_text_print(NULL, FONT_ID, 124, 110, "HELLO M64");
        rdpq_text_printf(NULL, FONT_ID, 108, 130, "stick %4d %4d", in.stick_x, in.stick_y);
        rdpq_detach_show();
    }
}
