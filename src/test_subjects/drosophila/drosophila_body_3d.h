// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_body_3d.h — 3D-модель тела личинки дрозофилы (голова + сегменты A1–A8)
// для рендеринга во вьюпорте. Зеркало tadpole_body_3d, но проще: перистальтическая
// деформация сегментов (сокращение → короче и толще) вместо хвоста-ленты.

#pragma once
#include <glm/glm.hpp>
#include <cstdint>

class DrosophilaBody3D {
public:
    DrosophilaBody3D() = default;

    bool Init();                 // шейдер + геометрия сферы (нужен GL-контекст)
    void Shutdown();
    void Render(const glm::mat4& view, const glm::mat4& proj);

    // Анимация / поза (inline — чистое состояние, тестируется без GL)
    void SetPosition(float x, float y, float z) { position_ = {x, y, z}; }
    void SetHeading(float radians) { heading_ = radians; }
    void SetContraction(const float* c, int n) {
        for (int i = 0; i < segment_count && i < n && i < 16; i++)
            contraction_[i] = c[i];
    }

    // Чистая геометрия (тестируемая без GL): позиция и масштаб сегмента i.
    // Сокращение c → сегмент короче (z) и толще (x/y), как мышца.
    static void SegmentTransform(int i, float contraction,
                                float segment_spacing, float segment_radius, float segment_length,
                                glm::vec3& out_pos, glm::vec3& out_scale) {
        out_pos = glm::vec3(0.0f, 0.0f, -(float)i * segment_spacing);
        float shrink = 1.0f - contraction * 0.4f;
        float bulge  = 1.0f + contraction * 0.3f;
        out_scale = glm::vec3(segment_radius * bulge, segment_radius * bulge,
                              segment_length * 0.5f * shrink);
    }

    // Размеры тела (мировые единицы = мкм)
    float head_radius      = 3.0f;   // голова (эллипсоид)
    float segment_radius   = 2.0f;   // сегменты A1–A8
    float segment_length   = 6.0f;
    float segment_spacing  = 6.0f;
    int   segment_count    = 8;

    // Цвета
    glm::vec3 head_color = {0.72f, 0.58f, 0.42f};  // голова (склеротизированная, темнее)
    glm::vec3 body_color = {0.90f, 0.88f, 0.80f};  // тело (светлое)

    // Доступ к состоянию
    const glm::vec3& GetPosition() const { return position_; }
    float GetHeading() const { return heading_; }
    float contraction(int i) const { return (i >= 0 && i < segment_count) ? contraction_[i] : 0.0f; }

private:
    unsigned int shader_ = 0, vao_ = 0, vbo_ = 0, ebo_ = 0;
    int index_count_ = 0;

    glm::vec3 position_ = {0, 0, 0};
    float heading_ = 0.0f;
    float contraction_[16] = {0};  // до 16 сегментов

    void BuildSphereGeometry();
    unsigned int CompileShader(const char* vs, const char* fs);
    void SetUniforms(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& color);
};
