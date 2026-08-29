// Forward renderer: one GLSL 3.30 program doing normal mapped Blinn-Phong
// with a pool of point lights, emissive surfaces and exponential fog.
// Targets OpenGL 3.3 core, so it runs on anything from a GTX 600 upward.
#ifndef RENDER_H
#define RENDER_H

#include "raylib.h"

#define MAX_SCENE_LIGHTS 3072     // lights in the world
#define MAX_SHADER_LIGHTS 24     // lights uploaded per frame (nearest first)

typedef struct {
    Vector3 pos;
    Vector3 colour;      // linear-ish 0..N
    float   radius;
    float   intensity;
    int     active;
    int     flicker;     // 1 = fire/neon style flicker
} LightSrc;

// ------------------------------------------------------------- mesh builder
typedef struct {
    float         *verts;
    float         *uvs;
    float         *normals;
    float         *tangents;
    unsigned char *colours;
    int            count;      // vertices written
    int            cap;        // vertices allocated
} MeshBuilder;

void mb_init(MeshBuilder *mb, int max_verts);
void mb_free(MeshBuilder *mb);
void mb_quad(MeshBuilder *mb, Vector3 a, Vector3 b, Vector3 c, Vector3 d,
             Vector3 n, Vector3 tangent, float u0, float v0, float u1, float v1, Color col);
// Axis aligned box. uv_scale is world units per texture repeat.
void mb_box(MeshBuilder *mb, Vector3 centre, Vector3 size, float uv_scale, Color col, int skip_bottom);
// Separate horizontal / vertical texture scales, for banners and shopfronts
// that must fit the texture exactly in one axis and tile in the other.
void mb_box_uv(MeshBuilder *mb, Vector3 centre, Vector3 size, float u_scale, float v_scale,
               Color col, int skip_bottom);
// Box rotated about Y - used for props and vehicle parts.
void mb_box_yaw(MeshBuilder *mb, Vector3 centre, Vector3 size, float yaw, float uv_scale, Color col);
Mesh mb_finish(MeshBuilder *mb);      // uploads to the GPU, frees the builder

// A tapered prism occupying y in [-1, 0], radius 0.5 at the top. Limbs and
// torsos built from these read as bodies rather than crates.
Mesh rnd_make_limb(int sides, float bottom_scale);

// Tiling factor applied to texture coordinates for the next draws.
void rnd_set_uv_scale(float u, float v);

// ---------------------------------------------------------------- renderer
void     rnd_init(void);
void     rnd_shutdown(void);
Shader   rnd_shader(void);
Material rnd_material(Texture2D albedo, Texture2D normal, int emissive);

void rnd_clear_lights(void);
int  rnd_add_light(Vector3 pos, Vector3 colour, float radius, float intensity, int flicker);
void rnd_set_light_active(int handle, int active);
void rnd_light_move(int handle, Vector3 pos);
void rnd_upload(Vector3 camera_pos, float time);   // picks nearest lights, sets uniforms
void rnd_set_fog(Vector3 colour, float density);
void rnd_set_ambient(Vector3 colour);
void rnd_set_sun(Vector3 dir, Vector3 colour);
int  rnd_lights_uploaded(void);

// Screen space night sky. Call before BeginMode3D.
void rnd_draw_sky(Camera3D cam, float time);

// --------------------------------------------------------- wet ground + post
// How mirror-like the surface about to be drawn is. Set per material batch.
void rnd_set_wetness(float amount);

// Planar reflection pass: render the city into a mirrored buffer, which the
// ground shader then samples in screen space.
Camera3D rnd_mirror_camera(Camera3D cam);
void rnd_reflect_begin(void);
void rnd_reflect_end(void);

// Bloom, tonemap, vignette, grain. Scene renders into an offscreen buffer.
void rnd_post_init(int w, int h);
void rnd_post_shutdown(void);
void rnd_post_begin(void);
void rnd_post_present(float time);

#endif // RENDER_H
