#pragma once

namespace aurora::gfx::postfx {
bool enabled();
}

extern "C" int aurora_fh_remaster_enabled(void);
extern "C" void aurora_fh_postfx_scene(void);
extern "C" void aurora_fh_postfx_scene_sun(float x, float y, float z, int valid);
