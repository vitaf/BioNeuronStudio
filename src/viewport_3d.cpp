// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "viewport_3d.h"
#include "histology_panel.h"
#include "color_maps.h"
#include "debug_log.h"
#define GL_GLEXT_PROTOTYPES
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <ImGuizmo.h>
#include <map>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "segment_model.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ── Хелперы для снапа ──────────────────────────────────────────────────────
static inline float Vec3Distance(Vec3 a, Vec3 b) {
    glm::vec3 va(a.x, a.y, a.z);
    glm::vec3 vb(b.x, b.y, b.z);
    return glm::distance(va, vb);
}
static inline Vec3 GetSegmentBase(const SegmentSnapshot& seg) { return seg.position; }
static inline Vec3 GetSegmentTip(const SegmentSnapshot& seg) {
    return {seg.position.x + seg.direction.x * seg.length,
            seg.position.y + seg.direction.y * seg.length,
            seg.position.z + seg.direction.z * seg.length};
}

// ── Вершинный шейдер ─────────────────────────────────────────────────────
static const char* kVertexShader = R"glsl(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

uniform float uRadiusBottom;
uniform float uRadiusTop;

out vec3 vPos;
out vec3 vNormal;
out vec3 vColor;

void main() {
    float t = aPos.y + 0.5;
    float r = mix(uRadiusBottom, uRadiusTop, t);
    vec3 pos = vec3(aPos.x * r, aPos.y, aPos.z * r);
    vec4 worldPos = uModel * vec4(pos, 1.0);
    vPos = worldPos.xyz;
    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vColor = aColor;
    gl_Position = uProj * uView * worldPos;
}
)glsl";

// ── Instanced-вариант вершинного шейдера ──────────────────────────────────
static const char* kInstancedVertexShader = R"glsl(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;

// Per-instance: model matrix columns + color + radius_bottom + radius_top
layout(location = 3) in vec4 iModel0;
layout(location = 4) in vec4 iModel1;
layout(location = 5) in vec4 iModel2;
layout(location = 6) in vec4 iModel3;
layout(location = 7) in vec3 iColor;
layout(location = 8) in float iRadius;
layout(location = 9) in float iRadiusTop;

uniform mat4 uView;
uniform mat4 uProj;
uniform vec3 uLightDir;
uniform vec3 uViewPos;
uniform float uAmbient;
uniform float uAlpha;

out vec3 vPos;
out vec3 vNormal;
out vec3 vColor;

void main() {
    float t = aPos.y + 0.5;
    float r = mix(iRadius, iRadiusTop, t);
    vec3 pos = vec3(aPos.x * r, aPos.y, aPos.z * r);
    mat4 uModel = mat4(iModel0, iModel1, iModel2, iModel3);
    vec4 worldPos = uModel * vec4(pos, 1.0);
    vPos = worldPos.xyz;
    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vColor = aColor * iColor;
    gl_Position = uProj * uView * worldPos;
}
)glsl";

static const char* kFragmentShader = R"glsl(#version 330 core
in vec3 vPos;
in vec3 vNormal;
in vec3 vColor;

uniform vec3 uLightDir;
uniform vec3 uViewPos;
uniform float uAmbient;
uniform float uAlpha;
uniform vec3 uColor;

out vec4 FragColor;

void main() {
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightDir);
    float diff = max(dot(N, L), 0.0);
    float ambient = uAmbient;
    float lighting = ambient + (1.0 - ambient) * diff;
    FragColor = vec4(vColor * uColor * lighting, uAlpha);
}
)glsl";

// ── Шейдер сетки ─────────────────────────────────────────────────────────
static const char* kGridVertex = R"glsl(#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uView;
uniform mat4 uProj;
void main() {
    gl_Position = uProj * uView * vec4(aPos, 1.0);
}
)glsl";

static const char* kGridFragment = R"glsl(#version 330 core
out vec4 FragColor;
uniform vec3 uColor;
void main() {
    FragColor = vec4(uColor, 1.0);
}
)glsl";

// ── Компиляция шейдера ───────────────────────────────────────────────────
static unsigned int CompileShader(const char* src, unsigned int type) {
    unsigned int s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    int ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, 512, nullptr, log);
        LOG("error", "[Shader] compile error: %s", log);
    }
    return s;
}

static unsigned int LinkProgram(unsigned int vs, unsigned int fs) {
    unsigned int p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    int ok;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(p, 512, nullptr, log);
        LOG("error", "[Program] link error: %s", log);
    }
    return p;
}

// ── Viewport3D ───────────────────────────────────────────────────────────
Viewport3D::~Viewport3D() { Shutdown(); }

bool Viewport3D::Init() {
    CompileShaders();
    // LOD 0: 32 slices cylinder/disc, 16×16 sphere (full quality)
    BuildCylinderGeometry(32, 0);
    BuildSphereGeometry(16, 16, 0);
    BuildDiscGeometry(32, 0);
    // LOD 1: 16 slices cylinder/disc, 8×8 sphere
    BuildCylinderGeometry(16, 1);
    BuildSphereGeometry(8, 8, 1);
    BuildDiscGeometry(16, 1);
    // LOD 2: 8 slices cylinder/disc, 4×4 sphere
    BuildCylinderGeometry(8, 2);
    BuildSphereGeometry(4, 4, 2);
    BuildDiscGeometry(8, 2);
    BuildGridGeometry(100.0f, 5.0f);

    // VBO для per-instance данных (GL_DYNAMIC_DRAW — обновляется каждый кадр)
    glGenBuffers(1, &instance_vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, instance_vbo_);
    glBufferData(GL_ARRAY_BUFFER, kMaxInstances * kInstanceStride, nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    return true;
}

void Viewport3D::Shutdown() {
    for (int i = 0; i < kLODLevels; i++) {
        if (cylinder_lod_[i].vao) { glDeleteVertexArrays(1, &cylinder_lod_[i].vao); cylinder_lod_[i].vao = 0; }
        if (cylinder_lod_[i].vbo) { glDeleteBuffers(1, &cylinder_lod_[i].vbo); cylinder_lod_[i].vbo = 0; }
        if (cylinder_lod_[i].ebo) { glDeleteBuffers(1, &cylinder_lod_[i].ebo); cylinder_lod_[i].ebo = 0; }
        if (sphere_lod_[i].vao)  { glDeleteVertexArrays(1, &sphere_lod_[i].vao);  sphere_lod_[i].vao = 0; }
        if (sphere_lod_[i].vbo)  { glDeleteBuffers(1, &sphere_lod_[i].vbo);  sphere_lod_[i].vbo = 0; }
        if (sphere_lod_[i].ebo)  { glDeleteBuffers(1, &sphere_lod_[i].ebo);  sphere_lod_[i].ebo = 0; }
        if (disc_lod_[i].vao)    { glDeleteVertexArrays(1, &disc_lod_[i].vao);    disc_lod_[i].vao = 0; }
        if (disc_lod_[i].vbo)    { glDeleteBuffers(1, &disc_lod_[i].vbo);    disc_lod_[i].vbo = 0; }
        if (disc_lod_[i].ebo)    { glDeleteBuffers(1, &disc_lod_[i].ebo);    disc_lod_[i].ebo = 0; }
    }
    if (grid_vao_)    { glDeleteVertexArrays(1, &grid_vao_);    grid_vao_ = 0; }
    if (grid_vbo_)    { glDeleteBuffers(1, &grid_vbo_);    grid_vbo_ = 0; }
    if (instance_vbo_) { glDeleteBuffers(1, &instance_vbo_); instance_vbo_ = 0; }
    if (shader_program_) { glDeleteProgram(shader_program_); shader_program_ = 0; }
    if (instanced_shader_) { glDeleteProgram(instanced_shader_); instanced_shader_ = 0; }
    if (grid_shader_) { glDeleteProgram(grid_shader_); grid_shader_ = 0; }
    if (line_vao_) { glDeleteVertexArrays(1, &line_vao_); line_vao_ = 0; }
    if (line_vbo_) { glDeleteBuffers(1, &line_vbo_); line_vbo_ = 0; }
    if (fbo_)         { glDeleteFramebuffers(1, &fbo_);          fbo_ = 0; }
    if (fbo_texture_) { glDeleteTextures(1, &fbo_texture_); fbo_texture_ = 0; }
    if (fbo_depth_)   { glDeleteRenderbuffers(1, &fbo_depth_);   fbo_depth_ = 0; }
}

void Viewport3D::CompileShaders() {
    unsigned int vs = CompileShader(kVertexShader, GL_VERTEX_SHADER);
    unsigned int fs = CompileShader(kFragmentShader, GL_FRAGMENT_SHADER);
    shader_program_ = LinkProgram(vs, fs);
    glDeleteShader(vs);
    glDeleteShader(fs);

    // Instanced-вариант
    unsigned int ivs = CompileShader(kInstancedVertexShader, GL_VERTEX_SHADER);
    unsigned int ifs = CompileShader(kFragmentShader, GL_FRAGMENT_SHADER);
    instanced_shader_ = LinkProgram(ivs, ifs);
    glDeleteShader(ivs);
    glDeleteShader(ifs);

    unsigned int gvs = CompileShader(kGridVertex, GL_VERTEX_SHADER);
    unsigned int gfs = CompileShader(kGridFragment, GL_FRAGMENT_SHADER);
    grid_shader_ = LinkProgram(gvs, gfs);
    glDeleteShader(gvs);
    glDeleteShader(gfs);
}

// ── Геометрия цилиндра ───────────────────────────────────────────────────
void Viewport3D::BuildCylinderGeometry(int slices, int lod) {
    // Цилиндр: единичный радиус, высота 1, ось Y
    std::vector<float> verts;
    std::vector<unsigned int> indices;

    for (int i = 0; i <= slices; ++i) {
        float angle = (float)i / slices * 2.0f * M_PI;
        float c = cosf(angle), s = sinf(angle);
        float nx = c, nz = s;
        // Нижняя точка
        verts.push_back(c); verts.push_back(-0.5f); verts.push_back(s);
        verts.push_back(nx); verts.push_back(0.0f); verts.push_back(nz);
        verts.push_back(1.0f); verts.push_back(1.0f); verts.push_back(1.0f);
        // Верхняя точка
        verts.push_back(c); verts.push_back(0.5f); verts.push_back(s);
        verts.push_back(nx); verts.push_back(0.0f); verts.push_back(nz);
        verts.push_back(1.0f); verts.push_back(1.0f); verts.push_back(1.0f);
    }

    for (int i = 0; i < slices; ++i) {
        int b0 = i * 2, b1 = i * 2 + 1;
        int t0 = (i + 1) * 2, t1 = (i + 1) * 2 + 1;
        // Два треугольника для quad
        indices.push_back(b0); indices.push_back(t0); indices.push_back(b1);
        indices.push_back(b1); indices.push_back(t0); indices.push_back(t1);
    }

    auto& geo = cylinder_lod_[lod];
    geo.index_count = (int)indices.size();

    glGenVertexArrays(1, &geo.vao);
    glBindVertexArray(geo.vao);

    glGenBuffers(1, &geo.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, geo.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);

    glGenBuffers(1, &geo.ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, geo.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    // layout: pos(3), normal(3), color(3) = 9 floats, stride=36
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
}

// ── Геометрия диска (торец цилиндра) ──────────────────────────────────────
void Viewport3D::BuildDiscGeometry(int slices, int lod) {
    // Единичный диск в плоскости XZ (Y=0), нормаль (0,1,0)
    std::vector<float> verts;
    std::vector<unsigned int> indices;

    // Центральная вершина
    verts.push_back(0.0f); verts.push_back(0.0f); verts.push_back(0.0f); // pos
    verts.push_back(0.0f); verts.push_back(1.0f); verts.push_back(0.0f); // normal
    verts.push_back(1.0f); verts.push_back(1.0f); verts.push_back(1.0f); // color

    // Кольцо
    for (int i = 0; i <= slices; ++i) {
        float angle = (float)i / slices * 2.0f * M_PI;
        float c = cosf(angle), s = sinf(angle);
        verts.push_back(c);  verts.push_back(0.0f); verts.push_back(s);
        verts.push_back(0.0f); verts.push_back(1.0f); verts.push_back(0.0f);
        verts.push_back(1.0f); verts.push_back(1.0f); verts.push_back(1.0f);
    }

    // Triangle fan: центр (0) + каждая пара соседей кольца
    for (int i = 0; i < slices; ++i) {
        indices.push_back(0);               // центр
        indices.push_back(1 + i + 1);       // следующая вершина кольца
        indices.push_back(1 + i);           // текущая вершина кольца
    }

    auto& geo = disc_lod_[lod];
    geo.index_count = (int)indices.size();

    glGenVertexArrays(1, &geo.vao);
    glBindVertexArray(geo.vao);

    glGenBuffers(1, &geo.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, geo.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);

    glGenBuffers(1, &geo.ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, geo.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
}

// ── Геометрия сферы ──────────────────────────────────────────────────────
void Viewport3D::BuildSphereGeometry(int slices, int stacks, int lod) {
    std::vector<float> verts;
    std::vector<unsigned int> indices;

    for (int j = 0; j <= stacks; ++j) {
        float phi = M_PI * (float)j / stacks;
        float y = cosf(phi), r = sinf(phi);
        for (int i = 0; i <= slices; ++i) {
            float theta = 2.0f * M_PI * (float)i / slices;
            float x = r * cosf(theta), z = r * sinf(theta);
            verts.push_back(x); verts.push_back(y); verts.push_back(z);  // pos
            verts.push_back(x); verts.push_back(y); verts.push_back(z);  // normal (=pos для сферы)
            verts.push_back(1.0f); verts.push_back(1.0f); verts.push_back(1.0f); // color
        }
    }

    for (int j = 0; j < stacks; ++j) {
        for (int i = 0; i < slices; ++i) {
            int a = j * (slices + 1) + i;
            int b = a + 1;
            int c = a + (slices + 1);
            int d = c + 1;
            indices.push_back(a); indices.push_back(c); indices.push_back(b);
            indices.push_back(b); indices.push_back(c); indices.push_back(d);
        }
    }

    auto& geo = sphere_lod_[lod];
    geo.index_count = (int)indices.size();

    glGenVertexArrays(1, &geo.vao);
    glBindVertexArray(geo.vao);

    glGenBuffers(1, &geo.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, geo.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);

    glGenBuffers(1, &geo.ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, geo.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
}

// ── Геометрия сетки ──────────────────────────────────────────────────────
void Viewport3D::BuildGridGeometry(float size, float step) {
    std::vector<float> lines;
    Color c = {0.3f, 0.3f, 0.3f, 1.0f};
    for (float x = -size; x <= size; x += step) {
        lines.push_back(x); lines.push_back(0); lines.push_back(-size);
        lines.push_back(x); lines.push_back(0); lines.push_back(size);
    }
    for (float z = -size; z <= size; z += step) {
        lines.push_back(-size); lines.push_back(0); lines.push_back(z);
        lines.push_back(size);  lines.push_back(0); lines.push_back(z);
    }
    grid_vertex_count_ = (int)lines.size() / 3;

    glGenVertexArrays(1, &grid_vao_);
    glBindVertexArray(grid_vao_);
    glGenBuffers(1, &grid_vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, grid_vbo_);
    glBufferData(GL_ARRAY_BUFFER, lines.size() * sizeof(float), lines.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
}

// ── Framebuffer ──────────────────────────────────────────────────────────
void Viewport3D::SetupFramebuffer(int w, int h) {
    if (w <= 0 || h <= 0) return;

    // После потери GL-контекста пересоздаём шейдеры и VAO
    if (gl_needs_reinit_) {
        gl_needs_reinit_ = false;
        CompileShaders();
        // VAO/VBO/grid будут пересозданы в следующем Render() через RebuildInstanceBuffers
        fbo_ = 0; fbo_texture_ = 0; fbo_depth_ = 0;  // форсируем пересоздание FBO
    }

    if (fbo_) {
        glDeleteFramebuffers(1, &fbo_);          fbo_ = 0;
        glDeleteTextures(1, &fbo_texture_);      fbo_texture_ = 0;
        glDeleteRenderbuffers(1, &fbo_depth_);   fbo_depth_ = 0;
    }

    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);

    glGenTextures(1, &fbo_texture_);
    glBindTexture(GL_TEXTURE_2D, fbo_texture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fbo_texture_, 0);

    glGenRenderbuffers(1, &fbo_depth_);
    glBindRenderbuffer(GL_RENDERBUFFER, fbo_depth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, fbo_depth_);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ── Авто-фит камеры под модель ───────────────────────────────────────────
void Viewport3D::FitCameraToModel(const NetworkModel& model) {
    if (model.segments.empty()) return;

    Vec3 bb_min = {1e9f, 1e9f, 1e9f};
    Vec3 bb_max = {-1e9f, -1e9f, -1e9f};

    for (const auto& seg : model.segments) {
        Vec3 tip = GetSegmentTip(seg);
        float r = seg.radius * 1.2f;

        // Base point ± radius
        bb_min.x = std::min(bb_min.x, seg.position.x - r);
        bb_min.y = std::min(bb_min.y, seg.position.y - r);
        bb_min.z = std::min(bb_min.z, seg.position.z - r);
        bb_max.x = std::max(bb_max.x, seg.position.x + r);
        bb_max.y = std::max(bb_max.y, seg.position.y + r);
        bb_max.z = std::max(bb_max.z, seg.position.z + r);

        // Tip point ± radius
        bb_min.x = std::min(bb_min.x, tip.x - r);
        bb_min.y = std::min(bb_min.y, tip.y - r);
        bb_min.z = std::min(bb_min.z, tip.z - r);
        bb_max.x = std::max(bb_max.x, tip.x + r);
        bb_max.y = std::max(bb_max.y, tip.y + r);
        bb_max.z = std::max(bb_max.z, tip.z + r);
    }

    // Центр bounding box → цель камеры
    camera_.target_x = (bb_min.x + bb_max.x) * 0.5f;
    camera_.target_y = (bb_min.y + bb_max.y) * 0.5f;
    camera_.target_z = (bb_min.z + bb_max.z) * 0.5f;

    // Диагональ bounding box
    float dx = bb_max.x - bb_min.x;
    float dy = bb_max.y - bb_min.y;
    float dz = bb_max.z - bb_min.z;
    float diag = sqrtf(dx*dx + dy*dy + dz*dz);

    // Дистанция: вписываем наибольшую ось в FOV с минимальным запасом
    float max_extent = std::max({dx, dy, dz});
    float half_fov = camera_.fov * 0.5f * (M_PI / 180.0f);
    float fit_dist = (max_extent * 0.5f) / tanf(half_fov);
    camera_.distance = std::max(fit_dist, max_extent * 0.6f);

    // Clamp в разумных пределах
    if (camera_.distance < 1.0f) camera_.distance = 1.0f;
    if (camera_.distance > 50000.0f) camera_.distance = 50000.0f;

    // Сброс углов на значения по умолчанию для предсказуемого обзора
    camera_.theta = 0.0f;
    camera_.phi = 0.8f;
}

// ── Матрицы камеры ───────────────────────────────────────────────────────
static glm::mat4 GetViewMatrix(const CameraState& cam) {
    float cx = cosf(cam.phi) * sinf(cam.theta);
    float cy = sinf(cam.phi);
    float cz = cosf(cam.phi) * cosf(cam.theta);
    glm::vec3 eye(cam.target_x + cx * cam.distance,
                  cam.target_y + cy * cam.distance,
                  cam.target_z + cz * cam.distance);
    glm::vec3 center(cam.target_x, cam.target_y, cam.target_z);
    glm::vec3 up(0.0f, 1.0f, 0.0f);
    return glm::lookAt(eye, center, up);
}

static glm::mat4 GetProjMatrix(const CameraState& cam, float aspect) {
    return glm::perspective(glm::radians(cam.fov), aspect, cam.near_plane, cam.far_plane);
}

// ── Отрисовка цилиндра ───────────────────────────────────────────────────
void Viewport3D::DrawCylinder(Vec3 p1, Vec3 p2, float radius, Color color) {
    glm::vec3 a(p1.x, p1.y, p1.z);
    glm::vec3 b(p2.x, p2.y, p2.z);
    glm::vec3 dir = b - a;
    float len = glm::length(dir);
    if (len < 0.0001f) return;

    glm::vec3 mid = (a + b) * 0.5f;
    glm::vec3 yAxis(0, 1, 0);
    glm::vec3 ndir = glm::normalize(dir);
    glm::vec3 axis = glm::normalize(glm::cross(yAxis, ndir));
    float angle = acosf(glm::dot(yAxis, ndir));

    glm::mat4 rotScale(1.0f);
    if (glm::length(axis) > 0.0001f)
        rotScale = glm::rotate(rotScale, angle, glm::normalize(axis));
    // Радиус — только через шейдер (uRadiusBottom/uRadiusTop), модель — позиция+направление+длина
    rotScale = glm::scale(rotScale, glm::vec3(1.0f, len, 1.0f));

    glm::mat4 model = glm::translate(glm::mat4(1.0f), mid) * rotScale;

    glUseProgram(shader_program_);

    CameraState& cam = camera_;
    glm::mat4 view = GetViewMatrix(cam);
    glm::mat4 proj = GetProjMatrix(cam, 1.0f);

    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniform3f(glGetUniformLocation(shader_program_, "uColor"), color.r, color.g, color.b);
    glUniform3f(glGetUniformLocation(shader_program_, "uLightDir"), 0.5f, 0.8f, 0.4f);
    glUniform1f(glGetUniformLocation(shader_program_, "uAmbient"), 0.3f);

    // Оба радиуса одинаковые для обычного цилиндра
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusBottom"), radius);
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusTop"), radius);

    // ── Тело цилиндра ──
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
    glBindVertexArray(cylinder_lod_[0].vao);
    glDrawElements(GL_TRIANGLES, cylinder_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);

    // ── Нижний торец (на p1, нормаль против оси) ──
    // T(mid) — от центра цилиндра, T(0, -0.5, 0) смещает к нижнему торцу в локальных единицах
    glm::mat4 capBottom = glm::translate(glm::mat4(1.0f), mid) * rotScale
                        * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.5f, 0.0f))
                        * glm::rotate(glm::mat4(1.0f), glm::radians(180.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(capBottom));
    glBindVertexArray(disc_lod_[0].vao);
    glDrawElements(GL_TRIANGLES, disc_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);

    // ── Верхний торец (на p2, нормаль по оси) ──
    glm::mat4 capTop = glm::translate(glm::mat4(1.0f), mid) * rotScale
                     * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.5f, 0.0f));
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(capTop));
    glBindVertexArray(disc_lod_[0].vao);
    glDrawElements(GL_TRIANGLES, disc_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);

    glBindVertexArray(0);
}

// ── Отрисовка усечённого конуса (frustum) для стыков ─────────────────────
void Viewport3D::DrawFrustum(Vec3 p1, float r1, Vec3 p2, float r2, Color color) {
    glm::vec3 a(p1.x, p1.y, p1.z);
    glm::vec3 b(p2.x, p2.y, p2.z);
    glm::vec3 dir = b - a;
    float len = glm::length(dir);
    if (len < 0.0001f) return;

    glm::vec3 mid = (a + b) * 0.5f;
    glm::vec3 yAxis(0, 1, 0);
    glm::vec3 ndir = glm::normalize(dir);
    glm::vec3 axis = glm::normalize(glm::cross(yAxis, ndir));
    float angle = acosf(glm::dot(yAxis, ndir));

    glm::mat4 rotScale(1.0f);
    if (glm::length(axis) > 0.0001f)
        rotScale = glm::rotate(rotScale, angle, glm::normalize(axis));
    rotScale = glm::scale(rotScale, glm::vec3(1.0f, len, 1.0f));

    glm::mat4 model = glm::translate(glm::mat4(1.0f), mid) * rotScale;

    glUseProgram(shader_program_);

    CameraState& cam = camera_;
    glm::mat4 view = GetViewMatrix(cam);

    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniform3f(glGetUniformLocation(shader_program_, "uColor"), color.r, color.g, color.b);
    glUniform3f(glGetUniformLocation(shader_program_, "uLightDir"), 0.5f, 0.8f, 0.4f);
    glUniform1f(glGetUniformLocation(shader_program_, "uAmbient"), 0.3f);

    // Разные радиусы на концах — ключевое отличие от цилиндра
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusBottom"), r1);
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusTop"), r2);

    glBindVertexArray(cylinder_lod_[0].vao);
    glDrawElements(GL_TRIANGLES, cylinder_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

// ── Отрисовка линии (синапс) ─────────────────────────────────────────────
void Viewport3D::DrawLine(Vec3 p1, Vec3 p2, Color color, bool dashed, bool double_line) {
    glUseProgram(shader_program_);

    glm::mat4 model(1.0f);
    glm::mat4 view = GetViewMatrix(camera_);
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniform3f(glGetUniformLocation(shader_program_, "uLightDir"), 0.5f, 0.8f, 0.4f);
    glUniform1f(glGetUniformLocation(shader_program_, "uAmbient"), 0.5f);
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusBottom"), 1.0f);
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusTop"), 1.0f);

    // Перпендикуляр к линии в плоскости экрана для double_line
    glm::vec3 dir = {p2.x - p1.x, p2.y - p1.y, p2.z - p1.z};
    float len = sqrtf(dir.x*dir.x + dir.y*dir.y + dir.z*dir.z);
    if (len < 0.0001f) len = 1.0f;
    dir.x /= len; dir.y /= len; dir.z /= len;
    // Перпендикуляр в мировых координатах: cross(dir, camera_up)
    glm::vec3 up = {0.0f, 1.0f, 0.0f};
    glm::vec3 perp = {dir.y * up.z - dir.z * up.y,
                       dir.z * up.x - dir.x * up.z,
                       dir.x * up.y - dir.y * up.x};
    float perp_len = sqrtf(perp.x*perp.x + perp.y*perp.y + perp.z*perp.z);
    if (perp_len > 0.0001f) { perp.x /= perp_len; perp.y /= perp_len; perp.z /= perp_len; }
    float offset = 0.3f; // смещение для double_line

    auto draw_seg = [&](Vec3 a, Vec3 b) {
        float verts[] = { a.x,a.y,a.z, 0,1,0, color.r,color.g,color.b,
                           b.x,b.y,b.z, 0,1,0, color.r,color.g,color.b };
        unsigned int vao, vbo;
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glDrawArrays(GL_LINES, 0, 2);
        glDeleteBuffers(1, &vbo);
        glDeleteVertexArrays(1, &vao);
    };

    if (double_line) {
        // Две параллельные линии
        Vec3 o = {perp.x * offset, perp.y * offset, perp.z * offset};
        draw_seg({p1.x + o.x, p1.y + o.y, p1.z + o.z},
                 {p2.x + o.x, p2.y + o.y, p2.z + o.z});
        draw_seg({p1.x - o.x, p1.y - o.y, p1.z - o.z},
                 {p2.x - o.x, p2.y - o.y, p2.z - o.z});
    } else if (dashed) {
        // Пунктир: разбиваем на сегменты, рисуем через один
        const int segments = 8;
        for (int i = 0; i < segments; i += 2) {
            float t0 = (float)i / (float)segments;
            float t1 = (float)(i + 1) / (float)segments;
            draw_seg({p1.x + dir.x * len * t0, p1.y + dir.y * len * t0, p1.z + dir.z * len * t0},
                     {p1.x + dir.x * len * t1, p1.y + dir.y * len * t1, p1.z + dir.z * len * t1});
        }
    } else {
        draw_seg(p1, p2);
    }
}

void Viewport3D::DrawSphere(Vec3 center, float radius, Color color) {
    glm::mat4 model(1.0f);
    model = glm::translate(model, glm::vec3(center.x, center.y, center.z));
    model = glm::scale(model, glm::vec3(radius));

    glm::mat4 view = GetViewMatrix(camera_);
    glm::mat4 proj = GetProjMatrix(camera_, 1.0f);

    glUseProgram(shader_program_);
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    glUniform3f(glGetUniformLocation(shader_program_, "uColor"), color.r, color.g, color.b);
    glUniform3f(glGetUniformLocation(shader_program_, "uLightDir"), 0.5f, 0.8f, 0.4f);
    glUniform1f(glGetUniformLocation(shader_program_, "uAmbient"), 0.4f);
    glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 1.0f);
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusBottom"), 1.0f);
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusTop"), 1.0f);

    glBindVertexArray(sphere_lod_[0].vao);
    glDrawElements(GL_TRIANGLES, sphere_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Viewport3D::DrawGrid() {
    glUseProgram(grid_shader_);
    glm::mat4 view = GetViewMatrix(camera_);
    glm::mat4 proj = GetProjMatrix(camera_, 1.0f); // aspect будет уточнён
    glUniformMatrix4fv(glGetUniformLocation(grid_shader_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(grid_shader_, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    glUniform3f(glGetUniformLocation(grid_shader_, "uColor"), 0.25f, 0.25f, 0.25f);
    glBindVertexArray(grid_vao_);
    glDrawArrays(GL_LINES, 0, grid_vertex_count_);
    glBindVertexArray(0);
}

void Viewport3D::DrawSegment(const SegmentSnapshot& seg, const NetworkModel& model,
                             bool is_selected, bool wireframe, bool live_simulation) {
    (void)wireframe;
    Color col = GetSegmentColorMulti(seg, model);

    if (live_simulation) {
        col = ApplyActivityToBase(col, seg.V_m, seg.prev_V_m, model.activity_step_mv, model.activity_source);
    }

    bool halo = is_selected && model.show_selection_halo;

    if (seg.type == SegmentType::SOMA) {
        // Сома — сфера
        if (halo) {
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 0.35f);
            DrawSphere(seg.position, seg.radius * 1.2f, {1.0f, 0.85f, 0.1f, 0.35f});
            glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 1.0f);
            glDepthMask(GL_TRUE); glDisable(GL_BLEND);
        }
        DrawSphere(seg.position, seg.radius, col);
    } else {
        Vec3 p2 = GetSegmentTip(seg);
        if (halo) {
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 0.35f);
            DrawCylinder(seg.position, p2, seg.radius * 1.2f, {1.0f, 0.85f, 0.1f, 0.35f});
            glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 1.0f);
            glDepthMask(GL_TRUE); glDisable(GL_BLEND);
        }
        DrawCylinder(seg.position, p2, seg.radius, col);
    }
}

// ── Управление мышью ─────────────────────────────────────────────────────
void Viewport3D::HandleMouseInput(int vp_width, int vp_height, const NetworkModel& model) {
    bool hovered = ImGui::IsItemHovered();
    if (!hovered || guizmo_active_) {
        dragging_ = false;
        panning_ = false;
        return;
    }

    auto& io = ImGui::GetIO();
    bool shift = io.KeyShift;
    bool ctrl = io.KeyCtrl;

    // Выделение по клику на Image (IsItemClicked = IsItemHovered + IsMouseClicked)
    if (model.show_network && ImGui::IsItemClicked(ImGuiMouseButton_Left) && !shift && !ctrl && on_segment_selected) {
        ImVec2 mouse = ImGui::GetMousePos();
        ImVec2 item_min = ImGui::GetItemRectMin();
        float mx = mouse.x - item_min.x;
        float my = mouse.y - item_min.y;
        HitResult hit = CastRay(mx, my, vp_width, vp_height, model);
        if (hit.hit) {
            on_segment_selected(hit.segment_id);
            segment_was_clicked_ = true; // подавить поворот камеры для этого клика
        }
    }

    // Правый клик — контекстное меню (только без перетаскивания)
    if (model.show_network && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && !right_dragging_ && on_segment_right_clicked) {
        ImVec2 mouse = ImGui::GetMousePos();
        ImVec2 item_min = ImGui::GetItemRectMin();
        float mx = mouse.x - item_min.x;
        float my = mouse.y - item_min.y;
        HitResult hit = CastRay(mx, my, vp_width, vp_height, model);
        if (hit.hit) {
            on_segment_right_clicked(hit.segment_id);
        }
    }

    // Поворот/pan камеры левой кнопкой с порогом 3px
    if (!dragging_ && !segment_was_clicked_ && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3.0f)) {
        dragging_ = true;
        panning_ = shift || ctrl;
        last_mx_ = io.MousePos.x;
        last_my_ = io.MousePos.y;
    }
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        dragging_ = false;
        panning_ = false;
        segment_was_clicked_ = false;
    }

    // Панорамирование правой кнопкой с Ctrl
    if (!right_dragging_ && ctrl && ImGui::IsMouseDragging(ImGuiMouseButton_Right, 3.0f)) {
        right_dragging_ = true;
        last_mx_ = io.MousePos.x;
        last_my_ = io.MousePos.y;
    }
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
        right_dragging_ = false;
    }

    if (right_dragging_) {
        float dx = (float)(io.MousePos.x - last_mx_);
        float dy = (float)(io.MousePos.y - last_my_);
        last_mx_ = io.MousePos.x;
        last_my_ = io.MousePos.y;

        float pan_speed = camera_.distance * 0.002f;
        float cx = cosf(camera_.phi) * cosf(camera_.theta);
        float cz = cosf(camera_.phi) * sinf(-camera_.theta);
        float rx = -sinf(camera_.theta);
        float rz = -cosf(camera_.theta);
        camera_.target_x += (rx * dx + cx * dy) * pan_speed;
        camera_.target_z += (rz * dx + cz * dy) * pan_speed;
    }

    if (dragging_) {
        float dx = (float)(io.MousePos.x - last_mx_);
        float dy = (float)(io.MousePos.y - last_my_);
        last_mx_ = io.MousePos.x;
        last_my_ = io.MousePos.y;

        if (panning_) {
            float pan_speed = camera_.distance * 0.002f;
            float cx = cosf(camera_.phi) * cosf(camera_.theta);
            float cz = cosf(camera_.phi) * sinf(-camera_.theta);
            float rx = -sinf(camera_.theta);
            float rz = -cosf(camera_.theta);
            camera_.target_x += (rx * dx + cx * dy) * pan_speed;
            camera_.target_z += (rz * dx + cz * dy) * pan_speed;
        } else {
            camera_.theta -= dx * 0.005f;
            camera_.phi   += dy * 0.005f;
            camera_.phi = std::clamp(camera_.phi, -1.5f, 1.5f);
        }
    }

    if (io.MouseWheel != 0 && !guizmo_active_) {
        camera_.distance -= io.MouseWheel * std::max(camera_.distance * 0.1f, 10.0f);
        camera_.distance = std::clamp(camera_.distance, 1.0f, 50000.0f);
    }
}

// ── Guizmo для перемещения выделенного сегмента ──────────────────────────
void Viewport3D::RenderGuizmo(const NetworkModel& model, int vp_width, int vp_height) {
    auto* seg = model.find_segment(model.selected_id);
    if (!seg) {
        guizmo_active_ = false;
        snap_active_ = false;
        return;
    }

    // Переключение translate/rotate по клавише R
    if (ImGui::IsKeyPressed(ImGuiKey_R) && !guizmo_active_) {
        rotate_mode_ = !rotate_mode_;
    }

    // Центр сегмента (середина цилиндра)
    glm::vec3 center(seg->position.x + seg->direction.x * seg->length * 0.5f,
                     seg->position.y + seg->direction.y * seg->length * 0.5f,
                     seg->position.z + seg->direction.z * seg->length * 0.5f);

    glm::mat4 modelMatrix = glm::translate(glm::mat4(1.0f), center);
    glm::mat4 viewMatrix = GetViewMatrix(camera_);
    glm::mat4 projMatrix = GetProjMatrix(camera_, (float)vp_width / vp_height);

    ImGuizmo::SetOrthographic(false);
    ImGuizmo::SetDrawlist();

    ImVec2 item_min = ImGui::GetItemRectMin();
    ImVec2 item_max = ImGui::GetItemRectMax();
    ImGuizmo::SetRect(item_min.x, item_min.y, item_max.x - item_min.x, item_max.y - item_min.y);

    ImGuizmo::OPERATION op = rotate_mode_ ? ImGuizmo::OPERATION::ROTATE : ImGuizmo::OPERATION::TRANSLATE;

    ImGuizmo::Manipulate(
        glm::value_ptr(viewMatrix),
        glm::value_ptr(projMatrix),
        op,
        ImGuizmo::MODE::WORLD,
        glm::value_ptr(modelMatrix),
        nullptr,
        nullptr
    );

    bool using_gizmo = ImGuizmo::IsUsing();

    // Первый кадр gizmo-операции → сохраняем undo-снимок
    if (using_gizmo && !guizmo_active_ && on_gizmo_begin) {
        on_gizmo_begin();
    }

    // Обнаружение снапа при отпускании (только в режиме перемещения)
    if (snap_was_active_last_frame_ && !using_gizmo && on_segment_snapped) {
        on_segment_snapped(seg->id, snapped_segment_id_);
    }

    guizmo_active_ = using_gizmo;

    if (!using_gizmo) {
        rotate_started_ = false;
    }

    if (using_gizmo) {
        if (rotate_mode_ && on_segment_rotated) {
            // Сохраняем изначальное направление при старте вращения
            if (!rotate_started_) {
                LOG("info", "guizmo: rotate started on seg #%u dir=(%.2f,%.2f,%.2f)",
                    seg->id, seg->direction.x, seg->direction.y, seg->direction.z);
                old_rotation_dir_ = seg->direction;
                rotate_started_ = true;
            }
            // Извлекаем поворот из modelMatrix
            glm::vec3 old_dir(old_rotation_dir_.x, old_rotation_dir_.y, old_rotation_dir_.z);
            glm::mat3 rotMatrix(modelMatrix);
            glm::vec3 new_dir = glm::normalize(rotMatrix * old_dir);

            Vec3 new_direction = {new_dir.x, new_dir.y, new_dir.z};
            Vec3 old_direction = {old_dir.x, old_dir.y, old_dir.z};
            on_segment_rotated(seg->id, new_direction, old_direction);
        } else if (!rotate_mode_ && on_segment_moved) {
            Vec3 new_pos = { modelMatrix[3].x - seg->direction.x * seg->length * 0.5f,
                             modelMatrix[3].y - seg->direction.y * seg->length * 0.5f,
                             modelMatrix[3].z - seg->direction.z * seg->length * 0.5f };
            LOG("info", "guizmo: translate seg #%u center=(%.1f,%.1f,%.1f) new_base=(%.1f,%.1f,%.1f) rotate_mode=%d",
                seg->id, modelMatrix[3].x, modelMatrix[3].y, modelMatrix[3].z,
                new_pos.x, new_pos.y, new_pos.z, (int)rotate_mode_);

            // ── Поиск ближайшего эндпоинта другого сегмента ──
            snap_active_ = false;
            float best_dist = kSnapThreshold;
            Vec3 snapped_base = new_pos;
            Vec3 snap_target = {0, 0, 0};

            Vec3 mv_base = {new_pos.x, new_pos.y, new_pos.z};
            Vec3 mv_tip  = {new_pos.x + seg->direction.x * seg->length,
                            new_pos.y + seg->direction.y * seg->length,
                            new_pos.z + seg->direction.z * seg->length};

            for (const auto& other : model.segments) {
                if (other.id == seg->id) continue;
                Vec3 ob = GetSegmentBase(other);
                Vec3 ot = GetSegmentTip(other);

                float d_bb = Vec3Distance(mv_base, ob);
                float d_bt = Vec3Distance(mv_base, ot);
                float d_tb = Vec3Distance(mv_tip,  ob);
                float d_tt = Vec3Distance(mv_tip,  ot);

                if (d_bb < best_dist) {
                    best_dist = d_bb;
                    snapped_base = ob;
                    snap_target = ob;
                    snapped_segment_id_ = other.id;
                }
                if (d_bt < best_dist) {
                    // moving base → target tip: ставим базу на кончик цели (наращиваем цепь)
                    best_dist = d_bt;
                    snapped_base = ot;
                    snap_target = ot;
                    snapped_segment_id_ = other.id;
                }
                if (d_tb < best_dist) {
                    // moving tip → target base: ставим кончик на базу цели
                    best_dist = d_tb;
                    snapped_base = {ob.x - seg->direction.x * seg->length,
                                    ob.y - seg->direction.y * seg->length,
                                    ob.z - seg->direction.z * seg->length};
                    snap_target = ob;
                    snapped_segment_id_ = other.id;
                }
                if (d_tt < best_dist) {
                    // moving tip → target tip: ставим кончик на кончик цели
                    best_dist = d_tt;
                    snapped_base = {ot.x - seg->direction.x * seg->length,
                                    ot.y - seg->direction.y * seg->length,
                                    ot.z - seg->direction.z * seg->length};
                    snap_target = ot;
                    snapped_segment_id_ = other.id;
                }
            }

            if (best_dist < kSnapThreshold) {
                new_pos = snapped_base;
                snap_active_ = true;
                snap_target_ = snap_target;
            }

            on_segment_moved(seg->id, new_pos);
        }
    }

    snap_was_active_last_frame_ = snap_active_ && using_gizmo;
}

// ── Ray casting: пересечение луча с цилиндром ───────────────────────────
HitResult Viewport3D::CastRay(float mouse_x, float mouse_y,
                              int vp_width, int vp_height,
                              const NetworkModel& model) {
    HitResult best;
    best.distance = 1e9f;

    // Преобразование из экранных координат в луч
    float ndc_x = (2.0f * mouse_x) / vp_width - 1.0f;
    float ndc_y = 1.0f - (2.0f * mouse_y) / vp_height;

    glm::mat4 proj = GetProjMatrix(camera_, (float)vp_width / vp_height);
    glm::mat4 view = GetViewMatrix(camera_);
    glm::mat4 invVP = glm::inverse(proj * view);

    glm::vec4 near_point = invVP * glm::vec4(ndc_x, ndc_y, -1.0f, 1.0f);
    glm::vec4 far_point  = invVP * glm::vec4(ndc_x, ndc_y,  1.0f, 1.0f);
    near_point /= near_point.w;
    far_point  /= far_point.w;

    glm::vec3 origin(near_point);
    glm::vec3 dir = glm::normalize(glm::vec3(far_point) - origin);

    for (const auto& seg : model.segments) {
        // Цилиндр: ось от pos до pos + direction * length
        glm::vec3 A(seg.position.x, seg.position.y, seg.position.z);
        glm::vec3 B(seg.position.x + seg.direction.x * seg.length,
                    seg.position.y + seg.direction.y * seg.length,
                    seg.position.z + seg.direction.z * seg.length);
        float radius = seg.radius;

        // ── Тест луч-цилиндр ──
        glm::vec3 AB = B - A;
        float len_ab = glm::length(AB);
        if (len_ab > 0.0001f) {
            glm::vec3 AO = origin - A;
            glm::vec3 cross_dir_ab = glm::cross(dir, AB);
            float denom = glm::length(cross_dir_ab);
            if (denom >= 0.0001f) {
                float t = -glm::dot(glm::cross(AO, AB), cross_dir_ab) / (denom * denom);
                if (t > 0) {
                    float proj = glm::dot(dir * t + AO, AB) / glm::dot(AB, AB);
                    if (proj >= 0.0f && proj <= 1.0f) {
                        glm::vec3 closest = A + AB * proj;
                        glm::vec3 point_on_ray = origin + dir * t;
                        float dist = glm::length(point_on_ray - closest);
                        if (dist <= radius && t < best.distance) {
                            best.hit = true;
                            best.segment_id = seg.id;
                            best.distance = t;
                        }
                    }
                }
            }
        }

        // ── Тест луч-сфера на концах (для коротких/сферических сегментов — сома) ──
        // Тестируем сферы на обоих концах сегмента и в центре
        glm::vec3 sphere_centers[3] = { A, B, (A + B) * 0.5f };
        float sphere_r = radius * 0.8f;
        for (int sc = 0; sc < 3; sc++) {
            glm::vec3 oc = origin - sphere_centers[sc];
            float b_dot = glm::dot(oc, dir);
            float c_val = glm::dot(oc, oc) - sphere_r * sphere_r;
            float disc = b_dot * b_dot - c_val;
            if (disc >= 0) {
                float t_sphere = -b_dot - sqrtf(disc);
                if (t_sphere > 0 && t_sphere < best.distance) {
                    best.hit = true;
                    best.segment_id = seg.id;
                    best.distance = t_sphere;
                }
            }
        }
    }

    return best;
}

// ── Frustum culling helpers ────────────────────────────────────────────────
void Viewport3D::ExtractFrustumPlanes(const glm::mat4& vp) {
    // Левая плоскость
    frustum_planes_[0][0] = vp[0][3] + vp[0][0];
    frustum_planes_[0][1] = vp[1][3] + vp[1][0];
    frustum_planes_[0][2] = vp[2][3] + vp[2][0];
    frustum_planes_[0][3] = vp[3][3] + vp[3][0];
    // Правая
    frustum_planes_[1][0] = vp[0][3] - vp[0][0];
    frustum_planes_[1][1] = vp[1][3] - vp[1][0];
    frustum_planes_[1][2] = vp[2][3] - vp[2][0];
    frustum_planes_[1][3] = vp[3][3] - vp[3][0];
    // Нижняя
    frustum_planes_[2][0] = vp[0][3] + vp[0][1];
    frustum_planes_[2][1] = vp[1][3] + vp[1][1];
    frustum_planes_[2][2] = vp[2][3] + vp[2][1];
    frustum_planes_[2][3] = vp[3][3] + vp[3][1];
    // Верхняя
    frustum_planes_[3][0] = vp[0][3] - vp[0][1];
    frustum_planes_[3][1] = vp[1][3] - vp[1][1];
    frustum_planes_[3][2] = vp[2][3] - vp[2][1];
    frustum_planes_[3][3] = vp[3][3] - vp[3][1];
    // Ближняя
    frustum_planes_[4][0] = vp[0][3] + vp[0][2];
    frustum_planes_[4][1] = vp[1][3] + vp[1][2];
    frustum_planes_[4][2] = vp[2][3] + vp[2][2];
    frustum_planes_[4][3] = vp[3][3] + vp[3][2];
    // Дальняя
    frustum_planes_[5][0] = vp[0][3] - vp[0][2];
    frustum_planes_[5][1] = vp[1][3] - vp[1][2];
    frustum_planes_[5][2] = vp[2][3] - vp[2][2];
    frustum_planes_[5][3] = vp[3][3] - vp[3][2];

    // Нормализация плоскостей
    for (int i = 0; i < 6; i++) {
        float len = sqrtf(frustum_planes_[i][0] * frustum_planes_[i][0] +
                          frustum_planes_[i][1] * frustum_planes_[i][1] +
                          frustum_planes_[i][2] * frustum_planes_[i][2]);
        if (len > 1e-8f) {
            frustum_planes_[i][0] /= len;
            frustum_planes_[i][1] /= len;
            frustum_planes_[i][2] /= len;
            frustum_planes_[i][3] /= len;
        }
    }
}

bool Viewport3D::SphereInFrustum(Vec3 center, float radius) const {
    for (int i = 0; i < 6; i++) {
        float dist = frustum_planes_[i][0] * center.x +
                     frustum_planes_[i][1] * center.y +
                     frustum_planes_[i][2] * center.z +
                     frustum_planes_[i][3];
        if (dist < -radius) return false;
    }
    return true;
}

// ── Uniform grid spatial index ──────────────────────────────────────────
void Viewport3D::BuildSpatialGrid(const NetworkModel& model) {
    if (model.segments.empty()) { grid_cells_.clear(); return; }

    // Compute bounding box
    Vec3 bb_min = {1e9f, 1e9f, 1e9f}, bb_max = {-1e9f, -1e9f, -1e9f};
    for (auto& seg : model.segments) {
        Vec3 p = {seg.position.x, seg.position.y, seg.position.z};
        Vec3 q = {p.x + seg.direction.x * seg.length, p.y + seg.direction.y * seg.length, p.z + seg.direction.z * seg.length};
        float r = seg.radius;
        if (p.x-r < bb_min.x) bb_min.x = p.x-r; if (p.x+r > bb_max.x) bb_max.x = p.x+r;
        if (p.y-r < bb_min.y) bb_min.y = p.y-r; if (p.y+r > bb_max.y) bb_max.y = p.y+r;
        if (p.z-r < bb_min.z) bb_min.z = p.z-r; if (p.z+r > bb_max.z) bb_max.z = p.z+r;
        if (q.x-r < bb_min.x) bb_min.x = q.x-r; if (q.x+r > bb_max.x) bb_max.x = q.x+r;
        if (q.y-r < bb_min.y) bb_min.y = q.y-r; if (q.y+r > bb_max.y) bb_max.y = q.y+r;
        if (q.z-r < bb_min.z) bb_min.z = q.z-r; if (q.z+r > bb_max.z) bb_max.z = q.z+r;
    }
    // Add 10% margin
    Vec3 extent = {bb_max.x - bb_min.x, bb_max.y - bb_min.y, bb_max.z - bb_min.z};
    bb_min.x -= extent.x * 0.05f; bb_max.x += extent.x * 0.05f;
    bb_min.y -= extent.y * 0.05f; bb_max.y += extent.y * 0.05f;
    bb_min.z -= extent.z * 0.05f; bb_max.z += extent.z * 0.05f;
    extent = {bb_max.x - bb_min.x, bb_max.y - bb_min.y, bb_max.z - bb_min.z};

    grid_min_ = bb_min; grid_max_ = bb_max;
    cell_size_ = {extent.x / grid_dim_, extent.y / grid_dim_, extent.z / grid_dim_};
    if (cell_size_.x < 1.0f) cell_size_.x = 1.0f;
    if (cell_size_.y < 1.0f) cell_size_.y = 1.0f;
    if (cell_size_.z < 1.0f) cell_size_.z = 1.0f;

    grid_cells_.clear();
    grid_cells_.resize(grid_dim_ * grid_dim_ * grid_dim_);

    for (size_t i = 0; i < model.segments.size(); i++) {
        auto& seg = model.segments[i];
        Vec3 center = {seg.position.x + seg.direction.x * seg.length * 0.5f,
                       seg.position.y + seg.direction.y * seg.length * 0.5f,
                       seg.position.z + seg.direction.z * seg.length * 0.5f};
        float r = seg.length * 0.5f + seg.radius;
        // Assign to cells overlapping bounding sphere
        int cx_min = (int)((center.x - r - grid_min_.x) / cell_size_.x);
        int cy_min = (int)((center.y - r - grid_min_.y) / cell_size_.y);
        int cz_min = (int)((center.z - r - grid_min_.z) / cell_size_.z);
        int cx_max = (int)((center.x + r - grid_min_.x) / cell_size_.x);
        int cy_max = (int)((center.y + r - grid_min_.y) / cell_size_.y);
        int cz_max = (int)((center.z + r - grid_min_.z) / cell_size_.z);
        if (cx_min < 0) cx_min = 0; if (cy_min < 0) cy_min = 0; if (cz_min < 0) cz_min = 0;
        if (cx_max >= grid_dim_) cx_max = grid_dim_-1;
        if (cy_max >= grid_dim_) cy_max = grid_dim_-1;
        if (cz_max >= grid_dim_) cz_max = grid_dim_-1;

        for (int cz = cz_min; cz <= cz_max; cz++)
        for (int cy = cy_min; cy <= cy_max; cy++)
        for (int cx = cx_min; cx <= cx_max; cx++) {
            int idx = (cz * grid_dim_ + cy) * grid_dim_ + cx;
            if (idx >= 0 && idx < (int)grid_cells_.size())
                grid_cells_[idx].segment_indices.push_back(i);
        }
    }
    grid_dirty_ = false;
}

bool Viewport3D::CellInFrustum(int cx, int cy, int cz) const {
    Vec3 cell_center = {grid_min_.x + (cx + 0.5f) * cell_size_.x,
                        grid_min_.y + (cy + 0.5f) * cell_size_.y,
                        grid_min_.z + (cz + 0.5f) * cell_size_.z};
    float cell_r = (cell_size_.x + cell_size_.y + cell_size_.z) * 0.33f;
    return SphereInFrustum(cell_center, cell_r);
}

void Viewport3D::ComputeSegmentModel(const SegmentSnapshot& seg,
                                      float* out_model16, float& out_radius) {
    SegmentModel::Compute(seg, out_model16, out_radius);
}

// ── Основной рендер ─────────────────────────────────────────────────────
void Viewport3D::Render(const NetworkModel& model, int width, int height, bool live_simulation,
                         const HistologyConfig* histo_cfg) {
    if (width <= 0 || height <= 0) return;

    // DEBUG: ловим NaN в данных модели
    static int nan_log_count = 0;
    if (nan_log_count < 50) {
        for (size_t i = 0; i < model.segments.size(); i++) {
            auto& s = model.segments[i];
            if (std::isnan(s.position.x) || std::isnan(s.position.y) || std::isnan(s.position.z)) {
                LOG("error", "NAN_POS: seg=%zu pos=(%.1f,%.1f,%.1f)", i, s.position.x, s.position.y, s.position.z);
                nan_log_count++;
            }
            if (std::isnan(s.V_m)) {
                LOG("error", "NAN_VM: seg=%zu Vm=%.2f", i, s.V_m);
                nan_log_count++;
            }
            if (std::isnan(s.I_buffer)) {
                LOG("error", "NAN_IBUF: seg=%zu I_buf=%.6f", i, s.I_buffer);
                nan_log_count++;
            }
        }
    }
    // DEBUG: ловим нулевой FBO или проблемы рендера
    static int fbo_log_count = 0;
    if (fbo_log_count < 3 && fbo_) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
        GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (st != GL_FRAMEBUFFER_COMPLETE) {
            LOG("error", "FBO_BAD: status=0x%x w=%d h=%d", st, width, height);
            fbo_log_count++;
        }
    }

    SetupFramebuffer(width, height);

    // ── Рендер в FBO ──
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glViewport(0, 0, width, height);
    glDisable(GL_SCISSOR_TEST);  // ImGui может оставить активным → glClear очищает частично
    glClearColor(0.08f, 0.08f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    glm::mat4 view = GetViewMatrix(camera_);
    glm::mat4 proj = GetProjMatrix(camera_, (float)width / height);
    glm::vec3 eye(camera_.target_x + cosf(camera_.phi) * sinf(camera_.theta) * camera_.distance,
                  camera_.target_y + sinf(camera_.phi) * camera_.distance,
                  camera_.target_z + cosf(camera_.phi) * cosf(camera_.theta) * camera_.distance);

    glUseProgram(shader_program_);
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    glUniform3f(glGetUniformLocation(shader_program_, "uViewPos"), eye.x, eye.y, eye.z);
    glUniform3f(glGetUniformLocation(shader_program_, "uLightDir"), 0.5f, 0.8f, 0.4f);
    glUniform1f(glGetUniformLocation(shader_program_, "uAmbient"), 0.25f);
    glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 1.0f);
    glUniform3f(glGetUniformLocation(shader_program_, "uColor"), 1.0f, 1.0f, 1.0f);
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusBottom"), 1.0f);
    glUniform1f(glGetUniformLocation(shader_program_, "uRadiusTop"), 1.0f);

    // ── Сетка ──
    if (model.show_grid) {
        DrawGrid();
    }

    // ── Кастомные 3D-сцены (тело головастика, среда обитания) ──
    for (auto& [key, func] : scene_renderers_) {
        func(view, proj);
    }

    if (model.show_network) {

    // ── Сегменты (instanced + frustum culling) ──
    {
        static size_t last_seg_count = 0;
        static uint32_t last_selected = 0;
        if (model.segments.size() != last_seg_count || model.selected_id != last_selected) {
            LOG("info", "viewport: rendering %zu segments, selected=%u, grid=%d",
                model.segments.size(), model.selected_id, (int)model.show_grid);
            last_seg_count = model.segments.size();
            last_selected = model.selected_id;
        }
    }

    // ── Извлечение frustum-плоскостей (нужны всем режимам) ──
    glm::mat4 vp = proj * view;
    ExtractFrustumPlanes(vp);

    // Проверяем, нужно ли пересчитать кеш model-матриц и ID→index
    bool need_recompute = model.dirty || model.segments.size() != cached_seg_count_;
    if (need_recompute) {
        // ID→index маппинг (первым — нужен для taper)
        seg_id_to_index_.clear();
        seg_id_to_index_.reserve(model.segments.size());  // без инкрементального rehash
        for (size_t i = 0; i < model.segments.size(); i++)
            seg_id_to_index_[model.segments[i].id] = i;

        cached_models_.resize(model.segments.size() * 16);
        cached_radii_.resize(model.segments.size());
        cached_taper_radii_.resize(model.segments.size());
        for (size_t i = 0; i < model.segments.size(); i++) {
            ComputeSegmentModel(model.segments[i], &cached_models_[i * 16], cached_radii_[i]);
            cached_taper_radii_[i] = cached_radii_[i];  // default = bottom
        }
        // Био-taper: верхний радиус = радиус connected сегмента (один проход O(conn))
        for (const auto& c : model.connections) {
            auto it_a = seg_id_to_index_.find(c.segment_a);
            auto it_b = seg_id_to_index_.find(c.segment_b);
            if (it_a != seg_id_to_index_.end() && it_b != seg_id_to_index_.end())
                cached_taper_radii_[it_a->second] = cached_radii_[it_b->second];
        }
        cached_seg_count_ = model.segments.size();
        cached_dirty_ = model.dirty;
    }

    // ── Instanced-рендеринг — только в Фактическом режиме ──
    if (model.histology_mode != HistologyMode::HISTO_MINIMALISTIC) {

    // ── Spatial grid (перестраиваем при изменении модели) ──
    if (grid_dirty_ || need_recompute) BuildSpatialGrid(model);

    // ── Joint-кеш (модельные матрицы — при изменении модели; LOD-группы — каждый кадр) ──
    bool need_joint_rebuild = need_recompute || model.connections.size() != cached_joint_conn_count_
                              || model.show_glial_connections != cached_show_glial_;
    if (need_joint_rebuild) {
        cached_joints_.clear();
        cached_joints_.reserve(model.connections.size());  // без реаллокаций
        // Быстрый distance cull: стыки дальше этого радиуса от камеры — пропускаем
        float cull_dist2 = (camera_.distance + 3000.0f) * (camera_.distance + 3000.0f);
        for (const auto& conn : model.connections) {
            auto it_a = seg_id_to_index_.find(conn.segment_a);
            auto it_b = seg_id_to_index_.find(conn.segment_b);
            if (it_a == seg_id_to_index_.end() || it_b == seg_id_to_index_.end()) continue;
            if (conn.is_intracellular == 0 && !model.show_glial_connections) continue;  // glia EXTRA_ONLY
            const auto& seg_a = model.segments[it_a->second];
            const auto& seg_b = model.segments[it_b->second];

            Vec3 a_base = GetSegmentBase(seg_a);
            Vec3 a_tip  = GetSegmentTip(seg_a);
            Vec3 b_base = GetSegmentBase(seg_b);
            Vec3 b_tip  = GetSegmentTip(seg_b);

            float d1 = Vec3Distance(a_base, b_base);
            float d2 = Vec3Distance(a_base, b_tip);
            float d3 = Vec3Distance(a_tip,  b_base);
            float d4 = Vec3Distance(a_tip,  b_tip);

            Vec3 pA = a_base, pB = b_base;
            float best = d1;
            if (d2 < best) { best = d2; pA = a_base; pB = b_tip; }
            if (d3 < best) { best = d3; pA = a_tip;  pB = b_base; }
            if (d4 < best) { best = d4; pA = a_tip;  pB = b_tip; }

            // Быстрый frustum/distance cull по мидпойнту
            float mx = (pA.x + pB.x) * 0.5f, my = (pA.y + pB.y) * 0.5f, mz = (pA.z + pB.z) * 0.5f;
            float d2cam = (mx-eye.x)*(mx-eye.x) + (my-eye.y)*(my-eye.y) + (mz-eye.z)*(mz-eye.z);
            if (d2cam > cull_dist2) continue;

            glm::vec3 dirAB(pB.x - pA.x, pB.y - pA.y, pB.z - pA.z);
            float dist = glm::length(dirAB);
            if (dist < 0.001f) {
                glm::vec3 parentDir(seg_a.direction.x, seg_a.direction.y, seg_a.direction.z);
                dirAB = parentDir * 0.02f;
                dist = 0.02f;
                pB = {pA.x + dirAB.x, pA.y + dirAB.y, pA.z + dirAB.z};
            }
            glm::vec3 n = dirAB / dist;
            float push = std::min(dist * 0.1f, 0.05f);
            glm::vec3 pa(pA.x + n.x * push, pA.y + n.y * push, pA.z + n.z * push);
            glm::vec3 pb(pB.x - n.x * push, pB.y - n.y * push, pB.z - n.z * push);

            glm::vec3 dir = pb - pa;
            float len = glm::length(dir);
            if (len < 0.0001f) continue;
            glm::vec3 mid = (pa + pb) * 0.5f;

            glm::vec3 yAxis(0, 1, 0);
            glm::vec3 ndir = glm::normalize(dir);
            glm::vec3 axis = glm::normalize(glm::cross(yAxis, ndir));
            float angle = acosf(glm::dot(yAxis, ndir));

            glm::mat4 rotScale(1.0f);
            if (glm::length(axis) > 0.0001f)
                rotScale = glm::rotate(rotScale, angle, glm::normalize(axis));
            rotScale = glm::scale(rotScale, glm::vec3(1.0f, len, 1.0f));
            glm::mat4 modelMat = glm::translate(glm::mat4(1.0f), mid) * rotScale;

            JointInstance ji;
            const float* src = glm::value_ptr(modelMat);
            for (int i = 0; i < 16; i++) ji.model[i] = src[i];
            ji.r_bottom = seg_a.radius;
            ji.r_top    = seg_b.radius;
            ji.seg_a_index = it_a->second;
            cached_joints_.push_back(ji);
        }
        cached_joint_conn_count_ = model.connections.size();
        cached_show_glial_ = model.show_glial_connections;
    }
    // LOD-группировка — каждый кадр (зависит от позиции камеры)
    for (int lod = 0; lod < kLODLevels; lod++) joint_groups_[lod].clear();
    if (model.show_smooth_joints && model.histology_mode != HistologyMode::HISTO_MINIMALISTIC) {
        for (size_t ji = 0; ji < cached_joints_.size(); ji++) {
            const auto& j = cached_joints_[ji];
            // Мидпойнт стыка = translation-компонент модельной матрицы (col3 = j.model[12,13,14])
            float dx = j.model[12] - eye.x;
            float dy = j.model[13] - eye.y;
            float dz = j.model[14] - eye.z;
            float cam_dist = sqrtf(dx*dx + dy*dy + dz*dz);
            int lod = (cam_dist < kLOD0MaxDist) ? 0 : (cam_dist < kLOD1MaxDist) ? 1 : 2;
            joint_groups_[lod].push_back(ji);
        }
    }

    std::vector<size_t> type_groups[5][kLODLevels];  // [type][lod]
    std::vector<bool> visited(model.segments.size(), false);

    // Frustum culling через spatial grid: O(N_visible) вместо O(N)
    for (int cz = 0; cz < grid_dim_; cz++)
    for (int cy = 0; cy < grid_dim_; cy++)
    for (int cx = 0; cx < grid_dim_; cx++) {
        if (!CellInFrustum(cx, cy, cz)) continue;
        int cell_idx = (cz * grid_dim_ + cy) * grid_dim_ + cx;
        if (cell_idx >= (int)grid_cells_.size()) continue;

        for (size_t seg_i : grid_cells_[cell_idx].segment_indices) {
            if (visited[seg_i]) continue;
            visited[seg_i] = true;

            const auto& seg = model.segments[seg_i];
            if (seg.id == model.selected_id) continue;

            // Точная проверка (bounding sphere vs frustum)
            Vec3 seg_center = {
                seg.position.x + seg.direction.x * seg.length * 0.5f,
                seg.position.y + seg.direction.y * seg.length * 0.5f,
                seg.position.z + seg.direction.z * seg.length * 0.5f
            };
            float bounding_r = seg.length * 0.5f + seg.radius;
            if (!SphereInFrustum(seg_center, bounding_r)) continue;

            // Per-segment LOD по расстоянию до камеры
            float dx = seg_center.x - eye.x;
            float dy = seg_center.y - eye.y;
            float dz = seg_center.z - eye.z;
            float dist = sqrtf(dx*dx + dy*dy + dz*dz);
            int lod = (dist < kLOD0MaxDist) ? 0 : (dist < kLOD1MaxDist) ? 1 : 2;

            type_groups[(int)seg.type][lod].push_back(seg_i);
        }
    }

    // ── Instanced отрисовка тел цилиндров по группам ──
    glUseProgram(instanced_shader_);
    glUniformMatrix4fv(glGetUniformLocation(instanced_shader_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(instanced_shader_, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    glUniform3f(glGetUniformLocation(instanced_shader_, "uViewPos"), eye.x, eye.y, eye.z);
    glUniform3f(glGetUniformLocation(instanced_shader_, "uLightDir"), 0.5f, 0.8f, 0.4f);
    glUniform1f(glGetUniformLocation(instanced_shader_, "uAmbient"), 0.25f);
    glUniform1f(glGetUniformLocation(instanced_shader_, "uAlpha"), 1.0f);
    glUniform3f(glGetUniformLocation(instanced_shader_, "uColor"), 1.0f, 1.0f, 1.0f);

    // ── LOD: при дальнем плане пропускаем тонкие структуры ──────────
    bool skip_thin = (camera_.distance > 3000.0f);      // только сомы и синапсы
    bool skip_dendrites = (camera_.distance > 1500.0f); // без дендритов
    bool is_bio = (model.histology_mode == HistologyMode::HISTO_BIOLOGICAL);

    const size_t stride = kInstanceStride;
    auto setInstancedAttr = [](int loc, int comps, size_t offset) {
        glVertexAttribPointer(loc, comps, GL_FLOAT, GL_FALSE, (GLsizei)stride,
                              (const void*)offset);
        glEnableVertexAttribArray(loc);
        glVertexAttribDivisor(loc, 1);
    };

    for (int type = 0; type < 5; type++) {
        if (skip_thin && (type == (int)SegmentType::DENDRITE || type == (int)SegmentType::AXON))
            continue;
        if (skip_dendrites && type == (int)SegmentType::DENDRITE)
            continue;

        bool is_soma = (static_cast<SegmentType>(type) == SegmentType::SOMA);

        for (int lod = 0; lod < kLODLevels; lod++) {
            size_t count = type_groups[type][lod].size();
            if (count == 0) continue;

        // Заполняем instance-буфер
        size_t floats_needed = count * (kInstanceStride / sizeof(float));
        if (instance_buffer_.size() < floats_needed)
            instance_buffer_.resize(floats_needed);

        size_t out_idx = 0;
        for (size_t seg_idx : type_groups[type][lod]) {
            const auto& seg = model.segments[seg_idx];

            // Берем model-матрицу и радиус из кеша
            const float* model16 = &cached_models_[seg_idx * 16];
            float r_bottom = cached_radii_[seg_idx];
            float r_top = is_bio ? cached_taper_radii_[seg_idx] : r_bottom;

            // Цвет: хотмэп или структурный + подсветка активности
            Color col = GetSegmentColorMulti(seg, model);
            if (live_simulation)
                col = ApplyActivityToBase(col, seg.V_m, seg.prev_V_m, model.activity_step_mv, model.activity_source);

            // Запись в буфер (stride = 21 floats = 84 bytes)
            float* dst = &instance_buffer_[out_idx];
            for (int c = 0; c < 4; c++) {
                dst[0 + c] = model16[0 + c];   // col0
                dst[4 + c] = model16[4 + c];   // col1
                dst[8 + c] = model16[8 + c];   // col2
                dst[12 + c] = model16[12 + c]; // col3
            }
            dst[16] = col.r; dst[17] = col.g; dst[18] = col.b;
            dst[19] = r_bottom;
            dst[20] = r_top;
            out_idx += kInstanceStride / sizeof(float);
        }

        // Загружаем в VBO
        glBindBuffer(GL_ARRAY_BUFFER, instance_vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, out_idx * sizeof(float), instance_buffer_.data());

        // Выбираем VAO: сфера для сомы, цилиндр для остальных — с учётом LOD
        unsigned int vao = is_soma ? sphere_lod_[lod].vao : cylinder_lod_[lod].vao;
        unsigned int idx_count = is_soma ? sphere_lod_[lod].index_count : cylinder_lod_[lod].index_count;
        glBindVertexArray(vao);

        setInstancedAttr(3, 4, 0);
        setInstancedAttr(4, 4, 16);
        setInstancedAttr(5, 4, 32);
        setInstancedAttr(6, 4, 48);
        setInstancedAttr(7, 3, 64);
        setInstancedAttr(8, 1, 76);
        setInstancedAttr(9, 1, 80);

        glDrawElementsInstanced(GL_TRIANGLES, idx_count,
                                GL_UNSIGNED_INT, nullptr, (GLsizei)count);

        // ── Instanced отрисовка торцевых дисков (caps) — только не для сом ──
        if (is_soma) continue;
        // Строим матрицы нижних и верхних торцов из model-матриц сегментов
        static thread_local std::vector<float> cap_buffer;
        size_t cap_floats = count * (kInstanceStride / sizeof(float));

        auto setupDiscInstanced = [&](glm::mat4 (*cap_xform)(const glm::mat4&)) {
            cap_buffer.resize(cap_floats);
            size_t ci = 0;
            for (size_t seg_idx : type_groups[type][lod]) {
                const float* model16 = &cached_models_[seg_idx * 16];
                float radius = cached_radii_[seg_idx];
                const auto& seg = model.segments[seg_idx];
                Color col = GetSegmentColorMulti(seg, model);
                if (live_simulation)
                    col = ApplyActivityToBase(col, seg.V_m, seg.prev_V_m, model.activity_step_mv, model.activity_source);

                glm::mat4 M = glm::make_mat4(model16);
                glm::mat4 capM = cap_xform(M);
                const float* src = glm::value_ptr(capM);
                float* dst = &cap_buffer[ci];
                for (int c = 0; c < 4; c++) {
                    dst[0+c] = src[0+c]; dst[4+c] = src[4+c];
                    dst[8+c] = src[8+c]; dst[12+c] = src[12+c];
                }
                dst[16] = col.r; dst[17] = col.g; dst[18] = col.b;
                dst[19] = radius;
                dst[20] = radius;
                ci += kInstanceStride / sizeof(float);
            }
            glBindBuffer(GL_ARRAY_BUFFER, instance_vbo_);
            glBufferSubData(GL_ARRAY_BUFFER, 0, ci * sizeof(float), cap_buffer.data());
            glBindVertexArray(disc_lod_[lod].vao);
            setInstancedAttr(3, 4, 0);
            setInstancedAttr(4, 4, 16);
            setInstancedAttr(5, 4, 32);
            setInstancedAttr(6, 4, 48);
            setInstancedAttr(7, 3, 64);
            setInstancedAttr(8, 1, 76);
            setInstancedAttr(9, 1, 80);
            glDrawElementsInstanced(GL_TRIANGLES, disc_lod_[lod].index_count,
                                    GL_UNSIGNED_INT, nullptr, (GLsizei)count);
            for (int loc = 3; loc <= 9; loc++)
                glVertexAttribDivisor(loc, 0);
            glBindVertexArray(0);
        };

        // Нижний торец: M * T(0, -0.5, 0) * R(180°, X)
        setupDiscInstanced([](const glm::mat4& M) {
            return M * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.5f, 0.0f))
                     * glm::rotate(glm::mat4(1.0f), glm::radians(180.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        });

        // Верхний торец: M * T(0, 0.5, 0)
        setupDiscInstanced([](const glm::mat4& M) {
            return M * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.5f, 0.0f));
        });

        // Сбрасываем divisor обратно (на всякий случай)
        for (int loc = 3; loc <= 9; loc++)
            glVertexAttribDivisor(loc, 0);

        glBindVertexArray(0);
        } // end lod loop
    } // end type loop

    // ── Instanced отрисовка frustum-стыков ────────────────────────────
    // В HISTO_BIOLOGICAL режиме стыки не нужны — сегменты уже tapered
    if (model.show_smooth_joints && !is_bio) {
        for (int lod = 0; lod < kLODLevels; lod++) {
            size_t count = joint_groups_[lod].size();
            if (count == 0) continue;

            size_t floats_needed = count * (kInstanceStride / sizeof(float));
            if (instance_buffer_.size() < floats_needed)
                instance_buffer_.resize(floats_needed);

            size_t out_idx = 0;
            for (size_t ji : joint_groups_[lod]) {
                const auto& j = cached_joints_[ji];
                const auto& seg_a = model.segments[j.seg_a_index];
                Color col = GetSegmentColorMulti(seg_a, model);
                if (live_simulation)
                    col = ApplyActivityToBase(col, seg_a.V_m, seg_a.prev_V_m,
                                              model.activity_step_mv, model.activity_source);

                float* dst = &instance_buffer_[out_idx];
                for (int c = 0; c < 16; c++) dst[c] = j.model[c];
                dst[16] = col.r; dst[17] = col.g; dst[18] = col.b;
                dst[19] = j.r_bottom;
                dst[20] = j.r_top;
                out_idx += kInstanceStride / sizeof(float);
            }

            glBindBuffer(GL_ARRAY_BUFFER, instance_vbo_);
            glBufferSubData(GL_ARRAY_BUFFER, 0, out_idx * sizeof(float), instance_buffer_.data());
            glBindVertexArray(cylinder_lod_[lod].vao);
            setInstancedAttr(3, 4, 0);
            setInstancedAttr(4, 4, 16);
            setInstancedAttr(5, 4, 32);
            setInstancedAttr(6, 4, 48);
            setInstancedAttr(7, 3, 64);
            setInstancedAttr(8, 1, 76);
            setInstancedAttr(9, 1, 80);
            glDrawElementsInstanced(GL_TRIANGLES, cylinder_lod_[lod].index_count,
                                    GL_UNSIGNED_INT, nullptr, (GLsizei)count);
            for (int loc = 3; loc <= 9; loc++)
                glVertexAttribDivisor(loc, 0);
            glBindVertexArray(0);
        }
    }

    // ── Instanced отрисовка синаптических облаков (сферы в щели) ──────
    {
        bool any_nt = false;
        for (int i = 0; i < NT_COUNT; i++) if (model.show_nts[i]) { any_nt = true; break; }
        if (any_nt) {
            // Группировка синапсов по LOD
            for (int lod = 0; lod < kLODLevels; lod++) synapse_cloud_groups_[lod].clear();
            for (size_t si = 0; si < model.synapses.size(); si++) {
                const auto& syn = model.synapses[si];
                float mx = (syn.pre_pos.x + syn.post_pos.x) * 0.5f;
                float my = (syn.pre_pos.y + syn.post_pos.y) * 0.5f;
                float mz = (syn.pre_pos.z + syn.post_pos.z) * 0.5f;
                float dx = mx - eye.x, dy = my - eye.y, dz = mz - eye.z;
                float dist = sqrtf(dx*dx + dy*dy + dz*dz);
                int lod = (dist < kLOD0MaxDist) ? 0 : (dist < kLOD1MaxDist) ? 1 : 2;
                synapse_cloud_groups_[lod].push_back(si);
            }
            // Отрисовка по LOD
            for (int lod = 0; lod < kLODLevels; lod++) {
                size_t count = synapse_cloud_groups_[lod].size();
                if (count == 0) continue;
                size_t floats_needed = count * (kInstanceStride / sizeof(float));
                if (instance_buffer_.size() < floats_needed)
                    instance_buffer_.resize(floats_needed);

                size_t out_idx = 0;
                for (size_t si : synapse_cloud_groups_[lod]) {
                    const auto& syn = model.synapses[si];
                    float mx = (syn.pre_pos.x + syn.post_pos.x) * 0.5f;
                    float my = (syn.pre_pos.y + syn.post_pos.y) * 0.5f;
                    float mz = (syn.pre_pos.z + syn.post_pos.z) * 0.5f;
                    // Концентрация NT определяет размер облака
                    float nt_conc = syn.cleft_nt[0];
                    float cloud_r = 0.15f + nt_conc * 0.3f;
                    Color col = NtToColor(syn.cleft_nt[0], 1.0f);

                    // Модельная матрица: translate(mid) * uniform_scale(cloud_r)
                    glm::mat4 M = glm::translate(glm::mat4(1.0f), glm::vec3(mx, my, mz))
                                * glm::scale(glm::mat4(1.0f), glm::vec3(cloud_r, cloud_r, cloud_r));
                    const float* src = glm::value_ptr(M);
                    float* dst = &instance_buffer_[out_idx];
                    for (int c = 0; c < 16; c++) dst[c] = src[c];
                    dst[16] = col.r; dst[17] = col.g; dst[18] = col.b;
                    dst[19] = 1.0f;   // radius_bottom (сфера: uniform scale в model, шейдер ×1)
                    dst[20] = 1.0f;   // radius_top
                    out_idx += kInstanceStride / sizeof(float);
                }

                glBindBuffer(GL_ARRAY_BUFFER, instance_vbo_);
                glBufferSubData(GL_ARRAY_BUFFER, 0, out_idx * sizeof(float), instance_buffer_.data());
                glBindVertexArray(sphere_lod_[lod].vao);
                setInstancedAttr(3, 4, 0);
                setInstancedAttr(4, 4, 16);
                setInstancedAttr(5, 4, 32);
                setInstancedAttr(6, 4, 48);
                setInstancedAttr(7, 3, 64);
                setInstancedAttr(8, 1, 76);
                setInstancedAttr(9, 1, 80);
                glDrawElementsInstanced(GL_TRIANGLES, sphere_lod_[lod].index_count,
                                        GL_UNSIGNED_INT, nullptr, (GLsizei)count);
                for (int loc = 3; loc <= 9; loc++)
                    glVertexAttribDivisor(loc, 0);
                glBindVertexArray(0);
            }
        }
    }

    // ── Instanced отрисовка пресинаптических бутонов (boutons) ────────
    {
        // Бутоны — варикозности аксона на pre-позициях синапсов
        for (int lod = 0; lod < kLODLevels; lod++) bouton_groups_[lod].clear();
        for (size_t si = 0; si < model.synapses.size(); si++) {
            const auto& syn = model.synapses[si];
            // Только химические синапсы имеют бутоны
            if (syn.type != SynapseType::CHEMICAL) continue;
            float dx = syn.pre_pos.x - eye.x;
            float dy = syn.pre_pos.y - eye.y;
            float dz = syn.pre_pos.z - eye.z;
            float dist = sqrtf(dx*dx + dy*dy + dz*dz);
            int lod = (dist < kLOD0MaxDist) ? 0 : (dist < kLOD1MaxDist) ? 1 : 2;
            bouton_groups_[lod].push_back(si);
        }
        for (int lod = 0; lod < kLODLevels; lod++) {
            size_t count = bouton_groups_[lod].size();
            if (count == 0) continue;
            size_t floats_needed = count * (kInstanceStride / sizeof(float));
            if (instance_buffer_.size() < floats_needed)
                instance_buffer_.resize(floats_needed);

            size_t out_idx = 0;
            for (size_t si : bouton_groups_[lod]) {
                const auto& syn = model.synapses[si];
                // Бутон: малая сфера на pre-позиции
                float bouton_r = 0.25f;  // ~1/4 типичного радиуса сегмента
                glm::mat4 M = glm::translate(glm::mat4(1.0f),
                    glm::vec3(syn.pre_pos.x, syn.pre_pos.y, syn.pre_pos.z))
                    * glm::scale(glm::mat4(1.0f), glm::vec3(bouton_r, bouton_r, bouton_r));
                const float* src = glm::value_ptr(M);
                float* dst = &instance_buffer_[out_idx];
                for (int c = 0; c < 16; c++) dst[c] = src[c];
                // Цвет бутона — по типу синапса
                switch (syn.type) {
                    case SynapseType::CHEMICAL:   dst[16]=0.3f; dst[17]=0.8f; dst[18]=0.3f; break;
                    case SynapseType::ELECTRICAL: dst[16]=0.3f; dst[17]=0.5f; dst[18]=1.0f; break;
                    case SynapseType::BRIDGE:     dst[16]=1.0f; dst[17]=0.6f; dst[18]=0.1f; break;
                    default: dst[16]=0.5f; dst[17]=0.5f; dst[18]=0.5f; break;
                }
                dst[19] = 1.0f;  // radius_bottom
                dst[20] = 1.0f;  // radius_top
                out_idx += kInstanceStride / sizeof(float);
            }

            glBindBuffer(GL_ARRAY_BUFFER, instance_vbo_);
            glBufferSubData(GL_ARRAY_BUFFER, 0, out_idx * sizeof(float), instance_buffer_.data());
            glBindVertexArray(sphere_lod_[lod].vao);
            setInstancedAttr(3, 4, 0);
            setInstancedAttr(4, 4, 16);
            setInstancedAttr(5, 4, 32);
            setInstancedAttr(6, 4, 48);
            setInstancedAttr(7, 3, 64);
            setInstancedAttr(8, 1, 76);
            setInstancedAttr(9, 1, 80);
            glDrawElementsInstanced(GL_TRIANGLES, sphere_lod_[lod].index_count,
                                    GL_UNSIGNED_INT, nullptr, (GLsizei)count);
            for (int loc = 3; loc <= 9; loc++)
                glVertexAttribDivisor(loc, 0);
            glBindVertexArray(0);
        }
    }

    } // end if not minimalistic (instanced rendering)

    glBindBuffer(GL_ARRAY_BUFFER, 0);

    // ── Выделенный сегмент ──
    if (model.selected_id != 0) {
        const auto* sel_seg = model.find_segment(model.selected_id);
        if (sel_seg) {
            glUseProgram(shader_program_);
            // Явно восстанавливаем view/proj/alpha — после instanced-рендера
            // юниформы могли быть перезаписаны другими шейдерами
            glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
            glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 1.0f);
            if (model.histology_mode == HistologyMode::HISTO_MINIMALISTIC) {
                Color col = GetSegmentColorMulti(*sel_seg, model);
                if (live_simulation)
                    col = ApplyActivityToBase(col, sel_seg->V_m, sel_seg->prev_V_m, model.activity_step_mv, model.activity_source);
                // Halo
                if (model.show_selection_halo) {
                    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                    glDepthMask(GL_FALSE);
                    glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 0.35f);
                    DrawSphere(sel_seg->position, 1.5f, {1.0f, 0.85f, 0.1f, 0.35f});
                    glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 1.0f);
                    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
                }
                if (sel_seg->type != SegmentType::SOMA) {
                    Vec3 tip = GetSegmentTip(*sel_seg);
                    DrawCylinder(sel_seg->position, tip, 0.4f, col);
                } else {
                    DrawSphere(sel_seg->position, 2.5f, col);
                }
            } else {
                DrawSegment(*sel_seg, model, true, model.show_wireframe, live_simulation);
            }
        }
    }

    // ── Минималистичный рендеринг: сомы кружками, отростки линиями, синапсы точками ──
    if (model.histology_mode == HistologyMode::HISTO_MINIMALISTIC) {
        glUseProgram(shader_program_);

        // Флаг: есть ли нейронная группировка
        bool have_neurons = !model.neurons.empty();

        if (have_neurons) {
            // ── Группировка по нейронам ──
            for (const auto& neuron : model.neurons) {
                if (neuron.segment_count == 0) continue;

                // Сома: только если soma_index действительно указывает на SOMA
                uint32_t soma_abs = neuron.segment_start + neuron.soma_index;
                bool soma_valid = soma_abs < model.segments.size()
                               && model.segments[soma_abs].type == SegmentType::SOMA
                               && model.segments[soma_abs].id != model.selected_id;

                if (soma_valid) {
                    const auto& soma = model.segments[soma_abs];
                    if (SphereInFrustum(soma.position, 3.0f)) {
                        Color soma_col = GetSegmentColorMulti(soma, model);
                        if (live_simulation)
                            soma_col = ApplyActivityToBase(soma_col, soma.V_m, soma.prev_V_m, model.activity_step_mv, model.activity_source);
                        DrawSphere(soma.position, 2.0f, soma_col);
                    }
                }

                // Отростки: тонкие цилиндры от базы до кончика
                for (uint32_t si = neuron.segment_start;
                     si < neuron.segment_start + neuron.segment_count; si++) {
                    if (si >= model.segments.size()) break;
                    const auto& seg = model.segments[si];
                    if (seg.type == SegmentType::SOMA) continue;
                    if (seg.id == model.selected_id) continue;

                    Vec3 tip = GetSegmentTip(seg);
                    Vec3 center = {
                        (seg.position.x + tip.x) * 0.5f,
                        (seg.position.y + tip.y) * 0.5f,
                        (seg.position.z + tip.z) * 0.5f
                    };
                    if (!SphereInFrustum(center, seg.length * 0.5f + 0.5f)) continue;

                    Color col = GetSegmentColorMulti(seg, model);
                    if (live_simulation)
                        col = ApplyActivityToBase(col, seg.V_m, seg.prev_V_m, model.activity_step_mv, model.activity_source);
                    DrawCylinder(seg.position, tip, 0.15f, col);
                }
            }
        } else {
            // ── Fallback: без нейронной группировки — перебираем все сегменты ──
            for (const auto& seg : model.segments) {
                if (seg.id == model.selected_id) continue;

                Vec3 tip = GetSegmentTip(seg);
                Vec3 center = {
                    (seg.position.x + tip.x) * 0.5f,
                    (seg.position.y + tip.y) * 0.5f,
                    (seg.position.z + tip.z) * 0.5f
                };
                if (!SphereInFrustum(center, seg.length * 0.5f + 0.5f)) continue;

                Color col = GetSegmentColorMulti(seg, model);
                if (live_simulation)
                    col = ApplyActivityToBase(col, seg.V_m, seg.prev_V_m, model.activity_step_mv, model.activity_source);

                if (seg.type == SegmentType::SOMA) {
                    DrawSphere(seg.position, 2.0f, col);
                } else {
                    DrawCylinder(seg.position, tip, 0.15f, col);
                }
            }
        }

        // Синапсы: заметные точки другого цвета чем сома
        for (const auto& syn : model.synapses) {
            // Пропускаем неинициализированные (обе позиции в нуле)
            float pre_len = syn.pre_pos.x + syn.pre_pos.y + syn.pre_pos.z;
            float post_len = syn.post_pos.x + syn.post_pos.y + syn.post_pos.z;
            if (pre_len == 0.0f && post_len == 0.0f) continue;

            Vec3 mid = {
                (syn.pre_pos.x + syn.post_pos.x) * 0.5f,
                (syn.pre_pos.y + syn.post_pos.y) * 0.5f,
                (syn.pre_pos.z + syn.post_pos.z) * 0.5f
            };
            Color dot_col;
            switch (syn.type) {
                case SynapseType::CHEMICAL:   dot_col = {0.2f, 0.95f, 0.2f, 1.0f}; break;
                case SynapseType::ELECTRICAL: dot_col = {0.2f, 0.5f, 1.0f, 1.0f}; break;
                case SynapseType::BRIDGE:     dot_col = {1.0f, 0.6f, 0.1f, 1.0f}; break;
            }
            DrawSphere(mid, 0.6f, dot_col);
        }
    }

    // ── Биологическая гистология 1:1 (HISTO_BIOLOGICAL) ──────────────────
    // Виртуальный гистологический срез: Nissl/H&E/Golgi/Myelin окраски,
    // настраиваемая плоскость и толщина среза, ядра/ядрышки, тканевая усадка.
    // N/C ratio, число ядрышек, паттерн хроматина и плотность Ниссль-вещества
    // определяются типом нейрона и уровнем генной активности — без суррогатов.

    // ── Биологические параметры: морфологический вывод ──────────────────
    // В реальной гистологии тип клетки определяют ПО морфологии (размер сомы,
    // N/C ratio, паттерн Ниссль-вещества, число ядрышек), а не из метки.
    // Используем measured radius и эмпирические нейроанатомические кривые
    // (Peters-Paley-Webster, Fine Structure of the Nervous System, 1991).
    auto getNCratio = [](float soma_radius_um) -> float {
        // N/C ratio обратно пропорционален размеру сомы:
        // гранулярные клетки (r~4-6µm): N/C~0.6-0.75
        // средние интернейроны (r~7-10µm): N/C~0.25-0.4
        // крупные пирамидные (r~12-18µm): N/C~0.15-0.2
        // мотонейроны/Пуркинье (r~15-25µm): N/C~0.1-0.15
        if (soma_radius_um < 0.1f) return 0.30f;
        float nc = 0.75f - 0.03f * soma_radius_um;  // линейная регрессия
        if (nc < 0.10f) nc = 0.10f;
        if (nc > 0.70f) nc = 0.70f;
        return nc;
    };
    auto getNucleolusCount = [](float soma_radius_um) -> int {
        // Количество ядрышек коррелирует с размером сомы и метаболизмом
        // Мелкие клетки (r<6µm): 1 ядрышко
        // Средние (r 6-12µm): 1-2 ядрышка
        // Крупные (r>12µm): 2-3 ядрышка (высокий синтез белка)
        if (soma_radius_um > 15.0f) return 3;  // крупные мотонейроны
        if (soma_radius_um > 10.0f) return 2;  // средние-крупные
        return 1;
    };
    auto getNisslDensity = [](float soma_radius_um) -> float {
        // Плотность Ниссль-вещества (шероховатый ЭПР) ~ объём цитоплазмы
        // Крупные клетки синтезируют больше белка → больше Ниссль
        // Мелкие гранулярные — тонкий ободок цитоплазмы → мало Ниссль
        if (soma_radius_um < 5.0f)  return 0.20f; // гранулярные
        if (soma_radius_um < 8.0f)  return 0.45f; // мелкие интернейроны
        if (soma_radius_um < 12.0f) return 0.65f; // средние
        if (soma_radius_um < 18.0f) return 0.85f; // крупные пирамидные
        return 0.95f;  // мотонейроны, Пуркинье — максимум Ниссль
    };

    if (model.histology_mode == HistologyMode::HISTO_BIOLOGICAL) {
        glUseProgram(shader_program_);

        // ── Конфигурация среза из HistologyConfig ────────────────────────
        HistologyConfig cfg;  // дефолты если histo_cfg не передан
        if (histo_cfg) cfg = *histo_cfg;
        float thickness = cfg.thickness;               // толщина среза, мкм
        float shrinkage = cfg.tissue_shrinkage;        // тканевая усадка, 0-1
        HistoStain stain = cfg.stain;                  // тип окраски

        // Плоскость среза (нормаль, origin)
        glm::vec3 plane_n;
        if (cfg.plane == SectionPlane::SAGITTAL)
            plane_n = glm::vec3(1, 0, 0);    // YZ-плоскость
        else if (cfg.plane == SectionPlane::HORIZONTAL)
            plane_n = glm::vec3(0, 1, 0);    // XZ-плоскость
        else
            plane_n = glm::vec3(0, 0, 1);    // XY-плоскость (корональный)

        glm::vec3 plane_origin(camera_.target_x, camera_.target_y, camera_.target_z);
        // Смещаем плоскость по section_z
        plane_origin += plane_n * cfg.section_z;

        // Функция расстояния точки до плоскости
        auto distToPlane = [&](const Vec3& p) -> float {
            return fabsf(glm::dot(glm::vec3(p.x, p.y, p.z) - plane_origin, plane_n));
        };

        // Функция проекции точки на плоскость среза
        auto projectToPlane = [&](const Vec3& p) -> Vec3 {
            glm::vec3 pt(p.x, p.y, p.z);
            float d = glm::dot(pt - plane_origin, plane_n);
            glm::vec3 proj = pt - d * plane_n;
            return {proj.x, proj.y, proj.z};
        };

        // Настройка uniforms
        glm::mat4 view = GetViewMatrix(camera_);
        glm::mat4 proj_ortho = glm::ortho(-80.0f, 80.0f, -60.0f, 60.0f, -1000.0f, 1000.0f);
        glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
        glUniform3f(glGetUniformLocation(shader_program_, "uLightDir"), 0.0f, 0.0f, 1.0f);
        glUniform1f(glGetUniformLocation(shader_program_, "uAmbient"), 0.85f);
        glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 1.0f);
        glUniform1f(glGetUniformLocation(shader_program_, "uRadiusBottom"), 1.0f);
        glUniform1f(glGetUniformLocation(shader_program_, "uRadiusTop"), 1.0f);

        bool have_neurons = !model.neurons.empty();

        // ── Цвета окраски ────────────────────────────────────────────────
        // Nissl (cresyl violet): сомы — светло-фиолетовые, ядра — тёмно-фиолетовые
        // H&E: цитоплазма — розовая (эозин), ядра — тёмно-синие (гематоксилин)
        // Golgi: выбранные нейроны — тёмно-коричневые/чёрные (импрегнация серебром)
        // Myelin: миелин — сине-зелёный (Luxol fast blue)

        auto stainColors = [&](bool is_soma, bool is_nucleus, bool is_nucleolus,
                                bool is_golgi) -> glm::vec3 {
            switch (stain) {
            case HistoStain::NISSL:
                if (is_nucleolus) return glm::vec3(0.08f, 0.04f, 0.25f);
                if (is_nucleus)   return glm::vec3(0.2f, 0.15f, 0.45f);
                if (is_soma)      return glm::vec3(0.55f, 0.45f, 0.7f);
                return glm::vec3(0.4f, 0.35f, 0.55f);  // отростки
            case HistoStain::GOLGI:
                if (is_golgi) {
                    if (is_nucleolus) return glm::vec3(0.02f, 0.01f, 0.01f);
                    if (is_nucleus)   return glm::vec3(0.08f, 0.05f, 0.03f);
                    return glm::vec3(0.15f, 0.1f, 0.05f);  // коричневый
                }
                return glm::vec3(0.9f, 0.85f, 0.75f);  // фон/не-Golgi — бледно-жёлтый
            case HistoStain::MYELIN:
                if (is_nucleolus) return glm::vec3(0.05f, 0.02f, 0.3f);
                if (is_nucleus)   return glm::vec3(0.15f, 0.1f, 0.45f);
                if (is_soma)      return glm::vec3(0.5f, 0.48f, 0.55f);
                return glm::vec3(0.1f, 0.25f, 0.5f);    // миелин — Luxol blue
            case HistoStain::HE:
            default:
                if (is_nucleolus) return glm::vec3(0.05f, 0.02f, 0.35f);
                if (is_nucleus)   return glm::vec3(0.15f, 0.1f, 0.5f);
                if (is_soma)      return glm::vec3(0.85f, 0.55f, 0.55f);  // эозин-розовый
                return glm::vec3(0.6f, 0.45f, 0.5f);   // отростки — бледнее
            }
        };

        if (have_neurons) {
            for (const auto& neuron : model.neurons) {
                if (neuron.segment_count == 0) continue;

                // Golgi: случайная выборка нейронов (импрегнация серебром ~3%)
                bool is_golgi = (stain == HistoStain::GOLGI &&
                    (neuron.segment_start * 2654435761u % 1000) < (unsigned)(cfg.golgi_fraction * 1000));

                if (stain == HistoStain::GOLGI && !is_golgi) {
                    // Не-Golgi нейроны в Golgi-окраске: только слабый фон сомы
                    uint32_t soma_abs = neuron.segment_start + neuron.soma_index;
                    if (soma_abs < model.segments.size()
                        && model.segments[soma_abs].type == SegmentType::SOMA
                        && model.segments[soma_abs].id != model.selected_id) {
                        const auto& soma = model.segments[soma_abs];
                        if (distToPlane(soma.position) > soma.radius * shrinkage + thickness) continue;
                        Vec3 proj = projectToPlane(soma.position);
                        float r = soma.radius * shrinkage;
                        glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(proj.x, proj.y, proj.z))
                            * glm::scale(glm::mat4(1.0f), glm::vec3(r * 2.0f, r * 2.0f, 1.0f));
                        glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(m));
                        glm::vec3 c = stainColors(true, false, false, false);
                        glUniform3f(glGetUniformLocation(shader_program_, "uColor"), c.r, c.g, c.b);
                        glBindVertexArray(disc_lod_[0].vao);
                        glDrawElements(GL_TRIANGLES, disc_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);
                    }
                    continue;
                }

                // Myelin-окраска: только отростки с миелином
                if (stain == HistoStain::MYELIN) {
                    for (uint32_t si = neuron.segment_start;
                         si < neuron.segment_start + neuron.segment_count; si++) {
                        const auto& seg = model.segments[si];
                        if (seg.id == model.selected_id) continue;
                        // Миелин есть только на аксонах и некоторых дендритах
                        bool is_myelinated = (seg.type == SegmentType::AXON);
                        if (!is_myelinated) {
                            // Проверяем наличие модификатора MOD_MYELIN
                            bool has_myelin_mod = false;
                            for (int mi = 0; mi < seg.modifier_count && mi < 16; mi++)
                                if (seg.modifiers[mi].mod_type() == ModifierType::MOD_MYELIN)
                                    has_myelin_mod = true;
                            is_myelinated = has_myelin_mod;
                        }
                        if (!is_myelinated) continue;

                        Vec3 tip = GetSegmentTip(seg);
                        if (distToPlane(seg.position) > thickness && distToPlane(tip) > thickness) continue;

                        Vec3 mid = projectToPlane({(seg.position.x + tip.x) * 0.5f,
                                                    (seg.position.y + tip.y) * 0.5f,
                                                    (seg.position.z + tip.z) * 0.5f});
                        float pr = seg.radius * 1.5f * shrinkage;
                        if (pr < 0.2f) pr = 0.2f;
                        if (pr > 1.5f) pr = 1.5f;
                        glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(mid.x, mid.y, mid.z))
                            * glm::scale(glm::mat4(1.0f), glm::vec3(pr * 2.0f, pr * 2.0f, 1.0f));
                        glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(m));
                        glm::vec3 c = stainColors(false, false, false, false);
                        glUniform3f(glGetUniformLocation(shader_program_, "uColor"), c.r, c.g, c.b);
                        glBindVertexArray(disc_lod_[0].vao);
                        glDrawElements(GL_TRIANGLES, disc_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);
                    }
                    continue;  // Myelin: пропускаем сомы
                }

                // ── Сома: цитоплазма + ядро + ядрышки ─────────────────────
                uint32_t soma_abs = neuron.segment_start + neuron.soma_index;
                if (soma_abs < model.segments.size()
                    && model.segments[soma_abs].type == SegmentType::SOMA
                    && model.segments[soma_abs].id != model.selected_id) {

                    const auto& soma = model.segments[soma_abs];
                    float sr = soma.radius * shrinkage;
                    if (distToPlane(soma.position) > sr + thickness) goto draw_processes;

                    Vec3 proj = projectToPlane(soma.position);

                    // Биологические параметры из морфологии (радиус сомы)
                    float nc_ratio = getNCratio(soma.radius);
                    int nucleoli = getNucleolusCount(soma.radius);
                    float nissl = getNisslDensity(soma.radius);
                    float nr = sr * nc_ratio;  // ядро: N/C ratio × радиус клетки
                    // Nissl-вещество: модифицирует насыщенность цитоплазмы
                    float cyto_sat = 0.6f + 0.4f * nissl; // 0.6 (низкий Nissl) → 1.0 (высокий)

                    // Цитоплазма (тело клетки) — насыщенность от Ниссль-вещества
                    {
                        glm::mat4 sm = glm::translate(glm::mat4(1.0f), glm::vec3(proj.x, proj.y, proj.z))
                            * glm::scale(glm::mat4(1.0f), glm::vec3(sr * 2.0f, sr * 2.0f, 1.0f));
                        glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(sm));
                        glm::vec3 c = stainColors(true, false, false, is_golgi);
                        // Ниссль-вещество: усиливаем фиолетовый/розовый в цитоплазме
                        c = glm::mix(glm::vec3(c.r * 0.7f, c.g * 0.7f, c.b * 0.7f), c, cyto_sat);
                        glUniform3f(glGetUniformLocation(shader_program_, "uColor"), c.r, c.g, c.b);
                        glBindVertexArray(disc_lod_[0].vao);
                        glDrawElements(GL_TRIANGLES, disc_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);
                    }

                    // Ядро (nucleus) — N/C ratio по типу нейрона
                    {
                        glm::mat4 nm = glm::translate(glm::mat4(1.0f), glm::vec3(proj.x, proj.y, proj.z + 0.1f))
                            * glm::scale(glm::mat4(1.0f), glm::vec3(nr * 2.0f, nr * 2.0f, 1.0f));
                        glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(nm));
                        glm::vec3 c = stainColors(false, true, false, is_golgi);
                        // Паттерн хроматина: H&E — эухроматин светлее, гетерохроматин темнее
                        // Высокий N/C (мелкое плотное ядро) → больше гетерохроматина → темнее
                        float chromatin_factor = 1.0f - 0.3f * nc_ratio; // низкий N/C = светлее (эухроматин)
                        c = glm::mix(c, glm::vec3(0.0f), chromatin_factor * 0.3f);
                        glUniform3f(glGetUniformLocation(shader_program_, "uColor"), c.r, c.g, c.b);
                        glDrawElements(GL_TRIANGLES, disc_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);
                    }

                    // Ядрышки — количество и размер по типу нейрона
                    float nlr = nr * 0.25f;  // ядрышко ~25% радиуса ядра (биол. норма 20-30%)
                    for (int ni = 0; ni < nucleoli; ni++) {
                        float ox = (ni == 0) ? nr * 0.2f : (ni == 1) ? -nr * 0.2f : nr * 0.35f;
                        float oy = (ni == 0) ? nr * 0.2f : (ni == 1) ? -nr * 0.2f : -nr * 0.3f;
                        glm::mat4 nlm = glm::translate(glm::mat4(1.0f), glm::vec3(proj.x + ox, proj.y + oy, proj.z + 0.2f))
                            * glm::scale(glm::mat4(1.0f), glm::vec3(nlr * 2.0f, nlr * 2.0f, 1.0f));
                        glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(nlm));
                        glm::vec3 c2 = stainColors(false, false, true, is_golgi);
                        glUniform3f(glGetUniformLocation(shader_program_, "uColor"), c2.r, c2.g, c2.b);
                        glDrawElements(GL_TRIANGLES, disc_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);
                    }
                }

draw_processes:
                // ── Отростки (дендриты/аксоны) пересекающие плоскость ────
                if (stain == HistoStain::GOLGI && !is_golgi) continue;

                for (uint32_t si = neuron.segment_start;
                     si < neuron.segment_start + neuron.segment_count; si++) {
                    const auto& seg = model.segments[si];
                    if (seg.id == model.selected_id) continue;
                    if (seg.type == SegmentType::SOMA) continue;

                    Vec3 tip = GetSegmentTip(seg);
                    if (distToPlane(seg.position) > thickness && distToPlane(tip) > thickness)
                        continue;

                    Vec3 mid = projectToPlane({(seg.position.x + tip.x) * 0.5f,
                                                (seg.position.y + tip.y) * 0.5f,
                                                (seg.position.z + tip.z) * 0.5f});
                    float pr = seg.radius * 1.5f * shrinkage;
                    if (pr < 0.3f) pr = 0.3f;
                    if (pr > 2.0f) pr = 2.0f;

                    glm::mat4 pm = glm::translate(glm::mat4(1.0f), glm::vec3(mid.x, mid.y, mid.z))
                        * glm::scale(glm::mat4(1.0f), glm::vec3(pr * 2.0f, pr * 2.0f, 1.0f));
                    glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(pm));
                    glm::vec3 c = stainColors(false, false, false, is_golgi);
                    glUniform3f(glGetUniformLocation(shader_program_, "uColor"), c.r, c.g, c.b);
                    glBindVertexArray(disc_lod_[0].vao);
                    glDrawElements(GL_TRIANGLES, disc_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);
                }
            }
        } else {
            // Fallback: без нейронной группировки
            for (const auto& seg : model.segments) {
                if (seg.id == model.selected_id) continue;
                if (distToPlane(seg.position) > seg.radius * shrinkage + thickness) continue;

                Vec3 proj = projectToPlane(seg.position);
                float r = (seg.type == SegmentType::SOMA) ? seg.radius : seg.radius * 1.5f;
                r *= shrinkage;
                if (r < 0.3f) r = 0.3f;

                glm::mat4 sm = glm::translate(glm::mat4(1.0f), glm::vec3(proj.x, proj.y, proj.z))
                    * glm::scale(glm::mat4(1.0f), glm::vec3(r * 2.0f, r * 2.0f, 1.0f));
                glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(sm));
                glm::vec3 c = stainColors(seg.type == SegmentType::SOMA, false, false, false);
                glUniform3f(glGetUniformLocation(shader_program_, "uColor"), c.r, c.g, c.b);
                glBindVertexArray(disc_lod_[0].vao);
                glDrawElements(GL_TRIANGLES, disc_lod_[0].index_count, GL_UNSIGNED_INT, nullptr);
            }
        }

        glBindVertexArray(0);
    }

    // ── Визуализация пробов (канюли/электроды) ──
    for (const auto& probe : model.probes) {
        auto it = seg_id_to_index_.find(probe.segment_id);
        if (it == seg_id_to_index_.end()) continue;
        const auto& seg = model.segments[it->second];
        Vec3 center = {
            seg.position.x + seg.direction.x * seg.length * 0.5f,
            seg.position.y + seg.direction.y * seg.length * 0.5f,
            seg.position.z + seg.direction.z * seg.length * 0.5f
        };
        // На соме — маленький маркер чтобы не двоилась сфера
        float probe_r = (seg.type == SegmentType::SOMA) ? 1.0f : seg.radius * 1.3f;
        Color probe_col = {probe.color[0], probe.color[1], probe.color[2], 1.0f};
        DrawSphere(center, probe_r, probe_col);
    }

    // ── События консолидации (новые/удалённые синапсы, диаметр) ──
    double now = glfwGetTime();
    for (size_t i = 0; i < consolidation_events_.size(); ) {
        auto& evt = consolidation_events_[i];
        double age = now - evt.timestamp;
        if (age > 5.0) {
            consolidation_events_.erase(consolidation_events_.begin() + i);
            continue;
        }
        i++;
        float alpha = 1.0f;
        if (age > 3.0f) alpha = 1.0f - (float)((age - 3.0) / 2.0);

        if (evt.type == ConsolidationVisualEvent::NEW_SYNAPSE) {
            // Зелёный пульсирующий
            float pulse = 0.5f + 0.5f * sinf((float)now * 5.0f);
            Color col = {0.2f, 1.0f, 0.2f, alpha * pulse};
            auto it_a = seg_id_to_index_.find(evt.pre_seg_id);
            auto it_b = seg_id_to_index_.find(evt.post_seg_id);
            if (it_a != seg_id_to_index_.end() && it_b != seg_id_to_index_.end()) {
                Vec3 p1 = GetSegmentBase(model.segments[it_a->second]);
                Vec3 p2 = GetSegmentBase(model.segments[it_b->second]);
                DrawCylinder(p1, p2, 0.15f, col);
            }
        } else if (evt.type == ConsolidationVisualEvent::DELETE_SYNAPSE) {
            // Красный fade-out
            Color col = {1.0f, 0.2f, 0.2f, alpha};
            auto it_a = seg_id_to_index_.find(evt.pre_seg_id);
            auto it_b = seg_id_to_index_.find(evt.post_seg_id);
            if (it_a != seg_id_to_index_.end() && it_b != seg_id_to_index_.end()) {
                Vec3 p1 = GetSegmentBase(model.segments[it_a->second]);
                Vec3 p2 = GetSegmentBase(model.segments[it_b->second]);
                DrawCylinder(p1, p2, 0.2f, col);
            }
        } else if (evt.type == ConsolidationVisualEvent::DIAMETER_CHANGE) {
            // Жёлтое кольцо
            auto it = seg_id_to_index_.find(evt.seg_id);
            if (it != seg_id_to_index_.end()) {
                Color col = {1.0f, 1.0f, 0.2f, alpha * 0.7f};
                Vec3 c = GetSegmentBase(model.segments[it->second]);
                DrawSphere(c, model.segments[it->second].radius * 1.4f, col);
            }
        }
    }

    // ── Синапсы + IntraConnection: собираем линии в батч ──
    line_verts_.clear();

    // Хелпер: проверка что позиция валидна (не NaN, не Inf, не за гранью)
    auto pos_valid = [](const Vec3& p) {
        return !std::isnan(p.x) && !std::isnan(p.y) && !std::isnan(p.z) &&
               !std::isinf(p.x) && !std::isinf(p.y) && !std::isinf(p.z) &&
               std::abs(p.x) < 1e6f && std::abs(p.y) < 1e6f && std::abs(p.z) < 1e6f;
    };

    for (const auto& syn : model.synapses) {
        if (!pos_valid(syn.pre_pos) || !pos_valid(syn.post_pos)) continue;
        // Пропускаем синапсы с нулевыми позициями (неинициализированные PRE/POST)
        if ((syn.pre_pos.x == 0.f && syn.pre_pos.y == 0.f && syn.pre_pos.z == 0.f) ||
            (syn.post_pos.x == 0.f && syn.post_pos.y == 0.f && syn.post_pos.z == 0.f)) continue;

        Color col = {0.5f, 0.5f, 0.8f, 1.0f};
        switch (syn.type) {
            case SynapseType::CHEMICAL:   col = {0.3f, 0.8f, 0.3f, 1.0f}; break;
            case SynapseType::ELECTRICAL: col = {0.3f, 0.5f, 1.0f, 1.0f}; break;
            case SynapseType::BRIDGE:     col = {1.0f, 0.6f, 0.1f, 1.0f}; break;
        }
        // Две вершины для линии (9 floats каждая)
        float v[] = {
            syn.pre_pos.x, syn.pre_pos.y, syn.pre_pos.z, 0.f,1.f,0.f, col.r,col.g,col.b,
            syn.post_pos.x, syn.post_pos.y, syn.post_pos.z, 0.f,1.f,0.f, col.r,col.g,col.b
        };
        line_verts_.insert(line_verts_.end(), std::begin(v), std::end(v));
    }

    for (const auto& conn : model.connections) {
        auto it_a = seg_id_to_index_.find(conn.segment_a);
        auto it_b = seg_id_to_index_.find(conn.segment_b);
        if (it_a == seg_id_to_index_.end() || it_b == seg_id_to_index_.end()) continue;
        if (conn.is_intracellular == 0 && !model.show_glial_connections) continue;
        const auto& seg_a = model.segments[it_a->second];
        const auto& seg_b = model.segments[it_b->second];

        Vec3 a_base = GetSegmentBase(seg_a);
        Vec3 a_tip  = GetSegmentTip(seg_a);
        Vec3 b_base = GetSegmentBase(seg_b);
        Vec3 b_tip  = GetSegmentTip(seg_b);

        if (!pos_valid(a_base) || !pos_valid(a_tip) || !pos_valid(b_base) || !pos_valid(b_tip)) continue;

        float d1 = Vec3Distance(a_base, b_base);
        float d2 = Vec3Distance(a_base, b_tip);
        float d3 = Vec3Distance(a_tip,  b_base);
        float d4 = Vec3Distance(a_tip,  b_tip);

        Vec3 p1 = a_base, p2 = b_base;
        float best = d1;
        if (d2 < best) { best = d2; p1 = a_base; p2 = b_tip; }
        if (d3 < best) { best = d3; p1 = a_tip;  p2 = b_base; }
        if (d4 < best) { best = d4; p1 = a_tip;  p2 = b_tip; }

        Color conn_col = {0.0f, 1.0f, 0.2f, 1.0f};  // яркий «ядовитый» зелёный
        float v[] = {
            p1.x, p1.y, p1.z, 0.f,1.f,0.f, conn_col.r,conn_col.g,conn_col.b,
            p2.x, p2.y, p2.z, 0.f,1.f,0.f, conn_col.r,conn_col.g,conn_col.b
        };
        line_verts_.insert(line_verts_.end(), std::begin(v), std::end(v));
    }

    // ── Один вызов отрисовки всех линий ──
    if (!line_verts_.empty()) {
        if (!line_vao_) {
            glGenVertexArrays(1, &line_vao_);
            glGenBuffers(1, &line_vbo_);
            glBindVertexArray(line_vao_);
            glBindBuffer(GL_ARRAY_BUFFER, line_vbo_);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(3 * sizeof(float)));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(6 * sizeof(float)));
            glEnableVertexAttribArray(2);
        } else {
            glBindVertexArray(line_vao_);
        }

        glBindBuffer(GL_ARRAY_BUFFER, line_vbo_);
        glBufferData(GL_ARRAY_BUFFER, line_verts_.size() * sizeof(float),
                     line_verts_.data(), GL_DYNAMIC_DRAW);

        glUseProgram(shader_program_);
        glUniform3f(glGetUniformLocation(shader_program_, "uColor"), 1.0f, 1.0f, 1.0f);
        glUniform1f(glGetUniformLocation(shader_program_, "uAlpha"), 1.0f);
        glm::mat4 model(1.0f);
        glm::mat4 view = GetViewMatrix(camera_);
        glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(shader_program_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
        glUniform3f(glGetUniformLocation(shader_program_, "uLightDir"), 0.5f, 0.8f, 0.4f);
        glUniform1f(glGetUniformLocation(shader_program_, "uAmbient"), 0.5f);
        glUniform1f(glGetUniformLocation(shader_program_, "uRadiusBottom"), 1.0f);
        glUniform1f(glGetUniformLocation(shader_program_, "uRadiusTop"), 1.0f);

        glDrawArrays(GL_LINES, 0, (GLsizei)line_verts_.size() / 9);
        glBindVertexArray(0);
    }

    // ── Индикатор привязки (snap) ──
    if (snap_active_) {
        Color snap_col = {1.0f, 0.9f, 0.2f, 0.9f};
        DrawSphere(snap_target_, 0.6f, snap_col);
    }

    // ── ОТЛАДОЧНЫЕ МАРКЕРЫ ──────────────────────────────────────────
    if (model.show_debug_markers) {
        // 1. Сироты: красные сферы на сегментах без связей
        std::map<uint32_t, int> conns;
        for (auto& c : model.connections) { conns[c.segment_a]++; conns[c.segment_b]++; }
        for (auto& seg : model.segments) {
            if (conns[seg.id] == 0 && seg.type != SegmentType::SOMA) {
                DrawSphere(seg.position, seg.radius * 1.5f, {1.0f, 0.0f, 0.0f, 0.8f});
            }
        }

        // 2. Gap-маркеры: зелёные линии между концом A и началом B для далёких связей
        for (auto& c : model.connections) {
            auto* sa = model.find_segment(c.segment_a);
            auto* sb = model.find_segment(c.segment_b);
            if (!sa || !sb) continue;
            Vec3 a_tip = {sa->position.x + sa->direction.x*sa->length,
                          sa->position.y + sa->direction.y*sa->length,
                          sa->position.z + sa->direction.z*sa->length};
            float dx = a_tip.x - sb->position.x;
            float dy = a_tip.y - sb->position.y;
            float dz = a_tip.z - sb->position.z;
            float gap = sqrtf(dx*dx + dy*dy + dz*dz);
            float max_gap = fmaxf(sa->length, sb->length) * 2.0f;
            if (gap > max_gap) {
                DrawLine(a_tip, sb->position, {0.0f, 1.0f, 0.0f, 1.0f}, false, false);
                // Маленькая сфера в точке разрыва
                Vec3 mid = {(a_tip.x+sb->position.x)*0.5f, (a_tip.y+sb->position.y)*0.5f, (a_tip.z+sb->position.z)*0.5f};
                DrawSphere(mid, gap * 0.1f, {1.0f, 1.0f, 0.0f, 0.9f});
            }
        }

        // 3. Поверхность сомы: кольца в точке ожидаемого контакта
        for (auto& seg : model.segments) {
            if (seg.type != SegmentType::SOMA) continue;
            for (auto& c : model.connections) {
                uint32_t other = (c.segment_a == seg.id) ? c.segment_b :
                                 (c.segment_b == seg.id) ? c.segment_a : 0;
                if (!other) continue;
                auto* child = model.find_segment(other);
                if (!child) continue;
                // Точка на поверхности сомы в направлении дочернего сегмента
                float dx = child->position.x - seg.position.x;
                float dy = child->position.y - seg.position.y;
                float dz = child->position.z - seg.position.z;
                float dist = sqrtf(dx*dx + dy*dy + dz*dz);
                if (dist > 0.001f) {
                    Vec3 surf = {seg.position.x + dx/dist * seg.radius,
                                 seg.position.y + dy/dist * seg.radius,
                                 seg.position.z + dz/dist * seg.radius};
                    DrawSphere(surf, 0.3f, {0.0f, 0.8f, 1.0f, 0.9f});
                    // Линия от поверхности сомы к началу дочернего сегмента
                    DrawLine(surf, child->position, {0.0f, 0.8f, 1.0f, 1.0f}, false, false);
                }
            }
        }
    }

    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // ── Отображение текстуры в ImGui ──
    ImGui::Image((void*)(intptr_t)fbo_texture_, ImVec2((float)width, (float)height),
                 ImVec2(0, 1), ImVec2(1, 0)); // Flip Y для OpenGL

    // Управление мышью — всегда (орбита/зум/пан)
    HandleMouseInput(width, height, model);
    // Guizmo — только когда сеть видна (невидимые сегменты не двигаем)
    if (model.show_network) {
        RenderGuizmo(model, width, height);
    }
}

bool Viewport3D::CapturePixels(int w, int h, uint8_t* out_rgb) {
    if (!fbo_texture_ || w <= 0 || h <= 0 || !out_rgb) return false;
    // Читаем FBO-текстуру через glGetTexImage (OpenGL 3.0+)
    glBindTexture(GL_TEXTURE_2D, fbo_texture_);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, out_rgb);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}
