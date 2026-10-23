// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_habitat_3d.cpp — OpenGL-рендеринг среды обитания

#include "tadpole_habitat_3d.h"
#define GL_GLEXT_PROTOTYPES
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstdio>
#include <algorithm>

static const char* kSimpleVert = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uModel, uView, uProj;
void main() { gl_Position = uProj * uView * uModel * vec4(aPos, 1.0); }
)";

static const char* kWaterFrag = R"(
#version 330 core
uniform vec3 uColor;
uniform float uAlpha;
out vec4 FragColor;
void main() { FragColor = vec4(uColor, uAlpha); }
)";

bool TadpoleHabitat3D::Init() {
    // Компиляция шейдера
    auto compile = [](unsigned int t, const char* s) {
        unsigned int sh = glCreateShader(t); glShaderSource(sh, 1, &s, nullptr);
        glCompileShader(sh); return sh;
    };
    unsigned int v = compile(GL_VERTEX_SHADER, kSimpleVert);
    unsigned int f = compile(GL_FRAGMENT_SHADER, kWaterFrag);
    habitat_shader_ = glCreateProgram();
    glAttachShader(habitat_shader_, v); glAttachShader(habitat_shader_, f);
    glLinkProgram(habitat_shader_);
    glDeleteShader(v); glDeleteShader(f);

    // Плоскость воды — заполняет куб по XZ, на среднем уровне воды
    float hx = 400.0f, hz = 400.0f, wy = 25.0f;
    float wverts[] = { -hx,wy,-hz, hx,wy,-hz, -hx,wy,hz, hx,wy,hz };
    water_vert_count_ = 4;
    glGenVertexArrays(1, &water_vao_); glBindVertexArray(water_vao_);
    glGenBuffers(1, &water_vbo_); glBindBuffer(GL_ARRAY_BUFFER, water_vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(wverts), wverts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr); glEnableVertexAttribArray(0);

    // Частицы еды (точки)
    glGenVertexArrays(1, &food_vao_); glBindVertexArray(food_vao_);
    glGenBuffers(1, &food_vbo_); glBindBuffer(GL_ARRAY_BUFFER, food_vbo_);
    glBufferData(GL_ARRAY_BUFFER, kMaxFood * 3 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr); glEnableVertexAttribArray(0);
    glBindVertexArray(0);
    return true;
}

void TadpoleHabitat3D::Shutdown() {
    if (habitat_shader_) glDeleteProgram(habitat_shader_);
    if (water_vao_) glDeleteVertexArrays(1, &water_vao_);
    if (water_vbo_) glDeleteBuffers(1, &water_vbo_);
    if (food_vao_) glDeleteVertexArrays(1, &food_vao_);
    if (food_vbo_) glDeleteBuffers(1, &food_vbo_);
    if (barrier_vao_) glDeleteVertexArrays(1, &barrier_vao_);
    if (barrier_vbo_) glDeleteBuffers(1, &barrier_vbo_);
    habitat_shader_ = 0;
    water_vao_ = water_vbo_ = food_vao_ = food_vbo_ = barrier_vao_ = barrier_vbo_ = 0;
}

void TadpoleHabitat3D::Render(const glm::mat4& view, const glm::mat4& proj) {
    glUseProgram(habitat_shader_);
    glUniformMatrix4fv(glGetUniformLocation(habitat_shader_, "uView"), 1, GL_FALSE, &view[0][0]);
    glUniformMatrix4fv(glGetUniformLocation(habitat_shader_, "uProj"), 1, GL_FALSE, &proj[0][0]);
    glm::mat4 id(1.0f);
    glUniformMatrix4fv(glGetUniformLocation(habitat_shader_, "uModel"), 1, GL_FALSE, &id[0][0]);

    // Вода (полупрозрачная, без записи в depth — тело видно сквозь неё)
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);  // не перекрываем тело
    glUniform3f(glGetUniformLocation(habitat_shader_, "uColor"), 0.1f, 0.3f, 0.6f);
    glUniform1f(glGetUniformLocation(habitat_shader_, "uAlpha"), 0.12f);
    glBindVertexArray(water_vao_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, water_vert_count_);
    glDepthMask(GL_TRUE);   // восстанавливаем depth write

    // Частицы еды
    if (!food.empty()) {
        std::vector<float> pos; for (auto& f : food) { pos.push_back(f.pos.x); pos.push_back(f.pos.y); pos.push_back(f.pos.z); }
        glBindVertexArray(food_vao_);
        glBindBuffer(GL_ARRAY_BUFFER, food_vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, pos.size() * sizeof(float), pos.data());
        glUniform3f(glGetUniformLocation(habitat_shader_, "uColor"), 0.8f, 0.6f, 0.2f);
        glUniform1f(glGetUniformLocation(habitat_shader_, "uAlpha"), 0.9f);
        glPointSize(6.0f);
        glDrawArrays(GL_POINTS, 0, (int)food.size());
        glPointSize(1.0f);
    }

    // Источник света (точка)
    if (light_intensity > 0) {
        float lp[] = {light_pos.x, light_pos.y, light_pos.z};
        glBindVertexArray(food_vao_);
        glBindBuffer(GL_ARRAY_BUFFER, food_vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(lp), lp);
        glUniform3f(glGetUniformLocation(habitat_shader_, "uColor"), 1.0f, 0.95f, 0.3f);
        glUniform1f(glGetUniformLocation(habitat_shader_, "uAlpha"), 1.0f);
        glPointSize(12.0f);
        glDrawArrays(GL_POINTS, 0, 1);
        glPointSize(1.0f);
    }

    // Преграда (полупрозрачная тёмная плоскость)
    if (barrier.active) {
        // Строим геометрию плоскости из центра, нормали, ширины и высоты
        glm::vec3 u, v;
        if (fabsf(barrier.normal.x) < 0.9f) u = glm::normalize(glm::cross(barrier.normal, glm::vec3(1,0,0)));
        else u = glm::normalize(glm::cross(barrier.normal, glm::vec3(0,1,0)));
        v = glm::normalize(glm::cross(barrier.normal, u));
        glm::vec3 hw = u * barrier.width * 0.5f;
        glm::vec3 hh = v * barrier.height * 0.5f;
        glm::vec3 c = barrier.center;
        float bverts[] = {
            (c - hw - hh).x, (c - hw - hh).y, (c - hw - hh).z,
            (c + hw - hh).x, (c + hw - hh).y, (c + hw - hh).z,
            (c - hw + hh).x, (c - hw + hh).y, (c - hw + hh).z,
            (c + hw + hh).x, (c + hw + hh).y, (c + hw + hh).z,
        };
        if (!barrier_vao_) {
            glGenVertexArrays(1, &barrier_vao_);
            glGenBuffers(1, &barrier_vbo_);
        }
        glBindVertexArray(barrier_vao_);
        glBindBuffer(GL_ARRAY_BUFFER, barrier_vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(bverts), bverts, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
        glEnableVertexAttribArray(0);
        glUniform3f(glGetUniformLocation(habitat_shader_, "uColor"), 0.05f, 0.05f, 0.1f);
        glUniform1f(glGetUniformLocation(habitat_shader_, "uAlpha"), 0.4f);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    // Куб воды (wireframe) — не перекрывает тело
    if (cube.show) {
        glDepthMask(GL_FALSE);
        glLineWidth(1.5f);
        float x0 = bounds.x_min, x1 = bounds.x_max;
        float y0 = bounds.y_min, y1 = bounds.y_max;
        float z0 = bounds.z_min, z1 = bounds.z_max;
        float lines[] = {
            x0,y0,z0, x1,y0,z0, x0,y0,z1, x1,y0,z1, x0,y1,z0, x1,y1,z0, x0,y1,z1, x1,y1,z1,
            x0,y0,z0, x0,y1,z0, x1,y0,z0, x1,y1,z0, x0,y0,z1, x0,y1,z1, x1,y0,z1, x1,y1,z1,
            x0,y0,z0, x0,y0,z1, x1,y0,z0, x1,y0,z1, x0,y1,z0, x0,y1,z1, x1,y1,z0, x1,y1,z1
        };
        glUniform3f(glGetUniformLocation(habitat_shader_, "uColor"), 0.15f, 0.45f, 0.75f);
        glUniform1f(glGetUniformLocation(habitat_shader_, "uAlpha"), 0.2f);
        GLuint cube_vao=0, cube_vbo=0;
        glGenVertexArrays(1, &cube_vao); glGenBuffers(1, &cube_vbo);
        glBindVertexArray(cube_vao); glBindBuffer(GL_ARRAY_BUFFER, cube_vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(lines), lines, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
        glEnableVertexAttribArray(0);
        glDrawArrays(GL_LINES, 0, 24);
        glDeleteBuffers(1, &cube_vbo); glDeleteVertexArrays(1, &cube_vao);
        glDepthMask(GL_TRUE);
        glLineWidth(1.0f);
    }

    glDisable(GL_BLEND);
    glBindVertexArray(0);
}

void TadpoleHabitat3D::ShedVortex(const glm::vec3& tail_tip, const glm::vec3& tail_vel) {
    if ((int)vortices.size() >= kMaxVortices) vortices.erase(vortices.begin());
    float strength = glm::length(tail_vel) * 0.3f;
    if (strength > 0.01f) vortices.emplace_back(tail_tip, strength);
}

void TadpoleHabitat3D::UpdateVortices(float dt) {
    for (auto& v : vortices) {
        v.lifetime += dt;
        v.strength *= (1.0f - 0.5f * dt);  // exponential decay
        // Медленный дрейф с потоком
        v.pos += flow_dir * flow_velocity * dt * 0.2f;
    }
    // Удаляем затухшие
    vortices.erase(std::remove_if(vortices.begin(), vortices.end(),
        [](const Vortex& v) { return v.strength < 0.01f || v.lifetime > 10.0f; }),
        vortices.end());
}

glm::vec3 TadpoleHabitat3D::GetFlowAt(const glm::vec3& pos) const {
    glm::vec3 flow = flow_dir * flow_velocity;
    // Добавляем вихри с пространственным falloff
    for (auto& v : vortices) {
        glm::vec3 to_center = pos - v.pos;
        float r = glm::length(to_center);
        if (r < 0.01f) continue;
        float falloff = v.strength / (1.0f + r * r * 0.001f);
        // Единичная касательная × falloff (не растёт с расстоянием)
        glm::vec3 radial = to_center / r;
        glm::vec3 tangent = glm::cross(radial, glm::vec3(0, 1, 0));
        flow += tangent * falloff;
    }
    // Турбулентный шум
    if (turbulence > 0.001f) {
        float noise_scale = turbulence * flow_velocity * 0.5f;
        flow.x += ((float)rand()/(float)RAND_MAX - 0.5f) * noise_scale;
        flow.y += ((float)rand()/(float)RAND_MAX - 0.5f) * noise_scale;
        flow.z += ((float)rand()/(float)RAND_MAX - 0.5f) * noise_scale;
    }
    return flow;
}

void TadpoleHabitat3D::AddShelter(const glm::vec3& pos, float radius, float opacity) {
    if ((int)shelters.size() < kMaxShelters)
        shelters.push_back({pos, radius, opacity});
}

float TadpoleHabitat3D::QueryShelterShadow(const glm::vec3& world_pos) const {
    float shadow = 0.0f;
    for (auto& s : shelters) {
        float dist = glm::distance(world_pos, s.pos);
        if (dist < s.radius) {
            float factor = 1.0f - dist / s.radius;  // 1 у центра, 0 у края
            shadow = fmaxf(shadow, s.opacity * factor);
        }
    }
    return shadow;
}

float TadpoleHabitat3D::GetDaylightIntensity() const {
    if (!circadian_enabled) return light_intensity;
    // Синусоида: пик в 12:00 (полдень), минимум в 0:00/24:00 (полночь)
    float phase = (time_of_day / day_duration) * 2.0f * (float)M_PI;
    float daylight = 0.5f + 0.5f * sinf(phase - (float)M_PI * 0.5f);
    return daylight;
}

void TadpoleHabitat3D::UpdateWaterParams() {
    // Вязкость воды падает с ростом температуры
    // η(T) ≈ 1.0 / (1.0 + 0.025*(T-20)) — нормировано к 20°C
    water_viscosity = 1.0f / (1.0f + 0.025f * (water_temperature - 20.0f));
}

bool TadpoleHabitat3D::ClampToBounds(glm::vec3& pos, glm::vec3& contact_point, glm::vec3& contact_normal) {
    bool hit = false;
    contact_normal = {0, 0, 0};

    if (pos.x < bounds.x_min) {
        pos.x = bounds.x_min;
        contact_normal.x += 1.0f;
        contact_point.x = bounds.x_min;
        hit = true;
    } else if (pos.x > bounds.x_max) {
        pos.x = bounds.x_max;
        contact_normal.x -= 1.0f;
        contact_point.x = bounds.x_max;
        hit = true;
    }

    if (pos.y < bounds.y_min) {
        pos.y = bounds.y_min;
        contact_normal.y += 1.0f;
        contact_point.y = bounds.y_min;
        hit = true;
    } else if (pos.y > bounds.y_max) {
        pos.y = bounds.y_max;
        contact_normal.y -= 1.0f;
        contact_point.y = bounds.y_max;
        hit = true;
    }

    if (pos.z < bounds.z_min) {
        pos.z = bounds.z_min;
        contact_normal.z += 1.0f;
        contact_point.z = bounds.z_min;
        hit = true;
    } else if (pos.z > bounds.z_max) {
        pos.z = bounds.z_max;
        contact_normal.z -= 1.0f;
        contact_point.z = bounds.z_max;
        hit = true;
    }

    if (hit) {
        float len = sqrtf(contact_normal.x*contact_normal.x +
                          contact_normal.y*contact_normal.y +
                          contact_normal.z*contact_normal.z);
        if (len > 1e-6f) { contact_normal.x /= len; contact_normal.y /= len; contact_normal.z /= len; }
        // Заполняем не задетыми осями позицию тела (точка контакта = тело на границе)
        if (fabsf(contact_normal.x) < 1e-6f) contact_point.x = pos.x;
        if (fabsf(contact_normal.y) < 1e-6f) contact_point.y = pos.y;
        if (fabsf(contact_normal.z) < 1e-6f) contact_point.z = pos.z;
    }
    return hit;
}

void TadpoleHabitat3D::AddFood(glm::vec3 pos) {
    if ((int)food.size() < kMaxFood)
        food.push_back({pos, {0, 0.2f, 0}, 1.0f});
}

float TadpoleHabitat3D::IsLineToLightBlocked(const glm::vec3& world_pos) const {
    if (!barrier.active) return 0.0f;

    // Луч от точки к источнику света
    glm::vec3 ray_dir = light_pos - world_pos;
    float ray_len = glm::length(ray_dir);
    if (ray_len < 0.001f) return 0.0f;
    ray_dir /= ray_len;

    // Пересечение луча с плоскостью барьера
    float denom = glm::dot(barrier.normal, ray_dir);
    if (fabsf(denom) < 1e-6f) return 0.0f;  // луч параллелен плоскости

    float t = glm::dot(barrier.normal, barrier.center - world_pos) / denom;
    if (t <= 0.0f || t > ray_len) return 0.0f;  // пересечение позади или дальше света

    // Точка пересечения
    glm::vec3 hit = world_pos + ray_dir * t;

    // Проверка: внутри прямоугольника барьера?
    glm::vec3 u, v;
    if (fabsf(barrier.normal.x) < 0.9f) u = glm::normalize(glm::cross(barrier.normal, glm::vec3(1,0,0)));
    else u = glm::normalize(glm::cross(barrier.normal, glm::vec3(0,1,0)));
    v = glm::normalize(glm::cross(barrier.normal, u));

    glm::vec3 local = hit - barrier.center;
    float du = fabsf(glm::dot(local, u));
    float dv = fabsf(glm::dot(local, v));

    if (du <= barrier.width * 0.5f && dv <= barrier.height * 0.5f)
        return barrier.opacity;  // точка в тени
    return 0.0f;
}

void TadpoleHabitat3D::UpdateParticles(float dt) {
    for (auto& f : food) {
        f.pos.x += f.vel.x * dt; f.pos.y += f.vel.y * dt; f.pos.z += f.vel.z * dt;
        if (f.pos.y < -30.0f) { f.pos.y = -30.0f; f.vel.y *= -0.3f; }
        f.vel.y -= 0.01f * dt;
    }
}
