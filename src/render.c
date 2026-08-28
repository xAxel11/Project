#include "render.h"
#include "mathx.h"
#include "rlgl.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// ============================================================== mesh builder

void mb_init(MeshBuilder *mb, int max_verts)
{
    memset(mb, 0, sizeof(*mb));
    mb->cap = max_verts;
    mb->verts    = (float *)malloc(sizeof(float) * 3 * (size_t)max_verts);
    mb->uvs      = (float *)malloc(sizeof(float) * 2 * (size_t)max_verts);
    mb->normals  = (float *)malloc(sizeof(float) * 3 * (size_t)max_verts);
    mb->tangents = (float *)malloc(sizeof(float) * 4 * (size_t)max_verts);
    mb->colours  = (unsigned char *)malloc(4 * (size_t)max_verts);
}

void mb_free(MeshBuilder *mb)
{
    free(mb->verts); free(mb->uvs); free(mb->normals); free(mb->tangents); free(mb->colours);
    memset(mb, 0, sizeof(*mb));
}

static void mb_vertex(MeshBuilder *mb, Vector3 p, Vector3 n, Vector3 t, float u, float v, Color c)
{
    if (mb->count >= mb->cap) return;
    int i = mb->count++;
    mb->verts[i * 3 + 0] = p.x; mb->verts[i * 3 + 1] = p.y; mb->verts[i * 3 + 2] = p.z;
    mb->normals[i * 3 + 0] = n.x; mb->normals[i * 3 + 1] = n.y; mb->normals[i * 3 + 2] = n.z;
    mb->tangents[i * 4 + 0] = t.x; mb->tangents[i * 4 + 1] = t.y;
    mb->tangents[i * 4 + 2] = t.z; mb->tangents[i * 4 + 3] = 1.0f;
    mb->uvs[i * 2 + 0] = u; mb->uvs[i * 2 + 1] = v;
    mb->colours[i * 4 + 0] = c.r; mb->colours[i * 4 + 1] = c.g;
    mb->colours[i * 4 + 2] = c.b; mb->colours[i * 4 + 3] = c.a;
}

void mb_quad(MeshBuilder *mb, Vector3 a, Vector3 b, Vector3 c, Vector3 d,
             Vector3 n, Vector3 tangent, float u0, float v0, float u1, float v1, Color col)
{
    mb_vertex(mb, a, n, tangent, u0, v0, col);
    mb_vertex(mb, b, n, tangent, u0, v1, col);
    mb_vertex(mb, c, n, tangent, u1, v1, col);

    mb_vertex(mb, a, n, tangent, u0, v0, col);
    mb_vertex(mb, c, n, tangent, u1, v1, col);
    mb_vertex(mb, d, n, tangent, u1, v0, col);
}

void mb_box(MeshBuilder *mb, Vector3 centre, Vector3 size, float uv_scale, Color col, int skip_bottom)
{
    float hx = size.x * 0.5f, hy = size.y * 0.5f, hz = size.z * 0.5f;
    float x0 = centre.x - hx, x1 = centre.x + hx;
    float y0 = centre.y - hy, y1 = centre.y + hy;
    float z0 = centre.z - hz, z1 = centre.z + hz;
    float s = (uv_scale > 0.0001f) ? 1.0f / uv_scale : 1.0f;

    // +Z and -Z
    mb_quad(mb, v3(x0,y0,z1), v3(x0,y1,z1), v3(x1,y1,z1), v3(x1,y0,z1),
            v3(0,0,1), v3(1,0,0), 0, 0, size.x * s, size.y * s, col);
    mb_quad(mb, v3(x1,y0,z0), v3(x1,y1,z0), v3(x0,y1,z0), v3(x0,y0,z0),
            v3(0,0,-1), v3(-1,0,0), 0, 0, size.x * s, size.y * s, col);
    // +X and -X
    mb_quad(mb, v3(x1,y0,z1), v3(x1,y1,z1), v3(x1,y1,z0), v3(x1,y0,z0),
            v3(1,0,0), v3(0,0,-1), 0, 0, size.z * s, size.y * s, col);
    mb_quad(mb, v3(x0,y0,z0), v3(x0,y1,z0), v3(x0,y1,z1), v3(x0,y0,z1),
            v3(-1,0,0), v3(0,0,1), 0, 0, size.z * s, size.y * s, col);
    // top
    mb_quad(mb, v3(x0,y1,z1), v3(x0,y1,z0), v3(x1,y1,z0), v3(x1,y1,z1),
            v3(0,1,0), v3(1,0,0), 0, 0, size.x * s, size.z * s, col);
    if (!skip_bottom)
        mb_quad(mb, v3(x0,y0,z0), v3(x0,y0,z1), v3(x1,y0,z1), v3(x1,y0,z0),
                v3(0,-1,0), v3(1,0,0), 0, 0, size.x * s, size.z * s, col);
}

void mb_box_yaw(MeshBuilder *mb, Vector3 centre, Vector3 size, float yaw, float uv_scale, Color col)
{
    float c = cosf(yaw), s = sinf(yaw);
    float hx = size.x * 0.5f, hy = size.y * 0.5f, hz = size.z * 0.5f;
    float us = (uv_scale > 0.0001f) ? 1.0f / uv_scale : 1.0f;

    // corners in local space, rotated about Y
    Vector3 corner[8];
    int k = 0;
    for (int iy = 0; iy < 2; iy++)
        for (int iz = 0; iz < 2; iz++)
            for (int ix = 0; ix < 2; ix++) {
                float lx = ix ? hx : -hx, ly = iy ? hy : -hy, lz = iz ? hz : -hz;
                corner[k++] = v3(centre.x + lx * c + lz * s, centre.y + ly, centre.z - lx * s + lz * c);
            }
    // index helper: bit0 = x, bit1 = z, bit2 = y
    #define C(ix,iz,iy) corner[(iy)*4 + (iz)*2 + (ix)]
    Vector3 fwd   = v3(s, 0, c);      // local +z
    Vector3 right = v3(c, 0, -s);     // local +x

    mb_quad(mb, C(0,1,0), C(0,1,1), C(1,1,1), C(1,1,0), fwd, right, 0,0, size.x*us, size.y*us, col);
    mb_quad(mb, C(1,0,0), C(1,0,1), C(0,0,1), C(0,0,0), Vector3Negate(fwd), Vector3Negate(right), 0,0, size.x*us, size.y*us, col);
    mb_quad(mb, C(1,1,0), C(1,1,1), C(1,0,1), C(1,0,0), right, Vector3Negate(fwd), 0,0, size.z*us, size.y*us, col);
    mb_quad(mb, C(0,0,0), C(0,0,1), C(0,1,1), C(0,1,0), Vector3Negate(right), fwd, 0,0, size.z*us, size.y*us, col);
    mb_quad(mb, C(0,1,1), C(0,0,1), C(1,0,1), C(1,1,1), v3(0,1,0), right, 0,0, size.x*us, size.z*us, col);
    mb_quad(mb, C(0,0,0), C(0,1,0), C(1,1,0), C(1,0,0), v3(0,-1,0), right, 0,0, size.x*us, size.z*us, col);
    #undef C
}

Mesh mb_finish(MeshBuilder *mb)
{
    Mesh m = { 0 };
    m.vertexCount = mb->count;
    m.triangleCount = mb->count / 3;

    m.vertices  = (float *)malloc(sizeof(float) * 3 * (size_t)mb->count);
    m.texcoords = (float *)malloc(sizeof(float) * 2 * (size_t)mb->count);
    m.normals   = (float *)malloc(sizeof(float) * 3 * (size_t)mb->count);
    m.tangents  = (float *)malloc(sizeof(float) * 4 * (size_t)mb->count);
    m.colors    = (unsigned char *)malloc(4 * (size_t)mb->count);

    memcpy(m.vertices,  mb->verts,    sizeof(float) * 3 * (size_t)mb->count);
    memcpy(m.texcoords, mb->uvs,      sizeof(float) * 2 * (size_t)mb->count);
    memcpy(m.normals,   mb->normals,  sizeof(float) * 3 * (size_t)mb->count);
    memcpy(m.tangents,  mb->tangents, sizeof(float) * 4 * (size_t)mb->count);
    memcpy(m.colors,    mb->colours,  4 * (size_t)mb->count);

    UploadMesh(&m, false);
    mb_free(mb);
    return m;
}

// =================================================================== shaders

static const char *kVertexShader =
"#version 330\n"
"in vec3 vertexPosition;\n"
"in vec2 vertexTexCoord;\n"
"in vec3 vertexNormal;\n"
"in vec4 vertexColor;\n"
"in vec4 vertexTangent;\n"
"uniform mat4 mvp;\n"
"uniform mat4 matModel;\n"
"uniform mat4 matNormal;\n"
"out vec3 fragPosition;\n"
"out vec2 fragTexCoord;\n"
"out vec4 fragColor;\n"
"out mat3 fragTBN;\n"
"void main()\n"
"{\n"
"    fragPosition = vec3(matModel * vec4(vertexPosition, 1.0));\n"
"    fragTexCoord = vertexTexCoord;\n"
"    fragColor = vertexColor;\n"
"    vec3 N = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));\n"
"    vec3 T = normalize(vec3(matNormal * vec4(vertexTangent.xyz, 0.0)));\n"
"    T = normalize(T - dot(T, N) * N);\n"
"    vec3 B = cross(N, T) * (vertexTangent.w < 0.0 ? -1.0 : 1.0);\n"
"    fragTBN = mat3(T, B, N);\n"
"    gl_Position = mvp * vec4(vertexPosition, 1.0);\n"
"}\n";

static const char *kFragmentShader =
"#version 330\n"
"#define MAX_LIGHTS 24\n"
"in vec3 fragPosition;\n"
"in vec2 fragTexCoord;\n"
"in vec4 fragColor;\n"
"in mat3 fragTBN;\n"
"out vec4 finalColor;\n"
"uniform sampler2D texture0;\n"      // albedo, alpha = emissive mask
"uniform sampler2D texture2;\n"      // normal, alpha = specular
"uniform vec4 colDiffuse;\n"
"uniform vec3 viewPos;\n"
"uniform int  lightCount;\n"
"uniform vec3 lightPos[MAX_LIGHTS];\n"
"uniform vec3 lightColour[MAX_LIGHTS];\n"
"uniform vec2 lightParam[MAX_LIGHTS];\n"   // x = radius, y = intensity
"uniform vec3 ambientColour;\n"
"uniform vec3 sunDir;\n"
"uniform vec3 sunColour;\n"
"uniform vec3 fogColour;\n"
"uniform float fogDensity;\n"
"uniform float emissiveBoost;\n"
"uniform float gameTime;\n"
"void main()\n"
"{\n"
"    vec4 albedoTex = texture(texture0, fragTexCoord);\n"
"    vec4 normalTex = texture(texture2, fragTexCoord);\n"
"    vec3 albedo = albedoTex.rgb * fragColor.rgb * colDiffuse.rgb;\n"
"    float specStrength = normalTex.a;\n"
"    vec3 n = normalTex.rgb * 2.0 - 1.0;\n"
"    vec3 N = normalize(fragTBN * n);\n"
"    vec3 V = normalize(viewPos - fragPosition);\n"
"\n"
"    vec3 lit = albedo * ambientColour;\n"
"    float sunNdotL = max(dot(N, -normalize(sunDir)), 0.0);\n"
"    lit += albedo * sunColour * sunNdotL;\n"
"\n"
"    for (int i = 0; i < lightCount; i++)\n"
"    {\n"
"        vec3 toLight = lightPos[i] - fragPosition;\n"
"        float dist = length(toLight);\n"
"        float radius = lightParam[i].x;\n"
"        if (dist > radius) continue;\n"
"        vec3 L = toLight / max(dist, 0.0001);\n"
"        float falloff = clamp(1.0 - dist / radius, 0.0, 1.0);\n"
"        falloff *= falloff;\n"
"        float ndl = max(dot(N, L), 0.0);\n"
"        vec3 H = normalize(L + V);\n"
"        float spec = pow(max(dot(N, H), 0.0), 48.0) * specStrength * 2.2;\n"
"        lit += (albedo * ndl + vec3(spec)) * lightColour[i] * falloff * lightParam[i].y;\n"
"    }\n"
"\n"
"    // emissive: lit windows and neon burn through the night\n"
"    lit += albedo * albedoTex.a * emissiveBoost;\n"
"\n"
"    float dist = length(viewPos - fragPosition);\n"
"    float fog = 1.0 - exp(-dist * fogDensity);\n"
"    fog = clamp(fog, 0.0, 1.0);\n"
"    vec3 colour = mix(lit, fogColour, fog);\n"
"\n"
"    // filmic-ish shoulder so the neon does not clip to flat white\n"
"    colour = colour / (colour + vec3(0.85));\n"
"    colour = pow(colour, vec3(1.0 / 1.35));\n"
"    finalColor = vec4(colour, 1.0);\n"
"}\n";

// ================================================================= renderer

static Shader    g_shader;
static LightSrc  g_lights[MAX_SCENE_LIGHTS];
static int       g_light_count;
static int       g_uploaded;

static int u_viewPos, u_lightCount, u_lightPos, u_lightColour, u_lightParam;
static int u_ambient, u_sunDir, u_sunColour, u_fogColour, u_fogDensity, u_emissive, u_time;

static Vector3 g_fog = { 0.055f, 0.060f, 0.090f };
static float   g_fog_density = 0.0085f;
static Vector3 g_ambient = { 0.10f, 0.11f, 0.15f };
static Vector3 g_sun_dir = { -0.35f, -0.86f, -0.37f };
static Vector3 g_sun_colour = { 0.10f, 0.12f, 0.19f };

void rnd_init(void)
{
    g_shader = LoadShaderFromMemory(kVertexShader, kFragmentShader);

    g_shader.locs[SHADER_LOC_MAP_DIFFUSE]  = GetShaderLocation(g_shader, "texture0");
    g_shader.locs[SHADER_LOC_MAP_NORMAL]   = GetShaderLocation(g_shader, "texture2");
    g_shader.locs[SHADER_LOC_COLOR_DIFFUSE]= GetShaderLocation(g_shader, "colDiffuse");
    g_shader.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(g_shader, "matModel");
    g_shader.locs[SHADER_LOC_MATRIX_NORMAL]= GetShaderLocation(g_shader, "matNormal");
    g_shader.locs[SHADER_LOC_VERTEX_TANGENT] = GetShaderLocationAttrib(g_shader, "vertexTangent");

    u_viewPos     = GetShaderLocation(g_shader, "viewPos");
    u_lightCount  = GetShaderLocation(g_shader, "lightCount");
    u_lightPos    = GetShaderLocation(g_shader, "lightPos");
    u_lightColour = GetShaderLocation(g_shader, "lightColour");
    u_lightParam  = GetShaderLocation(g_shader, "lightParam");
    u_ambient     = GetShaderLocation(g_shader, "ambientColour");
    u_sunDir      = GetShaderLocation(g_shader, "sunDir");
    u_sunColour   = GetShaderLocation(g_shader, "sunColour");
    u_fogColour   = GetShaderLocation(g_shader, "fogColour");
    u_fogDensity  = GetShaderLocation(g_shader, "fogDensity");
    u_emissive    = GetShaderLocation(g_shader, "emissiveBoost");
    u_time        = GetShaderLocation(g_shader, "gameTime");

    g_light_count = 0;
}

void rnd_shutdown(void){ UnloadShader(g_shader); }
Shader rnd_shader(void){ return g_shader; }
int rnd_lights_uploaded(void){ return g_uploaded; }

Material rnd_material(Texture2D albedo, Texture2D normal, int emissive)
{
    Material m = LoadMaterialDefault();
    m.shader = g_shader;
    m.maps[MATERIAL_MAP_DIFFUSE].texture = albedo;
    m.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    m.maps[MATERIAL_MAP_NORMAL].texture = normal;
    (void)emissive;
    return m;
}

void rnd_clear_lights(void){ g_light_count = 0; }

int rnd_add_light(Vector3 pos, Vector3 colour, float radius, float intensity, int flicker)
{
    if (g_light_count >= MAX_SCENE_LIGHTS) return -1;
    LightSrc *l = &g_lights[g_light_count];
    l->pos = pos; l->colour = colour; l->radius = radius;
    l->intensity = intensity; l->active = 1; l->flicker = flicker;
    return g_light_count++;
}

void rnd_set_light_active(int handle, int active)
{
    if (handle >= 0 && handle < g_light_count) g_lights[handle].active = active;
}

void rnd_light_move(int handle, Vector3 pos)
{
    if (handle >= 0 && handle < g_light_count) g_lights[handle].pos = pos;
}

void rnd_set_fog(Vector3 colour, float density){ g_fog = colour; g_fog_density = density; }
void rnd_set_ambient(Vector3 colour){ g_ambient = colour; }
void rnd_set_sun(Vector3 dir, Vector3 colour){ g_sun_dir = dir; g_sun_colour = colour; }

// Pick the nearest active lights to the camera and push them to the GPU.
void rnd_upload(Vector3 camera_pos, float time)
{
    int   idx[MAX_SHADER_LIGHTS];
    float best[MAX_SHADER_LIGHTS];
    int   n = 0;

    for (int i = 0; i < g_light_count; i++) {
        if (!g_lights[i].active) continue;
        Vector3 d = Vector3Subtract(g_lights[i].pos, camera_pos);
        float score = d.x * d.x + d.y * d.y + d.z * d.z;
        // lights whose sphere cannot reach the camera area sort later
        if (n < MAX_SHADER_LIGHTS) {
            idx[n] = i; best[n] = score; n++;
        } else {
            int worst = 0;
            for (int k = 1; k < n; k++) if (best[k] > best[worst]) worst = k;
            if (score < best[worst]) { best[worst] = score; idx[worst] = i; }
        }
    }

    float pos[MAX_SHADER_LIGHTS * 3];
    float col[MAX_SHADER_LIGHTS * 3];
    float par[MAX_SHADER_LIGHTS * 2];

    for (int k = 0; k < n; k++) {
        LightSrc *l = &g_lights[idx[k]];
        float flick = 1.0f;
        if (l->flicker) {
            float f = sinf(time * 11.0f + (float)idx[k] * 2.7f) * 0.5f + 0.5f;
            float g = sinf(time * 27.0f + (float)idx[k] * 1.3f) * 0.5f + 0.5f;
            flick = 0.78f + 0.22f * (f * 0.6f + g * 0.4f);
        }
        pos[k * 3 + 0] = l->pos.x; pos[k * 3 + 1] = l->pos.y; pos[k * 3 + 2] = l->pos.z;
        col[k * 3 + 0] = l->colour.x; col[k * 3 + 1] = l->colour.y; col[k * 3 + 2] = l->colour.z;
        par[k * 2 + 0] = l->radius;
        par[k * 2 + 1] = l->intensity * flick;
    }

    SetShaderValue(g_shader, u_viewPos, &camera_pos, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_shader, u_lightCount, &n, SHADER_UNIFORM_INT);
    if (n > 0) {
        SetShaderValueV(g_shader, u_lightPos, pos, SHADER_UNIFORM_VEC3, n);
        SetShaderValueV(g_shader, u_lightColour, col, SHADER_UNIFORM_VEC3, n);
        SetShaderValueV(g_shader, u_lightParam, par, SHADER_UNIFORM_VEC2, n);
    }
    SetShaderValue(g_shader, u_ambient, &g_ambient, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_shader, u_sunDir, &g_sun_dir, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_shader, u_sunColour, &g_sun_colour, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_shader, u_fogColour, &g_fog, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_shader, u_fogDensity, &g_fog_density, SHADER_UNIFORM_FLOAT);
    float boost = 1.35f;
    SetShaderValue(g_shader, u_emissive, &boost, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_shader, u_time, &time, SHADER_UNIFORM_FLOAT);

    g_uploaded = n;
}

// ===================================================================== sky

#define STAR_COUNT 320
static Vector3 g_stars[STAR_COUNT];
static float   g_star_bright[STAR_COUNT];
static int     g_stars_ready;

static void stars_init(void)
{
    for (int i = 0; i < STAR_COUNT; i++) {
        // even-ish spread over the upper hemisphere
        float u = hash2(i, 7, 991u);
        float v = hash2(i, 13, 4211u);
        float theta = u * 2.0f * PI;
        float phi = acosf(0.05f + 0.95f * v);      // keep them off the horizon
        g_stars[i] = v3(sinf(phi) * cosf(theta), cosf(phi), sinf(phi) * sinf(theta));
        g_star_bright[i] = 0.25f + hash2(i, 29, 77u) * 0.75f;
    }
    g_stars_ready = 1;
}

void rnd_draw_sky(Camera3D cam, float time)
{
    if (!g_stars_ready) stars_init();

    int w = GetScreenWidth(), h = GetScreenHeight();
    Color top = (Color){ 6, 7, 16, 255 };
    Color bottom = (Color){ (unsigned char)(g_fog.x * 255.0f * 1.6f),
                            (unsigned char)(g_fog.y * 255.0f * 1.6f),
                            (unsigned char)(g_fog.z * 255.0f * 1.6f), 255 };
    DrawRectangleGradientV(0, 0, w, h, top, bottom);

    Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));

    for (int i = 0; i < STAR_COUNT; i++) {
        Vector3 world = Vector3Add(cam.position, Vector3Scale(g_stars[i], 600.0f));
        if (Vector3DotProduct(Vector3Normalize(Vector3Subtract(world, cam.position)), fwd) < 0.15f) continue;
        Vector2 sp = GetWorldToScreen(world, cam);
        if (sp.x < 0 || sp.y < 0 || sp.x > (float)w || sp.y > (float)h) continue;
        float twinkle = 0.75f + 0.25f * sinf(time * 2.1f + (float)i * 1.7f);
        float b = g_star_bright[i] * twinkle;
        unsigned char a = (unsigned char)(b * 200.0f);
        float size = b > 0.8f ? 2.0f : 1.0f;
        DrawRectangleV(sp, (Vector2){ size, size }, (Color){ 225, 230, 245, a });
    }

    // the moon, low and cold, matching the directional light
    Vector3 moon_dir = Vector3Normalize(Vector3Negate(g_sun_dir));
    Vector3 moon = Vector3Add(cam.position, Vector3Scale(moon_dir, 600.0f));
    if (Vector3DotProduct(moon_dir, fwd) > 0.1f) {
        Vector2 sp = GetWorldToScreen(moon, cam);
        for (int r = 5; r >= 1; r--)
            DrawCircleV(sp, 16.0f + (float)r * 9.0f, (Color){ 150, 165, 200, (unsigned char)(4 + r) });
        DrawCircleV(sp, 15.0f, (Color){ 214, 222, 238, 255 });
        DrawCircleV((Vector2){ sp.x + 5.0f, sp.y - 3.0f }, 11.0f, (Color){ 226, 232, 245, 255 });
    }
}
