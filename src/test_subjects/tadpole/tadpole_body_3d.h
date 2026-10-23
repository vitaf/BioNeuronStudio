// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_body_3d.h — 3D-модель тела головастика для рендеринга во вьюпорте

#pragma once
#include <glm/glm.hpp>
#include <vector>
#include <cstdint>

// Forward declarations
struct Vec3;
struct NetworkModel;

// ── Рецептивные структуры на поверхности тела ──────────────────────────

struct SkinReceptor {
    glm::vec3 local_pos;
    uint32_t  neural_seg_id = 0;
    float     radius = 5.0f;
    bool      is_head = false;
    float     activation = 0.0f;  // 0..1 текущая активация касанием
};

struct Eye {
    glm::vec3 local_pos = {0, 0, 0};
    glm::vec3 look_dir = {0, 0, 1};
    float     fov_angle = 2.094f; // 120 градусов
    uint32_t  pineal_seg_id = 0;
    float     activation = 0.0f;  // 0..1 текущая активация светом
};

struct Neuromast {
    glm::vec3 local_pos;
    uint32_t  neural_seg_id = 0;
    float     sensitivity = 1.0f;
    float     activation = 0.0f;  // 0..1 текущая активация потоком
};

class TadpoleBody3D {
public:
    TadpoleBody3D() = default;

    bool Init();
    void Shutdown();
    void Render(const glm::mat4& view, const glm::mat4& proj);

    // Анимация
    void SetPose(float swim_phase, float turn_bias, float amplitude_factor = 1.0f);
    void SetJointAngles(const float* angles, int n);  // миотом-режим: углы суставов
    void SetPosition(float x, float y, float z);
    void SetHeading(float radians);

    bool use_myotome = false;  // true = рендерить хвост из joint_angles вместо синусоиды

    // Размеры тела (в мировых единицах = мкм)
    float head_radius_x = 3.0f;
    float head_radius_y = 2.0f;
    float head_radius_z = 2.5f;
    float trunk_length   = 30.0f;
    float trunk_radius   = 2.0f;
    float tail_length    = 60.0f;
    float tail_height    = 4.0f;
    int   tail_segments  = 16;

    // Цвета
    glm::vec3 body_color    = {0.2f, 0.6f, 0.3f};  // оливковый
    glm::vec3 tail_color    = {0.15f, 0.5f, 0.25f}; // темнее
    glm::vec3 eye_color     = {0.1f, 0.1f, 0.1f};   // чёрный
    glm::vec3 belly_color   = {0.8f, 0.85f, 0.7f};  // светлый

    // Моторный выход
    float left_mn_activation  = 0.0f;
    float right_mn_activation = 0.0f;

    // Доступ к состоянию
    const glm::vec3& GetPosition() const { return position_; }
    float GetHeading() const { return heading_; }
    float heading_ = 0.0f;  // public read

    // ── Визуализация роста (цветовые стадии) ─────────────────────────────
    bool  use_growth_colors = false;
    float growth_progress = 0.0f;
    int   current_segments = 2;
    int   target_segments = 10;

    // ── Рецептивный аппарат ─────────────────────────────────────────────
    std::vector<SkinReceptor> skin_receptors;
    Eye left_eye, right_eye;
    std::vector<Neuromast> lateral_line;
    bool receptors_bound_ = false;

public:
    void BindReceptors(const NetworkModel& network, float segment_spacing = 150.0f);
    bool IsReceptorsBound() const { return receptors_bound_; }

    // Запросы рецептивных полей
    struct TouchResult { uint32_t seg_id; int receptor_idx; float activation; };
    struct LateralLineResult { float total; float rostral; float caudal; int direction; };
    std::vector<TouchResult> QueryTouch(const glm::vec3& world_pos, float intensity) const;
    float QueryEye(const Eye& eye, const glm::vec3& world_light_pos, float intensity) const;
    LateralLineResult QueryLateralLine(const glm::vec3& world_flow_dir, float velocity) const;
    // Бинауральный слух: позиция источника + амплитуда → активация для левого/правого уха
    struct AuditoryResult { float left; float right; float itd; };
    AuditoryResult QueryAuditory(const glm::vec3& source_pos, float amplitude) const;

    // Вестибулярный аппарат: гравитация + ускорение → отолит/полукружный
    struct VestibularResult {
        float pitch;       // тангаж (наклон вперёд/назад), рад
        float roll;        // крен (наклон влево/вправо), рад
        float yaw_rate;    // угловая скорость (поворот), рад/с
        float linear_accel; // линейное ускорение тела, м/с²
    };
    VestibularResult QueryVestibular(const glm::vec3& gravity, const glm::vec3& body_velocity,
                                      float heading, float prev_heading, float dt) const;

    // Доступ к рецепторам для визуализации
    const std::vector<SkinReceptor>& GetSkinReceptors() const { return skin_receptors; }
    const Eye& GetLeftEye()  const { return left_eye; }
    const Eye& GetRightEye() const { return right_eye; }
    const std::vector<Neuromast>& GetLateralLine() const { return lateral_line; }

    float eye_activation_left  = 0.0f;
    float eye_activation_right = 0.0f;

private:
    unsigned int body_shader_ = 0;
    unsigned int body_vao_ = 0, body_vbo_ = 0, body_ebo_ = 0;
    unsigned int tail_vao_ = 0, tail_vbo_ = 0;
    unsigned int eye_vao_ = 0, eye_vbo_ = 0;
    unsigned int neuromast_vao_ = 0, neuromast_vbo_ = 0;

    int body_index_count_ = 0;
    int tail_vertex_count_ = 0;
    int eye_vert_count_[2] = {0, 0};
    int neuromast_count_ = 0;

    glm::vec3 position_ = {0, 0, 0};
    float swim_phase_ = 0.0f;
    float turn_bias_ = 0.0f;
    float amplitude_factor_ = 1.0f;

    // Миотом-режим: углы суставов хвоста
    std::vector<float> joint_angles_;

    // Геометрия
    void BuildBodyGeometry();
    void BuildTailGeometry();
    void BuildEyeGeometry();
    void BuildNeuromastGeometry();
    unsigned int CompileShader(const char* vertex_src, const char* fragment_src);
    void SetUniforms(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& color);
};
