// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_body_3d.cpp — OpenGL-рендеринг тела головастика

#include "tadpole_body_3d.h"
#include "../../data_model.h"
#define GL_GLEXT_PROTOTYPES
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cstdio>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// ── Шейдеры (GLSL 330 core, как во viewport_3d) ───────────────────────────

static const char* kBodyVertex = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uModel, uView, uProj;
out vec3 vNormal;
out vec3 vWorldPos;
void main() {
    vec4 world = uModel * vec4(aPos, 1.0);
    vWorldPos = world.xyz;
    vNormal = mat3(uModel) * aNormal;
    gl_Position = uProj * uView * world;
}
)";

static const char* kBodyFragment = R"(
#version 330 core
in vec3 vNormal;
in vec3 vWorldPos;
uniform vec3 uColor;
uniform vec3 uLightDir;
uniform float uAmbient;
out vec4 FragColor;
void main() {
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightDir);
    float diff = max(dot(N, L), 0.0);
    float lighting = uAmbient + (1.0 - uAmbient) * diff;
    FragColor = vec4(uColor * lighting, 1.0);
}
)";

// ── Конструктор/Деструктор ─────────────────────────────────────────────────

bool TadpoleBody3D::Init() {
    printf("[TadpoleBody3D] Init() start...\n"); fflush(stdout);
    body_shader_ = CompileShader(kBodyVertex, kBodyFragment);
    if (!body_shader_) { printf("[TadpoleBody3D] Init: shader compile FAILED\n"); fflush(stdout); return false; }
    printf("[TadpoleBody3D] Init: shader OK, building geometry...\n"); fflush(stdout);
    BuildBodyGeometry();
    BuildTailGeometry();
    BuildEyeGeometry();
    BuildNeuromastGeometry();
    printf("[TadpoleBody3D] Init: DONE\n"); fflush(stdout);
    return true;
}

void TadpoleBody3D::Shutdown() {
    if (body_shader_)     { body_shader_ = 0; }
    if (body_vao_)        { body_vao_ = 0; }
    if (tail_vao_)        { tail_vao_ = 0; }
    if (eye_vao_)         { eye_vao_ = 0; }
    if (neuromast_vao_)   { neuromast_vao_ = 0; }
}

// ── Компиляция шейдера ─────────────────────────────────────────────────────

unsigned int TadpoleBody3D::CompileShader(const char* vs, const char* fs) {
    auto compile = [](unsigned int type, const char* src) -> unsigned int {
        unsigned int s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        int ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char log[512]; glGetShaderInfoLog(s, 512, nullptr, log); printf("Shader err: %s\n", log); }
        return s;
    };
    unsigned int v = compile(GL_VERTEX_SHADER, vs);
    unsigned int f = compile(GL_FRAGMENT_SHADER, fs);
    unsigned int p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f);
    glLinkProgram(p);
    int linked; glGetProgramiv(p, GL_LINK_STATUS, &linked);
    if (!linked) { char log[512]; glGetProgramInfoLog(p, 512, nullptr, log); printf("[Body3D] Link err: %s\n", log); glDeleteProgram(p); glDeleteShader(v); glDeleteShader(f); return 0; }
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

// ── Геометрия тела (эллипсоидная голова + цилиндрическое туловище) ────────

void TadpoleBody3D::BuildBodyGeometry() {
    // Голова: сфера 16x8, масштабируется через model matrix
    int stacks = 8, slices = 16;
    std::vector<float> verts;
    std::vector<unsigned int> indices;

    for (int i = 0; i <= stacks; i++) {
        float phi = M_PI * (float)i / (float)stacks;
        for (int j = 0; j <= slices; j++) {
            float theta = 2.0f * M_PI * (float)j / (float)slices;
            float x = sinf(phi) * cosf(theta);
            float y = cosf(phi);
            float z = sinf(phi) * sinf(theta);
            verts.push_back(x); verts.push_back(y); verts.push_back(z);  // pos
            verts.push_back(x); verts.push_back(y); verts.push_back(z);  // normal
        }
    }
    for (int i = 0; i < stacks; i++) {
        for (int j = 0; j < slices; j++) {
            int a = i * (slices + 1) + j;
            int b = a + slices + 1;
            indices.push_back(a); indices.push_back(b); indices.push_back(a + 1);
            indices.push_back(a + 1); indices.push_back(b); indices.push_back(b + 1);
        }
    }
    body_index_count_ = (int)indices.size();

    glGenVertexArrays(1, &body_vao_);
    glBindVertexArray(body_vao_);
    unsigned int vbo, ebo;
    glGenBuffers(1, &vbo); body_vbo_ = vbo;
    glGenBuffers(1, &ebo); body_ebo_ = ebo;
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

// ── Геометрия хвоста (динамическая лента) ─────────────────────────────────

void TadpoleBody3D::BuildTailGeometry() {
    tail_vertex_count_ = tail_segments * 2;  // верхний и нижний край
    int vcount = tail_segments * 2;
    std::vector<float> verts(vcount * 6);  // pos+normal per vertex

    // Инициализация прямой лентой (будет деформироваться в Render)
    for (int i = 0; i < tail_segments; i++) {
        float t = (float)i / (float)(tail_segments - 1);
        float z = -trunk_length - t * tail_length;
        // Верхний край
        int vi = i * 2;
        verts[vi * 6 + 0] = 0; verts[vi * 6 + 1] = tail_height * (1.0f - t * 0.7f); verts[vi * 6 + 2] = z;
        verts[vi * 6 + 3] = 0; verts[vi * 6 + 4] = 1; verts[vi * 6 + 5] = 0;
        // Нижний край
        vi = i * 2 + 1;
        verts[vi * 6 + 0] = 0; verts[vi * 6 + 1] = -tail_height * 0.3f * (1.0f - t * 0.7f); verts[vi * 6 + 2] = z;
        verts[vi * 6 + 3] = 0; verts[vi * 6 + 4] = -1; verts[vi * 6 + 5] = 0;
    }

    glGenVertexArrays(1, &tail_vao_);
    glBindVertexArray(tail_vao_);
    unsigned int vbo;
    glGenBuffers(1, &vbo); tail_vbo_ = vbo;
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

// ── Геометрия глаз ─────────────────────────────────────────────────────────

void TadpoleBody3D::BuildEyeGeometry() {
    // Два конуса-глаза с направлением взгляда (look_dir) и FOV 120°
    int segs = 10;
    float cone_len = 2.0f;                  // длина конуса (мм)
    float fov_angle = 120.0f * M_PI / 180.0f; // FOV в радианах
    float base_r = cone_len * tanf(fov_angle * 0.5f); // радиус основания

    // Позиции и направления глаз (из плана)
    struct { glm::vec3 pos; glm::vec3 dir; } eyes[2] = {
        {{-1.5f, 1.0f, head_radius_z * 0.5f}, glm::normalize(glm::vec3(-0.7f, 0.0f, 0.7f))},
        {{+1.5f, 1.0f, head_radius_z * 0.5f}, glm::normalize(glm::vec3(+0.7f, 0.0f, 0.7f))},
    };

    std::vector<float> verts;
    for (int eye = 0; eye < 2; eye++) {
        glm::vec3 apex = eyes[eye].pos;
        glm::vec3 dir = eyes[eye].dir;
        // Базис для основания конуса
        glm::vec3 up = fabsf(dir.y) < 0.999f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
        glm::vec3 right = glm::normalize(glm::cross(dir, up));
        up = glm::normalize(glm::cross(right, dir));
        glm::vec3 base_center = apex + dir * cone_len;

        // Вершина конуса
        verts.push_back(apex.x); verts.push_back(apex.y); verts.push_back(apex.z);
        verts.push_back(-dir.x); verts.push_back(-dir.y); verts.push_back(-dir.z); // normal pointing back

        // Основание конуса (TRIANGLE_FAN)
        for (int s = 0; s <= segs; s++) {
            float a = 2.0f * M_PI * (float)s / (float)segs;
            glm::vec3 p = base_center + right * (base_r * cosf(a)) + up * (base_r * sinf(a));
            verts.push_back(p.x); verts.push_back(p.y); verts.push_back(p.z);
            glm::vec3 n = glm::normalize(p - apex);
            verts.push_back(n.x); verts.push_back(n.y); verts.push_back(n.z);
        }
    }

    glGenVertexArrays(1, &eye_vao_);
    glBindVertexArray(eye_vao_);
    unsigned int vbo;
    glGenBuffers(1, &vbo); eye_vbo_ = vbo;
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    eye_vert_count_[0] = segs + 2; // apex + (segs+1) base vertices per eye
    eye_vert_count_[1] = segs + 2;
}

// ── Геометрия нейромастов lateral line ──────────────────────────────────────

void TadpoleBody3D::BuildNeuromastGeometry() {
    // Максимум 32 нейромаста (по 16 на сторону)
    neuromast_count_ = 32;
    std::vector<float> verts(neuromast_count_ * 3, 0.0f);

    glGenVertexArrays(1, &neuromast_vao_);
    glBindVertexArray(neuromast_vao_);
    glGenBuffers(1, &neuromast_vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, neuromast_vbo_);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
}

// ── Установка юниформов ────────────────────────────────────────────────────

void TadpoleBody3D::SetUniforms(const glm::mat4& view, const glm::mat4& proj,
                                  const glm::vec3& color) {
    glUseProgram(body_shader_);
    glUniformMatrix4fv(glGetUniformLocation(body_shader_, "uView"), 1, GL_FALSE, &view[0][0]);
    glUniformMatrix4fv(glGetUniformLocation(body_shader_, "uProj"), 1, GL_FALSE, &proj[0][0]);
    glUniform3fv(glGetUniformLocation(body_shader_, "uColor"), 1, &color[0]);
    glUniform3f(glGetUniformLocation(body_shader_, "uLightDir"), 0.5f, 0.8f, 0.4f);
    glUniform1f(glGetUniformLocation(body_shader_, "uAmbient"), 0.3f);
}

// ── Основной рендер ────────────────────────────────────────────────────────

void TadpoleBody3D::Render(const glm::mat4& view, const glm::mat4& proj) {
    if (!body_shader_) return;

    // ── Цвета с учётом стадии роста ────────────────────────────────────
    glm::vec3 active_body = body_color;
    glm::vec3 active_tail = tail_color;
    if (use_growth_colors) {
        float ratio = (target_segments > 0) ? (float)current_segments / (float)target_segments : 0.0f;
        // Градиент: оливковый (молодой) → светло-зелёный → жёлто-зелёный → тёмно-зелёный (зрелый)
        glm::vec3 early  = {0.2f, 0.6f, 0.3f};
        glm::vec3 mid    = {0.4f, 0.7f, 0.2f};
        glm::vec3 late   = {0.6f, 0.8f, 0.1f};
        glm::vec3 mature = {0.3f, 0.5f, 0.2f};
        if (ratio < 0.33f) {
            float t = ratio / 0.33f;
            active_body = early * (1.0f - t) + mid * t;
        } else if (ratio < 0.66f) {
            float t = (ratio - 0.33f) / 0.33f;
            active_body = mid * (1.0f - t) + late * t;
        } else {
            float t = (ratio - 0.66f) / 0.34f;
            active_body = late * (1.0f - t) + mature * t;
        }
        float pulse = 0.7f + 0.3f * sinf(growth_progress * 2.0f * (float)M_PI);
        active_body *= pulse;
        active_tail = active_body * 0.8f;
    }

    glm::mat4 model = glm::translate(glm::mat4(1.0f), position_);
    model = glm::rotate(model, heading_, glm::vec3(0, 1, 0));

    // ── Голова (эллипсоид) ─────────────────────────────────────────────
    glm::mat4 head_model = model;
    head_model = glm::translate(head_model, glm::vec3(0, 0, head_radius_z));
    head_model = glm::scale(head_model, glm::vec3(head_radius_x, head_radius_y, head_radius_z));
    SetUniforms(view, proj, active_body);
    glUniformMatrix4fv(glGetUniformLocation(body_shader_, "uModel"), 1, GL_FALSE, &head_model[0][0]);
    glBindVertexArray(body_vao_);
    glDrawElements(GL_TRIANGLES, body_index_count_, GL_UNSIGNED_INT, nullptr);

    // ── Туловище ───────────────────────────────────────────────────────
    glm::mat4 trunk_model = model;
    trunk_model = glm::translate(trunk_model, glm::vec3(0, 0, -trunk_length * 0.5f));
    trunk_model = glm::scale(trunk_model, glm::vec3(trunk_radius, trunk_radius * 0.7f, trunk_length * 0.5f));
    SetUniforms(view, proj, active_body * 0.9f);
    glUniformMatrix4fv(glGetUniformLocation(body_shader_, "uModel"), 1, GL_FALSE, &trunk_model[0][0]);
    glBindVertexArray(body_vao_);
    glDrawElements(GL_TRIANGLES, body_index_count_, GL_UNSIGNED_INT, nullptr);

    // ── Хвост ──────────────────────────────────────────────────────────
    std::vector<float> tail_verts(tail_segments * 2 * 6);
    for (int i = 0; i < tail_segments; i++) {
        float t = (float)i / (float)(tail_segments - 1);
        float z = -trunk_length - t * tail_length;
        float x_offset, phase;
        if (use_myotome && !joint_angles_.empty()) {
            // Миотом-режим: позиция из цепочки joint_angles
            float cum_angle = 0.0f;
            for (int j = 0; j <= i && j < (int)joint_angles_.size(); j++)
                cum_angle += joint_angles_[j];
            x_offset = sinf(cum_angle) * tail_length * t;
            z = -trunk_length - tail_length * t * cosf(cum_angle * 0.7f);
            phase = cum_angle * 3.0f;
        } else {
            // Кинематическая синусоида (старый режим)
            phase = swim_phase_ + t * 2.5f;
            float amp = t * 0.4f * tail_height * amplitude_factor_;
            x_offset = amp * sinf(phase) + turn_bias_ * t * 0.3f;
        }

        int vi = i * 2;
        tail_verts[vi * 6 + 0] = x_offset;
        tail_verts[vi * 6 + 1] = tail_height * (1.0f - t * 0.7f);
        tail_verts[vi * 6 + 2] = z;
        tail_verts[vi * 6 + 3] = -sinf(phase + 0.3f); tail_verts[vi * 6 + 4] = 0.3f; tail_verts[vi * 6 + 5] = cosf(phase + 0.3f);
        vi = i * 2 + 1;
        tail_verts[vi * 6 + 0] = x_offset;
        tail_verts[vi * 6 + 1] = -tail_height * 0.3f * (1.0f - t * 0.7f);
        tail_verts[vi * 6 + 2] = z;
        tail_verts[vi * 6 + 3] = -sinf(phase + 0.3f); tail_verts[vi * 6 + 4] = -0.3f; tail_verts[vi * 6 + 5] = cosf(phase + 0.3f);
    }
    glBindVertexArray(tail_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, tail_vbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, tail_verts.size() * sizeof(float), tail_verts.data());

    glm::mat4 tail_model = model;
    SetUniforms(view, proj, active_tail);
    glUniformMatrix4fv(glGetUniformLocation(body_shader_, "uModel"), 1, GL_FALSE, &tail_model[0][0]);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, tail_segments * 2);

    // ── Нейромасты lateral line (точки вдоль тела и хвоста) ─────────────
    if (receptors_bound_ && !lateral_line.empty()) {
        int nm_count = std::min((int)lateral_line.size(), neuromast_count_);
        std::vector<float> nm_verts(nm_count * 3);
        bool bend_available = use_myotome && !joint_angles_.empty();
        for (int i = 0; i < nm_count; i++) {
            float ref_z = lateral_line[i].local_pos.z;
            // Определяем, на хвосте ли нейромаст (z <= -trunk_length = за туловищем)
            if (bend_available && ref_z <= -trunk_length) {
                // t вдоль хвоста: 0 = начало хвоста, 1 = кончик
                float t = (-ref_z - trunk_length) / tail_length;
                if (t > 1.0f) t = 1.0f;
                // Находим соответствующий сегмент хвоста
                int seg_i = (int)(t * (tail_segments - 1) + 0.5f);
                if (seg_i >= (int)joint_angles_.size()) seg_i = (int)joint_angles_.size() - 1;
                // Накопленный угол до этого сегмента
                float cum_angle = 0.0f;
                for (int j = 0; j <= seg_i && j < (int)joint_angles_.size(); j++)
                    cum_angle += joint_angles_[j];
                // Позиция средней линии хвоста
                float midline_x = sinf(cum_angle) * tail_length * t;
                float midline_z = -trunk_length - tail_length * t * cosf(cum_angle * 0.7f);
                // Латеральное смещение перпендикулярно midline
                float side_sign = (lateral_line[i].local_pos.x > 0) ? 1.0f : -1.0f;
                nm_verts[i * 3 + 0] = midline_x + side_sign * trunk_radius * cosf(cum_angle);
                nm_verts[i * 3 + 1] = lateral_line[i].local_pos.y;
                nm_verts[i * 3 + 2] = midline_z + side_sign * trunk_radius * sinf(cum_angle);
            } else {
                // На туловище или без joint_angles — прямая позиция
                nm_verts[i * 3 + 0] = lateral_line[i].local_pos.x;
                nm_verts[i * 3 + 1] = lateral_line[i].local_pos.y;
                nm_verts[i * 3 + 2] = lateral_line[i].local_pos.z;
            }
        }
        glBindVertexArray(neuromast_vao_);
        glBindBuffer(GL_ARRAY_BUFFER, neuromast_vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, nm_verts.size() * sizeof(float), nm_verts.data());

        // Цвет: голубой (покой) → белый (активация потоком)
        float nm_act = 0.0f;
        for (int i = 0; i < nm_count; i++) nm_act += lateral_line[i].activation;
        nm_act /= (float)nm_count;
        glm::vec3 nm_color = glm::vec3(0.2f, 0.7f, 1.0f) * (1.0f - nm_act) + glm::vec3(1.0f, 1.0f, 1.0f) * nm_act;
        SetUniforms(view, proj, nm_color);
        glUniformMatrix4fv(glGetUniformLocation(body_shader_, "uModel"), 1, GL_FALSE, &model[0][0]);

        glPointSize(4.0f);
        glDrawArrays(GL_POINTS, 0, nm_count);
        glPointSize(1.0f);
    }

    // ── Подсветка тактильных рецепторов ─────────────────────────────────
    if (receptors_bound_ && !skin_receptors.empty()) {
        bool any_active = false;
        for (auto& rec : skin_receptors) if (rec.activation > 0.05f) { any_active = true; break; }
        if (any_active) {
            // 12-сегментный круг для рецептивного поля
            const int circle_segs = 12;
            std::vector<float> circle_verts;
            for (auto& rec : skin_receptors) {
                if (rec.activation < 0.05f) continue;
                for (int s = 0; s <= circle_segs; s++) {
                    float a = 2.0f * M_PI * (float)s / (float)circle_segs;
                    circle_verts.push_back(rec.local_pos.x + rec.radius * cosf(a));
                    circle_verts.push_back(rec.local_pos.y + rec.radius * sinf(a));
                    circle_verts.push_back(rec.local_pos.z);
                }
            }

            if (!circle_verts.empty()) {
                unsigned int circle_vao, circle_vbo;
                glGenVertexArrays(1, &circle_vao);
                glBindVertexArray(circle_vao);
                glGenBuffers(1, &circle_vbo);
                glBindBuffer(GL_ARRAY_BUFFER, circle_vbo);
                glBufferData(GL_ARRAY_BUFFER, circle_verts.size() * sizeof(float), circle_verts.data(), GL_STREAM_DRAW);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
                glEnableVertexAttribArray(0);

                glm::vec3 touch_color(1.0f, 0.2f, 0.1f);  // красный
                SetUniforms(view, proj, touch_color);
                glUniformMatrix4fv(glGetUniformLocation(body_shader_, "uModel"), 1, GL_FALSE, &model[0][0]);

                int vert_offset = 0;
                for (auto& rec : skin_receptors) {
                    if (rec.activation < 0.05f) continue;
                    glDrawArrays(GL_LINE_LOOP, vert_offset, circle_segs);
                    vert_offset += (circle_segs + 1);
                }

                glDeleteBuffers(1, &circle_vbo);
                glDeleteVertexArrays(1, &circle_vao);
            }
        }
    }

    // ── Глаза-конусы (с активацией) ─────────────────────────────────────
    glm::vec3 active_eye = eye_color;
    if (eye_activation_left > 0.1f || eye_activation_right > 0.1f) {
        float avg = (eye_activation_left + eye_activation_right) * 0.5f;
        active_eye = eye_color * (1.0f - avg) + glm::vec3(1.0f, 1.0f, 0.0f) * avg;
    }

    SetUniforms(view, proj, active_eye);
    glUniformMatrix4fv(glGetUniformLocation(body_shader_, "uModel"), 1, GL_FALSE, &model[0][0]);
    glBindVertexArray(eye_vao_);
    int offset = 0;
    glDrawArrays(GL_TRIANGLE_FAN, offset, eye_vert_count_[0]); offset += eye_vert_count_[0];
    glDrawArrays(GL_TRIANGLE_FAN, offset, eye_vert_count_[1]);

    glBindVertexArray(0);
}

// ── Управление позой ───────────────────────────────────────────────────────

void TadpoleBody3D::SetPose(float swim_phase, float turn_bias, float amplitude_factor) {
    swim_phase_ = swim_phase;
    turn_bias_ = turn_bias;
    amplitude_factor_ = amplitude_factor;
    // heading_ обновляется через SetHeading() в эмуляции — единая точка управления
}

void TadpoleBody3D::SetJointAngles(const float* angles, int n) {
    joint_angles_.resize(n);
    for (int i = 0; i < n; i++) joint_angles_[i] = angles[i];
}

void TadpoleBody3D::SetPosition(float x, float y, float z) {
    position_ = {x, y, z};
}

void TadpoleBody3D::SetHeading(float radians) {
    heading_ = radians;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Привязка рецепторов к нейронам сети
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleBody3D::BindReceptors(const NetworkModel& network, float segment_spacing) {
    skin_receptors.clear();
    lateral_line.clear();
    receptors_bound_ = false;

    // ── Глаза ────────────────────────────────────────────────────────────
    left_eye.local_pos  = glm::vec3(-1.5f, 1.0f, head_radius_z);
    left_eye.look_dir   = glm::normalize(glm::vec3(-0.7f, 0.1f, 0.7f));
    left_eye.fov_angle  = 2.094f; // 120°
    left_eye.activation = 0.0f;

    right_eye.local_pos  = glm::vec3(1.5f, 1.0f, head_radius_z);
    right_eye.look_dir   = glm::normalize(glm::vec3(0.7f, 0.1f, 0.7f));
    right_eye.fov_angle  = 2.094f;
    right_eye.activation = 0.0f;

    // Ищем PINEAL-нейроны для привязки глаз
    for (const auto& seg : network.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (seg.position.y < 95.0f) continue; // PINEAL: DV >= 95
        // Находим два самых латеральных pineal (по X)
        if (seg.position.x < 0 && (left_eye.pineal_seg_id == 0 ||
            fabsf(seg.position.x) < fabsf(seg.position.x)))
            left_eye.pineal_seg_id = seg.id;
        if (seg.position.x > 0 && (right_eye.pineal_seg_id == 0 ||
            fabsf(seg.position.x) > fabsf(seg.position.x)))
            right_eye.pineal_seg_id = seg.id;
    }
    // Если pineal один (медиальный) — привязываем к обоим глазам
    if (left_eye.pineal_seg_id == 0) left_eye.pineal_seg_id = right_eye.pineal_seg_id;
    if (right_eye.pineal_seg_id == 0) right_eye.pineal_seg_id = left_eye.pineal_seg_id;

    // ── Кожа головы: 6 точек на эллипсоиде ──────────────────────────────
    // Эллипсоид: rx=3.0, ry=2.0, rz=2.5, центр Z=head_radius_z
    float hx = head_radius_x, hy = head_radius_y, hz = head_radius_z;
    glm::vec3 head_pts[] = {
        {0, hy, hz},          // верх
        {0, hy*0.5f, hz+hz},  // перед
        {-hx, 0, hz},         // лево
        {hx, 0, hz},          // право
        {0, -hy*0.5f, hz},    // низ
        {0, 0, hz-hz*0.3f},   // затылок
    };
    for (const auto& pt : head_pts) {
        SkinReceptor r;
        r.local_pos = pt;
        r.radius = 6.0f;
        r.is_head = true;
        skin_receptors.push_back(r);
    }

    // ── Кожа туловища: 4 точки вдоль Z ──────────────────────────────────
    for (int i = 0; i < 4; i++) {
        float z = -(float)i * (trunk_length / 3.0f);
        SkinReceptor r;
        r.local_pos = glm::vec3(0, trunk_radius * 0.7f, z);
        r.radius = 5.0f;
        r.is_head = false;
        skin_receptors.push_back(r);
    }

    // ── Lateral line: 8 нейромастов вдоль туловища и хвоста ─────────────
    for (int i = 0; i < 8; i++) {
        float t = (float)i / 7.0f;
        float z = -t * (trunk_length + tail_length);
        for (int side = -1; side <= 1; side += 2) {
            Neuromast nm;
            nm.local_pos = glm::vec3((float)side * trunk_radius, 0, z);
            nm.sensitivity = 1.0f;
            nm.activation = 0.0f;
            lateral_line.push_back(nm);
        }
    }

    // ── Привязка к нейронам: маппинг рецептора → RB своего сегмента и стороны ─
    // Биологически: левый рецептор → левый RB, правый → правый RB
    for (auto& rec : skin_receptors) {
        float rec_z = rec.local_pos.z;
        float rec_x = rec.local_pos.x;
        int seg_idx = (int)(-rec_z / segment_spacing + 0.5f);
        for (const auto& seg : network.segments) {
            if (seg.type != SegmentType::SOMA) continue;
            if (seg.position.y < 85.0f || seg.position.y > 95.0f) continue;
            int s_idx = (int)(-seg.position.z / segment_spacing + 0.5f);
            if (s_idx != seg_idx) continue;
            // Латеральность: рецептор слева → левый RB, справа → правый RB
            bool rec_left = (rec_x < -0.5f);
            bool rec_right = (rec_x > 0.5f);
            bool seg_left = (seg.position.x < -1.0f);
            bool seg_right = (seg.position.x > 1.0f);
            if (rec_left && !seg_left) continue;
            if (rec_right && !seg_right) continue;
            // Медиальные рецепторы (|x| < 0.5) — любой RB
            rec.neural_seg_id = seg.id;
            break;
        }
        // Фолбек: если латеральный рецептор не нашёл свою сторону — берём любой
        if (rec.neural_seg_id == 0) {
            for (const auto& seg : network.segments) {
                if (seg.type != SegmentType::SOMA) continue;
                if (seg.position.y < 85.0f || seg.position.y > 95.0f) continue;
                int s_idx = (int)(-seg.position.z / segment_spacing + 0.5f);
                if (s_idx == seg_idx) { rec.neural_seg_id = seg.id; break; }
            }
        }
    }
    for (auto& nm : lateral_line) {
        float nm_z = nm.local_pos.z;
        float nm_x = nm.local_pos.x;
        int seg_idx = (int)(-nm_z / segment_spacing + 0.5f);
        for (const auto& seg : network.segments) {
            if (seg.type != SegmentType::SOMA) continue;
            if (seg.position.y < 78.0f || seg.position.y > 85.0f) continue;
            int s_idx = (int)(-seg.position.z / segment_spacing + 0.5f);
            if (s_idx != seg_idx) continue;
            // Латеральность нейромастов
            if (nm_x < -0.5f && seg.position.x > -1.0f) continue;
            if (nm_x > 0.5f && seg.position.x < 1.0f) continue;
            nm.neural_seg_id = seg.id;
            break;
        }
    }

    receptors_bound_ = true;
    printf("[TadpoleBody3D] Рецепторы привязаны: %zu кожных, 2 глаза, %zu нейромастов\n",
           skin_receptors.size(), lateral_line.size());
}

// ═══════════════════════════════════════════════════════════════════════════════
// Запрос тактильных рецепторов
// ═══════════════════════════════════════════════════════════════════════════════
std::vector<TadpoleBody3D::TouchResult> TadpoleBody3D::QueryTouch(
    const glm::vec3& world_pos, float intensity) const
{
    std::vector<TouchResult> results;
    // world_pos в мировых координатах; тело в position_ + heading_
    glm::vec3 raw = world_pos - position_;
    // Поворот в локальную систему тела (вокруг Y против heading_)
    float ch = cosf(-heading_), sh = sinf(-heading_);
    glm::vec3 local(raw.x * ch - raw.z * sh, raw.y, raw.x * sh + raw.z * ch);
    for (int i = 0; i < (int)skin_receptors.size(); i++) {
        const auto& rec = skin_receptors[i];
        float dist = glm::length(local - rec.local_pos);
        if (dist < rec.radius) {
            float act = intensity * (1.0f - dist / rec.radius);
            if (rec.is_head) act *= 1.5f;
            results.push_back({rec.neural_seg_id, i, act});
        }
    }
    return results;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Запрос глаза: направленный свет
// ═══════════════════════════════════════════════════════════════════════════════
float TadpoleBody3D::QueryEye(const Eye& eye, const glm::vec3& world_light_pos,
                               float intensity) const
{
    glm::vec3 eye_world = position_ + eye.local_pos;
    glm::vec3 to_light = world_light_pos - eye_world;
    float dist = glm::length(to_light);
    if (dist < 0.001f) return intensity;

    glm::vec3 dir = to_light / dist;
    float dot = glm::dot(dir, eye.look_dir);
    float half_fov = eye.fov_angle * 0.5f;
    float angle = acosf(fmaxf(-1.0f, fminf(1.0f, dot)));

    if (angle > half_fov) return 0.0f; // вне поля зрения

    // Активация: интенсивность × косинус угла × затухание с расстоянием
    float angular = 1.0f - angle / half_fov;
    float falloff = 1.0f / (1.0f + 0.001f * dist * dist);
    return intensity * angular * falloff;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Запрос lateral line: поток воды
// ═══════════════════════════════════════════════════════════════════════════════
TadpoleBody3D::LateralLineResult TadpoleBody3D::QueryLateralLine(const glm::vec3& world_flow_dir,
                                                     float velocity) const
{
    glm::vec3 flow_normalized = glm::length(world_flow_dir) > 0.001f
        ? glm::normalize(world_flow_dir) : glm::vec3(0, 0, -1);

    float rostral_act = 0.0f, caudal_act = 0.0f;
    int rostral_count = 0, caudal_count = 0;

    for (const auto& nm : lateral_line) {
        // Разделение: ростральные (Z>0, голова/туловище) vs каудальные (Z<0, хвост)
        float lateral = fabsf(flow_normalized.y) * velocity * nm.sensitivity * 0.01f;
        if (nm.local_pos.z > 0.0f) {
            rostral_act += lateral;
            rostral_count++;
        } else {
            caudal_act += lateral;
            caudal_count++;
        }
    }
    if (rostral_count > 0) rostral_act /= (float)rostral_count;
    if (caudal_count > 0) caudal_act  /= (float)caudal_count;

    float total = (rostral_act + caudal_act) * 0.5f;
    // direction: +1=каудальный поток (хвост→голова), -1=ростральный, 0=нет
    int direction = (fabsf(caudal_act - rostral_act) < 0.001f) ? 0 :
                    (caudal_act > rostral_act) ? 1 : -1;

    return {total, rostral_act, caudal_act, direction};
}

TadpoleBody3D::AuditoryResult TadpoleBody3D::QueryAuditory(
    const glm::vec3& source_pos, float amplitude) const
{
    // Бинауральная модель: левое и правое «ухо» на голове
    // Упрощённо: уши на ±head_width от центра головы
    const float head_width = 3.0f;
    const float ear_y = 1.0f;     // Y выше центра (дорсально)
    const float ear_z = 1.5f;     // Z вперёд (рострально)
    const float attenuation_r2 = 10000.0f;  // r² на котором амплитуда падает вдвое

    glm::vec3 head_center = position_ + glm::vec3(0, ear_y, ear_z);
    glm::vec3 left_ear = head_center + glm::vec3(-head_width, 0, 0);
    glm::vec3 right_ear = head_center + glm::vec3(head_width, 0, 0);

    float dist_l = glm::distance(left_ear, source_pos);
    float dist_r = glm::distance(right_ear, source_pos);

    // Затухание: ~1/(1 + r²/R²)
    float act_l = amplitude / (1.0f + dist_l * dist_l / attenuation_r2);
    float act_r = amplitude / (1.0f + dist_r * dist_r / attenuation_r2);

    // Межушная разница во времени (ITD): Δt = Δd / v_sound
    const float v_sound_water = 1500.0f;  // м/с в условных единицах
    float itd = (dist_l - dist_r) / v_sound_water;

    return {act_l, act_r, itd};
}

TadpoleBody3D::VestibularResult TadpoleBody3D::QueryVestibular(
    const glm::vec3& gravity, const glm::vec3& body_velocity,
    float heading, float prev_heading, float dt) const
{
    // Локальная система координат тела (heading — угол в плоскости XZ)
    float cos_h = cosf(heading), sin_h = sinf(heading);

    // Проекция гравитации на оси тела:
    // Локальные оси: X=вправо, Y=вверх (дорсально), Z=вперёд (рострально)
    // Мировая гравитация: (0, -9.81, 0)
    // Pitch: наклон вперёд/назад — угол между Y-осью тела и вертикалью в плоскости YZ
    // Roll:  наклон влево/вправо   — угол между Y-осью тела и вертикалью в плоскости XY

    // Упрощённо: проекция на локальные оси через heading
    glm::vec3 local_grav;
    local_grav.x = -sin_h * gravity.y;  // боковая компонента
    local_grav.y = gravity.y;            // вертикальная (не меняется в 2D-повороте)
    local_grav.z = 0;                    // для простоты

    float pitch = atan2f(local_grav.z, -local_grav.y);  // вперёд/назад
    float roll  = atan2f(local_grav.x, -local_grav.y);  // влево/вправо

    // Угловая скорость из изменения heading
    float yaw_rate = dt > 0.001f ? (heading - prev_heading) / dt : 0.0f;

    // Линейное ускорение из изменения скорости
    float linear_accel = glm::length(body_velocity);

    return {pitch, roll, yaw_rate, linear_accel};
}
