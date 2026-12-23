#include <libdragon.h>

#include "scene.h"
#include "view_sprites.h"

int main(void)
{
    debug_init_usblog();
    debug_init_emulog();
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE);
    dfs_init(DFS_DEFAULT_LOCATION);
    rdpq_init();
    joypad_init();
    view_sprites_init();

    static Scene scene;
    scene_init(&scene);

    while (1) {
        joypad_poll();
        scene_update(&scene, display_get_delta_time());
        rdpq_attach(display_get(), NULL);
        view_sprites_draw(&scene);
        rdpq_detach_show();
    }
}
