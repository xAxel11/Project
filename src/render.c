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
    mb_box_uv(mb, centre, size, uv_scale, uv_scale, col, skip_bottom);
}

void mb_box_uv(MeshBuilder *mb, Vector3 centre, Vector3 size, float u_scale, float v_scale,
               Color col, int skip_bottom)
{
    float hx = size.x * 0.5f, hy = size.y * 0.5f, hz = size.z * 0.5f;
    float x0 = centre.x - hx, x1 = centre.x + hx;
    float y0 = centre.y - hy, y1 = centre.y + hy;
    float z0 = centre.z - hz, z1 = centre.z + hz;
    float us = (u_scale > 0.0001f) ? 1.0f / u_scale : 1.0f;
    float vs = (v_scale > 0.0001f) ? 1.0f / v_scale : 1.0f;

    // +Z and -Z
    mb_quad(mb, v3(x0,y0,z1), v3(x0,y1,z1), v3(x1,y1,z1), v3(x1,y0,z1),
            v3(0,0,1), v3(1,0,0), 0, 0, size.x * us, size.y * vs, col);
    mb_quad(mb, v3(x1,y0,z0), v3(x1,y1,z0), v3(x0,y1,z0), v3(x0,y0,z0),
            v3(0,0,-1), v3(-1,0,0), 0, 0, size.x * us, size.y * vs, col);
    // +X and -X
    mb_quad(mb, v3(x1,y0,z1), v3(x1,y1,z1), v3(x1,y1,z0), v3(x1,y0,z0),
            v3(1,0,0), v3(0,0,-1), 0, 0, size.z * us, size.y * vs, col);
    mb_quad(mb, v3(x0,y0,z0), v3(x0,y1,z0), v3(x0,y1,z1), v3(x0,y0,z1),
            v3(-1,0,0), v3(0,0,1), 0, 0, size.z * us, size.y * vs, col);
    // top
    mb_quad(mb, v3(x0,y1,z1), v3(x0,y1,z0), v3(x1,y1,z0), v3(x1,y1,z1),
            v3(0,1,0), v3(1,0,0), 0, 0, size.x * us, size.z * vs, col);
    if (!skip_bottom)
        mb_quad(mb, v3(x0,y0,z0), v3(x0,y0,z1), v3(x1,y0,z1), v3(x1,y0,z0),
                v3(0,-1,0), v3(1,0,0), 0, 0, size.x * us, size.z * vs, col);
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
"uniform vec2 uvScale;\n"
"out vec3 fragPosition;\n"
"out vec2 fragTexCoord;\n"
"out vec4 fragColor;\n"
"out mat3 fragTBN;\n"
"void main()\n"
"{\n"
"    fragPosition = vec3(matModel * vec4(vertexPosition, 1.0));\n"
"    fragTexCoord = vertexTexCoord * uvScale;\n"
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
"uniform sampler2D reflectTex;\n"
"uniform vec2 screenSize;\n"
"uniform float wetness;\n"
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
"    // wet ground: mirror the city back out of the asphalt\n"
"    if (wetness > 0.01)\n"
"    {\n"
"        vec2 suv = gl_FragCoord.xy / screenSize;\n"
"        vec2 ripple = vec2(sin(fragPosition.z * 1.7 + gameTime * 1.1),\n"
"                           cos(fragPosition.x * 1.9 - gameTime * 0.9)) * 0.004;\n"
"        suv += n.xy * 0.035 + ripple;\n"
"        vec3 refl = texture(reflectTex, clamp(suv, vec2(0.001), vec2(0.999))).rgb;\n"
"        float fres = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 3.0);\n"
"        float puddle = smoothstep(0.10, 0.34, specStrength);\n"
"        float amount = clamp(wetness * puddle * (0.10 + 0.90 * fres), 0.0, 0.88);\n"
"        lit = mix(lit, refl * 0.92 + lit * 0.18, amount);\n"
"        lit += refl * amount * 0.10;\n"
"    }\n"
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
static int u_reflect, u_screen, u_wetness, u_uvscale;
static Vector2 g_uv_scale = { 1.0f, 1.0f };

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
    u_reflect     = GetShaderLocation(g_shader, "reflectTex");
    u_screen      = GetShaderLocation(g_shader, "screenSize");
    u_wetness     = GetShaderLocation(g_shader, "wetness");
    u_uvscale     = GetShaderLocation(g_shader, "uvScale");
    { Vector2 one = { 1.0f, 1.0f }; SetShaderValue(g_shader, u_uvscale, &one, SHADER_UNIFORM_VEC2); }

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

void rnd_set_uv_scale(float u, float v)
{
    if (u == g_uv_scale.x && v == g_uv_scale.y) return;
    g_uv_scale.x = u; g_uv_scale.y = v;
    SetShaderValue(g_shader, u_uvscale, &g_uv_scale, SHADER_UNIFORM_VEC2);
}

// Octagonal by default: cheap, and the silhouette stops reading as a box.
Mesh rnd_make_limb(int sides, float bottom_scale)
{
    if (sides < 3) sides = 3;
    MeshBuilder mb;
    mb_init(&mb, sides * 18 + 24);   // 6 verts for the side quad, 12 for the two caps

    float top_r = 0.5f, bot_r = 0.5f * bottom_scale;
    for (int i = 0; i < sides; i++) {
        float a0 = (float)i / (float)sides * 2.0f * PI;
        float a1 = (float)(i + 1) / (float)sides * 2.0f * PI;
        float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);

        Vector3 t0 = v3(c0 * top_r, 0.0f, s0 * top_r);
        Vector3 t1 = v3(c1 * top_r, 0.0f, s1 * top_r);
        Vector3 b0 = v3(c0 * bot_r, -1.0f, s0 * bot_r);
        Vector3 b1 = v3(c1 * bot_r, -1.0f, s1 * bot_r);

        float mid = (a0 + a1) * 0.5f;
        Vector3 n = Vector3Normalize(v3(cosf(mid), (top_r - bot_r) * 0.5f, sinf(mid)));
        Vector3 tan = v3(-sinf(mid), 0.0f, cosf(mid));

        float u0 = (float)i / (float)sides, u1 = (float)(i + 1) / (float)sides;
        mb_quad(&mb, b0, t0, t1, b1, n, tan, u0, 0.0f, u1, 1.0f, WHITE);

        // caps
        mb_quad(&mb, v3(0,0,0), t0, t1, v3(0,0,0), v3(0,1,0), v3(1,0,0), 0.5f, 0.5f, u1, 1.0f, WHITE);
        mb_quad(&mb, v3(0,-1,0), b1, b0, v3(0,-1,0), v3(0,-1,0), v3(1,0,0), 0.5f, 0.5f, u1, 1.0f, WHITE);
    }
    return mb_finish(&mb);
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

// ============================================================ post + mirrors

static RenderTexture2D g_scene, g_refl, g_bloomA, g_bloomB;
static Shader g_bright, g_blur, g_composite;
static int g_post_ready, g_post_w, g_post_h;
static int ub_threshold, ubl_dir, ubl_texel, uc_bloom, uc_time, uc_vig, uc_ab;
static float g_wetness_current = -1.0f;

static const char *kBrightFS =
"#version 330\n"
"in vec2 fragTexCoord;\n"
"out vec4 finalColor;\n"
"uniform sampler2D texture0;\n"
"uniform float threshold;\n"
"void main()\n"
"{\n"
"    vec3 c = texture(texture0, fragTexCoord).rgb;\n"
"    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));\n"
"    float k = clamp((l - threshold) / max(1.0 - threshold, 0.001), 0.0, 1.0);\n"
"    finalColor = vec4(c * k * k, 1.0);\n"
"}\n";

static const char *kBlurFS =
"#version 330\n"
"in vec2 fragTexCoord;\n"
"out vec4 finalColor;\n"
"uniform sampler2D texture0;\n"
"uniform vec2 dir;\n"
"uniform vec2 texelSize;\n"
"void main()\n"
"{\n"
"    float w[5] = float[](0.227027, 0.194594, 0.121621, 0.054054, 0.016216);\n"
"    vec3 sum = texture(texture0, fragTexCoord).rgb * w[0];\n"
"    for (int i = 1; i < 5; i++)\n"
"    {\n"
"        vec2 off = dir * texelSize * float(i) * 1.65;\n"
"        sum += texture(texture0, fragTexCoord + off).rgb * w[i];\n"
"        sum += texture(texture0, fragTexCoord - off).rgb * w[i];\n"
"    }\n"
"    finalColor = vec4(sum, 1.0);\n"
"}\n";

static const char *kCompositeFS =
"#version 330\n"
"in vec2 fragTexCoord;\n"
"out vec4 finalColor;\n"
"uniform sampler2D texture0;\n"
"uniform sampler2D bloomTex;\n"
"uniform float bloomAmount;\n"
"uniform float postTime;\n"
"uniform float vignetteAmount;\n"
"uniform float aberration;\n"
"vec3 aces(vec3 x)\n"
"{\n"
"    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;\n"
"    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);\n"
"}\n"
"void main()\n"
"{\n"
"    vec2 uv = fragTexCoord;\n"
"    vec2 fromCentre = uv - vec2(0.5);\n"
"    float r2 = dot(fromCentre, fromCentre);\n"
"\n"
"    // lens fringing, strongest at the edges\n"
"    vec2 shift = fromCentre * aberration * r2;\n"
"    vec3 scene;\n"
"    scene.r = texture(texture0, clamp(uv + shift, vec2(0.0), vec2(1.0))).r;\n"
"    scene.g = texture(texture0, uv).g;\n"
"    scene.b = texture(texture0, clamp(uv - shift, vec2(0.0), vec2(1.0))).b;\n"
"\n"
"    vec3 bloom = texture(bloomTex, uv).rgb;\n"
"    vec3 c = scene + bloom * bloomAmount;\n"
"\n"
"    // the scene pass already fitted the range - just shape contrast here\n"
"    c = clamp(c, 0.0, 1.0);\n"
"    c = c * c * (3.0 - 2.0 * c) * 0.35 + c * 0.65;\n"
"\n"
"    // cool the shadows, warm the highlights\n"
"    float luma = dot(c, vec3(0.2126, 0.7152, 0.0722));\n"
"    c = mix(c * vec3(0.88, 0.95, 1.12), c * vec3(1.07, 1.01, 0.90), smoothstep(0.25, 0.85, luma));\n"
"    c = mix(vec3(luma), c, 1.14);\n"
"\n"
"    float vig = 1.0 - vignetteAmount * smoothstep(0.15, 0.75, r2);\n"
"    c *= vig;\n"
"\n"
"    float grain = fract(sin(dot(uv * vec2(1.0 + postTime * 0.0007, 1.0), vec2(12.9898, 78.233))) * 43758.5453);\n"
"    c += (grain - 0.5) * 0.022;\n"
"\n"
"    finalColor = vec4(clamp(c, 0.0, 1.0), 1.0);\n"
"}\n";

void rnd_set_wetness(float amount)
{
    if (amount == g_wetness_current) return;
    g_wetness_current = amount;
    SetShaderValue(g_shader, u_wetness, &amount, SHADER_UNIFORM_FLOAT);
}

Camera3D rnd_mirror_camera(Camera3D cam)
{
    Camera3D m = cam;
    m.position.y = -cam.position.y;
    m.target.y   = -cam.target.y;
    m.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    return m;
}

void rnd_post_init(int w, int h)
{
    if (g_post_ready) rnd_post_shutdown();

    g_post_w = w; g_post_h = h;
    g_scene  = LoadRenderTexture(w, h);
    g_refl   = LoadRenderTexture(w / 2, h / 2);
    g_bloomA = LoadRenderTexture(w / 4, h / 4);
    g_bloomB = LoadRenderTexture(w / 4, h / 4);

    SetTextureFilter(g_scene.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(g_refl.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(g_bloomA.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(g_bloomB.texture, TEXTURE_FILTER_BILINEAR);

    g_bright    = LoadShaderFromMemory(NULL, kBrightFS);
    g_blur      = LoadShaderFromMemory(NULL, kBlurFS);
    g_composite = LoadShaderFromMemory(NULL, kCompositeFS);

    ub_threshold = GetShaderLocation(g_bright, "threshold");
    ubl_dir      = GetShaderLocation(g_blur, "dir");
    ubl_texel    = GetShaderLocation(g_blur, "texelSize");
    uc_bloom     = GetShaderLocation(g_composite, "bloomAmount");
    uc_time      = GetShaderLocation(g_composite, "postTime");
    uc_vig       = GetShaderLocation(g_composite, "vignetteAmount");
    uc_ab        = GetShaderLocation(g_composite, "aberration");

    Vector2 screen = { (float)w, (float)h };
    SetShaderValue(g_shader, u_screen, &screen, SHADER_UNIFORM_VEC2);
    g_post_ready = 1;
}

void rnd_post_shutdown(void)
{
    if (!g_post_ready) return;
    UnloadRenderTexture(g_scene);
    UnloadRenderTexture(g_refl);
    UnloadRenderTexture(g_bloomA);
    UnloadRenderTexture(g_bloomB);
    UnloadShader(g_bright);
    UnloadShader(g_blur);
    UnloadShader(g_composite);
    g_post_ready = 0;
}

void rnd_reflect_begin(void)
{
    if (!g_post_ready) return;
    BeginTextureMode(g_refl);
    ClearBackground((Color){ 5, 6, 11, 255 });
    rlDisableBackfaceCulling();     // mirroring flips the winding
}

void rnd_reflect_end(void)
{
    if (!g_post_ready) return;
    rlEnableBackfaceCulling();
    EndTextureMode();
    SetShaderValueTexture(g_shader, u_reflect, g_refl.texture);
}

void rnd_post_begin(void)
{
    if (!g_post_ready) return;
    BeginTextureMode(g_scene);
}

void rnd_post_present(float time)
{
    if (!g_post_ready) return;
    EndTextureMode();

    Rectangle src = { 0.0f, 0.0f, (float)g_scene.texture.width, -(float)g_scene.texture.height };
    Rectangle quarter = { 0.0f, 0.0f, (float)g_bloomA.texture.width, -(float)g_bloomA.texture.height };

    // bright pass, downsampled
    float threshold = 0.55f;
    BeginTextureMode(g_bloomA);
    ClearBackground(BLANK);
    BeginShaderMode(g_bright);
    SetShaderValue(g_bright, ub_threshold, &threshold, SHADER_UNIFORM_FLOAT);
    DrawTexturePro(g_scene.texture, src,
                   (Rectangle){ 0, 0, (float)g_bloomA.texture.width, (float)g_bloomA.texture.height },
                   (Vector2){ 0, 0 }, 0.0f, WHITE);
    EndShaderMode();
    EndTextureMode();

    Vector2 texel = { 1.0f / (float)g_bloomA.texture.width, 1.0f / (float)g_bloomA.texture.height };
    Vector2 horiz = { 1.0f, 0.0f }, vert = { 0.0f, 1.0f };

    for (int pass = 0; pass < 2; pass++) {
        BeginTextureMode(g_bloomB);
        ClearBackground(BLANK);
        BeginShaderMode(g_blur);
        SetShaderValue(g_blur, ubl_dir, &horiz, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_blur, ubl_texel, &texel, SHADER_UNIFORM_VEC2);
        DrawTexturePro(g_bloomA.texture, quarter,
                       (Rectangle){ 0, 0, (float)g_bloomB.texture.width, (float)g_bloomB.texture.height },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
        EndShaderMode();
        EndTextureMode();

        BeginTextureMode(g_bloomA);
        ClearBackground(BLANK);
        BeginShaderMode(g_blur);
        SetShaderValue(g_blur, ubl_dir, &vert, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_blur, ubl_texel, &texel, SHADER_UNIFORM_VEC2);
        DrawTexturePro(g_bloomB.texture, quarter,
                       (Rectangle){ 0, 0, (float)g_bloomA.texture.width, (float)g_bloomA.texture.height },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
        EndShaderMode();
        EndTextureMode();
    }

    float bloom = 1.05f, vig = 0.34f, ab = 0.0030f;
    BeginShaderMode(g_composite);
    SetShaderValue(g_composite, uc_bloom, &bloom, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_composite, uc_time, &time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_composite, uc_vig, &vig, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_composite, uc_ab, &ab, SHADER_UNIFORM_FLOAT);
    SetShaderValueTexture(g_composite, GetShaderLocation(g_composite, "bloomTex"), g_bloomA.texture);
    DrawTexturePro(g_scene.texture, src,
                   (Rectangle){ 0, 0, (float)GetScreenWidth(), (float)GetScreenHeight() },
                   (Vector2){ 0, 0 }, 0.0f, WHITE);
    EndShaderMode();
}
