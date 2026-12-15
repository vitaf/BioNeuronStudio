// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_body_3d.cpp — OpenGL-рендеринг тела личинки дрозофилы.

#include "drosophila_body_3d.h"
#define GL_GLEXT_PROTOTYPES
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cstdio>
#include <cmath>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// ── Шейдеры (GLSL 330 core, как в tadpole_body_3d) ─────────────────────────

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

// ── Компиляция шейдера ─────────────────────────────────────────────────────

unsigned int DrosophilaBody3D::CompileShader(const char* vs, const char* fs) {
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

// ── Сфера (16 срезов × 8 стеков), масштабируется model matrix ──────────────

void DrosophilaBody3D::BuildSphereGeometry() {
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
            verts.push_back(x); verts.push_back(y); verts.push_back(z);
            verts.push_back(x); verts.push_back(y); verts.push_back(z);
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
    index_count_ = (int)indices.size();

    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

// ── Жизненный цикл ─────────────────────────────────────────────────────────

bool DrosophilaBody3D::Init() {
    shader_ = CompileShader(kBodyVertex, kBodyFragment);
    if (!shader_) return false;
    BuildSphereGeometry();
    return true;
}

void DrosophilaBody3D::Shutdown() {
    shader_ = 0; vao_ = 0; vbo_ = 0; ebo_ = 0;
}

// ── Рендер ─────────────────────────────────────────────────────────────────

void DrosophilaBody3D::SetUniforms(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& color) {
    glUseProgram(shader_);
    glUniformMatrix4fv(glGetUniformLocation(shader_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(shader_, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    glUniform3fv(glGetUniformLocation(shader_, "uColor"), 1, glm::value_ptr(color));
    glUniform3fv(glGetUniformLocation(shader_, "uLightDir"), 1, glm::value_ptr(glm::vec3(0.4f, 0.8f, 0.6f)));
    glUniform1f(glGetUniformLocation(shader_, "uAmbient"), 0.35f);
}

void DrosophilaBody3D::Render(const glm::mat4& view, const glm::mat4& proj) {
    if (!shader_ || !vao_) return;

    glm::mat4 model = glm::translate(glm::mat4(1.0f), position_);
    model = glm::rotate(model, heading_, glm::vec3(0.0f, 1.0f, 0.0f));

    glBindVertexArray(vao_);

    // ── Голова ──
    glm::mat4 head_model = glm::scale(model, glm::vec3(head_radius, head_radius, head_radius));
    SetUniforms(view, proj, head_color);
    glUniformMatrix4fv(glGetUniformLocation(shader_, "uModel"), 1, GL_FALSE, glm::value_ptr(head_model));
    glDrawElements(GL_TRIANGLES, index_count_, GL_UNSIGNED_INT, nullptr);

    // ── Сегменты A1–A8 (перистальтика: сокращение → короче/толще) ──
    SetUniforms(view, proj, body_color);
    for (int i = 0; i < segment_count; i++) {
        glm::vec3 pos, scale;
        SegmentTransform(i, contraction_[i], segment_spacing, segment_radius, segment_length, pos, scale);
        glm::mat4 seg_model = glm::translate(model, pos);
        seg_model = glm::scale(seg_model, scale);
        glUniformMatrix4fv(glGetUniformLocation(shader_, "uModel"), 1, GL_FALSE, glm::value_ptr(seg_model));
        glDrawElements(GL_TRIANGLES, index_count_, GL_UNSIGNED_INT, nullptr);
    }

    glBindVertexArray(0);
}
